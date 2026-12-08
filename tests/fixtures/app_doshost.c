/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A stand-in DOS host (ADR-269), started as DOSHOST.EXE for a DOS program. It
 * waits for its starter's FOREIGN_GO, since its starter opens the program's
 * file alone first; then it asks the kernel for its program, reads the file
 * itself and compares, and checks what its process shows of it. It ends with
 * the program's kind in its exit code's second byte and a bit for each check
 * in the first, which its starter reads (ADR-029).
 */

#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void *hModule, char *lpFilename,
                                                                 unsigned long nSize);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall VirtualQuery(const void *lpAddress, void *lpBuffer,
                                                           unsigned long dwLength);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetConsoleTitleA(char *lpConsoleTitle,
                                                               unsigned long nSize);
__declspec(dllimport) void *__stdcall OpenEventA(unsigned long dwDesiredAccess,
                                                 int bInheritHandle, const char *lpName);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

typedef struct
{
    void *BaseAddress;
    void *AllocationBase;
    unsigned long AllocationProtect;
    unsigned long RegionSize;
    unsigned long State;
    unsigned long Protect;
    unsigned long Type;
} MEMORY_BASIC_INFORMATION;

#define SYSCALL_FOREIGN_PROGRAM 0xF029UL
#define GENERIC_READ 0x80000000UL
#define FILE_SHARE_READ 0x1UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define PAGE_READONLY 0x02UL
#define SYNCHRONIZE 0x00100000UL
#define INFINITE 0xFFFFFFFFUL
#define LONG_LINE 600UL

#define HOST_GIVEN 0x01UL
#define HOST_BYTES 0x02UL
#define HOST_READ_ONLY 0x04UL
#define HOST_PATH 0x08UL
#define HOST_COMMAND_LINE 0x10UL
#define HOST_TITLE 0x20UL

typedef struct
{
    unsigned long kind;
    unsigned long address;
    unsigned long size;
} Program;

static unsigned char file_bytes[4096];

static unsigned long foreign_program(Program *program)
{
    unsigned long answer = SYSCALL_FOREIGN_PROGRAM;
    Program *block = program;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(block) : : "edx", "memory", "cc");

    return answer;
}

/* The bytes the kernel gave are the file's, and cannot be written. */
static unsigned long program_bits(const Program *program, const char *path)
{
    MEMORY_BASIC_INFORMATION info;
    unsigned long bits = HOST_GIVEN;
    unsigned long got = 0;
    void *file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);

    if (file != INVALID_HANDLE_VALUE) {
        if (ReadFile(file, file_bytes, sizeof(file_bytes), &got, 0) && got == program->size &&
            app_bytes_equal(file_bytes, (const void *) program->address, got)) {
            bits |= HOST_BYTES;
        }
        CloseHandle(file);
    }
    if (VirtualQuery((const void *) program->address, &info, sizeof(info)) == sizeof(info) &&
        info.Protect == PAGE_READONLY) {
        bits |= HOST_READ_ONLY;
    }

    return bits;
}

/* Just the program, or the long line its starter gives the .COM: 'a's up to "END". */
static int line_right(const char *line, unsigned long path_length)
{
    unsigned long length = app_strlen(line);

    if (length == path_length) {
        return 1;
    }
    if (length != LONG_LINE || line[path_length] != ' ' ||
        !app_text_equal(line + LONG_LINE - 3UL, "END")) {
        return 0;
    }
    for (unsigned long at = path_length + 1UL; at < LONG_LINE - 3UL; at++) {
        if (line[at] != 'a') {
            return 0;
        }
    }

    return 1;
}

/* A console of its own is titled with the program's name, without its extension. */
static int title_right(const char *path)
{
    char title[64];
    char expected[64];
    const char *name = path;
    unsigned long length = 0;

    for (const char *at = path; *at != '\0'; at++) {
        if (*at == '\\') {
            name = at + 1;
        }
    }
    while (name[length] != '\0' && name[length] != '.' && length + 1UL < sizeof(expected)) {
        expected[length] = name[length];
        length++;
    }
    expected[length] = '\0';

    return GetConsoleTitleA(title, sizeof(title)) != 0 && app_text_equal(title, expected);
}

void mainCRTStartup(void)
{
    Program program;
    char path[260];
    unsigned long bits = 0;
    unsigned long kind = 0;
    unsigned long length = GetModuleFileNameA(0, path, sizeof(path));
    const char *line = GetCommandLineA();
    void *go = OpenEventA(SYNCHRONIZE, 0, "FOREIGN_GO");

    if (go != 0) {
        WaitForSingleObject(go, INFINITE);
        CloseHandle(go);
    }
    if (foreign_program(&program) == 1 && program.address >= 0x400000UL && program.size != 0 &&
        program.size <= sizeof(file_bytes) && length != 0) {
        kind = program.kind;
        bits |= program_bits(&program, path);
    }
    if (length != 0 && app_bytes_equal(line, path, length) &&
        (line[length] == ' ' || line[length] == '\0')) {
        bits |= HOST_PATH;
    }
    if (line_right(line, length)) {
        bits |= HOST_COMMAND_LINE;
    }
    if (title_right(path)) {
        bits |= HOST_TITLE;
    }

    ExitProcess((kind << 8) | bits);
}
