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
 *     names one;
 *   - mmio (ADR-394): the tune's file walked down to its WAVE form, its
 *     "fmt " chunk and its samples, each read back as written, a chunk that
 *     is not there not found, and a file that is not there not opened; its
 *     samples read in place from the open's buffer, as DirectX's samples
 *     read a WAV.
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
__declspec(dllimport) void *__stdcall GetProcessHeap(void);
__declspec(dllimport) void *__stdcall HeapAlloc(void *hHeap, unsigned long dwFlags,
                                                unsigned long dwBytes);
__declspec(dllimport) int __stdcall HeapFree(void *hHeap, unsigned long dwFlags, void *lpMem);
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

typedef struct
{
    unsigned long ckid;
    unsigned long cksize;
    unsigned long fccType;
    unsigned long dwDataOffset;
    unsigned long dwFlags;
} MMCKINFO;

typedef struct
{
    unsigned long dwFlags;
    unsigned long fccIOProc;
    void *pIOProc;
    unsigned int wErrorRet;
    void *htask;
    long cchBuffer;
    char *pchBuffer;
    char *pchNext;
    char *pchEndRead;
    char *pchEndWrite;
    long lBufOffset;
    long lDiskOffset;
    unsigned long adwInfo[3];
    unsigned long dwReserved1;
    unsigned long dwReserved2;
    void *hmmio;
} MMIOINFO;

__declspec(dllimport) void *__stdcall mmioOpenA(char *szFilename, MMIOINFO *lpmmioinfo,
                                                unsigned long dwOpenFlags);
__declspec(dllimport) long __stdcall mmioRead(void *hmmio, char *pch, long cch);
__declspec(dllimport) long __stdcall mmioSeek(void *hmmio, long lOffset, int iOrigin);
__declspec(dllimport) unsigned int __stdcall mmioDescend(void *hmmio, MMCKINFO *lpck,
                                                         const MMCKINFO *lpckParent,
                                                         unsigned int wFlags);
__declspec(dllimport) unsigned int __stdcall mmioAscend(void *hmmio, MMCKINFO *lpck,
                                                        unsigned int wFlags);
__declspec(dllimport) unsigned int __stdcall mmioClose(void *hmmio, unsigned int wFlags);
__declspec(dllimport) unsigned int __stdcall mmioSetBuffer(void *hmmio, char *pchBuffer,
                                                           long cchBuffer, unsigned int wFlags);
__declspec(dllimport) unsigned int __stdcall mmioGetInfo(void *hmmio, MMIOINFO *lpmmioinfo,
                                                         unsigned int wFlags);
__declspec(dllimport) unsigned int __stdcall mmioSetInfo(void *hmmio, const MMIOINFO *lpmmioinfo,
                                                         unsigned int wFlags);
__declspec(dllimport) unsigned int __stdcall mmioAdvance(void *hmmio, MMIOINFO *lpmmioinfo,
                                                         unsigned int wFlags);

#define FOURCC(a, b, c, d)                                                                         \
    ((unsigned long) (a) | (unsigned long) (b) << 8 | (unsigned long) (c) << 16 |                  \
     (unsigned long) (d) << 24)
#define MMIO_READ 0x00000000UL
#define MMIO_ALLOCBUF 0x00010000UL
#define MMIO_FINDCHUNK 0x0010U
#define MMIO_FINDRIFF 0x0020U
#define MMIOERR_CHUNKNOTFOUND 265U
#define MMSYSERR_INVALHANDLE 5U
#define MMIOERR_UNBUFFERED 266U
#define MMIO_DEFAULTBUFFER 8192L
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
static unsigned char read_back[TUNE_BYTES + 16];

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

static int same_bytes(const unsigned char *a, const unsigned char *b, unsigned long count)
{
    for (unsigned long i = 0; i < count; i++) {
        if (a[i] != b[i]) {
            return 0;
        }
    }

    return 1;
}

/* The tune's file opened and into its WAVE form, from the start: 0 when either fails. */
static void *open_form(MMCKINFO *riff)
{
    static char tune[] = TUNE_FILE;
    void *mmio;
    unsigned int answer;

    CALL(mmio = mmioOpenA(tune, 0, MMIO_READ | MMIO_ALLOCBUF));
    if (mmio == 0) {
        return 0;
    }
    app_fill(riff, 0, sizeof(*riff));
    riff->fccType = FOURCC('W', 'A', 'V', 'E');
    CALL(answer = mmioDescend(mmio, riff, 0, MMIO_FINDRIFF));
    if (answer != 0 || riff->ckid != FOURCC('R', 'I', 'F', 'F') ||
        riff->cksize != 36 + TUNE_BYTES || riff->dwDataOffset != 8) {
        CALL(mmioClose(mmio, 0));
        return 0;
    }

    return mmio;
}

/*
 * The tune's file by its chunks: a chunk of an id its form lacks is looked
 * for past "fmt " and "data" and not found; its "fmt " and "data" chunks are
 * read back as written; past the form's end there is no chunk; a closed
 * handle reads nothing; a file that is not there does not open.
 */
