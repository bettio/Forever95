/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The console life program: its console left with FreeConsole and a new one
 * made with AllocConsole, as Q57CON measured them; children that share its
 * console, that get one of their own with CREATE_NEW_CONSOLE, and that get
 * none with DETACHED_PROCESS; a console handle a child inherits as its
 * standard output; and the control handlers' answers. Each child reports
 * through its exit code, and the program in its exit status (ADR-029).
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

__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  SECURITY_ATTRIBUTES *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall AllocConsole(void);
__declspec(dllimport) int __stdcall FreeConsole(void);
__declspec(dllimport) int __stdcall GetConsoleMode(void *hConsoleHandle, unsigned long *lpMode);
__declspec(dllimport) int __stdcall WriteConsoleA(void *hConsoleOutput, const void *lpBuffer,
                                                  unsigned long nNumberOfCharsToWrite,
                                                  unsigned long *lpNumberOfCharsWritten,
                                                  void *lpReserved);
__declspec(dllimport) unsigned long __stdcall GetConsoleTitleA(char *lpConsoleTitle,
                                                               unsigned long nSize);
__declspec(dllimport) int __stdcall SetConsoleCursorPosition(void *hConsoleOutput,
                                                             unsigned long dwCursorPosition);
__declspec(dllimport) int __stdcall WriteConsoleOutputCharacterA(void *hConsoleOutput,
                                                                 const char *lpCharacter,
                                                                 unsigned long nLength,
                                                                 unsigned long dwWriteCoord,
                                                                 unsigned long *lpWritten);
__declspec(dllimport) int __stdcall ReadConsoleOutputCharacterA(void *hConsoleOutput,
                                                                char *lpCharacter,
                                                                unsigned long nLength,
                                                                unsigned long dwReadCoord,
                                                                unsigned long *lpRead);
__declspec(dllimport) int __stdcall SetConsoleCtrlHandler(void *HandlerRoutine, int Add);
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
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE ((void *) -1)
#define ERROR_INVALID_FUNCTION 1
#define ERROR_INVALID_HANDLE 6
#define ERROR_INVALID_PARAMETER 87
#define DETACHED_PROCESS 0x00000008UL
#define CREATE_NEW_CONSOLE 0x00000010UL
#define STARTF_USESTDHANDLES 0x00000100UL
#define INFINITE 0xFFFFFFFFUL
#define KEPT 0xF00DUL

/* The children, by the character after "/child ". */
#define CHILD_SHARED '1'
#define CHILD_OWN '2'
#define CHILD_DETACHED '3'
#define CHILD_INHERITED '4'
#define CHILD_GIVEN '5'
#define CHILD_RIGHT 1UL
#define CHILD_WRONG 2UL

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int failed_with(int answer, unsigned long error)
{
    return !answer && GetLastError() == error;
}

static unsigned long coord(int x, int y)
{
    return ((unsigned long) x & 0xFFFFUL) | ((unsigned long) y << 16);
}

static int same(const char *a, const char *b, unsigned long count)
{
    unsigned long i;

    for (i = 0; i < count; i++) {
        if (a[i] != b[i]) {
            return 0;
        }
    }

    return 1;
}

static void *open_console(const char *name, int inherit)
{
    SECURITY_ATTRIBUTES attributes;
    void *handle;

    attributes.nLength = sizeof(attributes);
    attributes.lpSecurityDescriptor = 0;
    attributes.bInheritHandle = inherit;
    CALL(handle = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 3, &attributes, OPEN_EXISTING,
                              0, 0));

    return handle;
}

/* What @p count cells of the console that CONOUT$ opens now hold from (x, y). */
static int console_holds(int x, int y, const char *text, unsigned long count)
{
    char cells[16];
    unsigned long read = 0;
    void *out = open_console("CONOUT$", 0);
    int ok;

    if (out == INVALID_HANDLE) {
        return 0;
    }
    CALL(ok = ReadConsoleOutputCharacterA(out, cells, count, coord(x, y), &read));
    CALL(CloseHandle(out));

    return ok && read == count && same(cells, text, count);
}

