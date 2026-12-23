/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Programs started from their files on C: (ADR-200), on the programs disk:
 * KID.EXE in each place a name is looked for, DKID.EXE with its DLL beside
 * it, and a text file named as a program. Each child says by its end whether
 * GetModuleFileNameA named it as Windows 95 would (Q73NAME): its full path,
 * in capitals.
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
__declspec(dllimport) unsigned int __stdcall WinExec(const char *lpCmdLine, unsigned int uCmdShow);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall SetCurrentDirectoryA(const char *lpPathName);
__declspec(dllimport) int __stdcall SetEnvironmentVariableA(const char *lpName,
                                                            const char *lpValue);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                  int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode,
                                                 void *lpSecurityAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) int __stdcall FreeLibrary(void *hLibModule);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void *hModule, char *lpFilename,
                                                                 unsigned long nSize);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x1UL
#define FILE_SHARE_WRITE 0x2UL
#define OPEN_EXISTING 3UL
#define INFINITE 0xFFFFFFFFUL
#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_ACCESS_DENIED 5UL
#define ERROR_SHARING_VIOLATION 32UL
#define ERROR_BAD_EXE_FORMAT 193UL
#define ERROR_DLL_NOT_FOUND 1157UL

/* What KID.EXE and DKID.EXE end with. */
#define NAMED_WRONG 0x60UL
#define NAMED_RIGHT 0x61UL
#define LIBRARY_FOUND 0x62UL
#define WAITED 0x63UL
#define NOT_STARTED 0xFFFFFFFFUL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static char line[200];

#define WINDOWS_RAN 0x64UL

/* A child started and waited for: its exit code, or NOT_STARTED with the last error kept. */
static unsigned long run(const char *application, const char *command)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = NOT_STARTED;
    unsigned long i;
    int ok;

    for (i = 0; command[i] != '\0' && i + 1 < sizeof(line); i++) {
        line[i] = command[i];
    }
    line[i] = '\0';
    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    CALL(ok = CreateProcessA(application, line, 0, 0, 0, 0, 0, 0, &startup, &process));
    if (!ok) {
        return NOT_STARTED;
    }
    CALL(WaitForSingleObject(process.hProcess, INFINITE));
    CALL(GetExitCodeProcess(process.hProcess, &code));
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));

    return code;
}

/* By its full path, in either case: named in capitals all the same (Q73NAME p_lower). */
static int check_full(void)
{
    return run(0, "C:\\PROG\\KID.EXE C:\\PROG\\KID.EXE") == NAMED_RIGHT &&
           run(0, "c:\\prog\\kid.exe C:\\PROG\\KID.EXE") == NAMED_RIGHT;
}

/* Q54PROC relative: a path made full against the current directory. */
static int check_relative(void)
{
    CALL(SetCurrentDirectoryA("C:\\"));

    return run(0, "PROG\\KID.EXE C:\\PROG\\KID.EXE") == NAMED_RIGHT;
}

/*
 * Q73LOAD cmd and winexec: a bare name, ".EXE" added, looked for in the
 * caller's program's directory (C:\, the boot's program's), the current
 * directory, SYSTEM, WINDOWS and PATH.
 */
static int check_search(void)
{
    unsigned int started;
    int right;

    CALL(SetCurrentDirectoryA("C:\\CWD"));
    right = run(0, "ROOTKID C:\\ROOTKID.EXE") == NAMED_RIGHT &&
            run(0, "CWDKID C:\\CWD\\CWDKID.EXE") == NAMED_RIGHT &&
            run(0, "SYSKID C:\\WINDOWS\\SYSTEM\\SYSKID.EXE") == NAMED_RIGHT &&
            run(0, "WINKID C:\\WINDOWS\\WINKID.EXE") == NAMED_RIGHT;
    CALL(SetEnvironmentVariableA("PATH", "C:\\PATHDIR"));
    right = right && run(0, "PATHKID C:\\PATHDIR\\PATHKID.EXE") == NAMED_RIGHT;
    CALL(started = WinExec("SYSKID C:\\WINDOWS\\SYSTEM\\SYSKID.EXE", 1));

    return right && started > 31;
}

