/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * MMSYSTEM's Media Control Interface for 16-bit code, over WINMM.DLL's. A
 * command's parameters are a block of DWORDs that is the same in both widths
 * but for what points somewhere or is a window: those are widened in a copy,
 * and what the command answers goes back into the program's block
 * (gui.w16_mci). Without WINMM.DLL there is no device to be opened.
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define MCI_OPEN 0x0803U
#define MCI_CLOSE 0x0804U
#define MCI_PLAY 0x0806U
#define MCI_SEEK 0x0807U
#define MCI_STOP 0x0808U
#define MCI_PAUSE 0x0809U
#define MCI_INFO 0x080AU
#define MCI_GETDEVCAPS 0x080BU
#define MCI_SET 0x080DU
#define MCI_RECORD 0x080FU
#define MCI_SAVE 0x0813U
#define MCI_STATUS 0x0814U
#define MCI_LOAD 0x0850U
#define MCI_RESUME 0x0855U

#define MCI_NOTIFY 0x00000001UL
#define MCI_OPEN_ELEMENT 0x00000200UL
#define MCI_OPEN_ALIAS 0x00000400UL
#define MCI_OPEN_ELEMENT_ID 0x00000800UL
#define MCI_OPEN_TYPE_ID 0x00001000UL
#define MCI_OPEN_TYPE 0x00002000UL
/* A sequencer's or a wave device's own settings, whose values follow the common ones. Some of the
 * flags are for either, one thing for the one and another for the other. */
#define MCI_DEVICE_SETTINGS 0x01FF0000UL

#define MCIERR_UNRECOGNIZED_COMMAND 261U
#define MCIERR_CANNOT_LOAD_DRIVER 266U
#define MCIERR_DRIVER 278U
#define MCIERR_NULL_PARAMETER_BLOCK 297U
#define FIRST_CONTROL_ERROR 256U
#define FIRST_DRIVER_ERROR 512U

/* "MMSYSTEM" with an error's three digits and a space, before its text. */
#define NUMBER_LENGTH 12U
#define ERROR_TEXT_SIZE (128U + NUMBER_LENGTH)

/* Where each DWORD is: the window to be told, the answer, an open's texts. */
#define BLOCK_WINDOW 0U
#define BLOCK_ANSWER 1U
#define BLOCK_TEXT 1U
#define BLOCK_TEXT_SIZE 2U
#define BLOCK_TYPE 2U
#define BLOCK_ELEMENT 3U
#define BLOCK_ALIAS 4U
#define BLOCK_MOST 11U
/* A sequencer's MCI_SET; a wave device's is the longest. */
#define BLOCK_SEQUENCER 8U

/* A command's block: its DWORDs, and the bytes of its answer, after the window. */
typedef struct
{
    uint16_t command;
    uint8_t count;
    uint8_t answer;
} CommandBlock;

static const CommandBlock blocks[] = {
    {MCI_OPEN, 5, 2}, {MCI_CLOSE, 1, 0},  {MCI_PLAY, 3, 0}, {MCI_SEEK, 2, 0},
    {MCI_STOP, 1, 0}, {MCI_PAUSE, 1, 0},  {MCI_INFO, 3, 0}, {MCI_GETDEVCAPS, 3, 4},
    {MCI_SET, 3, 0},  {MCI_RECORD, 3, 0}, {MCI_SAVE, 2, 0}, {MCI_STATUS, 4, 4},
    {MCI_LOAD, 2, 0}, {MCI_RESUME, 1, 0},
};

typedef DWORD(WINAPI *SendCommandProcedure)(UINT IDDevice, UINT uMsg, DWORD fdwCommand,
                                            DWORD dwParam);
typedef BOOL(WINAPI *ErrorStringProcedure)(DWORD fdwError, char *lpszErrorText, UINT cchErrorText);
typedef UINT(WINAPI *ErrorTextProcedure)(UINT mmrError, char *pszText, UINT cchText);

void *w16_winmm_call(const char *name)
{
    static HINSTANCE module;

    if (module == NULL) {
        module = LoadLibraryExA("WINMM.DLL", NULL, 0);
    }

    return module != NULL ? GetProcAddress(module, name) : NULL;
}

static const CommandBlock *block_of(uint16_t command)
{
    for (uint32_t at = 0; at < sizeof(blocks) / sizeof(blocks[0]); at++) {
        if (blocks[at].command == command) {
            return &blocks[at];
        }
    }

    return NULL;
}

/* The text that a block's DWORD points at, where it is; false for a bad pointer. */
static bool widen_text(W16Host *host, DWORD *text)
{
    uint32_t length = 0;
    const char *at =
        cpu_string_at(host->vm, (uint16_t) (*text >> 16), *text & DOS_OFFSET_MASK, &length);
    bool good = at != NULL || *text == 0;

    *text = (DWORD) (uintptr_t) at;

    return good;
}

