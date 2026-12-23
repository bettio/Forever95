/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The process program: it starts itself again with CreateProcessA, as
 * Q54PROC does, and holds what Windows 95 answered that probe. A child takes
 * its part from its command line and ends with what it saw in its exit code,
 * which the parent reads back. The handles and ids a start gives, a wait on
 * the child and on its thread, the codes each ends with, a child still
 * running, a handle closed, the programs that cannot be started, the last
 * error a start leaves, twenty children one after the other, one that
 * faults, the command line a child is given, and two children left behind:
 * one that outlives its parent and prints a line after it, and one blocked
 * for good, which the run ends. Each child also reads what it was started
 * with, as Q54PROC's report child does: the STARTUPINFOA its parent gave,
 * the environment it inherited or was given, and the one current directory
 * there is. A child gets its parent's inheritable handles at the same values
 * and no others, as Q54PROC's inherited and not_inherited children did with a
 * file, here an event; and a handle copied into a running child and back
 * names the same event. A child another process ends ends with the code it
 * was given, and its thread with 0xFFFFFFFF, as Q54PROC's terminated child.
 * A child made with CREATE_SUSPENDED waits for ResumeThread, and so does a
 * thread CreateThread holds. Started with /control, it holds WinExec's and
 * OpenProcess's answers instead, that one process more is refused while
 * sixty-three children and itself fill the pool, that an ended child stays what
 * its handle names however many processes come after it, that a wait keeps
 * the process it waits for when the last handle to it closes meanwhile, and
 * that closing the last handle to another process's ended thread leaves this
 * one's own memory alone. It reports what it found in its exit status
 * (ADR-029).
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
__declspec(dllimport) unsigned long __stdcall WaitForMultipleObjects(unsigned long nCount,
                                                                    void *const *lpHandles,
                                                                    int bWaitAll,
                                                                    unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall ResumeThread(void *hThread);
__declspec(dllimport) void __stdcall ExitThread(unsigned long dwExitCode);
__declspec(dllimport) unsigned int __stdcall WinExec(const char *lpCmdLine, unsigned int uCmdShow);
__declspec(dllimport) unsigned long __stdcall LoadModule(const char *lpModuleName,
                                                        void *lpParameterBlock);
__declspec(dllimport) void *__stdcall OpenProcess(unsigned long dwDesiredAccess, int bInheritHandle,
                                                 unsigned long dwProcessId);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall GetStartupInfoA(STARTUPINFOA *lpStartupInfo);
__declspec(dllimport) unsigned long __stdcall GetEnvironmentVariableA(const char *lpName,
                                                                      char *lpBuffer,
                                                                      unsigned long nSize);
__declspec(dllimport) int __stdcall SetEnvironmentVariableA(const char *lpName,
                                                            const char *lpValue);
__declspec(dllimport) char *__stdcall GetEnvironmentStrings(void);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                  int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) int __stdcall ResetEvent(void *hEvent);
__declspec(dllimport) void *__stdcall GetCurrentProcess(void);
__declspec(dllimport) int __stdcall DuplicateHandle(void *hSourceProcessHandle, void *hSourceHandle,
                                                    void *hTargetProcessHandle,
                                                    void **lpTargetHandle,
                                                    unsigned long dwDesiredAccess,
                                                    int bInheritHandle, unsigned long dwOptions);

typedef struct
{
    unsigned long nLength;
    void *lpSecurityDescriptor;
    int bInheritHandle;
} SECURITY_ATTRIBUTES;

#define ERROR_FILE_NOT_FOUND 2
#define ERROR_INVALID_HANDLE 6
#define ERROR_INVALID_PARAMETER 87
#define ERROR_BAD_EXE_FORMAT 193
#define ERROR_DIRECTORY 267
#define STARTF_USESHOWWINDOW 0x00000001
#define STARTF_USESIZE 0x00000002
#define STARTF_USEPOSITION 0x00000004
#define SW_SHOWMINNOACTIVE 7
#define SW_SHOWNORMAL 1
#define PROCESS_ALL_ACCESS 0x001F0FFFUL
#define ERROR_NOT_ENOUGH_MEMORY 8
#define POOL_CHILDREN 63
#define DUPLICATE_CLOSE_SOURCE 0x00000001
#define CREATE_SUSPENDED 0x00000004
#define DUPLICATE_SAME_ACCESS 0x00000002
#define STILL_ACTIVE 0x103
#define WAIT_OBJECT_0 0
#define WAIT_TIMEOUT 0x102
#define WAIT_FAILED 0xFFFFFFFFUL
#define INFINITE 0xFFFFFFFFUL
#define STARTF_USESTDHANDLES 0x00000100
#define KEPT 0x5454UL
#define FAULTED 0xFFFFFFFFUL