/* Q73LOAD app: a bare application name is looked for in the current directory alone. */
static int check_application_name(void)
{
    unsigned long code;

    CALL(SetCurrentDirectoryA("C:\\CWD"));
    if (run("CWDKID.EXE", "CWDKID C:\\CWD\\CWDKID.EXE") != NAMED_RIGHT) {
        return 0;
    }
    SetLastError(0);
    code = run("SYSKID.EXE", "SYSKID x");

    return code == NOT_STARTED && GetLastError() == ERROR_FILE_NOT_FOUND;
}

/* Q73LOAD implicit: a DLL beside its program, which the caller's places do not hold. */
static int check_library(void)
{
    CALL(SetCurrentDirectoryA("C:\\"));

    return run(0, "C:\\PROG\\DKID.EXE") == LIBRARY_FOUND;
}

/* Q54PROC rev: a file that is no program is 193; one not there 2. */
/*
 * A program linked for the Windows subsystem starts from a drive where the
 * boot would run it, in a kernel with windows, which USER32 tells; one
 * without refuses it as no program it can run, 193, as the boot does.
 */
static int check_windows(void)
{
    void *user32;
    unsigned long code;

    CALL(user32 = GetModuleHandleA("USER32.DLL"));
    SetLastError(0);
    code = run("C:\\PROG\\WINKID.EXE", "WINKID.EXE");
    if (user32 != 0) {
        return code == WINDOWS_RAN;
    }

    return code == NOT_STARTED && GetLastError() == ERROR_BAD_EXE_FORMAT;
}

static int check_refused(void)
{
    unsigned long code;
    unsigned long error;

    SetLastError(0);
    code = run(0, "C:\\PROG\\TEXT.EXE");
    error = GetLastError();
    if (code != NOT_STARTED || error != ERROR_BAD_EXE_FORMAT) {
        return 0;
    }
    SetLastError(0);
    code = run(0, "C:\\PROG\\NONE.EXE");

    return code == NOT_STARTED && GetLastError() == ERROR_FILE_NOT_FOUND;
}

/*
 * A path with blanks and no quotes: ever longer pieces of the line are tried
 * as one until one names a program, and the child, which reads its own path
 * after its line's first name, finds that piece in quotes. The shortest piece
 * wins (ONE.EXE before ONE TWO.EXE), and when none starts the error is the
 * first word's, whatever a longer piece found.
 */
static int check_blanks(void)
{
    unsigned int started;
    unsigned long code;
    unsigned long error;
    int right;

    right = run(0, "C:\\Program Files\\A Kid\\KID.EXE C:\\PROGRAM FILES\\A KID\\KID.EXE") ==
                NAMED_RIGHT &&
            run(0, "C:\\Program Files\\A Kid\\KID \tC:\\PROGRAM FILES\\A KID\\KID.EXE") ==
                NAMED_RIGHT &&
            run(0, "C:\\Program Files\\One Two C:\\PROGRAM FILES\\ONE TWO.EXE") == NAMED_WRONG;
    CALL(started = WinExec("C:\\Program Files\\A Kid\\KID.EXE", 1));
    right = right && started > 31;
    CALL(started = WinExec("C:\\Program Files\\A Kid\\NONE.EXE x", 1));
    right = right && started == ERROR_FILE_NOT_FOUND;
    SetLastError(0);
    code = run(0, "C:\\Program Files\\TEXT.EXE x");
    error = GetLastError();

    return right && code == NOT_STARTED && error == ERROR_FILE_NOT_FOUND;
}

typedef unsigned long(__stdcall *DiskValue)(void);

/*
 * Q73LOAD ll: a DLL loaded by its path from a drive brings the DLLs it
 * imports, looked for where the caller's own would be (DISKLIB.DLL in the
 * current directory), and both go at its last FreeLibrary.
 */
