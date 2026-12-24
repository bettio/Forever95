/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * MMSYSTEM, Windows 95's 16-bit multimedia module, for 16-bit programs
 * (ADR-392). Its sound calls are our WINMM.DLL's, in W16HOST's own process,
 * loaded when a program first asks: a W16HOST without it runs on as a
 * machine with no sound driver does. Its time calls need no WINMM: the time
 * is the kernel's milliseconds (0xF042), as WINMM's is. The calls that
 * would call back into 16-bit code from another thread, waveOut's streaming
 * and timeSetEvent, are not built.
 */

#include "w16_handlers.h"

#include "win32.h"

#define TIME_CALL 0xF042UL
#define TIME_MS 0x0001U
#define TIMERR_NOERROR 0U
#define TIMERR_NOCANDO 97U
/* The periods a 16-bit TIMECAPS' words can hold (PROVISIONAL until A1). */
#define TIME_PERIOD_MIN 1U
#define TIME_PERIOD_MAX 0xFFFFU
/* What mmsystemGetVersion answers: 3.10, as WINMM's (PROVISIONAL until A1). */
#define MMSYSTEM_VERSION 0x030AU
#define MMSYSERR_NOERROR 0U
#define MMSYSERR_BADDEVICEID 2U
#define MMSYSERR_NODRIVER 6U
#define MMSYSERR_INVALPARAM 11U
#define MAXERRORLENGTH 128U
#define WAVE_MAPPER_16 0xFFFFU
#define WAVE_MAPPER_32 0xFFFFFFFFUL

#define SND_MEMORY 0x00000004UL
#define SND_ALIAS_ID 0x00110000UL
#define SND_RESOURCE 0x00040004UL
/* What SND_RESOURCE adds to SND_MEMORY: the resource's bytes are handed on as memory. */
#define SND_RESOURCE_ONLY 0x00040000UL

/* The 16-bit structures' sizes: MMTIME, TIMECAPS and WAVEOUTCAPS with 16-bit UINTs. */
#define MMTIME16_SIZE 8U
#define TIMECAPS16_SIZE 4U
#define WAVEOUTCAPS16_SIZE 48U
#define PNAME_SIZE 32U

/* WINMM's WAVEOUTCAPSA. */
typedef struct
{
    WORD wMid;
    WORD wPid;
    DWORD vDriverVersion;
    char szPname[PNAME_SIZE];
    DWORD dwFormats;
    WORD wChannels;
    WORD wReserved1;
    DWORD dwSupport;
} WaveOutCaps32;

typedef BOOL(WINAPI *PlaySoundAProcedure)(const char *pszSound, HINSTANCE hmod, DWORD fdwSound);
typedef BOOL(WINAPI *SndPlaySoundAProcedure)(const char *lpszSound, UINT fuSound);
typedef UINT(WINAPI *NumDevsProcedure)(void);
typedef UINT(WINAPI *DevCapsProcedure)(UINT uDeviceID, WaveOutCaps32 *pwoc, UINT cbwoc);
typedef UINT(WINAPI *ErrorTextProcedure)(UINT mmrError, char *pszText, UINT cchText);

typedef struct
{
    bool tried;
    PlaySoundAProcedure play_sound;
    SndPlaySoundAProcedure snd_play_sound;
    NumDevsProcedure num_devs;
    DevCapsProcedure dev_caps;
    ErrorTextProcedure error_text;
} Winmm;

/* One task a process (ADR-276), so one set of calls, loaded once. */
static Winmm winmm;

static const Winmm *winmm_calls(void)
{
    if (!winmm.tried) {
        HINSTANCE module = LoadLibraryExA("WINMM.DLL", 0, 0);

        winmm.tried = true;
        if (module != 0) {
            winmm.play_sound = (PlaySoundAProcedure) GetProcAddress(module, "PlaySoundA");
            winmm.snd_play_sound = (SndPlaySoundAProcedure) GetProcAddress(module, "sndPlaySoundA");
            winmm.num_devs = (NumDevsProcedure) GetProcAddress(module, "waveOutGetNumDevs");
            winmm.dev_caps = (DevCapsProcedure) GetProcAddress(module, "waveOutGetDevCapsA");
            winmm.error_text = (ErrorTextProcedure) GetProcAddress(module, "waveOutGetErrorTextA");
        }
    }

    return &winmm;
}

