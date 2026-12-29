/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A console program's console of its own, shown in a window of its own when
 * CONSOLE.EXE is in the boot, as Windows 95 shows one a windowed program
 * starts (Q65RISK; ADR-272). A child started with CREATE_NEW_CONSOLE and
 * SW_HIDE has its window hidden. Once the program has freed its console, as
 * a windowed program has none, a child gets a window titled after it and
 * reported as its own, and its standard handles are its console's, what it
 * writes mirrored; one its starter gave standard handles keeps them, and
 * what it writes on its console is not mirrored. A child of its own that is
 * handed its standard output writes on that console, as a Windows program
 * started at the MS-DOS Prompt has to. Each child reports through
 * its exit code, and the program in its exit status (ADR-029).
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
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall ReadConsoleOutputCharacterA(void *hConsoleOutput,
                                                                char *lpCharacter,
                                                                unsigned long nLength,
                                                                unsigned long dwReadCoord,
                                                                unsigned long *lpNumberOfCharsRead);
__declspec(dllimport) int __stdcall GetConsoleMode(void *hConsoleHandle, unsigned long *lpMode);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void *hWnd,
                                                                       unsigned long *lpdwProcessId);

#define SYSCALL_CONSOLE_ORIGIN 0xF02CUL
#define ORIGIN_OWN_WINDOW 0x102UL
#define CREATE_NEW_CONSOLE 0x00000010UL
#define STARTF_USESHOWWINDOW 0x00000001UL
#define STARTF_USESTDHANDLES 0x00000100UL
#define SW_HIDE 0
#define SW_SHOWNORMAL 1
#define STD_OUTPUT_HANDLE ((unsigned long) (-11))
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE ((void *) -1)
#define INFINITE 0xFFFFFFFFUL
#define CHILD_FAILED 0xFFFFFFFFUL
/* How long a view may take to make its window: 5 s, in steps of 50 ms. */
#define WINDOW_TRIES 100UL
#define WINDOW_STEP 50UL

/* The children, by the character after "/child ". */
#define CHILD_SHOWN '1'
#define CHILD_KEPT '2'
#define CHILD_HIDDEN '3'
/* It is started by the one that is shown, with that one's output. */
#define CHILD_HANDED '4'
#define HANDED "child_shown handed"

/* What each child found, in its exit code. */
#define FOUND_ORIGIN 0x01UL
#define FOUND_HANDLES 0x02UL
#define FOUND_WINDOW 0x04UL
#define FOUND_OWNER 0x08UL
#define FOUND_WRITTEN 0x10UL
#define FOUND_ALL 0x1FUL
/* The one that is shown alone: what its own child wrote is on its console. */
#define FOUND_HANDED 0x20UL

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static unsigned long origin(void)
{
    unsigned long answer = SYSCALL_CONSOLE_ORIGIN;

    __asm__ __volatile__("int $0x30" : "+a"(answer) : : "ecx", "edx", "memory", "cc");

    return answer;
}

/* Where @p text starts on the command line, or NULL. */
static const char *find(const char *text)
{
    for (const char *line = GetCommandLineA(); *line != '\0'; line++) {
        unsigned long at = 0;

        while (text[at] != '\0' && line[at] == text[at]) {
            at++;
        }
        if (text[at] == '\0') {
            return line;
        }
    }

    return 0;
}

/* The console's window, titled after the program, once its view has made it. */
static void *console_window(int visible)
{
    for (unsigned long tries = 0; tries < WINDOW_TRIES; tries++) {
        void *window;

        CALL(window = FindWindowA("tty", "APP"));
        if (window != 0 && (!visible || IsWindowVisible(window))) {
            return window;
        }
        CALL(Sleep(WINDOW_STEP));
    }

    return 0;
}

static int write_to(void *file, const char *text)
{
    unsigned long written = 0;
    int ok;

    CALL(ok = WriteFile(file, text, app_strlen(text), &written, 0));

    return ok && written == app_strlen(text);
}

static unsigned long run_child(char part, unsigned long flags, int show, int give_output);

/* Whether the console's second row begins with what the child was to write there. */
static int handed_shown(void)
{
    char cells[sizeof(HANDED) - 1];
    unsigned long read = 0;
    void *console;
    int ok;
    int right;

    CALL(console = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE, 3, 0, OPEN_EXISTING, 0, 0));
    if (console == INVALID_HANDLE) {
        return 0;
    }
    CALL(ok = ReadConsoleOutputCharacterA(console, cells, sizeof(cells), 1UL << 16, &read));
    right = ok && read == sizeof(cells);
    for (unsigned long i = 0; right && i < sizeof(cells); i++) {
        right = cells[i] == HANDED[i];
    }
    CALL(CloseHandle(console));

    return right;
}