/* The children, by the number after "/child". */
#define CHILD_IDS '1'
#define CHILD_SLEEP '2'
#define CHILD_FAULT '3'
#define CHILD_BLOCKED '4'
#define CHILD_OUTLIVES '5'
#define CHILD_COMMAND_LINE '6'
#define CHILD_RUNTIME '7'
#define CHILD_STARTUP '8'
#define CHILD_PLAIN_STARTUP '9'
#define CHILD_INHERITED 'a'
#define CHILD_BLOCK 'b'
#define CHILD_HANDLES 'c'
#define CHILD_WINEXEC 'e'
#define CHILD_THREAD_ENDS 'f'
#define CHILD_LEFT_LINE 'g'
#define CHILD_LINE_LENGTH 'h'
#define CHILD_LOADMODULE 'm'
#define THREAD_ENDS_CODE 0x77UL
#define PROCESS_ENDS_CODE 0x66UL
#define CYCLE_CHILDREN 16
/* Far longer than what it waits for takes; a wait that looks at another process lasts it out. */
#define WAITS_FOR_BOTH_MS 5000UL

/* What the handles child reports: which of the two values it was given worked. */
#define HANDLES_REPORTED 0x10UL
#define HANDLES_INHERITED 0x01UL
#define HANDLES_KEPT 0x02UL

/* What the command-line child is started with, and checks it reads back. */
static char command_line_child[] = "\"C:\\APP.EXE\" /child 6 with  two spaces";

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int same(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

/* The character after "/child " in the command line, or 0 for the parent. */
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

static int text_is(const char *text, const char *wanted)
{
    return text != 0 && same(text, wanted);
}

/* Q54PROC startup: everything the parent gave, the title copied, no desktop. */
static int startup_as_given(void)
{
    STARTUPINFOA startup;

    GetStartupInfoA(&startup);

    return startup.cb == sizeof(startup) &&
           startup.dwFlags ==
               (STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW | STARTF_USEPOSITION | STARTF_USESIZE) &&
           startup.wShowWindow == SW_SHOWMINNOACTIVE && text_is(startup.lpTitle, "Q54TITLE") &&
           startup.dwX == 11 && startup.dwY == 22 && startup.dwXSize == 333 &&
           startup.dwYSize == 144 && startup.lpDesktop == 0 && startup.cbReserved2 == 0 &&
           startup.hStdOutput == GetStdHandle(STD_OUTPUT_HANDLE);
}

/* Q54PROC report: the standard handles alone, nothing else said. */
static int startup_plain(void)
{
    STARTUPINFOA startup;

    GetStartupInfoA(&startup);

    return startup.cb == sizeof(startup) && startup.dwFlags == STARTF_USESTDHANDLES &&
           startup.wShowWindow == 0 && startup.lpTitle == 0 && startup.lpDesktop == 0 &&
           startup.hStdOutput == GetStdHandle(STD_OUTPUT_HANDLE);
}

static int entries(void)
{
    const char *block = GetEnvironmentStrings();
    int count = 0;

    while (*block != '\0') {
        while (*block != '\0') {
            block++;
        }
        block++;
        count++;
    }

    return count;
}

/* Q54PROC env_inherited and env_block: the parent's variable, or the block alone. */
static int environment_as(const char *wanted, int with_path)
{
    char value[16];
    char path[16];
    unsigned long length = GetEnvironmentVariableA("Q54VAR", value, sizeof(value));
    unsigned long path_length = GetEnvironmentVariableA("PATH", path, sizeof(path));

    return length != 0 && same(value, wanted) && (path_length != 0) == with_path &&
           (with_path || entries() == 3);
}

/* The two values after "/child c": eight hex digits each, as the parent wrote them. */
static void *hex_after(int index)
{
    const char *line = GetCommandLineA();
    unsigned long value = 0;
    int i;

    for (; *line != '\0'; line++) {
        if (line[0] == '/' && line[1] == 'c' && line[2] == 'h' && line[6] == ' ' &&
            line[7] == CHILD_HANDLES) {
            break;
        }
    }
    if (*line == '\0') {
        return 0;
    }
    line += 9 + index * 9;
    for (i = 0; i < 8; i++) {
        char c = line[i];

        value = value * 16 + (unsigned long) (c <= '9' ? c - '0' : c - 'A' + 10);
    }

    return (void *) value;
}

/* Q54PROC c_write: a value the child inherited names the object; one it did not, nothing (6). */
static unsigned long handles_used(void)
{
    unsigned long code = HANDLES_REPORTED;

    SetLastError(KEPT);
    if (SetEvent(hex_after(0))) {
        code |= HANDLES_INHERITED;
    } else if (GetLastError() != ERROR_INVALID_HANDLE) {
        return 0;
    }
    SetLastError(KEPT);
    if (SetEvent(hex_after(1))) {
        code |= HANDLES_KEPT;
    } else if (GetLastError() != ERROR_INVALID_HANDLE) {
        return 0;
    }

    return code;
}

/* Keeps its process going a while after the primary thread has ended. */
static unsigned long __stdcall outliving_thread(void *parameter)
{
    (void) parameter;
    Sleep(300);
    ExitProcess(PROCESS_ENDS_CODE);

    return 0;
}

static void child(char part)
{
    unsigned long ids = GetCurrentProcessId() ^ GetCurrentThreadId();
    unsigned long tid;

    switch (part) {
    case CHILD_SLEEP:
        Sleep(200);
        break;
    case CHILD_FAULT:
        __asm__ __volatile__("movl $0, %%eax\n\tmovl %%eax, (%%eax)" : : : "eax", "memory");
        break;
    case CHILD_BLOCKED:
        Sleep(INFINITE);
        break;
    case CHILD_OUTLIVES:
        Sleep(300);
        app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), "spawn: outlived\r\n");
        break;
    case CHILD_COMMAND_LINE:
        ExitProcess(same(GetCommandLineA(), command_line_child) ? 1 : 2);
        break;
    case CHILD_LINE_LENGTH:
        ExitProcess(app_strlen(GetCommandLineA()));
        break;
    case CHILD_RUNTIME:
        app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), "spawn: child ran\r\n");
        ExitProcess(7);
        break;
    case CHILD_STARTUP:
        ExitProcess(startup_as_given() ? 1 : 2);
        break;
    case CHILD_PLAIN_STARTUP:
        ExitProcess(startup_plain() ? 1 : 2);
        break;
    case CHILD_INHERITED:
        ExitProcess(environment_as("inherited", 1) ? 1 : 2);
        break;
    case CHILD_BLOCK:
        ExitProcess(environment_as("custom", 0) ? 1 : 2);
        break;
    case CHILD_HANDLES:
        ExitProcess(handles_used());
        break;
    case CHILD_WINEXEC:
        app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), "spawn: winexec child\r\n");
        break;
    case CHILD_LOADMODULE:
        app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), "spawn: loadmodule child\r\n");
        break;
    case CHILD_THREAD_ENDS:
        if (CreateThread(0, 0, outliving_thread, 0, 0, &tid) != 0) {
            ExitThread(THREAD_ENDS_CODE);
        }
        break;
    case CHILD_LEFT_LINE:
        /* No line end: only the run's end, which ends this child, sends it on. */
        app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), "spawn: left behind");
        Sleep(INFINITE);
        break;
    default:
        break;
    }

    ExitProcess(ids);
}