static int check_load_imports(void)
{
    void *use;
    void *imported;
    void *gone;
    DiskValue value;
    char name[64];
    unsigned long length = 0;
    int right;

    CALL(SetCurrentDirectoryA("C:\\PROG"));
    CALL(use = LoadLibraryA("C:\\USE\\DISKUSE.DLL"));
    if (use == 0) {
        return 0;
    }
    CALL(value = (DiskValue) GetProcAddress(use, "DiskUseValue"));
    CALL(imported = GetModuleHandleA("DISKLIB.DLL"));
    if (imported != 0) {
        CALL(length = GetModuleFileNameA(imported, name, sizeof(name)));
    }
    right = value != 0 && value() == 0x63 && length == 19 &&
            app_text_equal(name, "C:\\PROG\\DISKLIB.DLL");
    CALL(FreeLibrary(use));
    CALL(gone = GetModuleHandleA("DISKLIB.DLL"));

    return right && gone == 0;
}

/*
 * Q73NAME again, with this disk's DLL: a copy of DISKLIB.DLL from another
 * directory is a module of its own, the bare name answers the copy loaded
 * last and then, once it is freed, the first; the first copy's path loaded
 * again answers the first copy's module (73N:26-31, 39).
 */
static int check_same_path(void)
{
    void *first;
    void *second;
    void *again;
    void *bare;
    void *after;
    int right;

    CALL(first = LoadLibraryA("C:\\PROG\\DISKLIB.DLL"));
    CALL(second = LoadLibraryA("C:\\TWO\\DISKLIB.DLL"));
    CALL(again = LoadLibraryA("C:\\PROG\\DISKLIB.DLL"));
    CALL(bare = GetModuleHandleA("DISKLIB.DLL"));
    right = first != 0 && second != 0 && second != first && again == first && bare == second;
    CALL(FreeLibrary(second));
    CALL(after = GetModuleHandleA("DISKLIB.DLL"));
    CALL(FreeLibrary(again));
    CALL(FreeLibrary(first));

    return right && after == first;
}

/*
 * Q73NAME h_*: a path names a module as the module's own full path does, in
 * any case, and is never resolved: a relative path, or another directory's,
 * names nothing (73N:16-24).
 */
static int check_handle_path(void)
{
    void *library;
    void *full;
    void *lower;
    void *relative;
    void *other;

    CALL(SetCurrentDirectoryA("C:\\PROG"));
    CALL(library = LoadLibraryA("DISKLIB.DLL"));
    CALL(full = GetModuleHandleA("C:\\PROG\\DISKLIB.DLL"));
    CALL(lower = GetModuleHandleA("c:\\prog\\disklib.dll"));
    CALL(relative = GetModuleHandleA("..\\PROG\\DISKLIB.DLL"));
    CALL(other = GetModuleHandleA("C:\\USE\\DISKLIB.DLL"));
    CALL(FreeLibrary(library));

    return library != 0 && full == library && lower == library && relative == 0 && other == 0;
}

/*
 * Q73LOAD ll and Q73NAME dllname, use: a DLL a drive holds is found by its
 * bare name from the current directory and is the same module by its path,
 * named by its full path in capitals, held while loaded and closed at its
 * last FreeLibrary; the load leaves the last error alone (73:29-40), and a
 * name found nowhere is 1157.
 */