/* What points in a block widened; false for a bad pointer. */
static bool widen(W16Host *host, uint16_t command, DWORD flags, DWORD *block)
{
    bool good = true;

    if ((flags & MCI_NOTIFY) != 0) {
        block[BLOCK_WINDOW] = w16_window32(host, (uint16_t) block[BLOCK_WINDOW]);
    }
    switch (command) {
    case MCI_OPEN:
        block[BLOCK_ANSWER] = 0;
        if ((flags & (MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID)) == MCI_OPEN_TYPE) {
            good = widen_text(host, &block[BLOCK_TYPE]);
        }
        if ((flags & (MCI_OPEN_ELEMENT | MCI_OPEN_ELEMENT_ID)) == MCI_OPEN_ELEMENT) {
            good = widen_text(host, &block[BLOCK_ELEMENT]) && good;
        }
        if ((flags & MCI_OPEN_ALIAS) != 0) {
            good = widen_text(host, &block[BLOCK_ALIAS]) && good;
        }
        return good;
    case MCI_SAVE:
    case MCI_LOAD:
        return widen_text(host, &block[BLOCK_TEXT]);
    case MCI_INFO: {
        uint32_t far = block[BLOCK_TEXT];
        void *text = far != 0 && block[BLOCK_TEXT_SIZE] != 0
                         ? cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                       block[BLOCK_TEXT_SIZE], true)
                         : NULL;

        block[BLOCK_TEXT] = (DWORD) (uintptr_t) text;
        return text != NULL || far == 0 || block[BLOCK_TEXT_SIZE] == 0;
    }
    default:
        return true;
    }
}

/* MCI_SET's block, as far as it goes: a wave device's is longer than a sequencer's, and the flags
 * do not say which it is. */
static uint32_t settings_count(W16Host *host, uint32_t far)
{
    return cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                       BLOCK_MOST * (uint32_t) sizeof(DWORD), false) != NULL
               ? BLOCK_MOST
               : BLOCK_SEQUENCER;
}

/* A command with its block: WINMM's answer, MCI's number for an error. */
static DWORD send_command(W16Host *host, UINT device, uint16_t command, DWORD flags, uint32_t far)
{
    SendCommandProcedure send = (SendCommandProcedure) w16_winmm_call("mciSendCommandA");
    const CommandBlock *known = block_of(command);
    DWORD block[BLOCK_MOST] = {0};
    uint32_t count = known == NULL ? 0U
                     : command == MCI_SET && (flags & MCI_DEVICE_SETTINGS) != 0
                         ? settings_count(host, far)
                         : known->count;
    DWORD error;

    if (send == NULL) {
        return MCIERR_CANNOT_LOAD_DRIVER;
    }
    if (far == 0) {
        return send(device, command, flags, 0);
    }
    if (known == NULL) {
        return MCIERR_UNRECOGNIZED_COMMAND;
    }
    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, block,
                  count * (uint32_t) sizeof(block[0])) ||
        !widen(host, command, flags, block)) {
        return MCIERR_NULL_PARAMETER_BLOCK;
    }
    error = send(device, command, flags, (DWORD) (uintptr_t) block);
    if (known->answer != 0) {
        (void) cpu_write(host->vm, (uint16_t) (far >> 16),
                         (far & DOS_OFFSET_MASK) + (uint32_t) sizeof(block[0]),
                         &block[BLOCK_ANSWER], known->answer);
    }

    return error;
}

/* mciSendCommand(uDeviceID, uMessage, dwParam1, dwParam2). */
cpu_next_t mm16_mciSendCommand(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, send_command(host, w16_arg16(host, regs, 10), w16_arg16(host, regs, 8),
                                     w16_arg32(host, regs, 4), w16_arg32(host, regs, 0)));

    return CpuGoOn;
}

/*
 * The words for an error as 16-bit code has them, the number in front but for
 * none: below 256 the sound calls' own, from 512 on, or with a device's number
 * in the high half, one text for whatever a driver means. False for a number
 * without a text.
 */
static bool words_for(DWORD error, char *words, UINT size)
{
    ErrorTextProcedure sound = (ErrorTextProcedure) w16_winmm_call("waveOutGetErrorTextA");
    ErrorStringProcedure control = (ErrorStringProcedure) w16_winmm_call("mciGetErrorStringA");

    if (error < FIRST_CONTROL_ERROR) {
        return sound != NULL && sound(error, words, size) == 0;
    }
    error = error < FIRST_DRIVER_ERROR ? error : MCIERR_DRIVER;
    (void) wsprintfA(words, "MMSYSTEM%03lu ", error);

    return control != NULL && control(error, words + NUMBER_LENGTH, size - NUMBER_LENGTH);
}

/* mciGetErrorString(wError, lpstrBuffer, uLength): whether there is a text for the number. */
cpu_next_t mm16_mciGetErrorString(W16Host *host, GuestRegs *regs)
{
    uint32_t size = w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    DWORD error = w16_arg32(host, regs, 6);
    char *out =
        size != 0 ? cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, size, true)
                  : NULL;
    char words[ERROR_TEXT_SIZE] = "";
    bool known = out != NULL && words_for(error, words, sizeof(words));
    const char *from = known && error != 0 ? words : known ? words + NUMBER_LENGTH : "";
    uint32_t at = 0;

    for (; out != NULL && at + 1U < size && from[at] != '\0'; at++) {
        out[at] = from[at];
    }
    if (out != NULL) {
        out[at] = '\0';
    }
    w16_set_ax(regs, known ? 1U : 0U);

    return CpuGoOn;
}
