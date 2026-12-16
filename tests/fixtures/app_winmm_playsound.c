/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * WINMM's PlaySoundA and sndPlaySoundA (ADR-388), over C: and the wave
 * device. The program writes C major's arpeggio and a fifth of a second of
 * silence to C:\WINDOWS as WAV files and names them in the sound scheme
 * (HKEY_CURRENT_USER\AppEvents\Schemes\Apps\.Default), then plays the tune by
 * its event, the one sound the harness hears; every other case plays
 * silence. It checks:
 *   - events and files that are not there, with SND_NODEFAULT and without a
 *     default to fall back on;
 *   - an event that names no file;
 *   - files, by PlaySoundA and sndPlaySoundA, and an event by sndPlaySoundA;
 *   - memory, and memory that is no WAV;
 *   - this program's WAVE resource;
 *   - SND_ASYNC refused by SND_NOSTOP while it plays and stopped by NULL;
 *   - SND_LOOP refused without SND_ASYNC and stopped by SND_PURGE with it;
 *   - SND_ALIAS_ID;
 *   - the default sound for an event that is not there, once ".Default"
 *     names one.
 * It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) long __stdcall RegCreateKeyA(void *hKey, const char *lpSubKey,
                                                   void **phkResult);
__declspec(dllimport) long __stdcall RegSetValueA(void *hKey, const char *lpSubKey,
                                                  unsigned long dwType, const char *lpData,
                                                  unsigned long cbData);
__declspec(dllimport) int __stdcall PlaySoundA(const char *pszSound, void *hmod,
                                               unsigned long fdwSound);
__declspec(dllimport) int __stdcall sndPlaySoundA(const char *lpszSound, unsigned int fuSound);

#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define REG_SZ 1UL

#define SND_SYNC 0x0000UL
#define SND_ASYNC 0x0001UL
#define SND_NODEFAULT 0x0002UL
#define SND_MEMORY 0x0004UL
#define SND_LOOP 0x0008UL
#define SND_NOSTOP 0x0010UL
#define SND_PURGE 0x0040UL
#define SND_ALIAS 0x00010000UL
#define SND_ALIAS_ID 0x00110000UL
#define SND_FILENAME 0x00020000UL
#define SND_RESOURCE 0x00040004UL
#define SND_ALIAS_SYSTEMASTERISK ('S' | ('*' << 8))

#define SCHEME "AppEvents\\Schemes\\Apps\\.Default\\"
#define TUNE_FILE "C:\\WINDOWS\\TUNE.WAV"
#define QUIET_FILE "C:\\WINDOWS\\QUIET.WAV"

/* tests/sound/arpeggio_s16.txt, as app_wave.c makes it (sound_check.py's samples). */
#define TUNE_AMPLITUDE 12000L
#define TUNE_NOTES 4
#define TUNE_FRAMES 27561UL
#define TUNE_BYTES (TUNE_FRAMES * 2)
#define QUIET_BYTES 8820UL
#define LONG_QUIET_BYTES 88200UL
#define HEADER 44

static const unsigned long note_frames[TUNE_NOTES] = {5512UL, 5512UL, 5512UL, 11025UL};
static const unsigned long note_steps[TUNE_NOTES] = {101920470UL, 128411750UL, 152708176UL,
                                                     203840959UL};

static unsigned char tune_wav[HEADER + TUNE_BYTES];
static unsigned char quiet_wav[HEADER + QUIET_BYTES];
static unsigned char long_quiet_wav[HEADER + LONG_QUIET_BYTES];
static unsigned char not_wav[64];

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void put32(unsigned char *at, unsigned long value)
{
    at[0] = (unsigned char) value;
    at[1] = (unsigned char) (value >> 8);
    at[2] = (unsigned char) (value >> 16);
    at[3] = (unsigned char) (value >> 24);
}

static void put16(unsigned char *at, unsigned long value)
{
    at[0] = (unsigned char) value;
    at[1] = (unsigned char) (value >> 8);
}

static void copy_bytes(unsigned char *to, const char *from, unsigned long count)
{
    for (unsigned long i = 0; i < count; i++) {
        to[i] = (unsigned char) from[i];
    }
}

/* A WAV header for @p bytes of signed 16-bit mono at 22050 Hz. */
static void header_of(unsigned char *wav, unsigned long bytes)
{
    copy_bytes(wav, "RIFF", 4);
    put32(wav + 4, 36 + bytes);
    copy_bytes(wav + 8, "WAVEfmt ", 8);
    put32(wav + 16, 16);
    put16(wav + 20, 1);
    put16(wav + 22, 1);
    put32(wav + 24, 22050);
    put32(wav + 28, 44100);
    put16(wav + 32, 2);
    put16(wav + 34, 16);
    copy_bytes(wav + 36, "data", 4);
    put32(wav + 40, bytes);
}

static long triangle(unsigned long phase)
{
    long top = (long) (phase >> 16);
    long value = top < 32768L ? top - 16384L : 49151L - top;

    return (value * TUNE_AMPLITUDE) >> 14;
}

