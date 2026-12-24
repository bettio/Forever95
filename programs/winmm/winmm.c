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

#include "fm_output.h"

/* What mmsystemGetVersion answers: 3.10, as MMSYSTEM's (PROVISIONAL). */
#define WINMM_VERSION 0x030AU

/* How many bytes of the buffer the words leave free (PROVISIONAL). */
#define ERROR_FORMAT_LENGTH 16U

CRITICAL_SECTION winmm_lock;

/*
 * Windows 95's words for the codes it knows, by code: the multimedia system's
 * own, from 0, waveOut's, from 32, and midiOut's, from 64. "MMSYSTEM" and the
 * code go before them (error_text).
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

static const char *const midi_texts[] = {
    "The MIDI header was not prepared. Use the Prepare function to prepare the header, and then "
    "try again.",
    "Media data is still playing. Reset the device, or wait until the data is finished playing.",
    "There are no instruments defined for MIDI mapper. Use the MIDI tab in 'Multimedia "
    "Properties' to set up instruments.",
    "The port is transmitting data to the device. Wait until the data has been transmitted, and "
    "then try again.",
    /* MIDIERR_NODEVICE has no words. */
    0,
    "The MIDI Instrument Description File (.IDF) is invalid. For more information, contact the "
    "file's manufacturer.",
    "A MIDI call was made which is invalid with the current open mode. Reopen the device with the "
    "correct mode.",
    "Driver condition - do not callback this input event",
};

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) instance;
    (void) reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        InitializeCriticalSection(&winmm_lock);
        InitializeCriticalSection(&winmm_midi_lock);
    }

    return TRUE;
}

UINT WINAPI mmsystemGetVersion(void)
{
    return WINMM_VERSION;
}

/* No device of these classes: no recording, no MIDI input, no mixer, no joystick (PROVISIONAL). */
UINT WINAPI waveInGetNumDevs(void)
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

/* Puts @p piece into @p text from @p at on, cut to @p size with its terminator: the new end. */
static UINT append(char *text, UINT size, UINT at, const char *piece)
{
    while (at + 1 < size && *piece != '\0') {
        text[at++] = *piece++;
    }
    text[at] = '\0';

    return at;
}

/*
 * An error's text as Windows 95 writes it: MMSYSTEM's name, the code in three
 * digits, a blank and the words, which are the system's own or, from @p first
 * on, one of the @p count of a class of devices. A code that has none answers
 * so, with an empty text; a size of 0 is no error, and nothing is written. The
 * words are cut four bytes sooner than they need be (PROVISIONAL).
 */
static MMRESULT error_text(MMRESULT error, const char *const *words, UINT first, UINT count,
                           char *text, UINT size)
{
    char start[] = "MMSYSTEM000 ";
    const char *found = 0;
    UINT room = size > ERROR_FORMAT_LENGTH ? size - ERROR_FORMAT_LENGTH : 1;
    UINT at;

    if (size == 0) {
        return MMSYSERR_NOERROR;
    }
    if (IsBadWritePtr(text, size)) {
        return MMSYSERR_INVALPARAM;
    }
    if (error < sizeof(system_texts) / sizeof(system_texts[0])) {
        found = system_texts[error];
    } else if (error >= first && error - first < count) {
        found = words[error - first];
    }
    text[0] = '\0';
    if (found == 0) {
        return MMSYSERR_BADERRNUM;
    }
    /* Every code that has words is below 100. */
    start[9] = (char) ('0' + error / 10);
    start[10] = (char) ('0' + error % 10);
    at = append(text, size, 0, start);
    append(text, at + room, at, found);

    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutGetErrorTextA(MMRESULT error, char *text, UINT size)
{
    return error_text(error, wave_texts, WAVERR_BADFORMAT,
                      sizeof(wave_texts) / sizeof(wave_texts[0]), text, size);
}

MMRESULT WINAPI midiOutGetErrorTextA(MMRESULT error, char *text, UINT size)
{
    return error_text(error, midi_texts, MIDIERR_UNPREPARED,
                      sizeof(midi_texts) / sizeof(midi_texts[0]), text, size);
}

void winmm_tell(DWORD kind, DWORD callback, HANDLE handle, UINT message, DWORD instance,
                DWORD first)
{
    switch (kind) {
    case CALLBACK_WINDOW:
        PostMessageA((HWND) callback, message, (WPARAM) handle, (LPARAM) first);
        break;
    case CALLBACK_THREAD:
        PostThreadMessageA(callback, message, (WPARAM) handle, (LPARAM) first);
        break;
    case CALLBACK_FUNCTION:
        ((WAVECALLBACK) callback)(handle, message, instance, first, 0);
        break;
    case CALLBACK_EVENT:
        SetEvent((HANDLE) callback);
        break;
    default:
        break;
    }
}