static int mmio_walked(void)
{
    static char none[] = "C:\\WINDOWS\\NONE.WAV";
    MMIOINFO info;
    MMCKINFO riff;
    MMCKINFO chunk;
    void *mmio;
    unsigned int answer;
    long got;
    int ok;

    app_fill(&info, 0, sizeof(info));
    CALL(mmio = mmioOpenA(none, &info, MMIO_READ));
    if (mmio != 0 || info.wErrorRet == 0) {
        return 0;
    }
    mmio = open_form(&riff);
    if (mmio == 0) {
        return 0;
    }
    app_fill(&chunk, 0, sizeof(chunk));
    chunk.ckid = FOURCC('j', 'u', 'n', 'k');
    CALL(answer = mmioDescend(mmio, &chunk, &riff, MMIO_FINDCHUNK));
    CALL(mmioClose(mmio, 0));
    if (answer != MMIOERR_CHUNKNOTFOUND) {
        return 0;
    }
    mmio = open_form(&riff);
    if (mmio == 0) {
        return 0;
    }
    app_fill(&chunk, 0, sizeof(chunk));
    chunk.ckid = FOURCC('f', 'm', 't', ' ');
    CALL(answer = mmioDescend(mmio, &chunk, &riff, MMIO_FINDCHUNK));
    CALL(got = mmioRead(mmio, (char *) read_back, 16));
    ok = answer == 0 && chunk.cksize == 16 && chunk.dwDataOffset == 20 && got == 16 &&
         same_bytes(read_back, tune_wav + 20, 16);
    CALL(answer = mmioAscend(mmio, &chunk, 0));
    ok = ok && answer == 0;
    app_fill(&chunk, 0, sizeof(chunk));
    chunk.ckid = FOURCC('d', 'a', 't', 'a');
    CALL(answer = mmioDescend(mmio, &chunk, &riff, MMIO_FINDCHUNK));
    CALL(got = mmioRead(mmio, (char *) read_back, sizeof(read_back)));
    ok = ok && answer == 0 && chunk.cksize == TUNE_BYTES && chunk.dwDataOffset == HEADER &&
         got == TUNE_BYTES && same_bytes(read_back, tune_wav + HEADER, TUNE_BYTES);
    CALL(got = mmioRead(mmio, (char *) read_back, 16));
    ok = ok && got == 0;
    CALL(answer = mmioAscend(mmio, &riff, 0));
    ok = ok && answer == 0;
    app_fill(&chunk, 0, sizeof(chunk));
    CALL(answer = mmioDescend(mmio, &chunk, 0, 0));
    ok = ok && answer == MMIOERR_CHUNKNOTFOUND;
    CALL(answer = mmioClose(mmio, 0));
    CALL(got = mmioRead(mmio, (char *) read_back, 16));

    return ok && answer == 0 && got == -1;
}

/*
 * mmioSeek on the tune's file (a game moves through its WAVs so): from the
 * start, from where it stands and from the end, a read where it lands, a bad
 * origin, and a handle closed.
 */
static int mmio_seeks(void)
{
    MMCKINFO riff;
    void *mmio = open_form(&riff);
    long at;
    long got;
    int ok;

    if (mmio == 0) {
        return 0;
    }
    CALL(at = mmioSeek(mmio, 0, 1));
    ok = at == 12;
    CALL(at = mmioSeek(mmio, 20, 0));
    CALL(got = mmioRead(mmio, (char *) read_back, 16));
    ok = ok && at == 20 && got == 16 && same_bytes(read_back, tune_wav + 20, 16);
    CALL(at = mmioSeek(mmio, 0, 2));
    ok = ok && at == HEADER + TUNE_BYTES;
    CALL(at = mmioSeek(mmio, -4, 1));
    CALL(got = mmioRead(mmio, (char *) read_back, 16));
    ok = ok && at == HEADER + TUNE_BYTES - 4 && got == 4 &&
         same_bytes(read_back, tune_wav + HEADER + TUNE_BYTES - 4, 4);
    CALL(at = mmioSeek(mmio, 0, 3));
    ok = ok && at == -1;
    CALL(mmioClose(mmio, 0));
    CALL(at = mmioSeek(mmio, 0, 0));

    return ok && at == -1;
}

/*
 * The tune's samples read in place, as DirectX's samples read a WAV: from
 * the buffer an MMIO_ALLOCBUF open holds, refilled by mmioAdvance at its
 * end, the open's place taken back by mmioSetInfo (the file's end next); an
 * open without a buffer has none to advance.
 */