static void make_sounds(void)
{
    unsigned long phase = 0;
    unsigned long at = HEADER;

    header_of(tune_wav, TUNE_BYTES);
    for (int note = 0; note < TUNE_NOTES; note++) {
        for (unsigned long frame = 0; frame < note_frames[note]; frame++) {
            long value = triangle(phase);

            tune_wav[at++] = (unsigned char) (value & 0xFF);
            tune_wav[at++] = (unsigned char) ((value >> 8) & 0xFF);
            phase += note_steps[note];
        }
    }
    header_of(quiet_wav, QUIET_BYTES);
    header_of(long_quiet_wav, LONG_QUIET_BYTES);
    for (unsigned long i = 0; i < sizeof(not_wav); i++) {
        not_wav[i] = (unsigned char) (i * 7);
    }
}

static int write_file(const char *path, const unsigned char *bytes, unsigned long size)
{
    void *file;
    unsigned long written = 0;
    int ok;

    CALL(file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0));
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(ok = WriteFile(file, bytes, size, &written, 0));
    CALL(CloseHandle(file));

    return ok && written == size;
}

/* An event of the scheme naming @p file; an empty @p file names no sound. */
static int set_event(const char *event, const char *file)
{
    char path[96];
    unsigned long at = 0;
    void *key = 0;
    long result;

    for (const char *from = SCHEME; *from != '\0'; from++) {
        path[at++] = *from;
    }
    for (const char *from = event; *from != '\0'; from++) {
        path[at++] = *from;
    }
    path[at] = '\0';
    CALL(result = RegCreateKeyA(HKEY_CURRENT_USER, path, &key));
    if (result != 0) {
        return 0;
    }
    CALL(result = RegSetValueA(key, ".Current", REG_SZ, file, app_strlen(file)));

    return result == 0;
}

static int play(const char *name, unsigned long flags)
{
    int played;

    CALL(played = PlaySoundA(name, 0, flags));

    return played;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *self;
    int ok;

    make_sounds();
    if (!write_file(TUNE_FILE, tune_wav, sizeof(tune_wav)) ||
        !write_file(QUIET_FILE, quiet_wav, sizeof(quiet_wav)) ||
        !set_event("Q104Tune", TUNE_FILE) || !set_event("Q104Quiet", QUIET_FILE) ||
        !set_event("Q104Silent", "")) {
        CALL(ExitProcess(APP_CHECKS_STATUS(checks)));
    }
    if (play("Q104Tune", SND_ALIAS | SND_SYNC | SND_NODEFAULT)) {
        checks |= APP_PLAYSOUND_ALIAS;
    }
    if (!play("Q104NoSuchEvent", SND_ALIAS | SND_SYNC | SND_NODEFAULT) &&
        !play("C:\\WINDOWS\\NONE.WAV", SND_FILENAME | SND_SYNC | SND_NODEFAULT) &&
        !play("Q104NoSuchEvent", SND_ALIAS | SND_SYNC)) {
        checks |= APP_PLAYSOUND_MISSING;
    }
    if (play("Q104Silent", SND_ALIAS | SND_SYNC | SND_NODEFAULT)) {
        checks |= APP_PLAYSOUND_NO_FILE;
    }
    CALL(ok = sndPlaySoundA(QUIET_FILE, SND_SYNC) && sndPlaySoundA("Q104Quiet", SND_SYNC));
    if (play(QUIET_FILE, SND_FILENAME | SND_SYNC) && ok) {
        checks |= APP_PLAYSOUND_FILE;
    }
    if (play((const char *) quiet_wav, SND_MEMORY | SND_SYNC) &&
        !play((const char *) not_wav, SND_MEMORY | SND_SYNC | SND_NODEFAULT)) {
        checks |= APP_PLAYSOUND_MEMORY;
    }
    CALL(self = GetModuleHandleA(0));
    CALL(ok = PlaySoundA("QUIET", self, SND_RESOURCE | SND_SYNC));
    if (ok) {
        checks |= APP_PLAYSOUND_RESOURCE;
    }
    if (play((const char *) long_quiet_wav, SND_MEMORY | SND_ASYNC) &&
        !play((const char *) quiet_wav, SND_MEMORY | SND_ASYNC | SND_NOSTOP) && play(0, 0) &&
        play((const char *) quiet_wav, SND_MEMORY | SND_SYNC | SND_NOSTOP)) {
        checks |= APP_PLAYSOUND_ASYNC;
    }
    if (!play((const char *) quiet_wav, SND_MEMORY | SND_LOOP | SND_SYNC) &&
        play((const char *) quiet_wav, SND_MEMORY | SND_LOOP | SND_ASYNC)) {
        CALL(Sleep(500));
        if (play(0, SND_PURGE) &&
            play((const char *) quiet_wav, SND_MEMORY | SND_SYNC | SND_NOSTOP)) {
            checks |= APP_PLAYSOUND_LOOP;
        }
    }
    if (set_event("SystemAsterisk", QUIET_FILE) &&
        play((const char *) SND_ALIAS_SYSTEMASTERISK, SND_ALIAS_ID | SND_SYNC)) {
        checks |= APP_PLAYSOUND_ALIAS_ID;
    }
    if (set_event(".Default", QUIET_FILE) && play("Q104NoSuchEvent", SND_ALIAS | SND_SYNC)) {
        checks |= APP_PLAYSOUND_DEFAULT;
    }
    if (stack_balanced) {
        checks |= APP_PLAYSOUND_STACK_BALANCE;
    }
    CALL(ExitProcess(APP_CHECKS_STATUS(checks)));
}