static uint32_t milliseconds(void)
{
    uint32_t id = TIME_CALL;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "memory");

    return id;
}

static void put16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static void put32(uint8_t *at, uint32_t value)
{
    put16(at, value);
    put16(at + 2, value >> 16);
}

static bool write_far(W16Host *host, uint32_t far, const void *bytes, uint32_t size)
{
    return far != 0 && cpu_write(host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, bytes, size);
}

static const char *text_at(W16Host *host, uint32_t far)
{
    uint32_t length;

    return cpu_string_at(host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, &length);
}

/*
 * The host's pointer to the WAV image at @p far, whole as its RIFF header
 * sizes it; NULL when it is no RIFF image or runs past its segment.
 */
static const void *wave_image(W16Host *host, uint32_t far)
{
    uint8_t header[8];
    uint32_t size;

    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, header, sizeof(header)) ||
        header[0] != 'R' || header[1] != 'I' || header[2] != 'F' || header[3] != 'F') {
        return NULL;
    }
    size = (uint32_t) header[4] | (uint32_t) header[5] << 8 | (uint32_t) header[6] << 16 |
           (uint32_t) header[7] << 24;
    if (size > 0x10000UL) {
        return NULL;
    }

    return cpu_host_at(host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, size + 8U, false);
}

cpu_next_t mm16_Wep(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_ax(regs, 1);

    return CpuGoOn;
}

/* sndPlaySound(lpszSoundName, uFlags): WINMM's, with the name or the image in memory. */
cpu_next_t mm16_sndPlaySound(W16Host *host, GuestRegs *regs)
{
    uint32_t flags = w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    const Winmm *calls = winmm_calls();
    const void *sound = NULL;
    BOOL answer = FALSE;

    if (far != 0) {
        sound =
            (flags & SND_MEMORY) != 0 ? wave_image(host, far) : (const void *) text_at(host, far);
    }
    if (calls->snd_play_sound != NULL && (far == 0 || sound != NULL)) {
        answer = calls->snd_play_sound((const char *) sound, flags);
    }
    w16_set_ax(regs, (uint16_t) answer);

    return CpuGoOn;
}

/*
 * PlaySound(pszSound, hmod, fdwSound): WINMM's. A resource is the WAVE of
 * that name in the 16-bit module, handed on as memory; an alias's id goes
 * as it is.
 */
cpu_next_t mm16_PlaySound(W16Host *host, GuestRegs *regs)
{
    uint32_t flags = w16_arg32(host, regs, 0);
    uint16_t module = w16_arg16(host, regs, 4);
    uint32_t far = w16_arg32(host, regs, 6);
    const Winmm *calls = winmm_calls();
    const void *sound = NULL;
    BOOL answer = FALSE;

    if (far == 0 || (flags & SND_ALIAS_ID) == SND_ALIAS_ID) {
        sound = (const void *) (uintptr_t) far;
    } else if ((flags & SND_RESOURCE) == SND_RESOURCE) {
        uint32_t length;

        sound = w16_resource_of_type(host, module, "WAVE", far, &length);
        flags &= ~SND_RESOURCE_ONLY;
    } else if ((flags & SND_MEMORY) != 0) {
        sound = wave_image(host, far);
    } else {
        sound = text_at(host, far);
    }
    if (calls->play_sound != NULL && (far == 0 || sound != NULL)) {
        answer = calls->play_sound((const char *) sound, 0, flags);
    }
    w16_set_ax(regs, (uint16_t) answer);

    return CpuGoOn;
}

cpu_next_t mm16_mmsystemGetVersion(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_ax(regs, MMSYSTEM_VERSION);

    return CpuGoOn;
}

/*
 * The classes with no device, as WINMM answers them: recording, MIDI input, aux,
 * mixer, joystick. MIDI output too, though WINMM has a device on a PC with an FM
 * chip (STAND-IN until MMSYSTEM's midiOut calls are built here: a program that
 * saw the device would end at the first of them it made).
 */
cpu_next_t mm16_NoDevices(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_ax(regs, 0);

    return CpuGoOn;
}

cpu_next_t mm16_waveOutGetNumDevs(W16Host *host, GuestRegs *regs)
{
    const Winmm *calls = winmm_calls();

    (void) host;
    w16_set_ax(regs, (uint16_t) (calls->num_devs != NULL ? calls->num_devs() : 0));

    return CpuGoOn;
}