static void plain_startup(STARTUPINFOA *startup)
{
    unsigned long i;

    for (i = 0; i < sizeof(*startup); i++) {
        ((char *) startup)[i] = 0;
    }
    startup->cb = sizeof(*startup);
    startup->dwFlags = STARTF_USESTDHANDLES;
    startup->hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup->hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    startup->hStdError = GetStdHandle(STD_ERROR_HANDLE);
}

/* "C:\APP.EXE" /child N, started with what Q54PROC starts its children with. */
static int start_with(char part, STARTUPINFOA *startup, void *environment,
                      const char *directory, PROCESS_INFORMATION *process)
{
    static char line[] = "\"C:\\APP.EXE\" /child 0";
    unsigned long i;

    line[sizeof(line) - 2] = part;
    for (i = 0; i < sizeof(*process); i++) {
        ((char *) process)[i] = 0;
    }

    return CreateProcessA("C:\\APP.EXE", line, 0, 0, 1, 0, environment, directory, startup,
                          process);
}

static int start(char part, PROCESS_INFORMATION *process)
{
    STARTUPINFOA startup;

    plain_startup(&startup);

    return start_with(part, &startup, 0, 0, process);
}

/* What a started child ended with, and nothing of it left open. */
static unsigned long wait_code(PROCESS_INFORMATION *process)
{
    unsigned long code = 0;

    WaitForSingleObject(process->hProcess, INFINITE);
    GetExitCodeProcess(process->hProcess, &code);
    CloseHandle(process->hThread);
    CloseHandle(process->hProcess);

    return code;
}

/* Q54PROC spawn and reaped: the handles, the ids, the waits and both codes. */
static int ended_right(void)
{
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    unsigned long thread_code = 0;
    unsigned long waited;
    unsigned long thread_waited;
    int started;
    int right;

    SetLastError(KEPT);
    CALL(started = start(CHILD_IDS, &process));
    right = started && GetLastError() == KEPT && process.hProcess != 0 && process.hThread != 0 &&
            process.hProcess != process.hThread && process.dwProcessId != 0 &&
            process.dwThreadId != 0;
    if (!started) {
        return 0;
    }
    CALL(waited = WaitForSingleObject(process.hProcess, INFINITE));
    CALL(thread_waited = WaitForSingleObject(process.hThread, 0));
    CALL(right = right && GetExitCodeProcess(process.hProcess, &code));
    CALL(right = right && GetExitCodeThread(process.hThread, &thread_code));
    right = right && waited == WAIT_OBJECT_0 && thread_waited == WAIT_OBJECT_0 &&
            code == (process.dwProcessId ^ process.dwThreadId) && thread_code != code;
    CALL(right = right && CloseHandle(process.hThread) && CloseHandle(process.hProcess));

    return right;
}

/* Q54PROC running, then closed: 258 and STILL_ACTIVE, then 6 for a closed handle. */
static int running_right(void)
{
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    unsigned long first;
    unsigned long thread_first;
    unsigned long last;
    int right;

    if (!start(CHILD_SLEEP, &process)) {
        return 0;
    }
    CALL(first = WaitForSingleObject(process.hProcess, 0));
    CALL(thread_first = WaitForSingleObject(process.hThread, 0));
    CALL(right = GetExitCodeProcess(process.hProcess, &code));
    right = right && first == WAIT_TIMEOUT && thread_first == WAIT_TIMEOUT && code == STILL_ACTIVE;
    CALL(last = WaitForSingleObject(process.hProcess, INFINITE));
    CALL(right = right && last == WAIT_OBJECT_0 && CloseHandle(process.hThread) &&
                 CloseHandle(process.hProcess));
    SetLastError(KEPT);
    CALL(last = WaitForSingleObject(process.hProcess, 0));
    right = right && last == WAIT_FAILED && GetLastError() == ERROR_INVALID_HANDLE;
    SetLastError(KEPT);
    CALL(right = right && !CloseHandle(process.hProcess));

    return right && GetLastError() == ERROR_INVALID_HANDLE;
}

