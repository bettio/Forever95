/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is Windows program code, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What the programs that play MIDI files through MCI share (ADR-731): the part
 * of Windows 95's MMSYSTEM.H they use, and a song of their own. Like
 * app_support.h, everything here is static.
 */

#ifndef APP_MCI_H
#define APP_MCI_H

__declspec(dllimport) unsigned long __stdcall mciSendCommandA(unsigned int IDDevice,
                                                              unsigned int uMsg,
                                                              unsigned long fdwCommand,
                                                              unsigned long dwParam);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);

#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define INVALID_HANDLE_VALUE ((void *) -1)

#define MM_MCINOTIFY 0x3B9U
#define MCI_NOTIFY_SUCCESSFUL 1U
#define MCI_NOTIFY_SUPERSEDED 2U
#define MCI_NOTIFY_ABORTED 4U

#define MCI_OPEN 0x0803U
#define MCI_CLOSE 0x0804U
#define MCI_PLAY 0x0806U
#define MCI_SEEK 0x0807U
#define MCI_STOP 0x0808U
#define MCI_PAUSE 0x0809U
#define MCI_INFO 0x080AU
#define MCI_GETDEVCAPS 0x080BU
#define MCI_SET 0x080DU
#define MCI_STATUS 0x0814U
#define MCI_RESUME 0x0855U

#define MCI_ALL_DEVICE_ID ((unsigned int) -1)

#define MCI_NOTIFY 0x0001UL
#define MCI_WAIT 0x0002UL
#define MCI_FROM 0x0004UL
#define MCI_TO 0x0008UL
#define MCI_TRACK 0x0010UL

#define MCI_OPEN_SHAREABLE 0x0100UL
#define MCI_OPEN_ELEMENT 0x0200UL
#define MCI_OPEN_ALIAS 0x0400UL
#define MCI_OPEN_TYPE_ID 0x1000UL
#define MCI_OPEN_TYPE 0x2000UL

#define MCI_STATUS_ITEM 0x0100UL
#define MCI_STATUS_START 0x0200UL
#define MCI_STATUS_LENGTH 1UL
#define MCI_STATUS_POSITION 2UL
#define MCI_STATUS_NUMBER_OF_TRACKS 3UL
#define MCI_STATUS_MODE 4UL
#define MCI_STATUS_MEDIA_PRESENT 5UL
#define MCI_STATUS_TIME_FORMAT 6UL
#define MCI_STATUS_READY 7UL
#define MCI_SEQ_STATUS_TEMPO 0x4002UL
#define MCI_SEQ_STATUS_PORT 0x4003UL
#define MCI_SEQ_STATUS_OFFSET 0x4009UL
#define MCI_SEQ_STATUS_DIVTYPE 0x400AUL

#define MCI_MODE_STOP 525UL
#define MCI_MODE_PLAY 526UL
#define MCI_MODE_PAUSE 529UL

#define MCI_SET_TIME_FORMAT 0x0400UL
#define MCI_SEQ_SET_TEMPO 0x00010000UL
#define MCI_SEQ_SET_PORT 0x00020000UL
#define MCI_FORMAT_MILLISECONDS 0UL

#define MCI_GETDEVCAPS_ITEM 0x0100UL
#define MCI_GETDEVCAPS_CAN_PLAY 8UL

#define MCIERR_INVALID_DEVICE_ID 257UL
#define MCIERR_SEQ_PORT_INUSE 337UL
#define MCIERR_SEQ_PORT_NONEXISTENT 338UL

typedef struct
{
    unsigned long dwCallback;
    unsigned long wDeviceID;
    const char *lpstrDeviceType;
    const char *lpstrElementName;
    const char *lpstrAlias;
} MCI_OPEN_PARMSA;

/*
 * The song, 10 ms a tick and 2,400 ms long: A of 440 Hz by an ocarina, the F
 * below it by a vibraphone, A by a harp and F by a piano, 300 ms each, then
 * C, E and D above by the ocarina, 400 ms each, every note let go a tick before
 * the next. A trumpet holds a low note through either half, with its volume at 0
 * from the start, so that nobody hears it.
 */
#define SONG_FILE "C:\\TUNE.MID"

static const unsigned char song[] = {
    'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 1, 0, 3, 0, 100,
    /* A second a quarter note, a copyright and a name. */
    'M', 'T', 'r', 'k', 0, 0, 0, 27,
    0, 0xFF, 0x51, 3, 0x0F, 0x42, 0x40,
    0, 0xFF, 0x02, 4, 'M', 'i', 'n', 'e',
    0, 0xFF, 0x03, 4, 'T', 'u', 'n', 'e',
    0, 0xFF, 0x2F, 0,
    /* The ocarina, on channel 1. */
    'M', 'T', 'r', 'k', 0, 0, 0, 39,
    0, 0xC0, 79,
    0, 0x90, 69, 100, 29, 0x80, 69, 64,
    91, 0x90, 72, 100, 39, 0x80, 72, 64,
    1, 0x90, 76, 100, 39, 0x80, 76, 64,
    1, 0x90, 74, 100, 39, 0x80, 74, 64,
    0, 0xFF, 0x2F, 0,
    /* The vibraphone, the harp, the piano, and the trumpet nobody hears. */
    'M', 'T', 'r', 'k', 0, 0, 0, 57,
    0, 0xC1, 11, 0, 0xC2, 46, 0, 0xC3, 56, 0, 0xB3, 7, 0,
    0, 0x93, 52, 127,
    30, 0x91, 65, 100, 29, 0x81, 65, 64,
    1, 0x92, 69, 100, 29, 0x82, 69, 64,
    1, 0x94, 65, 100, 29, 0x84, 65, 64,
    1, 0x83, 52, 64, 0, 0x93, 52, 127,
    120, 0x83, 52, 64,
    0, 0xFF, 0x2F, 0,
};

static int write_file(const char *name, const void *bytes, unsigned long size)
{
    void *file = CreateFileA(name, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    int written = file != INVALID_HANDLE_VALUE && app_write(file, bytes, size);

    CloseHandle(file);

    return written;
}

#endif /* APP_MCI_H */
