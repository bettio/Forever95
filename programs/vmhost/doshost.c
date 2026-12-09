/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * DOSHOST.EXE, the DOS host (ADR-269, ADR-273). The kernel starts it for a
 * DOS program, whose whole file it finds read-only in its own arena (0xF029).
 * It lays out the program's low megabyte as Windows 95's DOS box laid it out,
 * runs the program in virtual-8086 mode, and serves DOS's calls through the
 * Win32 calls any console program makes. It ends with the program's code.
 */

#include "win32.h"

#include "command.h"
#include "cpu.h"
#include "dos.h"
#include "dos_os.h"
#include "v86.h"

#define SYSCALL_FOREIGN_PROGRAM 0xF029UL
#define PROGRAM_MZ 1UL
#define PROGRAM_COM 2UL

/* Its own ends, past every code a DOS program can end with (PROVISIONAL). */
#define EXIT_NO_PROGRAM 0x100U
#define EXIT_NO_MEGABYTE 0x101U
#define EXIT_NOT_LOADED 0x102U
#define EXIT_NOT_RUN 0x103U

#define PATH_SIZE 260

/* What 0xF029 answers: the program's kind, its file's address and its size. */
typedef struct
{
    DWORD kind;
    DWORD address;
    DWORD size;
} ForeignProgram;

/* Statics, so they start zeroed with no C runtime to zero them, and stay off the stack. */
static Vm vm;
static Dos dos;
static DosHandles handles;
static char tail[COMMAND_TAIL_MAX + 1];
static char path[PATH_SIZE];
static char short_path[PATH_SIZE];

void mainCRTStartup(void);

static BOOL foreign_program(ForeignProgram *program)
{
    DWORD answer = SYSCALL_FOREIGN_PROGRAM;
    ForeignProgram *block = program;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(block) : : "edx", "memory", "cc");

    return answer == 1 && (program->kind == PROGRAM_MZ || program->kind == PROGRAM_COM);
}

/* The program's path as its environment ends with it: DOS's own, its short form. */
static void program_path(void)
{
    if (GetModuleFileNameA(0, path, sizeof(path)) == 0 ||
        GetShortPathNameA(path, short_path, sizeof(short_path)) == 0) {
        lstrcpynA(short_path, path, sizeof(short_path));
    }
}

/* What ends a program a fault ended, with no handler of its own (PROVISIONAL: B8). */
static DWORD exception_of(uint32_t vector)
{
    switch (vector) {
    case 0:
        return EXCEPTION_INT_DIVIDE_BY_ZERO;
    case 6:
        return EXCEPTION_ILLEGAL_INSTRUCTION;
    default:
        return EXCEPTION_ACCESS_VIOLATION;
    }
}

void mainCRTStartup(void)
{
    ForeignProgram program;
    CommandSplit split;
    DosProgram given;
    DosLoaded loaded;

    if (!foreign_program(&program)) {
        ExitProcess(EXIT_NO_PROGRAM);
    }
    if (command_split(GetCommandLineA(), &split)) {
        command_tail(&split, tail);
    }
    program_path();
    given.image = (const uint8_t *) program.address;
    given.image_size = program.size;
    given.mz = program.kind == PROGRAM_MZ;
    given.tail = tail;
    given.environment = GetEnvironmentStrings();
    given.path = short_path;
    if (!v86_start(&vm)) {
        ExitProcess(EXIT_NO_MEGABYTE);
    }
    if (dos_load(&vm, &given, &loaded) != DosLoadOk) {
        ExitProcess(EXIT_NOT_LOADED);
    }
    handles.output = GetStdHandle(STD_OUTPUT_HANDLE);
    handles.error = GetStdHandle(STD_ERROR_HANDLE);
    dos_start(&vm, &dos, &dos_os, &handles, loaded.psp);
    if (!cpu_run(&vm, &loaded.regs)) {
        ExitProcess(EXIT_NOT_RUN);
    }
    if (dos.faulted) {
        RaiseException(exception_of(dos.fault_vector), EXCEPTION_NONCONTINUABLE, 0, 0);
    }
    ExitProcess(dos.exit_code);
}