static int refused_with(const char *application, char *command_line, unsigned long error)
{
    PROCESS_INFORMATION process;
    STARTUPINFOA startup;
    unsigned long i;
    int started;

    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    process.hProcess = (void *) 1;
    SetLastError(KEPT);
    CALL(started = CreateProcessA(application, command_line, 0, 0, 0, 0, 0, 0, &startup,
                                  &process));

    return !started && GetLastError() == error && process.hProcess == (void *) 1;
}

/* Q54PROC refused: not there, below a directory that is not there, no names, no program. */
static int refused_right(void)
{
    return refused_with("C:\\NOPE.EXE", 0, ERROR_FILE_NOT_FOUND) &&
           refused_with("C:\\W95T\\APP.EXE", 0, ERROR_FILE_NOT_FOUND) &&
           refused_with(0, 0, ERROR_INVALID_PARAMETER) &&
           refused_with("C:\\REV.TXT", 0, ERROR_BAD_EXE_FORMAT);
}

/* Q54PROC cmdonly: the command line alone names the program, and 6 is left behind. */
static int command_only_right(void)
{
    static char line[] = "\"C:\\APP.EXE\" /child 1";
    PROCESS_INFORMATION process;
    STARTUPINFOA startup;
    unsigned long code = 0;
    unsigned long i;
    int started;
    int right;

    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    SetLastError(KEPT);
    CALL(started = CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process));
    right = started && GetLastError() == ERROR_INVALID_HANDLE;
    if (!started) {
        return 0;
    }
    CALL(right = right && WaitForSingleObject(process.hProcess, INFINITE) == WAIT_OBJECT_0 &&
                 GetExitCodeProcess(process.hProcess, &code) &&
                 code == (process.dwProcessId ^ process.dwThreadId));
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return right;
}

static int code_of(char part, unsigned long wanted)
{
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    int right;

    if (!start(part, &process)) {
        return 0;
    }
    right = WaitForSingleObject(process.hProcess, INFINITE) == WAIT_OBJECT_0 &&
            GetExitCodeProcess(process.hProcess, &code) && code == wanted;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return right;
}

/* More children than the pool has slots, each gone before the next. */
static int many_right(void)
{
    int right = 1;
    int i;

    for (i = 0; i < 20 && right; i++) {
        right = ended_right();
    }

    return right;
}

/* The command line exactly as given, spaces and quotes included. */
static int command_line_right(void)
{
    PROCESS_INFORMATION process;
    STARTUPINFOA startup;
    unsigned long code = 0;
    unsigned long i;
    int right;

    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command_line_child, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        return 0;
    }
    right = WaitForSingleObject(process.hProcess, INFINITE) == WAIT_OBJECT_0 &&
            GetExitCodeProcess(process.hProcess, &code) && code == 1;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return right;
}

/* Q54PROC startup and report: a child reads back the STARTUPINFOA it was given. */
static int startup_right(void)
{
    PROCESS_INFORMATION process;
    STARTUPINFOA startup;
    int right;

    plain_startup(&startup);
    startup.dwFlags |= STARTF_USESHOWWINDOW | STARTF_USEPOSITION | STARTF_USESIZE;
    startup.wShowWindow = SW_SHOWMINNOACTIVE;
    startup.lpTitle = "Q54TITLE";
    startup.dwX = 11;
    startup.dwY = 22;
    startup.dwXSize = 333;
    startup.dwYSize = 144;
    right = start_with(CHILD_STARTUP, &startup, 0, "C:\\", &process) && wait_code(&process) == 1;
    plain_startup(&startup);

    return right && start_with(CHILD_PLAIN_STARTUP, &startup, 0, 0, &process) &&
           wait_code(&process) == 1;
}

/* Q54PROC env_inherited and env_block: what the parent set, or the block it named. */
static int environment_right(void)
{
    static char block[] = "Q54VAR=custom\0A=1\0Z=last\0";
    PROCESS_INFORMATION process;
    STARTUPINFOA startup;
    int right;

    plain_startup(&startup);
    SetEnvironmentVariableA("Q54VAR", "inherited");
    right = start_with(CHILD_INHERITED, &startup, 0, 0, &process) && wait_code(&process) == 1;
    right = right && start_with(CHILD_BLOCK, &startup, block, 0, &process) &&
            wait_code(&process) == 1;
    SetEnvironmentVariableA("Q54VAR", 0);

    return right;
}

