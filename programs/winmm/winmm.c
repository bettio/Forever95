/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * WINMM.DLL, ours, in ring 3 (ADR-387). It plays through the kernel's wave
 * device (ADR-386); the classes it has no device for count none. Its calls are
 * at Windows 95's ordinals, and the ones not built answer a failure and say so
 * once a process (stubs.c, ADR-251).
 */

#include "winmm.h"

/* What mmsystemGetVersion answers: 3.10, as MMSYSTEM's (PROVISIONAL). */
#define WINMM_VERSION 0x030AU

CRITICAL_SECTION winmm_lock;

/*
 * Windows 95's texts for the codes it knows, by code: the multimedia system's
 * own, from 0, and waveOut's, from 32.
 */
static const char *const system_texts[] = {
    "The specified command was carried out.",
    "Undefined external error.",
    "A device ID has been used that is out of range for your system.",
    "The driver was not enabled.",
    "The specified device is already in use. Wait until it is free, and then try again.",
    "The specified device handle is invalid.",
    "There is no driver installed on your system.",
    "There is not enough memory available for this task. Quit one or more programs, and then try "
    "again.",
    "This function is not supported. Use the Capabilities function to determine what this driver "
    "supports.",
    "An error number was specified that is not defined in the system.",
    "An invalid flag was passed to a system function.",
    "An invalid parameter was passed to a system function.",
    "Handle being used simultaneously on another thread (eg callback).",
    "Specified alias not found in WIN.INI.",
    "The registry database is corrupt.",
    "The specified registry key was not found.",
    "The registry could not be opened or could not be read.",
    "The registry could not be written to.",
    "The specified registry key could not be deleted.",
    "The specified registry key value could not be found.",
    "The driver did not generate a valid OPEN callback.",
};

static const char *const wave_texts[] = {
    "The specified format cannot be translated or supported. Use the Capabilities function to "
    "view supported formats.",
    "Media data is still playing. Reset the device, or wait until the data is finished playing.",
    "The wave header was not prepared. Use the Prepare function to prepare the header, and then "
    "try again.",
    "Cannot open the device without using the WAVE_ALLOWSYNC flag. Use the flag, and then try "
    "again.",
};

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) instance;
    (void) reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        InitializeCriticalSection(&winmm_lock);
    }

    return TRUE;
}

UINT WINAPI mmsystemGetVersion(void)
{
    return WINMM_VERSION;
}

/* No device of these classes: no MIDI, no recording, no mixer, no joystick (PROVISIONAL). */
UINT WINAPI waveInGetNumDevs(void)
{
    return 0;
}

UINT WINAPI midiOutGetNumDevs(void)
{
    return 0;
}

UINT WINAPI midiInGetNumDevs(void)
{
    return 0;
}

UINT WINAPI auxGetNumDevs(void)
{
    return 0;
}

UINT WINAPI mixerGetNumDevs(void)
{
    return 0;
}

UINT WINAPI joyGetNumDevs(void)
{
    return 0;
}

/*
 * Milliseconds since the machine started, by the kernel's tick: steps of
 * 10 ms where Windows 95's are of 1 (PROVISIONAL until the time calls get
 * their own private call, ADR-387).
 */
DWORD WINAPI timeGetTime(void)
{
    return GetTickCount();
}

/* Periods of 1 to 1,000,000 ms, as Windows 95's timer answers them (PROVISIONAL). */
MMRESULT WINAPI timeGetDevCaps(TIMECAPS *caps, UINT size)
{
    if (caps == 0 || size < sizeof(TIMECAPS)) {
        return TIMERR_NOCANDO;
    }
    caps->wPeriodMin = 1;
    caps->wPeriodMax = 1000000;

    return TIMERR_NOERROR;
}

MMRESULT WINAPI timeBeginPeriod(UINT period)
{
    return period == 0 || period > 1000000 ? TIMERR_NOCANDO : TIMERR_NOERROR;
}

MMRESULT WINAPI timeEndPeriod(UINT period)
{
    return period == 0 || period > 1000000 ? TIMERR_NOCANDO : TIMERR_NOERROR;
}

/* Copies @p text into @p out, cut to @p size with its terminator; nothing for a size of 0. */
static void copy_text(char *out, UINT size, const char *text)
{
    UINT i = 0;

    if (out == 0 || size == 0) {
        return;
    }
    while (i + 1 < size && text[i] != '\0') {
        out[i] = text[i];
        i++;
    }
    out[i] = '\0';
}

MMRESULT WINAPI waveOutGetErrorTextA(MMRESULT error, char *text, UINT size)
{
    const char *found = 0;

    if (error < sizeof(system_texts) / sizeof(system_texts[0])) {
        found = system_texts[error];
    } else if (error >= WAVERR_BADFORMAT &&
               error - WAVERR_BADFORMAT < sizeof(wave_texts) / sizeof(wave_texts[0])) {
        found = wave_texts[error - WAVERR_BADFORMAT];
    }
    if (found == 0) {
        copy_text(text, size, system_texts[MMSYSERR_BADERRNUM]);
        return MMSYSERR_BADERRNUM;
    }
    if (text == 0 || size == 0) {
        return MMSYSERR_INVALPARAM;
    }
    copy_text(text, size, found);

    return MMSYSERR_NOERROR;
}
