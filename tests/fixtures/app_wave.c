/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The wave device's program (ADR-386): over the wave test's list, the Sound
 * Blaster 16's driver and the audio server, it plays C major's arpeggio
 * through private call 0xF041, as WINMM does, in four buffers; the harness
 * holds what the card played to tests/sound/arpeggio_s16.txt, whose numbers
 * this program makes its samples from as sound_check.py does. Before the
 * open, a write and a wait are refused, and so are opens of three channels
 * and of 48000 and 96000 Hz, which the card lacks; while it holds the device, a second
 * open of its own and a child's are busy; its buffers finish in the order
 * they were written; after its close a write is refused again. The open
 * tells its slots and their size: the list's 128 KiB of samples in pieces
 * of 4096 bytes. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define CHILD_WAIT_MS 10000UL
#define CHILD_FAILED 0xFFFFFFFFUL

/* The wave device's call (kernel/win32/user_startup.h). */
#define SYSCALL_WAVE 0xF041UL
#define WAVE_OP_DEVICES 0UL
#define WAVE_OP_OPEN 1UL
#define WAVE_OP_WRITE 2UL
#define WAVE_OP_WAIT 3UL
#define WAVE_OP_CLOSE 5UL
#define WAVE_OK 0UL
#define WAVE_BUSY 2UL
#define WAVE_BAD_FORMAT 3UL
#define WAVE_NOT_OPEN 4UL

/* The wave list's sound_data, 128 KiB, in the kernel's slots of 4096 bytes. */
#define WAVE_SLOTS 32UL
#define WAVE_SLOT_SIZE 4096UL

/*
 * sDDF's numbers for a take: S16 is format 5, 22050 Hz rate 4, 48000 Hz rate 7
 * (a rate the Sound Blaster does not list, refused though the mixer could take
 * it) and 96000 Hz rate 10.
 */
#define PARAMS(channels, format, rate) ((channels) | ((format) << 8) | ((rate) << 16))
#define TUNE_PARAMS PARAMS(1UL, 5UL, 4UL)

/* tests/sound/arpeggio_s16.txt: its notes' frames and phase steps, at 22050 Hz, amplitude 12000. */
#define TUNE_AMPLITUDE 12000L
#define TUNE_NOTES 4
#define TUNE_FRAMES 27561UL
#define TUNE_BUFFERS 4UL

static const unsigned long note_frames[TUNE_NOTES] = {5512UL, 5512UL, 5512UL, 11025UL};
static const unsigned long note_steps[TUNE_NOTES] = {101920470UL, 128411750UL, 152708176UL,
                                                     203840959UL};

static unsigned char tune[TUNE_FRAMES * 2];
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static unsigned long wave(unsigned long operation, unsigned long first, unsigned long second,
                          unsigned long *value)
{
    unsigned long id = SYSCALL_WAVE;
    unsigned long out = first;
    unsigned long op = operation;
    unsigned long other = second;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+d"(out), "+c"(op), "+b"(other) : : "memory");
    if (value != 0) {
        *value = out;
    }

    return id;
}

/* sound_check.py's triangle: a 32-bit phase's top half, two slopes, the amplitude. */
static long triangle(unsigned long phase)
{
    long top = (long) (phase >> 16);
    long value = top < 32768L ? top - 16384L : 49151L - top;

    return (value * TUNE_AMPLITUDE) >> 14;
}

static void make_tune(void)
{
    unsigned long phase = 0;
    unsigned long at = 0;

    for (int note = 0; note < TUNE_NOTES; note++) {
        for (unsigned long frame = 0; frame < note_frames[note]; frame++) {
            long value = triangle(phase);

            tune[at++] = (unsigned char) (value & 0xFF);
            tune[at++] = (unsigned char) ((value >> 8) & 0xFF);
            phase += note_steps[note];
        }
    }
}

static const char *find(const char *word)
{
    const char *line;

    CALL(line = GetCommandLineA());
    for (; *line != '\0'; line++) {
        const char *a = line;
        const char *b = word;

        while (*b != '\0' && *a == *b) {
            a++;
            b++;
        }
        if (*b == '\0') {
            return line;
        }
    }

    return 0;
}

/* A copy of this program, which only opens the device; its exit code, its open's answer. */
static unsigned long run_child(void)
{
    static char line[] = "APP.EXE /child";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = CHILD_FAILED;
    int ok;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    CALL(ok = CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process));
    if (!ok) {
        return CHILD_FAILED;
    }
    CALL(WaitForSingleObject(process.hProcess, CHILD_WAIT_MS));
    CALL(ok = GetExitCodeProcess(process.hProcess, &code));
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));

    return ok ? code : CHILD_FAILED;
}