/* The one directory there is until a file system: the root, and nothing below it. */
static int directory_right(void)
{
    PROCESS_INFORMATION process;
    STARTUPINFOA startup;
    int started;

    plain_startup(&startup);
    if (!start_with(CHILD_IDS, &startup, 0, "c:\\", &process) ||
        wait_code(&process) != (process.dwProcessId ^ process.dwThreadId)) {
        return 0;
    }
    SetLastError(KEPT);
    CALL(started = start_with(CHILD_IDS, &startup, 0, "C:\\W95T\\OUT", &process));

    return !started && GetLastError() == ERROR_DIRECTORY;
}

static void put_hex(char *at, unsigned long value)
{
    static const char digits[] = "0123456789ABCDEF";
    int i;

    for (i = 7; i >= 0; i--) {
        at[i] = digits[value & 0xF];
        value >>= 4;
    }
}

/* The handles child, told two values, with or without its parent's inheritable handles. */
static unsigned long handles_code(void *inherited, void *kept, int inherit)
{
    static char line[] = "\"C:\\APP.EXE\" /child c 00000000 00000000";
    PROCESS_INFORMATION process;
    STARTUPINFOA startup;

    put_hex(&line[sizeof(line) - 18], (unsigned long) inherited);
    put_hex(&line[sizeof(line) - 9], (unsigned long) kept);
    plain_startup(&startup);
    if (!CreateProcessA("C:\\APP.EXE", line, 0, 0, inherit, 0, 0, 0, &startup, &process)) {
        return 0;
    }

    return wait_code(&process);
}

/* Q54PROC inherited and not_inherited, with events in place of its file. */
static int inherit_right(void)
{
    SECURITY_ATTRIBUTES security;
    void *inherited;
    void *kept;
    int right;

    security.nLength = sizeof(security);
    security.lpSecurityDescriptor = 0;
    security.bInheritHandle = 1;
    CALL(inherited = CreateEventA(&security, 1, 0, 0));
    CALL(kept = CreateEventA(0, 1, 0, 0));
    right = inherited != 0 && kept != 0 &&
            handles_code(inherited, kept, 1) == (HANDLES_REPORTED | HANDLES_INHERITED) &&
            WaitForSingleObject(inherited, 0) == WAIT_OBJECT_0;
    ResetEvent(inherited);
    right = right && handles_code(inherited, kept, 0) == HANDLES_REPORTED &&
            WaitForSingleObject(inherited, 0) == WAIT_TIMEOUT;
    CloseHandle(inherited);
    CloseHandle(kept);

    return right;
}

/* An event copied into a running child and back, the second copy closing the child's. */
static int duplicate_right(void)
{
    PROCESS_INFORMATION process;
    void *event;
    void *in_child = 0;
    void *back = 0;
    void *again = 0;
    int right;

    CALL(event = CreateEventA(0, 1, 0, 0));
    if (event == 0 || !start(CHILD_SLEEP, &process)) {
        return 0;
    }
    CALL(right = DuplicateHandle(GetCurrentProcess(), event, process.hProcess, &in_child, 0, 0,
                                 DUPLICATE_SAME_ACCESS));
    CALL(right = right && DuplicateHandle(process.hProcess, in_child, GetCurrentProcess(), &back, 0,
                                          0, DUPLICATE_SAME_ACCESS | DUPLICATE_CLOSE_SOURCE));
    right = right && back != 0 && back != event && SetEvent(back) &&
            WaitForSingleObject(event, 0) == WAIT_OBJECT_0;
    SetLastError(KEPT);
    CALL(right = right && !DuplicateHandle(process.hProcess, in_child, GetCurrentProcess(), &again,
                                           0, 0, DUPLICATE_SAME_ACCESS) &&
                 GetLastError() == ERROR_INVALID_HANDLE);
    wait_code(&process);
    CloseHandle(back);
    CloseHandle(event);

    return right;
}

/* Q54PROC terminate and terminate2: the code given, then the same, the thread's 0xFFFFFFFF. */
static int terminate_right(void)
{
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    unsigned long thread_code = 0;
    int ended;
    int again;
    int right;

    if (!start(CHILD_BLOCKED, &process)) {
        return 0;
    }
    SetLastError(KEPT);
    CALL(ended = TerminateProcess(process.hProcess, 0x1234));
    right = ended && GetLastError() == KEPT &&
            WaitForSingleObject(process.hProcess, INFINITE) == WAIT_OBJECT_0 &&
            GetExitCodeProcess(process.hProcess, &code) && code == 0x1234;
    SetLastError(KEPT);
    CALL(again = TerminateProcess(process.hProcess, 7));
    right = right && again && GetLastError() == KEPT &&
            GetExitCodeProcess(process.hProcess, &code) && code == 0x1234 &&
            GetExitCodeThread(process.hThread, &thread_code) && thread_code == FAULTED;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return right;
}

static volatile int held_thread_ran;

static unsigned long __stdcall held_thread(void *parameter)
{
    (void) parameter;
    held_thread_ran = 1;

    return 0;
}

