/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The Media Control Interface by commands, as Visual Basic's multimedia
 * control uses it: a small MIDI file opened, asked of, moved in and closed;
 * what cannot be opened; and the texts for errors.
 */
#include "kit.h"
#include <mmsystem.h>

const char w16_name[] = "W16MCI";

/* Two quarter notes, 96 ticks each, at the usual tempo: a second of music. */
static const BYTE song[] = {'M',  'T', 'h', 'd', 0,   0,    0,   6,   0,  0,   0,    1,    0,
                            96,   'M', 'T', 'r', 'k', 0,    0,   0,   23, 0,   0xC0, 0,    0,
                            0x90, 60,  100, 96,  0x80, 60,  0,   0,   0x90, 64, 100, 96,   0x80,
                            64,   0,   0,   0xFF, 0x2F, 0};

static char path[144];

static void answered(const char *tag, DWORD error)
{
    w16_line(tag);
    w16_dec("error", error);
}

static UINT opened(const char *tag, LPCSTR type, LPCSTR element, LPCSTR alias)
{
    MCI_OPEN_PARMS open;
    DWORD flags = 0;
    DWORD error;

    open.dwCallback = 0;
    open.wDeviceID = 0;
    open.wReserved0 = 0;
    open.lpstrDeviceType = type;
    open.lpstrElementName = element;
    open.lpstrAlias = alias;
    flags |= type != NULL ? MCI_OPEN_TYPE : 0;
    flags |= element != NULL ? MCI_OPEN_ELEMENT : 0;
    flags |= alias != NULL ? MCI_OPEN_ALIAS : 0;
    error = mciSendCommand(0, MCI_OPEN, flags, (DWORD) (LPVOID) &open);
    answered(tag, error);
    if (error == 0) {
        w16_dec("device", open.wDeviceID != 0);
    }
    w16_flush();

    return open.wDeviceID;
}

static void status(UINT device, const char *tag, DWORD item)
{
    MCI_STATUS_PARMS asked;

    asked.dwCallback = 0;
    asked.dwReturn = 0x55555555L;
    asked.dwItem = item;
    asked.dwTrack = 0;
    answered(tag, mciSendCommand(device, MCI_STATUS, MCI_STATUS_ITEM, (DWORD) (LPVOID) &asked));
    w16_hex("is", asked.dwReturn, 8);
    w16_flush();
}

static void statuses(UINT device)
{
    status(device, "length", MCI_STATUS_LENGTH);
    status(device, "position", MCI_STATUS_POSITION);
    status(device, "mode", MCI_STATUS_MODE);
    status(device, "format", MCI_STATUS_TIME_FORMAT);
    status(device, "tracks", MCI_STATUS_NUMBER_OF_TRACKS);
}

static void info(UINT device, const char *tag, DWORD what)
{
    static char text[144];
    MCI_INFO_PARMS asked;

    asked.dwCallback = 0;
    asked.lpstrReturn = text;
    asked.dwRetSize = sizeof(text);
    answered(tag, mciSendCommand(device, MCI_INFO, what, (DWORD) (LPVOID) &asked));
    w16_text("text", what == MCI_INFO_FILE ? (lstrcmpi(text, path) == 0 ? "path" : text) : text);
    w16_flush();
}

static void error_text(DWORD error)
{
    static char text[129];

    text[0] = '\0';
    w16_line("text");
    w16_hex("of", error, 8);
    w16_dec("ok", mciGetErrorString(error, text, sizeof(text)));
    w16_text("is", text);
    w16_flush();
}

/* A command that tells a window when it is done: what the window hears. */
static void notified(UINT device, HWND hwnd)
{
    MCI_GENERIC_PARMS plain;
    MSG msg;
    int heard = 0;

    plain.dwCallback = MAKELONG(hwnd, 0);
    answered("notify", mciSendCommand(device, MCI_STOP, MCI_NOTIFY, (DWORD) (LPVOID) &plain));
    while (PeekMessage(&msg, NULL, MM_MCINOTIFY, MM_MCINOTIFY, PM_REMOVE)) {
        heard++;
        w16_dec("window", msg.hwnd == hwnd);
        w16_dec("wparam", msg.wParam);
        w16_dec("device", msg.lParam == (LPARAM) device);
    }
    w16_dec("heard", heard);
    w16_flush();
}

static HWND small_window(void)
{
    return CreateWindow("STATIC", "", WS_POPUP, 0, 0, 10, 10, NULL, NULL, (HINSTANCE) w16_init[5],
                        NULL);
}

/* A window whose number needs more than 16 bits outside: every place had another one before. */
static HWND window_in_a_used_place(void)
{
    int used;

    for (used = 0; used < 260; used++) {
        DestroyWindow(small_window());
    }

    return small_window();
}

int w16_main(void)
{
    HWND hwnd = window_in_a_used_place();
    MCI_SET_PARMS set;
    MCI_SEEK_PARMS seek;
    MCI_GETDEVCAPS_PARMS caps;
    MCI_GENERIC_PARMS plain;
    OFSTRUCT gone;
    HFILE file;
    UINT device;
    UINT second;

    GetTempFileName(0, "W16", 0, path);
    file = _lcreat(path, 0);
    _lwrite(file, (LPCSTR) song, sizeof(song));
    _lclose(file);
    device = opened("open", "sequencer", path, "tune");
    statuses(device);
    set.dwCallback = 0;
    set.dwTimeFormat = MCI_FORMAT_MILLISECONDS;
    set.dwAudio = 0;
    answered("set", mciSendCommand(device, MCI_SET, MCI_SET_TIME_FORMAT, (DWORD) (LPVOID) &set));
    w16_flush();
    statuses(device);
    seek.dwCallback = 0;
    seek.dwTo = 500;
    answered("seek", mciSendCommand(device, MCI_SEEK, MCI_TO, (DWORD) (LPVOID) &seek));
    w16_flush();
    status(device, "position", MCI_STATUS_POSITION);
    caps.dwCallback = 0;
    caps.dwReturn = 0x55555555L;
    caps.dwItem = MCI_GETDEVCAPS_DEVICE_TYPE;
    answered("caps", mciSendCommand(device, MCI_GETDEVCAPS, MCI_GETDEVCAPS_ITEM,
                                    (DWORD) (LPVOID) &caps));
    w16_dec("type", caps.dwReturn);
    w16_flush();
    info(device, "product", MCI_INFO_PRODUCT);
    info(device, "file", MCI_INFO_FILE);
    opened("again", "sequencer", path, "tune");
    second = opened("by_another_name", "sequencer", path, "second");
    if (second != 0) {
        answered("second_closed", mciSendCommand(second, MCI_CLOSE, 0, 0));
        w16_flush();
    }
    plain.dwCallback = 0;
    answered("stop", mciSendCommand(device, MCI_STOP, 0, (DWORD) (LPVOID) &plain));
    w16_flush();
    notified(device, hwnd);
    answered("close", mciSendCommand(device, MCI_CLOSE, 0, 0));
    w16_flush();
    status(device, "closed", MCI_STATUS_MODE);
    opened("no_file", "sequencer", "C:\\NOSUCH.W16", NULL);
    opened("no_type", "nosuch", path, NULL);
    answered("no_block", mciSendCommand(0, MCI_OPEN, MCI_OPEN_TYPE, 0));
    w16_flush();
    error_text(0);
    error_text(2);
    error_text(256);
    error_text(263);
    error_text(275);
    error_text(400);
    error_text(512);
    error_text(0x00010101UL);
    OpenFile(path, &gone, OF_DELETE);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 31;
}