/* 33 of the device's 4 KiB slots of silence: one buffer larger than all 32 together. */
static unsigned char silence[33 * 4096];

/* Waits until the buffer @p id has finished. */
static int wait_for(unsigned long id)
{
    unsigned long ids[8];

    for (;;) {
        unsigned long count = 0;

        if (wave(WAVE_OP_WAIT, (unsigned long) ids, 8, &count) != WAVE_OK || count == 0) {
            return 0;
        }
        for (unsigned long i = 0; i < count; i++) {
            if (ids[i] == id) {
                return 1;
            }
        }
    }
}

/* Every buffer written comes back finished, in the order written. */
static int wait_all_in_order(void)
{
    unsigned long ids[8];
    unsigned long expected = 1;

    while (expected <= TUNE_BUFFERS) {
        unsigned long count = 0;

        if (wave(WAVE_OP_WAIT, (unsigned long) ids, 8, &count) != WAVE_OK || count == 0) {
            return 0;
        }
        for (unsigned long i = 0; i < count; i++) {
            if (ids[i] != expected) {
                return 0;
            }
            expected++;
        }
    }

    return 1;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long value = 0;
    unsigned long ids[2];
    int written = 1;

    if (find("/child") != 0) {
        CALL(ExitProcess((unsigned int) wave(WAVE_OP_OPEN, TUNE_PARAMS, 0, 0)));
    }
    make_tune();
    if (wave(WAVE_OP_DEVICES, 0, 0, &value) == WAVE_OK && value == 1) {
        checks |= APP_WAVE_DEVICES;
    }
    if (wave(WAVE_OP_WRITE, (unsigned long) tune, 2, 0) == WAVE_NOT_OPEN &&
        wave(WAVE_OP_WAIT, (unsigned long) ids, 2, 0) == WAVE_NOT_OPEN) {
        checks |= APP_WAVE_NOT_OPEN;
    }
    if (wave(WAVE_OP_OPEN, PARAMS(3UL, 5UL, 4UL), 0, 0) == WAVE_BAD_FORMAT &&
        wave(WAVE_OP_OPEN, PARAMS(1UL, 5UL, 10UL), 0, 0) == WAVE_BAD_FORMAT &&
        wave(WAVE_OP_OPEN, PARAMS(1UL, 5UL, 7UL), 0, 0) == WAVE_BAD_FORMAT) {
        checks |= APP_WAVE_BAD_FORMAT;
    }
    if (wave(WAVE_OP_OPEN, TUNE_PARAMS, 0, &value) == WAVE_OK) {
        unsigned long piece = (TUNE_FRAMES * 2 / TUNE_BUFFERS) & ~1UL;

        checks |= APP_WAVE_OPENED;
        if (value == (WAVE_SLOTS | WAVE_SLOT_SIZE << 16)) {
            checks |= APP_WAVE_ROOM;
        }
        for (unsigned long i = 0; i < TUNE_BUFFERS; i++) {
            unsigned long from = i * piece;
            unsigned long bytes = i + 1 == TUNE_BUFFERS ? TUNE_FRAMES * 2 - from : piece;

            if (wave(WAVE_OP_WRITE, (unsigned long) (tune + from), bytes, &value) != WAVE_OK ||
                value != i + 1) {
                written = 0;
            }
            /* The rest comes while the card plays the first: it must follow with no gap. */
            if (i == 0) {
                CALL(Sleep(60));
            }
        }
        if (wave(WAVE_OP_OPEN, TUNE_PARAMS, 0, 0) == WAVE_BUSY && run_child() == WAVE_BUSY) {
            checks |= APP_WAVE_BUSY;
        }
        if (written && wait_all_in_order()) {
            checks |= APP_WAVE_FINISHED;
        }
        if (wave(WAVE_OP_CLOSE, 0, 0, 0) == WAVE_OK &&
            wave(WAVE_OP_WRITE, (unsigned long) tune, 2, 0) == WAVE_NOT_OPEN) {
            checks |= APP_WAVE_CLOSED;
        }
        /* A stream's first buffer larger than every slot: it starts as the write waits. */
        if (wave(WAVE_OP_OPEN, TUNE_PARAMS, 0, 0) == WAVE_OK &&
            wave(WAVE_OP_WRITE, (unsigned long) silence, sizeof(silence), &value) == WAVE_OK &&
            wait_for(value) && wave(WAVE_OP_CLOSE, 0, 0, 0) == WAVE_OK) {
            checks |= APP_WAVE_LARGE;
        }
    }
    if (stack_balanced) {
        checks |= APP_WAVE_STACK_BALANCE;
    }
    CALL(ExitProcess(APP_CHECKS_STATUS(checks)));
}