/* Q54PROC held and resume_running, and a thread CreateThread holds the same way. */
static int suspended_right(void)
{
    static char line[] = "\"C:\\APP.EXE\" /child 1";
    PROCESS_INFORMATION process;
    STARTUPINFOA startup;
    unsigned long code = 0;
    unsigned long resumed;
    unsigned long tid;
    void *thread;
    int right;

    plain_startup(&startup);
    if (!CreateProcessA("C:\\APP.EXE", line, 0, 0, 1, CREATE_SUSPENDED, 0, 0, &startup,
                        &process)) {
        return 0;
    }
    right = WaitForSingleObject(process.hProcess, 100) == WAIT_TIMEOUT &&
            GetExitCodeProcess(process.hProcess, &code) && code == STILL_ACTIVE;
    SetLastError(KEPT);
    CALL(resumed = ResumeThread(process.hThread));
    right = right && resumed == 1 && GetLastError() == KEPT &&
            wait_code(&process) == (process.dwProcessId ^ process.dwThreadId);

    if (!start(CHILD_SLEEP, &process)) {
        return 0;
    }
    SetLastError(KEPT);
    CALL(resumed = ResumeThread(process.hThread));
    right = right && resumed == 0xFFFFFFFFUL && GetLastError() == KEPT;
    wait_code(&process);

    CALL(thread = CreateThread(0, 0, held_thread, 0, CREATE_SUSPENDED, &tid));
    Sleep(50);
    right = right && thread != 0 && !held_thread_ran;
    CALL(resumed = ResumeThread(thread));
    right = right && resumed == 1 && WaitForSingleObject(thread, INFINITE) == WAIT_OBJECT_0 &&
            held_thread_ran;
    CloseHandle(thread);

    return right;
}

/* Two children left behind: one that outlives this program, one blocked for good. */
static int left_behind(void)
{
    PROCESS_INFORMATION outlives;
    PROCESS_INFORMATION blocked;
    int right = start(CHILD_OUTLIVES, &outlives) && start(CHILD_BLOCKED, &blocked);

    if (right) {
        CloseHandle(outlives.hThread);
        CloseHandle(outlives.hProcess);
        CloseHandle(blocked.hThread);
    }

    /* The blocked child's process handle stays open as the run ends. */
    return right;
}

/* Q54PROC winexec: started, not there, below a missing directory, no program. */
static int winexec_right(void)
{
    static char self[] = "\"C:\\APP.EXE\" /child e";
    unsigned int answer;
    int right;

    SetLastError(KEPT);
    CALL(answer = WinExec(self, SW_SHOWMINNOACTIVE));
    right = answer > 31 && GetLastError() == 0;
    Sleep(300);
    SetLastError(KEPT);
    CALL(answer = WinExec("C:\\W95T\\NOPE.EXE", SW_SHOWNORMAL));
    right = right && answer == ERROR_FILE_NOT_FOUND && GetLastError() == ERROR_FILE_NOT_FOUND;
    SetLastError(KEPT);
    CALL(answer = WinExec("C:\\W95T\\NODIR\\NOPE.EXE", SW_SHOWNORMAL));
    right = right && answer == ERROR_FILE_NOT_FOUND && GetLastError() == ERROR_FILE_NOT_FOUND;
    SetLastError(KEPT);
    CALL(answer = WinExec("C:\\REV.TXT", SW_SHOWNORMAL));

    return right && answer == 0 && GetLastError() == ERROR_BAD_EXE_FORMAT;
}

/* LOADPARMS32, as LoadModule takes it. */
typedef struct
{
    void *environment;
    char *command_line;
    unsigned short *show;
    unsigned long reserved;
} LOAD_PARAMETERS;

/*
 * LoadModule: a start from a module's name and a counted command line,
 * which the child finds after its name; a program not there answers 2.
 */
static int loadmodule_right(void)
{
    static char counted[] = "\x08/child m\r";
    static unsigned short show[2] = {2, SW_SHOWMINNOACTIVE};
    LOAD_PARAMETERS block = {0, counted, show, 0};
    unsigned long answer;
    int right;

    SetLastError(KEPT);
    CALL(answer = LoadModule("C:\\APP.EXE", &block));
    right = answer > 31 && GetLastError() == 0;
    Sleep(300);
    SetLastError(KEPT);
    CALL(answer = LoadModule("C:\\W95T\\NOPE.EXE", &block));

    return right && answer == ERROR_FILE_NOT_FOUND && GetLastError() == ERROR_FILE_NOT_FOUND;
}

/* Q54PROC open and open_bad: a new handle to a running child, none for an id nobody has. */
static int open_right(void)
{
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    void *opened;
    void *bogus;
    int right;

    if (!start(CHILD_SLEEP, &process)) {
        return 0;
    }
    SetLastError(KEPT);
    CALL(opened = OpenProcess(PROCESS_ALL_ACCESS, 0, process.dwProcessId));
    right = opened != 0 && opened != process.hProcess && GetLastError() == KEPT;
    SetLastError(KEPT);
    CALL(bogus = OpenProcess(PROCESS_ALL_ACCESS, 0, 0x12345678));
    right = right && bogus == 0 && GetLastError() == ERROR_INVALID_PARAMETER;
    right = right && WaitForSingleObject(opened, INFINITE) == WAIT_OBJECT_0 &&
            GetExitCodeProcess(opened, &code) &&
            code == (process.dwProcessId ^ process.dwThreadId);
    CALL(right = right && CloseHandle(opened));
    wait_code(&process);

    return right;
}

