/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The disk, console and process program: the calls a C runtime imports for
 * files, directories, consoles, pipes and child processes, on a machine whose
 * C: holds an empty root. The current directory and full paths, attributes of
 * the root and of names that are not there, refused creation, console calls
 * on standard handles that are not a console, a program that cannot be
 * found, and the running process and thread asked about. The
 * wide calls Windows 95 only stubs, GetFileAttributesW, CreateProcessW and
 * the fifteen wide console calls, answer as its stubs do. It reports what it
 * found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall GetCurrentDirectoryA(unsigned long nBufferLength,
                                                                   char *lpBuffer);
__declspec(dllimport) int __stdcall SetCurrentDirectoryA(const char *lpPathName);
__declspec(dllimport) unsigned long __stdcall GetFullPathNameA(const char *lpFileName,
                                                               unsigned long nBufferLength,
                                                               char *lpBuffer, char **lpFilePart);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesW(const unsigned short *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetLogicalDrives(void);
__declspec(dllimport) unsigned int __stdcall GetDriveTypeA(const char *lpRootPathName);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName, void *lpAttributes);
__declspec(dllimport) int __stdcall RemoveDirectoryA(const char *lpPathName);
__declspec(dllimport) int __stdcall GetConsoleMode(void *hConsoleHandle, unsigned long *lpMode);
__declspec(dllimport) int __stdcall SetConsoleMode(void *hConsoleHandle, unsigned long dwMode);
__declspec(dllimport) int __stdcall WriteConsoleA(void *hConsoleOutput, const void *lpBuffer,
                                                  unsigned long nNumberOfCharsToWrite,
                                                  unsigned long *lpNumberOfCharsWritten,
                                                  void *lpReserved);
__declspec(dllimport) int __stdcall GetNumberOfConsoleInputEvents(void *hConsoleInput,
                                                                  unsigned long *lpNumber);
__declspec(dllimport) int __stdcall SetConsoleCtrlHandler(void *HandlerRoutine, int Add);
__declspec(dllimport) int __stdcall SetEndOfFile(void *hFile);
__declspec(dllimport) int __stdcall CreatePipe(void **hReadPipe, void **hWritePipe,
                                               void *lpPipeAttributes, unsigned long nSize);
__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   void *lpStartupInfo,
                                                   void *lpProcessInformation);
__declspec(dllimport) int __stdcall CreateProcessW(const unsigned short *lpApplicationName,
                                                   unsigned short *lpCommandLine,
                                                   void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const unsigned short *lpCurrentDirectory,
                                                   void *lpStartupInfo,
                                                   void *lpProcessInformation);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
/* The wide console calls, each a failing stub on Windows 95: only their argument counts matter. */
__declspec(dllimport) int __stdcall FillConsoleOutputCharacterW(void *a, unsigned short b,
                                                                unsigned long c, unsigned long d,
                                                                unsigned long *e);
__declspec(dllimport) unsigned long __stdcall GetConsoleTitleW(unsigned short *a, unsigned long b);
__declspec(dllimport) int __stdcall PeekConsoleInputW(void *a, void *b, unsigned long c,
                                                      unsigned long *d);
__declspec(dllimport) int __stdcall ReadConsoleInputW(void *a, void *b, unsigned long c,
                                                      unsigned long *d);
__declspec(dllimport) int __stdcall ReadConsoleOutputCharacterW(void *a, unsigned short *b,
                                                                unsigned long c, unsigned long d,
                                                                unsigned long *e);
__declspec(dllimport) int __stdcall ReadConsoleOutputW(void *a, void *b, unsigned long c,
                                                       unsigned long d, void *e);
__declspec(dllimport) int __stdcall ReadConsoleW(void *a, void *b, unsigned long c,
                                                 unsigned long *d, void *e);
__declspec(dllimport) int __stdcall ScrollConsoleScreenBufferW(void *a, const void *b,
                                                               const void *c, unsigned long d,
                                                               const void *e);
