/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Runs console programs side by side, so that a test of several that mostly
 * wait takes the time of one. Each line of its standard input is a command
 * line; those up to an empty line run at once, and the next ones when they have
 * all ended. Each prints into a file of its own, as with "> FILE" at a prompt,
 * and this shows the files in the lines' order, each below its command line;
 * what goes to standard error is seen before that, as at a prompt.
 */

#include "app_support.h"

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

__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  SECURITY_ATTRIBUTES *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) unsigned long __stdcall SetFilePointer(void *hFile, long lDistanceToMove,
                                                             long *lpDistanceToMoveHigh,
                                                             unsigned long dwMoveMethod);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, SECURITY_ATTRIBUTES *lpProcessAttributes,
    SECURITY_ATTRIBUTES *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define STARTF_USESTDHANDLES 0x00000100UL
#define INFINITE 0xFFFFFFFFUL
#define INVALID_HANDLE_VALUE ((void *) -1)

#define TEXT_SIZE 2048UL
#define PROGRAMS 26UL

typedef struct
{
    char *line;
    void *shown;
    void *process;
} Program;

static char text[TEXT_SIZE];
static Program programs[PROGRAMS];
static void *out;
static unsigned int failures;

/* Starts @p program, its output in the file C:\A.TXT, C:\B.TXT and so on, by its place. */
static void start(Program *program)
{
    static char name[] = "C:\\A.TXT";
    SECURITY_ATTRIBUTES inherited = {sizeof(inherited), 0, 1};
    STARTUPINFOA startup;
    PROCESS_INFORMATION started;

    name[3] = (char) ('A' + (program - programs));
    program->process = 0;
    program->shown =
        CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, &inherited, CREATE_ALWAYS, 0, 0);

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = program->shown;
    startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    if (program->shown != INVALID_HANDLE_VALUE &&
        CreateProcessA(0, program->line, 0, 0, 1, 0, 0, 0, &startup, &started)) {
        CloseHandle(started.hThread);
        program->process = started.hProcess;
    }
}

static void show(const Program *program)
{
    char piece[256];
    unsigned long count = 0;

    app_report(out, "> ", program->line);
    if (program->process == 0) {
        app_write_text(out, "(did not start)\n");
        failures++;
        return;
    }
    SetFilePointer(program->shown, 0, 0, 0);
    while (ReadFile(program->shown, piece, sizeof(piece), &count, 0) && count != 0) {
        app_write(out, piece, count);
    }
}

/* Runs the @p count programs that are to run at once, and shows them. */
static void run(unsigned long count)
{
    for (unsigned long index = 0; index < count; index++) {
        start(&programs[index]);
    }
    for (unsigned long index = 0; index < count; index++) {
        if (programs[index].process != 0) {
            WaitForSingleObject(programs[index].process, INFINITE);
            CloseHandle(programs[index].process);
        }
    }
    for (unsigned long index = 0; index < count; index++) {
        show(&programs[index]);
        CloseHandle(programs[index].shown);
    }
}

void mainCRTStartup(void)
{
    unsigned long length = 0;
    unsigned long count = 0;
    unsigned long taken = 0;
    char *line = text;

    out = GetStdHandle(STD_OUTPUT_HANDLE);
    while (length < TEXT_SIZE - 1 && ReadFile(GetStdHandle(STD_INPUT_HANDLE), text + length,
                                              TEXT_SIZE - 1 - length, &taken, 0) &&
           taken != 0) {
        length += taken;
    }

    for (char *at = text; at < text + length; at++) {
        if (*at != '\n') {
            continue;
        }
        *at = '\0';
        if (at == line || count == PROGRAMS) {
            run(count);
            count = 0;
        }
        if (at != line) {
            programs[count].line = line;
            count++;
        }
        line = at + 1;
    }
    run(count);

    ExitProcess(failures);
}
