/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Standard handles given to DOS programs, as Windows 95 treated them (W2 §5,
 * Q102RED; ADR-273). With no console of its own, this program starts
 * C:\DOS\HELLO.EXE with a file on C: as its output: the MZ program writes
 * into the file and ends at once with its 8, leaving no window. Then
 * HELLO.COM with another: the .COM writes to its own window, which stays
 * "Finished - HELLO" until it is closed, then ends with its 7, and its file
 * stays empty. HELLO.EXE given NUL, a character device and no file, is not
 * redirected: its window stays "Finished - HELLO" until it is closed, then
 * it ends with its 8 (PROVISIONAL: B8). C:\DOS\SPIN.EXE, an MZ program that
 * never ends, given a file, has its window titled with its path while it
 * runs, until it is ended. It reports in its exit status (ADR-029).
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

typedef struct
{
    unsigned long nLength;
    void *lpSecurityDescriptor;
    int bInheritHandle;
} SECURITY_ATTRIBUTES;

__declspec(dllimport) int __stdcall FreeConsole(void);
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
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  SECURITY_ATTRIBUTES *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE ((void *) -1)
#define STARTF_USESTDHANDLES 0x00000100UL
#define WM_SYSCOMMAND 0x0112U
#define SC_CLOSE 0xF060U
#define STILL_ACTIVE 259UL
#define WAIT_OBJECT_0 0UL
#define FINISHED_TITLE "Finished - HELLO"
#define HELLO_TEXT "Hello, world!\r\n"
#define SPIN_PATH "C:\\DOS\\SPIN.EXE"
#define SPIN_CODE 9UL
#define TRIES 200UL
#define STEP 50UL
#define END_WAIT 10000UL

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* The console window titled @p title, once its program has made it. */
static void *titled_window(const char *title)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        void *window;

        CALL(window = FindWindowA("tty", title));
        if (window != 0) {
            return window;
        }
        CALL(Sleep(STEP));
    }

    return 0;
}

static int gone(void *window)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        if (!IsWindow(window)) {
            return 1;
        }
        CALL(Sleep(STEP));
    }

    return 0;
}

/* @p command started with @p file as its standard output and error. */
static int start(char *command, void *file, PROCESS_INFORMATION *process)
{
    STARTUPINFOA startup;
    int ok;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = file;
    startup.hStdError = file;
    CALL(ok = CreateProcessA(0, command, 0, 0, 1, 0, 0, 0, &startup, process));

    return ok;
}

static void *output_file(const char *name)
{
    SECURITY_ATTRIBUTES inherited = {sizeof(SECURITY_ATTRIBUTES), 0, 1};
    void *file;

    CALL(file = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 3, &inherited, CREATE_ALWAYS, 0,
                            0));

    return file;
}

/* What @p name holds, at most @p size bytes of it. */
static unsigned long holds(const char *name, char *bytes, unsigned long size)
{
    unsigned long got = 0;
    void *file;

    CALL(file = CreateFileA(name, GENERIC_READ, 3, 0, OPEN_EXISTING, 0, 0));
    if (file == INVALID_HANDLE) {
        return 0xFFFFFFFFUL;
    }
    CALL(ReadFile(file, bytes, size, &got, 0));
    CALL(CloseHandle(file));

    return got;
}

static void reap(PROCESS_INFORMATION *process)
{
    CALL(CloseHandle(process->hThread));
    CALL(CloseHandle(process->hProcess));
}

/* The MZ writes into its file and ends at once, with no window left. */
static int mz_right(void)
{
    static char command[] = "C:\\DOS\\HELLO.EXE";
    PROCESS_INFORMATION process;
    char text[32];
    unsigned long code = 0;
    void *file = output_file("C:\\MZ.TXT");
    int right;

    if (file == INVALID_HANDLE || !start(command, file, &process)) {
        return 0;
    }
    CALL(right = WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0 &&
                 GetExitCodeProcess(process.hProcess, &code) && code == 8);
    right = right && FindWindowA("tty", FINISHED_TITLE) == 0;
    reap(&process);
    CALL(CloseHandle(file));
    app_fill(text, 0, sizeof(text));

    return right && holds("C:\\MZ.TXT", text, sizeof(text) - 1) == app_strlen(HELLO_TEXT) &&
           app_text_equal(text, HELLO_TEXT);
}

/* The .COM leaves its file empty and stays Finished in its window until it is closed. */
static int com_right(void)
{
    static char command[] = "C:\\DOS\\HELLO.COM";
    PROCESS_INFORMATION process;
    char text[32];
    unsigned long code = 0;
    void *file = output_file("C:\\COM.TXT");
    void *window;
    int right;

    if (file == INVALID_HANDLE || !start(command, file, &process)) {
        return 0;
    }
    window = titled_window(FINISHED_TITLE);
    CALL(right = window != 0 && GetExitCodeProcess(process.hProcess, &code) &&
                 code == STILL_ACTIVE);
    CALL(right = right && PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0));
    right = right && gone(window);
    CALL(right = right && WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0 &&
                 GetExitCodeProcess(process.hProcess, &code) && code == 7);
    reap(&process);
    CALL(CloseHandle(file));

    return right && holds("C:\\COM.TXT", text, sizeof(text)) == 0;
}

/* Handles that are not a file leave the MZ program in its window, Finished until it is closed. */
static int char_right(void)
{
    static char command[] = "C:\\DOS\\HELLO.EXE";
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    void *device = output_file("NUL");
    void *window;
    int right;

    if (device == INVALID_HANDLE || !start(command, device, &process)) {
        return 0;
    }
    window = titled_window(FINISHED_TITLE);
    CALL(right = window != 0 && GetExitCodeProcess(process.hProcess, &code) &&
                 code == STILL_ACTIVE);
    CALL(right = right && PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0));
    right = right && gone(window);
    CALL(right = right && WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0 &&
                 GetExitCodeProcess(process.hProcess, &code) && code == 8);
    reap(&process);
    CALL(CloseHandle(device));

    return right;
}

/* A redirected MZ program's window is titled with its path while the program runs. */
static int path_right(void)
{
    static char command[] = SPIN_PATH;
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    void *file = output_file("C:\\SPIN.TXT");
    void *window;
    int ended;
    int right;

    if (file == INVALID_HANDLE || !start(command, file, &process)) {
        return 0;
    }
    window = titled_window(SPIN_PATH);
    CALL(ended = TerminateProcess(process.hProcess, SPIN_CODE));
    CALL(right = window != 0 && ended &&
                 WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0 &&
                 GetExitCodeProcess(process.hProcess, &code) && code == SPIN_CODE);
    right = right && gone(window);
    reap(&process);
    CALL(CloseHandle(file));

    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    CALL(FreeConsole());
    if (mz_right()) {
        checks |= APP_DOS_REDIRECT_MZ;
    }
    if (com_right()) {
        checks |= APP_DOS_REDIRECT_COM;
    }
    if (char_right()) {
        checks |= APP_DOS_REDIRECT_CHAR;
    }
    if (path_right()) {
        checks |= APP_DOS_REDIRECT_PATH;
    }
    if (stack_balanced) {
        checks |= APP_DOS_REDIRECT_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