static int console_writes(int x, int y, const char *text, unsigned long count)
{
    unsigned long written = 0;
    void *out = open_console("CONOUT$", 0);
    int ok;

    if (out == INVALID_HANDLE) {
        return 0;
    }
    CALL(ok = WriteConsoleOutputCharacterA(out, text, count, coord(x, y), &written));
    CALL(CloseHandle(out));

    return ok && written == count;
}

static char child_part(void)
{
    const char *line = GetCommandLineA();

    for (; *line != '\0'; line++) {
        if (line[0] == '/' && line[1] == 'c' && line[2] == 'h' && line[3] == 'i' &&
            line[4] == 'l' && line[5] == 'd' && line[6] == ' ') {
            return line[7];
        }
    }

    return 0;
}

static unsigned long run_child(char part, unsigned long flags, void *output);

/* The children: each checks its console and ends with CHILD_RIGHT or CHILD_WRONG. */
static void child(char part)
{
    char title[8];
    unsigned long count;
    void *out;
    int right = 0;

    switch (part) {
        case CHILD_SHARED:
            right = console_writes(0, 5, "SHARED", 6);
            break;
        case CHILD_OWN:
            CALL(count = GetConsoleTitleA(title, sizeof(title)));
            right = count == 3 && same(title, "APP", 4) && console_holds(0, 5, "      ", 6) &&
                    console_writes(0, 6, "OWN", 3);
            break;
        case CHILD_DETACHED:
            SetLastError(KEPT);
            out = open_console("CONOUT$", 0);
            right = out == INVALID_HANDLE && GetLastError() == KEPT;
            CALL(right = right && AllocConsole());
            /* Its standard output is that console's now, for a child it hands it to as well. */
            CALL(out = GetStdHandle(STD_OUTPUT_HANDLE));
            right = right && run_child(CHILD_GIVEN, 0, out) == CHILD_RIGHT;
            right = right && console_writes(0, 0, "D", 1);
            break;
        case CHILD_INHERITED:
            CALL(right = WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), "INHERIT", 7, &count, 0));
            right = right && count == 7;
            break;
        case CHILD_GIVEN:
            CALL(right = GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &count));
            break;
        default:
            break;
    }
    ExitProcess(right && stack_balanced ? CHILD_RIGHT : CHILD_WRONG);
}

/* A child started with @p flags and, given, its standard output; what it ended with. */
static unsigned long run_child(char part, unsigned long flags, void *output)
{
    static char line[] = "\"C:\\APP.EXE\" /child ?";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    unsigned long i;
    int ok;

    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    if (output != 0) {
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdOutput = output;
        startup.hStdError = output;
    }
    line[sizeof(line) - 2] = part;
    CALL(ok = CreateProcessA(0, line, 0, 0, output != 0, flags, 0, 0, &startup, &process));
    if (!ok) {
        return 0;
    }
    CALL(WaitForSingleObject(process.hProcess, INFINITE));
    CALL(ok = GetExitCodeProcess(process.hProcess, &code));
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));

    return ok ? code : 0;
}

/* Q57CON alloc's second AllocConsole: a process that has a console is refused with error 1. */
static int alloc_refused_right(void)
{
    int ok;

    SetLastError(KEPT);
    CALL(ok = AllocConsole());

    return failed_with(ok, ERROR_INVALID_FUNCTION);
}

/*
 * Q57CON freecon and after: the console left, the last error 0; its handles
 * then name nothing, and CONOUT$ opens nothing, the last error kept (Q75FIO2
 * conn).
 */
static int free_right(void)
{
    void *in = open_console("CONIN$", 0);
    void *out = open_console("CONOUT$", 0);
    unsigned long count = 0;
    unsigned long mode = 9;
    char title[8];
    int ok;
    int right;

    SetLastError(KEPT);
    CALL(ok = FreeConsole());
    right = in != INVALID_HANDLE && out != INVALID_HANDLE && ok && GetLastError() == 0;
    CALL(ok = FreeConsole());
    right = right && failed_with(ok, ERROR_INVALID_FUNCTION);
    CALL(ok = WriteConsoleA(out, "x", 1, &count, 0));
    right = right && failed_with(ok, ERROR_INVALID_HANDLE);
    CALL(ok = GetConsoleMode(in, &mode));
    right = right && failed_with(ok, ERROR_INVALID_HANDLE) && mode == 9;
    SetLastError(KEPT);
    right = right && open_console("CONOUT$", 0) == INVALID_HANDLE && GetLastError() == KEPT;
    CALL(count = GetConsoleTitleA(title, sizeof(title)));
    right = right && count == 0;
    CALL(right = right && CloseHandle(in) && CloseHandle(out));

    return right;
}