static int check_load_library(void)
{
    void *library;
    void *again;
    void *missing;
    DiskValue value;
    char name[64];
    unsigned long length;
    unsigned long kept;
    int right;

    CALL(SetCurrentDirectoryA("C:\\PROG"));
    SetLastError(0x5EC);
    CALL(library = LoadLibraryA("DISKLIB.DLL"));
    kept = GetLastError();
    CALL(again = LoadLibraryA("C:\\PROG\\DISKLIB.DLL"));
    if (library == 0) {
        return 0;
    }
    CALL(value = (DiskValue) GetProcAddress(library, "DiskLibValue"));
    CALL(length = GetModuleFileNameA(library, name, sizeof(name)));
    right = kept == 0x5EC && again == library && value != 0 && value() == 0x62 && length == 19 &&
            app_text_equal(name, "C:\\PROG\\DISKLIB.DLL");
    SetLastError(0);
    CALL(right = right && !DeleteFileA("C:\\PROG\\DISKLIB.DLL") &&
                 GetLastError() == ERROR_ACCESS_DENIED);
    CALL(FreeLibrary(again));
    CALL(FreeLibrary(library));
    CALL(right = right && DeleteFileA("C:\\PROG\\DISKLIB.DLL"));
    SetLastError(0);
    CALL(missing = LoadLibraryA("NONE.DLL"));

    return right && missing == 0 && GetLastError() == ERROR_DLL_NOT_FOUND;
}

/*
 * Q70FIO busy: while a program runs its file is held open for reading,
 * shared for reading: deleted 5, opened to write 32, read by another; once
 * its wait returns, it can be deleted.
 */
static int check_busy(void)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    unsigned long i;
    void *go;
    void *other;
    int right;
    int ok;

    CALL(go = CreateEventA(0, 1, 0, "DISKGO"));
    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    for (i = 0; "C:\\PROG\\KID.EXE /wait"[i] != '\0'; i++) {
        line[i] = "C:\\PROG\\KID.EXE /wait"[i];
    }
    line[i] = '\0';
    CALL(ok = CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process));
    if (!ok || go == 0) {
        return 0;
    }

    SetLastError(0);
    CALL(right = !DeleteFileA("C:\\PROG\\KID.EXE") && GetLastError() == ERROR_ACCESS_DENIED);
    SetLastError(0);
    CALL(other = CreateFileA("C:\\PROG\\KID.EXE", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             0, OPEN_EXISTING, 0, 0));
    right = right && other == INVALID_HANDLE_VALUE && GetLastError() == ERROR_SHARING_VIOLATION;
    CALL(other = CreateFileA("C:\\PROG\\KID.EXE", GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                             0, 0));
    right = right && other != INVALID_HANDLE_VALUE;
    if (other != INVALID_HANDLE_VALUE) {
        CALL(CloseHandle(other));
    }

    CALL(SetEvent(go));
    CALL(WaitForSingleObject(process.hProcess, INFINITE));
    CALL(GetExitCodeProcess(process.hProcess, &code));
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));
    CALL(CloseHandle(go));

    return right && code == WAITED && DeleteFileA("C:\\PROG\\KID.EXE");
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (check_full()) {
        checks |= APP_DISKPROG_FULL;
    }
    if (check_relative()) {
        checks |= APP_DISKPROG_RELATIVE;
    }
    if (check_search()) {
        checks |= APP_DISKPROG_SEARCH;
    }
    if (check_application_name()) {
        checks |= APP_DISKPROG_APPNAME;
    }
    if (check_library()) {
        checks |= APP_DISKPROG_LIBRARY;
    }
    if (check_refused()) {
        checks |= APP_DISKPROG_REFUSED;
    }
    if (check_blanks()) {
        checks |= APP_DISKPROG_BLANKS;
    }
    if (check_windows()) {
        checks |= APP_DISKPROG_WINDOWS;
    }
    if (check_load_imports()) {
        checks |= APP_DISKPROG_LOAD_IMPORTS;
    }
    if (check_handle_path()) {
        checks |= APP_DISKPROG_HANDLE_PATH;
    }
    if (check_same_path()) {
        checks |= APP_DISKPROG_SAME_PATH;
    }
    if (check_load_library()) {
        checks |= APP_DISKPROG_LOAD_LIBRARY;
    }
    if (check_busy()) {
        checks |= APP_DISKPROG_BUSY;
    }
    if (stack_balanced) {
        checks |= APP_DISKPROG_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
