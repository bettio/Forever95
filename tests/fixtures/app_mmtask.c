/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * System sounds through MMTASK.EXE (ADR-390), over C: and the wave device. The
 * program writes C major's arpeggio and some silence to C:\WINDOWS, makes the
 * scheme's SystemAsterisk the tune and SystemHand and the default sound the
 * silence, and starts MMTASK.EXE, waiting for its "Forever95 MMTASK ready"
 * event; a second MMTASK.EXE ends at once with exit code 1. MessageBeep with
 * MB_ICONASTERISK then plays the tune, the one sound the harness hears;
 * MessageBeep with MB_ICONHAND, Beep and a message box with MB_ICONHAND, which
 * a second thread closes, ask for silence. Then the helper is ended: a
 * request made with no helper is dropped, and a new MMTASK.EXE registers and
 * takes the next one, as the suite counts. It reports what it found in its
 * exit status (ADR-029).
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

typedef unsigned long(__stdcall *THREAD_START)(void *parameter);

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
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) int __stdcall ResetEvent(void *hEvent);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   THREAD_START lpStartAddress, void *lpParameter,
                                                   unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall Beep(unsigned long dwFreq, unsigned long dwDuration);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) int __stdcall MessageBeep(unsigned int uType);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                                const char *lpCaption, unsigned int uType);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned long wParam, long lParam);
__declspec(dllimport) long __stdcall RegCreateKeyA(void *hKey, const char *lpSubKey,
                                                   void **phkResult);
__declspec(dllimport) long __stdcall RegSetValueA(void *hKey, const char *lpSubKey,
                                                  unsigned long dwType, const char *lpData,
                                                  unsigned long cbData);

#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define REG_SZ 1UL
#define WAIT_OBJECT_0 0UL
#define MB_OK 0x0000U
#define MB_ICONHAND 0x0010U
#define MB_ICONASTERISK 0x0040U
#define IDOK 1
/* The number of a lone OK. */
#define IDCANCEL 2
#define WM_COMMAND 0x0111U

#define SCHEME "AppEvents\\Schemes\\Apps\\.Default\\"
#define TUNE_FILE "C:\\WINDOWS\\TUNE.WAV"
#define QUIET_FILE "C:\\WINDOWS\\QUIET.WAV"
#define READY_EVENT "Forever95 MMTASK ready"
#define BOX_TITLE "Q104 MMTASK"

/* tests/sound/arpeggio_s16.txt, as app_wave.c makes it (sound_check.py's samples). */
#define TUNE_AMPLITUDE 12000L
#define TUNE_NOTES 4
#define TUNE_FRAMES 27561UL
#define TUNE_BYTES (TUNE_FRAMES * 2)
#define QUIET_BYTES 8820UL
#define HEADER 44

static const unsigned long note_frames[TUNE_NOTES] = {5512UL, 5512UL, 5512UL, 11025UL};
static const unsigned long note_steps[TUNE_NOTES] = {101920470UL, 128411750UL, 152708176UL,
                                                     203840959UL};

static unsigned char tune_wav[HEADER + TUNE_BYTES];
static unsigned char quiet_wav[HEADER + QUIET_BYTES];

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

/* MMTASK.EXE started; its process, or 0. */
static void *start_mmtask(void)
{
    static char line[] = "MMTASK.EXE";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    int ok;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    CALL(ok = CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process));
    if (!ok) {
        return 0;
    }
    CALL(CloseHandle(process.hThread));

    return process.hProcess;
}

/* Closes the box by its lone OK, which is numbered IDCANCEL, once it has shown for half a second. */
static unsigned long __stdcall closer(void *parameter)
{
    (void) parameter;
    for (int waited = 0; waited < 100; waited++) {
        void *box = FindWindowA(0, BOX_TITLE);

        if (box != 0) {
            Sleep(500);
            PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
            return 1;
        }
        Sleep(50);
    }

    return 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *helper;
    void *second;
    void *ready;
    void *thread;
    unsigned long code = 0;
    unsigned long thread_id;
    int ok;

    make_sounds();
    if (!write_file(TUNE_FILE, tune_wav, sizeof(tune_wav)) ||
        !write_file(QUIET_FILE, quiet_wav, sizeof(quiet_wav)) ||
        !set_event("SystemAsterisk", TUNE_FILE) || !set_event("SystemHand", QUIET_FILE) ||
        !set_event(".Default", QUIET_FILE)) {
        CALL(ExitProcess(APP_CHECKS_STATUS(checks)));
    }
    CALL(ready = CreateEventA(0, 1, 0, READY_EVENT));
    helper = start_mmtask();
    if (helper != 0 && ready != 0 && WaitForSingleObject(ready, 5000) == WAIT_OBJECT_0) {
        checks |= APP_MMTASK_READY;
    }
    second = start_mmtask();
    if (second != 0 && WaitForSingleObject(second, 5000) == WAIT_OBJECT_0 &&
        GetExitCodeProcess(second, &code) && code == 1) {
        checks |= APP_MMTASK_ONE;
    }
    if (second != 0) {
        CALL(CloseHandle(second));
    }
    CALL(ok = MessageBeep(MB_ICONASTERISK));
    if (ok) {
        checks |= APP_MMTASK_BEEP;
    }
    /* The tune, 1.25 s, plays out before any other request could cut it. */
    CALL(Sleep(2500));
    CALL(ok = MessageBeep(MB_ICONHAND) && Beep(440, 100));
    CALL(Sleep(400));
    if (ok) {
        checks |= APP_MMTASK_QUIET;
    }
    CALL(thread = CreateThread(0, 0, closer, 0, 0, &thread_id));
    CALL(ok = MessageBoxA(0, "Q104", BOX_TITLE, MB_OK | MB_ICONHAND));
    if (thread != 0) {
        CALL(WaitForSingleObject(thread, 5000));
        CALL(CloseHandle(thread));
    }
    if (ok == IDOK) {
        checks |= APP_MMTASK_BOX;
    }
    /* What the box asked for plays out before the helper is ended. */
    CALL(Sleep(800));
    if (helper != 0) {
        CALL(TerminateProcess(helper, 0));
        CALL(WaitForSingleObject(helper, 5000));
        CALL(CloseHandle(helper));
    }
    /* No helper: dropped, not kept for the next one. */
    CALL(MessageBeep(MB_ICONHAND));
    CALL(ResetEvent(ready));
    helper = start_mmtask();
    if (helper != 0 && WaitForSingleObject(ready, 5000) == WAIT_OBJECT_0) {
        checks |= APP_MMTASK_AGAIN;
    }
    CALL(MessageBeep(MB_ICONHAND));
    CALL(Sleep(400));
    if (stack_balanced) {
        checks |= APP_MMTASK_STACK_BALANCE;
    }
    CALL(ExitProcess(APP_CHECKS_STATUS(checks)));
}