static unsigned long child(char part)
{
    unsigned long found = origin() == ORIGIN_OWN_WINDOW ? FOUND_ORIGIN : 0;
    unsigned long mode = 0;
    unsigned long owner = 0;
    void *output;
    void *console;
    void *window;
    int ok;

    CALL(output = GetStdHandle(STD_OUTPUT_HANDLE));
    CALL(ok = GetConsoleMode(output, &mode));
    if (part == CHILD_HANDED) {
        return write_to(output, HANDED "\r\n") && ok && stack_balanced ? FOUND_ALL : 0;
    }
    window = console_window(part != CHILD_HIDDEN);
    if (window != 0) {
        found |= FOUND_WINDOW;
        CALL(GetWindowThreadProcessId(window, &owner));
        if (owner == GetCurrentProcessId()) {
            found |= FOUND_OWNER;
        }
    }
    switch (part) {
    case CHILD_SHOWN:
        found |= ok ? FOUND_HANDLES : 0;
        found |= write_to(output, "child_shown mirrored\r\n") ? FOUND_WRITTEN : 0;
        if (run_child(CHILD_HANDED, 0, SW_SHOWNORMAL, 1) == FOUND_ALL && handed_shown()) {
            found |= FOUND_HANDED;
        }
        break;
    case CHILD_KEPT:
        found |= !ok ? FOUND_HANDLES : 0;
        CALL(console = CreateFileA("CONOUT$", GENERIC_WRITE, 3, 0, OPEN_EXISTING, 0, 0));
        if (console != INVALID_HANDLE && write_to(console, "child_shown unmirrored\r\n") &&
            write_to(output, "child_shown kept\r\n")) {
            found |= FOUND_WRITTEN;
        }
        if (console != INVALID_HANDLE) {
            CALL(CloseHandle(console));
        }
        break;
    case CHILD_HIDDEN:
        found |= ok ? FOUND_HANDLES : 0;
        CALL(Sleep(500));
        if (window != 0 && !IsWindowVisible(window)) {
            found |= FOUND_WRITTEN;
        }
        break;
    default:
        break;
    }

    return stack_balanced ? found : 0;
}

/*
 * A console's window goes a moment after its last program has, closed by the
 * program that shows it (ADR-322). Each child looks for its own by a title
 * they share, so the one of the child that was @p child_pid is waited out.
 */
static void wait_window_out(unsigned long child_pid)
{
    for (unsigned long tries = 0; tries < WINDOW_TRIES; tries++) {
        unsigned long owner = 0;
        void *window;

        CALL(window = FindWindowA("tty", "APP"));
        if (window != 0) {
            CALL(GetWindowThreadProcessId(window, &owner));
        }
        if (window == 0 || owner != child_pid) {
            return;
        }
        CALL(Sleep(WINDOW_STEP));
    }
}

/* A child started with @p flags and its show state, or the program's own output; its code. */
static unsigned long run_child(char part, unsigned long flags, int show, int give_output)
{
    static char line[] = "\"C:\\APP.EXE\" /child ?";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = CHILD_FAILED;
    int ok;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = (unsigned short) show;
    if (give_output) {
        startup.dwFlags |= STARTF_USESTDHANDLES;
        CALL(startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE));
        startup.hStdError = startup.hStdOutput;
    }
    line[sizeof(line) - 2] = part;
    CALL(ok = CreateProcessA(0, line, 0, 0, give_output, flags, 0, 0, &startup, &process));
    if (!ok) {
        return CHILD_FAILED;
    }
    CALL(WaitForSingleObject(process.hProcess, INFINITE));
    CALL(ok = GetExitCodeProcess(process.hProcess, &code));
    wait_window_out(process.dwProcessId);
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));

    return ok ? code : CHILD_FAILED;
}

void mainCRTStartup(void)
{
    const char *child_at = find("/child ");
    unsigned long checks = 0;
    int ok;

    if (child_at != 0) {
        ExitProcess(child(child_at[7]));
    }
    if (run_child(CHILD_HIDDEN, CREATE_NEW_CONSOLE, SW_HIDE, 0) == FOUND_ALL) {
        checks |= APP_CHILD_SHOWN_HIDDEN;
    }
    CALL(ok = FreeConsole());
    if (ok) {
        unsigned long found = run_child(CHILD_SHOWN, 0, SW_SHOWNORMAL, 0);

        checks |= (found & FOUND_ALL) == FOUND_ALL && found != CHILD_FAILED ? APP_CHILD_SHOWN_WINDOW
                                                                            : 0;
        checks |= found == (FOUND_ALL | FOUND_HANDED) ? APP_CHILD_SHOWN_HANDED : 0;
    }
    if (ok && run_child(CHILD_KEPT, 0, SW_SHOWNORMAL, 1) == FOUND_ALL) {
        checks |= APP_CHILD_SHOWN_KEPT;
    }
    if (stack_balanced) {
        checks |= APP_CHILD_SHOWN_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
