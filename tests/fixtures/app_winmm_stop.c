/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * An asynchronous sound stopped at the two moments its player and the caller
 * could miss each other (ADR-388). Stopped at once, before the player has
 * opened the device, it must not play on to its end. And the player closes the
 * device as soon as the stop gives its samples back, while the stop is still
 * at work on it: a thread is suspended inside a stop every time, which holds
 * it on its way out of the kernel for as long as the player needs. Every sound
 * is silence.
 */

#include "app_support.h"

__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpAttributes, int bManual, int bInitial,
                                                   const char *lpName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpAttributes, unsigned long dwStackSize,
                                                   void *lpStart, void *lpParameter,
                                                   unsigned long dwFlags, unsigned long *lpId);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) unsigned long __stdcall ResumeThread(void *hThread);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall SuspendThread(void *hThread);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall PlaySoundA(const char *pszSound, void *hmod,
                                               unsigned long fdwSound);

#define SND_SYNC 0x0000UL
#define SND_ASYNC 0x0001UL
#define SND_MEMORY 0x0004UL
#define SND_NOSTOP 0x0010UL

#define HEADER 44U
/* A tenth of a second, and two seconds, of signed 16-bit mono at 22050 Hz. */
#define SHORT_BYTES 4410UL
#define LONG_BYTES 88200UL

#define ROUNDS 10UL
#define HELD_MS 50UL
#define WAIT_MS 10000UL

static unsigned char short_wav[HEADER + SHORT_BYTES];
static unsigned char long_wav[HEADER + LONG_BYTES];

/* The stopping thread is about to stop its sound; it has. */
static void *stopping;
static void *stopped;
static volatile unsigned long playing;

static void put32(unsigned char *at, unsigned long value)
{
    at[0] = (unsigned char) value;
    at[1] = (unsigned char) (value >> 8);
    at[2] = (unsigned char) (value >> 16);
    at[3] = (unsigned char) (value >> 24);
}

static void put_text(unsigned char *at, const char *text)
{
    while (*text != '\0') {
        *at++ = (unsigned char) *text++;
    }
}

static void header_of(unsigned char *wav, unsigned long bytes)
{
    put_text(wav, "RIFF");
    put32(wav + 4, 36 + bytes);
    put_text(wav + 8, "WAVEfmt ");
    put32(wav + 16, 16);
    put32(wav + 20, 0x00010001UL);
    put32(wav + 24, 22050);
    put32(wav + 28, 44100);
    put32(wav + 32, 0x00100002UL);
    put_text(wav + 36, "data");
    put32(wav + 40, bytes);
}

static void say(const char *what, unsigned long number)
{
    static char line[96];
    char digits[11];
    unsigned long used = 0;
    unsigned long written;

    while (*what != '\0') {
        line[used++] = *what++;
    }
    line[used++] = ' ';
    app_dec(number, digits);
    for (const char *from = digits; *from != '\0'; from++) {
        line[used++] = *from;
    }
    line[used++] = '\r';
    line[used++] = '\n';
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, used, &written, 0);
}

/* A sound played to its end, tried until the device is there. */
static int plays(void)
{
    for (int tries = 0; tries < 100; tries++) {
        if (PlaySoundA((const char *) short_wav, 0, SND_MEMORY | SND_SYNC)) {
            return 1;
        }
        Sleep(50);
    }

    return 0;
}

static int start(unsigned long flags)
{
    return PlaySoundA((const char *) long_wav, 0, SND_MEMORY | SND_ASYNC | flags);
}

static unsigned long __stdcall stop_often(void *unused)
{
    (void) unused;
    for (unsigned long round = 0; round < ROUNDS; round++) {
        start(0);
        Sleep(HELD_MS);
        /* Refused, for the sound still plays. */
        if (!start(SND_NOSTOP)) {
            playing++;
        }
        SetEvent(stopping);
        PlaySoundA(0, 0, 0);
        SetEvent(stopped);
    }

    return 0;
}

void mainCRTStartup(void)
{
    unsigned long rounds = 0;
    unsigned long began;
    unsigned long id;
    void *thread;

    header_of(short_wav, SHORT_BYTES);
    header_of(long_wav, LONG_BYTES);
    say("a sound plays", (unsigned long) plays());

    began = GetTickCount();
    start(0);
    PlaySoundA(0, 0, 0);
    say("stopped at once, before its end", GetTickCount() - began < 1000);

    stopping = CreateEventA(0, 0, 0, 0);
    stopped = CreateEventA(0, 0, 0, 0);
    thread = CreateThread(0, 0, (void *) stop_often, 0, 0, &id);
    while (rounds < ROUNDS && WaitForSingleObject(stopping, WAIT_MS) == 0) {
        SuspendThread(thread);
        Sleep(HELD_MS);
        ResumeThread(thread);
        if (WaitForSingleObject(stopped, WAIT_MS) != 0) {
            break;
        }
        rounds++;
    }
    WaitForSingleObject(thread, WAIT_MS);
    say("sounds that played when they were stopped", playing);
    say("stops held and gone through", rounds);
    say("a sound plays after them", (unsigned long) plays());

    CloseHandle(thread);
    CloseHandle(stopping);
    CloseHandle(stopped);
    ExitProcess(0);
}