/* Sixty-three children and this program fill the pool; the next is refused, then fits again. */
static int pool_right(void)
{
    PROCESS_INFORMATION children[POOL_CHILDREN];
    PROCESS_INFORMATION extra;
    int started = 0;
    int refused;
    int i;

    /* Two handles a child would be more than a process can have. */
    while (started < POOL_CHILDREN && start(CHILD_BLOCKED, &children[started])) {
        CloseHandle(children[started].hThread);
        started++;
    }
    SetLastError(KEPT);
    refused = started == POOL_CHILDREN && !start(CHILD_BLOCKED, &extra) &&
              GetLastError() == ERROR_NOT_ENOUGH_MEMORY;
    for (i = 0; i < started; i++) {
        TerminateProcess(children[i].hProcess, 0);
        WaitForSingleObject(children[i].hProcess, INFINITE);
        CloseHandle(children[i].hProcess);
    }

    return refused && start(CHILD_IDS, &extra) &&
           wait_code(&extra) == (extra.dwProcessId ^ extra.dwThreadId);
}

/*
 * A process that has ended keeps its slot while a handle names it, however
 * many processes come and go after it: its code and its end stay its own.
 */
static int slot_kept_right(void)
{
    PROCESS_INFORMATION first;
    PROCESS_INFORMATION other;
    unsigned long code = 0;
    int right;
    int i;

    if (!start(CHILD_IDS, &first)) {
        return 0;
    }
    right = WaitForSingleObject(first.hProcess, INFINITE) == WAIT_OBJECT_0 &&
            CloseHandle(first.hThread);
    for (i = 0; i < CYCLE_CHILDREN && right; i++) {
        right = start(CHILD_IDS, &other) &&
                wait_code(&other) == (other.dwProcessId ^ other.dwThreadId);
    }
    right = right && GetExitCodeProcess(first.hProcess, &code) &&
            code == (first.dwProcessId ^ first.dwThreadId) &&
            WaitForSingleObject(first.hProcess, 0) == WAIT_OBJECT_0;
    CALL(right = right && CloseHandle(first.hProcess));

    return right;
}

/* An event, and a child whose only handle closes while they are waited for. */
static void *waited[2];

static unsigned long __stdcall waits_for_both(void *parameter)
{
    (void) parameter;

    return WaitForMultipleObjects(2, waited, 1, WAITS_FOR_BOTH_MS);
}

static void wait_until_ended(unsigned long pid)
{
    void *process;

    while ((process = OpenProcess(PROCESS_ALL_ACCESS, 0, pid)) != 0) {
        CloseHandle(process);
        Sleep(10);
    }
}

/*
 * What a wait for both looks at again, once the event is set, is the child
 * that ended, not the one that was started after it.
 */
static int wait_held_right(void)
{
    PROCESS_INFORMATION child;
    PROCESS_INFORMATION next;
    unsigned long answer = WAIT_FAILED;
    unsigned long tid;
    void *thread;
    int right;

    waited[0] = CreateEventA(0, 1, 0, 0);
    if (waited[0] == 0 || !start(CHILD_SLEEP, &child)) {
        return 0;
    }
    waited[1] = child.hProcess;
    CALL(thread = CreateThread(0, 0, waits_for_both, 0, 0, &tid));
    if (thread == 0) {
        return 0;
    }
    Sleep(50);
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    wait_until_ended(child.dwProcessId);
    if (!start(CHILD_BLOCKED, &next)) {
        return 0;
    }
    SetEvent(waited[0]);
    right = WaitForSingleObject(thread, INFINITE) == WAIT_OBJECT_0 &&
            GetExitCodeThread(thread, &answer) && answer == WAIT_OBJECT_0;
    TerminateProcess(next.hProcess, 0);
    wait_code(&next);
    CloseHandle(thread);
    CloseHandle(waited[0]);

    return right;
}

/*
 * A child's primary thread ends while another of its threads goes on, and
 * this program closes the last handle to it: the thread goes from the child's
 * memory, not from this program's, where the same addresses hold this
 * program's own stack and thread block.
 */
static int thread_handle_right(void)
{
    PROCESS_INFORMATION process;
    unsigned long thread_code = 0;
    unsigned long code = 0;
    int right;

    if (!start(CHILD_THREAD_ENDS, &process)) {
        return 0;
    }
    right = WaitForSingleObject(process.hThread, INFINITE) == WAIT_OBJECT_0 &&
            GetExitCodeThread(process.hThread, &thread_code) &&
            thread_code == THREAD_ENDS_CODE &&
            WaitForSingleObject(process.hProcess, 0) == WAIT_TIMEOUT;
    CALL(right = CloseHandle(process.hThread) && right);
    right = right && WaitForSingleObject(process.hProcess, INFINITE) == WAIT_OBJECT_0 &&
            GetExitCodeProcess(process.hProcess, &code) && code == PROCESS_ENDS_CODE;
    CloseHandle(process.hProcess);

    return right;
}

static char long_line[1100];

/* A command line of @p length bytes for the child that answers with its own line's length. */
static void make_long_line(unsigned long length)
{
    static const char head[] = "C:\\APP.EXE /child h ";
    unsigned long i;

    for (i = 0; i < length; i++) {
        long_line[i] = i < sizeof(head) - 1 ? head[i] : 'x';
    }
    long_line[length] = '\0';
}

