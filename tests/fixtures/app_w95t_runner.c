/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * APP.EXE of a W95T test on a disk: it starts the probe from its file in
 * C:\W95T as TSTRUN starts every probe on the guest (GUEST/TOOLS/TSTRUN.C),
 * with the same command line, directory and handles, and ends with the
 * probe's exit code. Its standard input holds the probe's AUTO.LST fields
 * from INPUT on, "INPUT COMMAND [ARGUMENTS]": GRUB would not carry a module
 * line's backslashes through as they are.
 */

typedef struct
{
    unsigned long nLength;
    void *lpSecurityDescriptor;
    int bInheritHandle;
} SECURITY_ATTRIBUTES;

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

__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead, void *lpOverlapped);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  SECURITY_ATTRIBUTES *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, SECURITY_ATTRIBUTES *lpProcessAttributes,
    SECURITY_ATTRIBUTES *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define STD_INPUT_HANDLE ((unsigned long) -10)
#define STD_OUTPUT_HANDLE ((unsigned long) -11)
#define GENERIC_READ 0x80000000UL
#define FILE_SHARE_READ 0x00000001UL
#define OPEN_EXISTING 3UL
#define FILE_ATTRIBUTE_NORMAL 0x00000080UL
#define STARTF_USESTDHANDLES 0x00000100UL
#define SW_SHOWNORMAL 1
#define INFINITE 0xFFFFFFFFUL
#define INVALID_HANDLE_VALUE ((void *) -1)

/* What the runner ends with when it cannot start the probe: the error, marked. */
#define RUNNER_NO_START 0xF9500000UL

static const char root[] = "C:\\W95T";

/* root, a backslash and @p tail, cut at @p size - 1 bytes. */
static void rooted(char *out, unsigned long size, const char *tail)
{
    unsigned long length = 0;
    const char *c;

    for (c = root; *c != '\0' && length + 1 < size; c++) {
        out[length++] = *c;
    }
    if (length + 1 < size) {
        out[length++] = '\\';
    }
    for (c = tail; *c != '\0' && length + 1 < size; c++) {
        out[length++] = *c;
    }
    out[length] = '\0';
}

static void *open_input(const char *path)
{
    SECURITY_ATTRIBUTES security = {sizeof(SECURITY_ATTRIBUTES), 0, 1};

    return CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, &security, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, 0);
}

void mainCRTStartup(void)
{
    char line[512];
    char input[260];
    char full[1024];
    char module[260];
    unsigned long got = 0;
    unsigned long i = 0;
    unsigned long code = 0;
    unsigned long split;
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    void *in_handle;
    void *out_handle = GetStdHandle(STD_OUTPUT_HANDLE);
    char *c;

    if (!ReadFile(GetStdHandle(STD_INPUT_HANDLE), line, sizeof(line) - 1, &got, 0)) {
        got = 0;
    }
    line[got] = '\0';
    for (c = line; *c != '\0'; c++) {
        if (*c == '\r' || *c == '\n') {
            *c = '\0';
            break;
        }
    }

    /* INPUT: "-" is NUL, as TSTRUN opens it; any other is a file in the root. */
    for (c = line; *c != '\0' && *c != ' ' && i + 1 < sizeof(input); c++) {
        input[i++] = *c;
    }
    input[i] = '\0';
    while (*c == ' ') {
        c++;
    }
    if (input[0] == '-' && input[1] == '\0') {
        in_handle = open_input("NUL");
    } else {
        rooted(full, sizeof(full), input);
        in_handle = open_input(full);
    }

    rooted(full, sizeof(full), c);
    for (split = 0; full[split] != '\0' && full[split] != ' ' && split + 1 < sizeof(module);
         split++) {
        module[split] = full[split];
    }
    module[split] = '\0';

    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.wShowWindow = SW_SHOWNORMAL;
    startup.hStdInput = in_handle;
    startup.hStdOutput = out_handle;
    startup.hStdError = out_handle;

    if (!CreateProcessA(module, full, 0, 0, 1, 0, 0, root, &startup, &process)) {
        ExitProcess(RUNNER_NO_START | GetLastError());
    }
    WaitForSingleObject(process.hProcess, INFINITE);
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    if (in_handle != INVALID_HANDLE_VALUE) {
        CloseHandle(in_handle);
    }
    ExitProcess(code);
}