/*
 * waveOutGetDevCaps(uDeviceID, lpCaps, wSize): WINMM's caps in the 16-bit
 * WAVEOUTCAPS, as much of it as @p wSize holds. With no WINMM there is no
 * device to ask of.
 */
cpu_next_t mm16_waveOutGetDevCaps(W16Host *host, GuestRegs *regs)
{
    uint32_t size = w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    uint16_t device = w16_arg16(host, regs, 6);
    const Winmm *calls = winmm_calls();
    WaveOutCaps32 caps;
    uint8_t out[WAVEOUTCAPS16_SIZE];
    UINT answer = MMSYSERR_BADDEVICEID;

    if (calls->dev_caps != NULL) {
        answer = calls->dev_caps(device == WAVE_MAPPER_16 ? WAVE_MAPPER_32 : device, &caps,
                                 sizeof(caps));
    }
    if (answer == MMSYSERR_NOERROR && size != 0) {
        put16(out, caps.wMid);
        put16(out + 2, caps.wPid);
        put16(out + 4, caps.vDriverVersion);
        for (uint32_t at = 0; at < PNAME_SIZE; at++) {
            out[6 + at] = (uint8_t) caps.szPname[at];
        }
        put32(out + 38, caps.dwFormats);
        put16(out + 42, caps.wChannels);
        put32(out + 44, caps.dwSupport);
        if (!write_far(host, far, out, size < sizeof(out) ? size : sizeof(out))) {
            answer = MMSYSERR_INVALPARAM;
        }
    }
    w16_set_ax(regs, (uint16_t) answer);

    return CpuGoOn;
}

/* waveOutGetErrorText(wError, lpText, wSize): WINMM's answer and its text, cut to @p wSize. */
cpu_next_t mm16_waveOutGetErrorText(W16Host *host, GuestRegs *regs)
{
    uint32_t size = w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    uint16_t error = w16_arg16(host, regs, 6);
    const Winmm *calls = winmm_calls();
    char text[MAXERRORLENGTH];
    UINT answer = MMSYSERR_NODRIVER;
    uint32_t length = 0;

    text[0] = '\0';
    if (calls->error_text != NULL) {
        answer = calls->error_text(error, text, size < sizeof(text) ? size : sizeof(text));
    }
    while (text[length] != '\0') {
        length++;
    }
    if (size != 0 && !write_far(host, far, text, length + 1U)) {
        answer = MMSYSERR_INVALPARAM;
    }
    w16_set_ax(regs, (uint16_t) answer);

    return CpuGoOn;
}

/* timeGetSystemTime(lpTime, wSize): the time in milliseconds, in an MMTIME large enough. */
cpu_next_t mm16_timeGetSystemTime(W16Host *host, GuestRegs *regs)
{
    uint32_t size = w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    uint8_t time[6];

    if (size >= MMTIME16_SIZE) {
        put16(time, TIME_MS);
        put32(time + 2, milliseconds());
        (void) write_far(host, far, time, sizeof(time));
    }
    w16_set_ax(regs, TIMERR_NOERROR);

    return CpuGoOn;
}

/* timeGetDevCaps(lpTimeCaps, wSize): the periods a 16-bit TIMECAPS holds. */
cpu_next_t mm16_timeGetDevCaps(W16Host *host, GuestRegs *regs)
{
    uint32_t size = w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    uint8_t caps[TIMECAPS16_SIZE];

    put16(caps, TIME_PERIOD_MIN);
    put16(caps + 2, TIME_PERIOD_MAX);
    w16_set_ax(regs, size >= TIMECAPS16_SIZE && write_far(host, far, caps, sizeof(caps))
                         ? TIMERR_NOERROR
                         : TIMERR_NOCANDO);

    return CpuGoOn;
}

/* timeBeginPeriod(wPeriod) and timeEndPeriod(wPeriod): any period the caps name. */
cpu_next_t mm16_timePeriod(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_arg16(host, regs, 0) < TIME_PERIOD_MIN ? TIMERR_NOCANDO : TIMERR_NOERROR);

    return CpuGoOn;
}

cpu_next_t mm16_timeGetTime(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_dx_ax(regs, milliseconds());

    return CpuGoOn;
}