/* Q57CON alloc: a new console, titled after the program; the standard handles it was given kept. */
static int alloc_right(void)
{
    unsigned long mode = 9;
    char title[8];
    unsigned long count;
    int ok;
    int right;

    SetLastError(KEPT);
    CALL(ok = AllocConsole());
    right = ok && GetLastError() == KEPT;
    CALL(count = GetConsoleTitleA(title, sizeof(title)));
    right = right && count == 3 && same(title, "APP", 4);
    CALL(ok = GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode));

    return right && failed_with(ok, ERROR_INVALID_HANDLE) && console_writes(0, 0, "P", 1);
}

/* A console child shares its parent's console, unless asked for one of its own or for none. */
static int children_right(void)
{
    static char both[] = "\"C:\\APP.EXE\" /child 1";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long i;
    int ok;
    int right;

    right = run_child(CHILD_SHARED, 0, 0) == CHILD_RIGHT && console_holds(0, 5, "SHARED", 6);
    right = right && run_child(CHILD_OWN, CREATE_NEW_CONSOLE, 0) == CHILD_RIGHT &&
            console_holds(0, 6, "   ", 3);
    right = right && run_child(CHILD_DETACHED, DETACHED_PROCESS, 0) == CHILD_RIGHT &&
            console_holds(0, 0, "P", 1);
    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    CALL(ok = CreateProcessA(0, both, 0, 0, 0, CREATE_NEW_CONSOLE | DETACHED_PROCESS, 0, 0,
                             &startup, &process));

    return right && failed_with(ok, ERROR_INVALID_PARAMETER);
}

/* An inheritable CONOUT$ handle, a child's standard output, writes on the parent's console. */
static int inherit_right(void)
{
    void *out = open_console("CONOUT$", 1);
    int ok;
    int right;

    CALL(ok = SetConsoleCursorPosition(out, coord(0, 7)));
    right = out != INVALID_HANDLE && ok;
    right = right && run_child(CHILD_INHERITED, 0, out) == CHILD_RIGHT &&
            console_holds(0, 7, "INHERIT", 7);
    CALL(right = right && CloseHandle(out));

    return right;
}

/* Q57CON ctrlh: added, ignored and heeded are TRUE; a handler removed is FALSE, twice. */
static int handlers_right(void)
{
    int ok;
    int right;

    SetLastError(KEPT);
    CALL(ok = SetConsoleCtrlHandler((void *) mainCRTStartup, 1));
    right = ok && GetLastError() == KEPT;
    CALL(right = right && SetConsoleCtrlHandler(0, 1));
    CALL(right = right && SetConsoleCtrlHandler(0, 0));
    CALL(ok = SetConsoleCtrlHandler((void *) mainCRTStartup, 0));
    right = right && !ok;
    CALL(ok = SetConsoleCtrlHandler((void *) mainCRTStartup, 0));

    return right && !ok;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    char part = child_part();

    if (part != 0) {
        child(part);
    }
    if (alloc_refused_right()) {
        checks |= APP_CONSOLE_LIFE_ALLOC_REFUSED;
    }
    if (free_right()) {
        checks |= APP_CONSOLE_LIFE_FREE;
    }
    if (alloc_right()) {
        checks |= APP_CONSOLE_LIFE_ALLOC;
    }
    if (children_right()) {
        checks |= APP_CONSOLE_LIFE_CHILDREN;
    }
    if (inherit_right()) {
        checks |= APP_CONSOLE_LIFE_INHERIT;
    }
    if (handlers_right()) {
        checks |= APP_CONSOLE_LIFE_HANDLERS;
    }
    if (stack_balanced) {
        checks |= APP_CONSOLE_LIFE_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