/*
 * Q63PROC cmd300, cmd1000: a long command line reaches the child whole, up
 * to 1,023 bytes; one of 1,024 is a parameter refused (PROVISIONAL: Windows
 * 95's own longest).
 */
static int long_line_right(void)
{
    static const unsigned long lengths[2] = {1000, 1023};
    PROCESS_INFORMATION process;
    STARTUPINFOA startup;
    unsigned long code = 0;
    unsigned long i;
    unsigned long j;
    int right = 1;

    for (j = 0; j < 2 && right; j++) {
        for (i = 0; i < sizeof(startup); i++) {
            ((char *) &startup)[i] = 0;
        }
        startup.cb = sizeof(startup);
        make_long_line(lengths[j]);
        CALL(right = CreateProcessA(0, long_line, 0, 0, 0, 0, 0, 0, &startup, &process));
        if (!right) {
            return 0;
        }
        right = WaitForSingleObject(process.hProcess, INFINITE) == WAIT_OBJECT_0 &&
                GetExitCodeProcess(process.hProcess, &code) && code == lengths[j];
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    make_long_line(1024);
    SetLastError(KEPT);
    CALL(right = !CreateProcessA(0, long_line, 0, 0, 0, 0, 0, 0, &startup, &process) &&
                 GetLastError() == ERROR_INVALID_PARAMETER && right);

    return right;
}

/* /control: the calls the other checks have no bit left for. */
static void control(void)
{
    unsigned long checks = 0;

    if (winexec_right()) {
        checks |= APP_SPAWN_CONTROL_WINEXEC;
    }
    if (loadmodule_right()) {
        checks |= APP_SPAWN_CONTROL_LOADMODULE;
    }
    if (open_right()) {
        checks |= APP_SPAWN_CONTROL_OPEN;
    }
    if (pool_right()) {
        checks |= APP_SPAWN_CONTROL_POOL;
    }
    if (slot_kept_right()) {
        checks |= APP_SPAWN_CONTROL_SLOT_KEPT;
    }
    if (wait_held_right()) {
        checks |= APP_SPAWN_CONTROL_WAIT_HELD;
    }
    if (thread_handle_right()) {
        checks |= APP_SPAWN_CONTROL_THREAD_HANDLE;
    }
    if (long_line_right()) {
        checks |= APP_SPAWN_CONTROL_LONG_LINE;
    }
    if (stack_balanced) {
        checks |= APP_SPAWN_CONTROL_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}

/*
 * runtime.spawn: one child that prints a line, and its code as this program's;
 * another left blocked with half a line written, which the run's end ends.
 */
static void runtime_parent(void)
{
    PROCESS_INFORMATION process;
    PROCESS_INFORMATION left;
    unsigned long code = 0;

    if (!start(CHILD_RUNTIME, &process) ||
        WaitForSingleObject(process.hProcess, INFINITE) != WAIT_OBJECT_0 ||
        !GetExitCodeProcess(process.hProcess, &code) || !start(CHILD_LEFT_LINE, &left)) {
        ExitProcess(1);
    }
    Sleep(300);
    ExitProcess(code);
}

static int has_word(const char *word)
{
    const char *line = GetCommandLineA();
    unsigned long i;

    for (; *line != '\0'; line++) {
        for (i = 0; word[i] != '\0' && line[i] == word[i]; i++) {
        }
        if (word[i] == '\0') {
            return 1;
        }
    }

    return 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    char part = child_part();

    if (part != 0) {
        child(part);
    }
    if (has_word("/runtime")) {
        runtime_parent();
    }
    if (has_word("/control")) {
        control();
    }

    if (ended_right()) {
        checks |= APP_SPAWN_ENDED;
    }
    if (running_right()) {
        checks |= APP_SPAWN_RUNNING;
    }
    if (refused_right()) {
        checks |= APP_SPAWN_REFUSED;
    }
    if (command_only_right()) {
        checks |= APP_SPAWN_COMMAND_ONLY;
    }
    if (code_of(CHILD_FAULT, FAULTED)) {
        checks |= APP_SPAWN_FAULTED;
    }
    if (many_right()) {
        checks |= APP_SPAWN_MANY;
    }
    if (command_line_right()) {
        checks |= APP_SPAWN_COMMAND_LINE;
    }
    if (startup_right()) {
        checks |= APP_SPAWN_STARTUP;
    }
    if (environment_right()) {
        checks |= APP_SPAWN_ENVIRONMENT;
    }
    if (directory_right()) {
        checks |= APP_SPAWN_DIRECTORY;
    }
    if (inherit_right()) {
        checks |= APP_SPAWN_INHERIT;
    }
    if (duplicate_right()) {
        checks |= APP_SPAWN_DUPLICATE;
    }
    if (terminate_right()) {
        checks |= APP_SPAWN_TERMINATE;
    }
    if (suspended_right()) {
        checks |= APP_SPAWN_SUSPENDED;
    }
    if (left_behind()) {
        checks |= APP_SPAWN_LEFT_BEHIND;
    }
    if (stack_balanced) {
        checks |= APP_SPAWN_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