__declspec(dllimport) int __stdcall SetConsoleCP(unsigned int a);
__declspec(dllimport) int __stdcall SetConsoleOutputCP(unsigned int a);
__declspec(dllimport) int __stdcall SetConsoleTitleW(const unsigned short *a);
__declspec(dllimport) int __stdcall WriteConsoleInputW(void *a, const void *b, unsigned long c,
                                                       unsigned long *d);
__declspec(dllimport) int __stdcall WriteConsoleOutputCharacterW(void *a, const unsigned short *b,
                                                                 unsigned long c,
                                                                 unsigned long d,
                                                                 unsigned long *e);
__declspec(dllimport) int __stdcall WriteConsoleOutputW(void *a, const void *b, unsigned long c,
                                                        unsigned long d, void *e);
__declspec(dllimport) int __stdcall WriteConsoleW(void *a, const void *b, unsigned long c,
                                                  unsigned long *d, void *e);
__declspec(dllimport) unsigned long __stdcall ResumeThread(void *hThread);
__declspec(dllimport) void *__stdcall GetCurrentProcess(void);
__declspec(dllimport) void *__stdcall GetCurrentThread(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define ERROR_FILE_NOT_FOUND 2
#define ERROR_PATH_NOT_FOUND 3
#define ERROR_ACCESS_DENIED 5
#define ERROR_INVALID_HANDLE 6
#define ERROR_NOT_ENOUGH_MEMORY 8
#define ERROR_INVALID_FUNCTION 1
#define ERROR_INVALID_PARAMETER 87
#define ERROR_BUFFER_OVERFLOW 111
#define ERROR_CALL_NOT_IMPLEMENTED 120
#define ERROR_BAD_PATHNAME 161
#define STILL_ACTIVE 0x103
#define KEPT 0xF00DUL

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;
static char path[300];
static char command[16] = "game.exe";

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

static int failed_with(int answer, unsigned long error)
{
    return !answer && GetLastError() == error;
}

/* Q56DIR cwd and full, with the root current: answers and buffers too small. */
static int paths_right(void)
{
    char *part = 0;
    unsigned long answer;
    int ok;
    int right;

    CALL(answer = GetCurrentDirectoryA(sizeof(path), path));
    right = answer == 3 && same(path, "C:\\");
    path[0] = 'x';
    SetLastError(KEPT);
    CALL(answer = GetCurrentDirectoryA(2, path));
    right = right && answer == 4 && path[0] == 'x' && GetLastError() == ERROR_BUFFER_OVERFLOW;
    CALL(answer = GetCurrentDirectoryA(3, path));
    right = right && answer == 4 && path[0] == 'x';
    CALL(answer = GetCurrentDirectoryA(4, path));
    right = right && answer == 3 && same(path, "C:\\");
    CALL(answer = GetFullPathNameA("a\\..\\x.txt", sizeof(path), path, &part));
    right = right && answer == 8 && same(path, "C:\\x.txt") && part == path + 3;
    CALL(answer = GetFullPathNameA("sub\\", sizeof(path), path, &part));
    right = right && answer == 7 && same(path, "C:\\sub\\") && part == 0;
    SetLastError(KEPT);
    CALL(answer = GetFullPathNameA("x.txt", 8, path, &part));
    right = right && answer == 9 && GetLastError() == ERROR_BUFFER_OVERFLOW;
    CALL(answer = GetFullPathNameA("", sizeof(path), path, &part));
    right = right && answer == 0 && GetLastError() == ERROR_BAD_PATHNAME;
    CALL(ok = SetCurrentDirectoryA("\\"));
    right = right && ok;
    CALL(ok = SetCurrentDirectoryA("nodir"));
    right = right && failed_with(ok, ERROR_FILE_NOT_FOUND);
    CALL(ok = SetCurrentDirectoryA(""));

    return right && failed_with(ok, ERROR_BAD_PATHNAME);
}

static int disk_right(void)
{
    static const unsigned short wide_root[4] = {'C', ':', '\\', 0};
    static const unsigned short wide_name[6] = {'x', '.', 't', 'x', 't', 0};
    unsigned long answer;
    int ok;
    int right;

    CALL(answer = GetFileAttributesA("C:\\"));
    right = answer == 0x10;
    CALL(answer = GetFileAttributesA("x.txt"));
    right = right && answer == 0xFFFFFFFFUL && GetLastError() == ERROR_FILE_NOT_FOUND;
    CALL(answer = GetFileAttributesA("a\\b"));
    right = right && answer == 0xFFFFFFFFUL && GetLastError() == ERROR_PATH_NOT_FOUND;
    /* A stub on Windows 95: -1 and 120, even for the root. */
    CALL(answer = GetFileAttributesW(wide_root));
    right = right && answer == 0xFFFFFFFFUL && GetLastError() == ERROR_CALL_NOT_IMPLEMENTED;
    CALL(answer = GetFileAttributesW(wide_name));
    right = right && answer == 0xFFFFFFFFUL && GetLastError() == ERROR_CALL_NOT_IMPLEMENTED;
    CALL(answer = GetLogicalDrives());
    right = right && answer == 4;
    CALL(answer = GetDriveTypeA("C:\\"));
    right = right && answer == 3;
    CALL(answer = GetDriveTypeA("Q:\\"));
    right = right && answer == 1;
    CALL(ok = CreateDirectoryA("new", 0));
    right = right && failed_with(ok, ERROR_ACCESS_DENIED);
    CALL(ok = CreateDirectoryA("a\\b", 0));
    right = right && failed_with(ok, ERROR_PATH_NOT_FOUND);
    CALL(ok = RemoveDirectoryA("gone"));

    return right && failed_with(ok, ERROR_PATH_NOT_FOUND);
}

/*
 * The standard handles go where TSTRUN's did, to a file and a device rather
 * than to a console, so the console calls refuse them (Q57CON mode's
 * file_r); the control handlers answer as Q57CON ctrlh.
 */
static int console_right(void)
{
    void *in = GetStdHandle(STD_INPUT_HANDLE);
    void *out = GetStdHandle(STD_OUTPUT_HANDLE);
    unsigned long mode = 9;
    unsigned long written = 9;
    unsigned long events = 9;
    int ok;
    int right;

    CALL(ok = GetConsoleMode(in, &mode));
    right = failed_with(ok, ERROR_INVALID_HANDLE);
    CALL(ok = GetConsoleMode(out, &mode));
    right = right && failed_with(ok, ERROR_INVALID_HANDLE) && mode == 9;
    CALL(ok = GetConsoleMode((void *) 0x7777, &mode));
    right = right && failed_with(ok, ERROR_INVALID_HANDLE);
    CALL(ok = SetConsoleMode(in, 0x2));
    right = right && failed_with(ok, ERROR_INVALID_HANDLE);
    CALL(ok = SetConsoleMode(out, 0));
    right = right && failed_with(ok, ERROR_INVALID_HANDLE);
    CALL(ok = GetNumberOfConsoleInputEvents(in, &events));
    right = right && failed_with(ok, ERROR_INVALID_HANDLE) && events == 9;
    CALL(ok = WriteConsoleA(out, "CONSOLE-TEXT\r\n", 14, &written, 0));
    right = right && failed_with(ok, ERROR_INVALID_HANDLE) && written == 9;
    CALL(ok = SetConsoleCtrlHandler((void *) mainCRTStartup, 1));
    right = right && ok;
    CALL(ok = SetConsoleCtrlHandler((void *) mainCRTStartup, 0));
    right = right && !ok;
    CALL(ok = SetEndOfFile(out));

    return right && failed_with(ok, ERROR_INVALID_FUNCTION);
}

/* Windows 95's stubs: 0 and error 120, whatever they are given. */
static int console_wide_right(void)
{
    static const unsigned short wide[4] = {'a', 'b', 'c', 0};
    void *out = GetStdHandle(STD_OUTPUT_HANDLE);
    unsigned long count = 7;
    unsigned long answer;
    char block[64];
    int right = 1;
    int ok;

    CALL(ok = FillConsoleOutputCharacterW(out, 'x', 3, 0, &count));
    right = right && failed_with(ok, ERROR_CALL_NOT_IMPLEMENTED);
    CALL(answer = GetConsoleTitleW((unsigned short *) block, 8));
    right = right && answer == 0 && GetLastError() == ERROR_CALL_NOT_IMPLEMENTED;
    CALL(ok = PeekConsoleInputW(out, block, 1, &count));
    right = right && failed_with(ok, ERROR_CALL_NOT_IMPLEMENTED);
    CALL(ok = ReadConsoleInputW(out, block, 1, &count));
    right = right && failed_with(ok, ERROR_CALL_NOT_IMPLEMENTED);
    CALL(ok = ReadConsoleOutputCharacterW(out, (unsigned short *) block, 3, 0, &count));
    right = right && failed_with(ok, ERROR_CALL_NOT_IMPLEMENTED);
    CALL(ok = ReadConsoleOutputW(out, block, 0x00010001UL, 0, block));
    right = right && failed_with(ok, ERROR_CALL_NOT_IMPLEMENTED);
    CALL(ok = ReadConsoleW(out, block, 3, &count, 0));
    right = right && failed_with(ok, ERROR_CALL_NOT_IMPLEMENTED);
    CALL(ok = ScrollConsoleScreenBufferW(out, block, 0, 0, block));
    right = right && failed_with(ok, ERROR_CALL_NOT_IMPLEMENTED);
    CALL(ok = SetConsoleCP(437));
    right = right && failed_with(ok, ERROR_CALL_NOT_IMPLEMENTED);
    CALL(ok = SetConsoleOutputCP(437));
    right = right && failed_with(ok, ERROR_CALL_NOT_IMPLEMENTED);
    CALL(ok = SetConsoleTitleW(wide));
    right = right && failed_with(ok, ERROR_CALL_NOT_IMPLEMENTED);
    CALL(ok = WriteConsoleInputW(out, block, 1, &count));
    right = right && failed_with(ok, ERROR_CALL_NOT_IMPLEMENTED);
    CALL(ok = WriteConsoleOutputCharacterW(out, wide, 3, 0, &count));
    right = right && failed_with(ok, ERROR_CALL_NOT_IMPLEMENTED);
    CALL(ok = WriteConsoleOutputW(out, block, 0x00010001UL, 0, block));
    right = right && failed_with(ok, ERROR_CALL_NOT_IMPLEMENTED);
    CALL(ok = WriteConsoleW(out, wide, 3, &count, 0));

    return right && failed_with(ok, ERROR_CALL_NOT_IMPLEMENTED) && count == 7;
}

static int processes_right(void)
{
    static const unsigned short wide_game[9] = {'g', 'a', 'm', 'e', '.', 'e', 'x', 'e', 0};
    unsigned long code = 0;
    unsigned long answer;
    void *read_end;
    void *write_end;
    int ok;
    int right;

    CALL(ok = CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, 0, 0));
    right = failed_with(ok, ERROR_FILE_NOT_FOUND);
    CALL(ok = CreateProcessA(0, 0, 0, 0, 0, 0, 0, 0, 0, 0));
    right = right && failed_with(ok, ERROR_INVALID_PARAMETER);
    /* A stub on Windows 95, whatever it is given. */
    CALL(ok = CreateProcessW(wide_game, 0, 0, 0, 0, 0, 0, 0, 0, 0));
    right = right && failed_with(ok, ERROR_CALL_NOT_IMPLEMENTED);
    CALL(ok = GetExitCodeProcess(GetCurrentProcess(), &code));
    right = right && ok && code == STILL_ACTIVE;
    SetLastError(KEPT);
    CALL(answer = ResumeThread(GetCurrentThread()));
    right = right && answer == 0xFFFFFFFFUL && GetLastError() == KEPT;
    CALL(ok = CreatePipe(&read_end, &write_end, 0, 0));

    return right && failed_with(ok, ERROR_NOT_ENOUGH_MEMORY);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (paths_right()) {
        checks |= APP_FILES2_PATHS;
    }
    if (disk_right()) {
        checks |= APP_FILES2_DISK;
    }
    if (console_right()) {
        checks |= APP_FILES2_CONSOLE;
    }
    if (processes_right()) {
        checks |= APP_FILES2_PROCESSES;
    }
    if (console_wide_right()) {
        checks |= APP_FILES2_CONSOLE_W;
    }
    if (stack_balanced) {
        checks |= APP_FILES2_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
