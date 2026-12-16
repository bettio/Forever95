/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * MMSYSTEM for a 16-bit program (ADR-392): its version and devices, a
 * device's caps and an error text, the time calls, and its sounds. C major's
 * arpeggio, C:\WINDOWS\TUNE.WAV, plays by name with sndPlaySound, the one
 * sound the recording holds; QUIET.WAV, read into a global block, plays from
 * memory, and the program's own WAVE resource, as silent, with PlaySound.
 */
#include "kit.h"

#include <mmsystem.h>

/* Windows 95's MMSYSTEM has PlaySound, as Win32 has; Windows 3.1's headers do not. */
BOOL WINAPI PlaySound(LPCSTR pszSound, HINSTANCE hmod, DWORD fdwSound);
#define SND_RESOURCE 0x00040004L

#define QUIET_SIZE 4454

const char w16_name[] = "W16MMSYS";

static char text[MAXERRORLENGTH];

static void devices(void)
{
    WAVEOUTCAPS caps;
    UINT result;
    int length = 0;

    w16_line("devices");
    w16_hex("version", mmsystemGetVersion(), 4);
    w16_dec("wave_out", waveOutGetNumDevs());
    w16_dec("midi_out", midiOutGetNumDevs());
    w16_dec("wave_in", waveInGetNumDevs());
    w16_flush();
    result = waveOutGetDevCaps(0, &caps, sizeof(caps));
    w16_line("caps");
    w16_dec("result", result);
    w16_text("name", caps.szPname);
    w16_dec("channels", caps.wChannels);
    w16_hex("formats", caps.dwFormats, 8);
    w16_dec("none", waveOutGetDevCaps(5, &caps, sizeof(caps)));
    w16_flush();
    result = waveOutGetErrorText(MMSYSERR_ALLOCATED, text, sizeof(text));
    while (text[length] != '\0') {
        length++;
    }
    w16_line("error_text");
    w16_dec("result", result);
    w16_dec("length", length);
    w16_flush();
}

static void times(void)
{
    TIMECAPS caps;
    MMTIME time;
    DWORD before;
    DWORD last;
    int changes = 0;
    int fine = 0;
    UINT result;

    result = timeGetDevCaps(&caps, sizeof(caps));
    w16_line("time_caps");
    w16_dec("result", result);
    w16_dec("min", caps.wPeriodMin);
    w16_hex("max", caps.wPeriodMax, 4);
    w16_dec("small", timeGetDevCaps(&caps, 2));
    w16_dec("begin", timeBeginPeriod(1));
    w16_dec("end", timeEndPeriod(1));
    w16_dec("begin_0", timeBeginPeriod(0));
    w16_flush();
    /* The time moves by less than the 10 ms tick between some two reads. */
    before = timeGetTime();
    last = before;
    while (changes < 8 && timeGetTime() - before < 2000) {
        DWORD now = timeGetTime();

        if (now != last) {
            if (now - last < 10) {
                fine = 1;
            }
            changes++;
            last = now;
        }
    }
    result = timeGetSystemTime(&time, sizeof(time));
    w16_line("time");
    w16_dec("fine", fine);
    w16_dec("system", result);
    w16_dec("type", time.wType);
    w16_dec("system_later", time.u.ms >= last && time.u.ms - last < 1000);
    w16_flush();
}

static void sounds(void)
{
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, QUIET_SIZE);
    LPSTR quiet = block != NULL ? GlobalLock(block) : NULL;
    HFILE file = _lopen("C:\\WINDOWS\\QUIET.WAV", OF_READ);
    UINT read = 0;

    if (file != HFILE_ERROR) {
        read = _lread(file, quiet, QUIET_SIZE);
        _lclose(file);
    }
    w16_line("play");
    w16_dec("name", sndPlaySound("C:\\WINDOWS\\TUNE.WAV", SND_SYNC));
    w16_dec("read", read);
    w16_dec("memory", quiet != NULL && sndPlaySound(quiet, SND_SYNC | SND_MEMORY));
    w16_dec("resource", PlaySound("QUIET", (HINSTANCE) w16_init[5], SND_SYNC | SND_RESOURCE));
    w16_dec("missing", sndPlaySound("C:\\NOSUCH.WAV", SND_SYNC | SND_NODEFAULT));
    w16_dec("stop", sndPlaySound(NULL, 0));
    if (block != NULL) {
        GlobalUnlock(block);
        GlobalFree(block);
    }
}

int w16_main(void)
{
    devices();
    times();
    sounds();
    w16_flush();
    return 23;
}