static int mmio_in_place(void)
{
    static char tune[] = TUNE_FILE;
    MMCKINFO riff;
    MMCKINFO chunk;
    MMIOINFO info;
    void *mmio = open_form(&riff);
    unsigned int answer;
    unsigned long i;
    long at;
    long got;
    int ok;

    if (mmio == 0) {
        return 0;
    }
    app_fill(&chunk, 0, sizeof(chunk));
    chunk.ckid = FOURCC('d', 'a', 't', 'a');
    CALL(answer = mmioDescend(mmio, &chunk, &riff, MMIO_FINDCHUNK));
    ok = answer == 0;
    app_fill(&info, 0, sizeof(info));
    CALL(answer = mmioGetInfo(mmio, &info, 0));
    ok = ok && answer == 0 && info.cchBuffer == MMIO_DEFAULTBUFFER && info.pchBuffer != 0;
    for (i = 0; ok && i < TUNE_BYTES; i++) {
        if (info.pchNext == info.pchEndRead) {
            CALL(answer = mmioAdvance(mmio, &info, MMIO_READ));
            ok = answer == 0 && info.pchNext != info.pchEndRead;
        }
        if (ok) {
            read_back[i] = (unsigned char) *info.pchNext++;
        }
    }
    CALL(answer = mmioSetInfo(mmio, &info, 0));
    CALL(at = mmioSeek(mmio, 0, 1));
    CALL(got = mmioRead(mmio, (char *) read_back + TUNE_BYTES, 16));
    ok = ok && answer == 0 && at == HEADER + TUNE_BYTES && got == 0 &&
         same_bytes(read_back, tune_wav + HEADER, TUNE_BYTES);
    CALL(mmioClose(mmio, 0));
    CALL(mmio = mmioOpenA(tune, 0, MMIO_READ));
    if (mmio == 0) {
        return 0;
    }
    app_fill(&info, 0, sizeof(info));
    CALL(answer = mmioGetInfo(mmio, &info, 0));
    ok = ok && answer == 0 && info.cchBuffer == 0 && info.pchBuffer == 0;
    CALL(answer = mmioAdvance(mmio, &info, MMIO_READ));
    CALL(mmioClose(mmio, 0));

    return ok && answer == MMIOERR_UNBUFFERED;
}

/* The open stands at AT, with BUFFER of SIZE bytes, empty, and reads the tune on from there. */
static int reads_on(void *mmio, const char *buffer, long size, long at, long count)
{
    MMIOINFO info;
    unsigned int answer;
    long where;
    long got;

    app_fill(&info, 0, sizeof(info));
    CALL(answer = mmioGetInfo(mmio, &info, 0));
    CALL(where = mmioSeek(mmio, 0, 1));
    CALL(got = mmioRead(mmio, (char *) read_back, count));

    return answer == 0 && info.cchBuffer == size && (buffer == 0 || info.pchBuffer == buffer) &&
           (info.pchBuffer != 0) == (size != 0) && info.pchNext == info.pchBuffer &&
           info.pchEndRead == info.pchBuffer && where == at && got == count &&
           same_bytes(read_back, tune_wav + at, (unsigned long) count);
}

#define OWN_BUFFER 100L

/*
 * An open given a buffer of the program's, then one of WINMM's own, then none,
 * reading on in between from where it stood. The program's is still its own to
 * free at the end.
 */
static int mmio_set_buffer(void)
{
    static char tune[] = TUNE_FILE;
    char *buffer;
    void *mmio;
    unsigned int answer;
    long at = 5;
    int freed;
    int ok;

    CALL(buffer = (char *) HeapAlloc(GetProcessHeap(), 0, OWN_BUFFER));
    CALL(mmio = mmioOpenA(tune, 0, MMIO_READ | MMIO_ALLOCBUF));
    if (mmio == 0 || buffer == 0) {
        return 0;
    }
    CALL(ok = mmioRead(mmio, (char *) read_back, at) == at);
    CALL(answer = mmioSetBuffer(mmio, buffer, OWN_BUFFER, 0));
    ok = ok && answer == 0 && reads_on(mmio, buffer, OWN_BUFFER, at, 250) &&
         same_bytes((const unsigned char *) buffer, tune_wav + at + 200, 50);
    CALL(answer = mmioSetBuffer(mmio, 0, 64, 0));
    ok = ok && answer == 0 && reads_on(mmio, 0, 64, at + 250, 100);
    CALL(answer = mmioSetBuffer(mmio, 0, 0, 0));
    ok = ok && answer == 0 && reads_on(mmio, 0, 0, at + 350, 100);
    CALL(answer = mmioSetBuffer(mmio, buffer, OWN_BUFFER, 0));
    ok = ok && answer == 0 && reads_on(mmio, buffer, OWN_BUFFER, at + 450, 30);
    CALL(answer = mmioClose(mmio, 0));
    ok = ok && answer == 0;
    CALL(answer = mmioSetBuffer(mmio, 0, 64, 0));
    CALL(freed = HeapFree(GetProcessHeap(), 0, buffer));

    return ok && answer == MMSYSERR_INVALHANDLE && freed != 0;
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
    if (mmio_walked()) {
        checks |= APP_PLAYSOUND_MMIO;
    }
    if (mmio_seeks()) {
        checks |= APP_PLAYSOUND_MMIO_SEEK;
    }
    if (mmio_in_place()) {
        checks |= APP_PLAYSOUND_MMIO_IN_PLACE;
    }
    if (mmio_set_buffer()) {
        checks |= APP_PLAYSOUND_MMIO_SET_BUFFER;
    }
    if (stack_balanced) {
        checks |= APP_PLAYSOUND_STACK_BALANCE;
    }
    CALL(ExitProcess(APP_CHECKS_STATUS(checks)));
}
