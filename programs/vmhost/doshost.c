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
 * Some of DOS's calls are DOSHOST's alone, answered before the DOS layer it
 * shares with the Win16 host: memory's arena chain (dos_memory.c).
 *
 * Its console is any console program's (ADR-272), and it keeps Windows 95's
 * rules for a DOS program's window (W1 §8, PROVISIONAL until run 13): in its
 * starter's console it leaves the title alone and ends; in a window of its
 * own, titled with the program's name as the command spells it, it stays
 * "Finished - NAME" once the program has ended, until the window is closed.
 * With no console at all it makes one, as Windows 95 gave DETACHED_PROCESS a
 * window all the same. Given standard handles that are not a console, an MZ
 * program writes into them, its window titled with its path, and ends at
 * once; a .COM writes to its console regardless (W2 §5, Q102RED).
 */

#include "win32.h"

#include "command.h"
#include "cpu.h"
#include "dos.h"
#include "dos_memory.h"
#include "dos_os.h"
#include "v86.h"

#define SYSCALL_FOREIGN_PROGRAM 0xF029UL
#define SYSCALL_CONSOLE_ORIGIN 0xF02CUL
#define ORIGIN_KIND 0xFFUL
#define ORIGIN_NONE 0UL
#define ORIGIN_OWN 2UL
#define ORIGIN_WINDOW 0x100UL
#define PROGRAM_MZ 1UL
#define PROGRAM_COM 2UL

/* Its own ends, past every code a DOS program can end with (PROVISIONAL). */
#define EXIT_NO_PROGRAM 0x100U
#define EXIT_NO_MEGABYTE 0x101U
#define EXIT_NOT_LOADED 0x102U
#define EXIT_NOT_RUN 0x103U

#define PATH_SIZE 260
#define NAME_SIZE 64
#define FINISHED "Finished - "

/* What 0xF029 answers: the program's kind, its file's address and its size. */
typedef struct
{
    DWORD kind;
    DWORD address;
    DWORD size;
} ForeignProgram;

/*
 * What DOSHOST's own calls keep. dos_os's entries take their context as a
 * DosHandles, so the handles come first.
 */
typedef struct
{
    DosHandles handles;
    DosMemory memory;
} DosHost;

/* Statics, so they start zeroed with no C runtime to zero them, and stay off the stack. */
static Vm vm;
static Dos dos;
static DosHost host;
/* dos_os's table, with DOSHOST's own calls answered before DOS's. */
static DosOs host_os;
static char tail[COMMAND_TAIL_MAX + 1];
static char path[PATH_SIZE];
static char short_path[PATH_SIZE];
static char name[NAME_SIZE];
static char title[sizeof(FINISHED) + NAME_SIZE];
static uint8_t finished_code;

void mainCRTStartup(void);

/* The INT 21h calls only DOSHOST answers: memory, which the Win16 host keeps its own way. */
static bool on_dos_interrupt(void *context, Vm *machine, uint8_t vector, GuestRegs *regs,
                             cpu_next_t *next_out)
{
    DosHost *own = context;

    if (vector != 0x21 || !dos_memory_call(machine, &own->memory, dos.psp, regs)) {
        return false;
    }
    *next_out = CpuGoOn;

    return true;
}

static BOOL foreign_program(ForeignProgram *program)
{
    DWORD answer = SYSCALL_FOREIGN_PROGRAM;
    ForeignProgram *block = program;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(block) : : "edx", "memory", "cc");

    return answer == 1 && (program->kind == PROGRAM_MZ || program->kind == PROGRAM_COM);
}

static DWORD console_origin(void)
{
    DWORD answer = SYSCALL_CONSOLE_ORIGIN;

    __asm__ __volatile__("int $0x30" : "+a"(answer) : : "ecx", "edx", "memory", "cc");

    return answer;
}

/* A finished program's window goes at its user's word, and Ctrl+C does nothing to it. */
static BOOL WINAPI on_finished(DWORD event)
{
    if (event == CTRL_CLOSE_EVENT) {
        ExitProcess(finished_code);
    }

    return TRUE;
}

/* The window stays, "Finished - NAME", until it is closed (Q101DCON, Q102RED after_close). */
static void linger(uint8_t code)
{
    finished_code = code;
    lstrcpyA(title, FINISHED);
    lstrcatA(title, name);
    SetConsoleTitleA(title);
    SetConsoleCtrlHandler(on_finished, TRUE);
    for (;;) {
        Sleep(INFINITE);
    }
}

/* Whether its starter gave it standard handles, and the output is not a console's. */
static BOOL redirected(void)
{
    STARTUPINFOA startup;

    GetStartupInfoA(&startup);

    return (startup.dwFlags & STARTF_USESTDHANDLES) != 0 &&
           GetFileType(GetStdHandle(STD_OUTPUT_HANDLE)) != FILE_TYPE_CHAR;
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
        command_name(&split, name, sizeof(name));
    }
    program_path();

    DWORD origin = console_origin();

    if ((origin & ORIGIN_KIND) == ORIGIN_NONE && AllocConsole()) {
        origin = console_origin();
    }

    BOOL own = (origin & ORIGIN_KIND) == ORIGIN_OWN;
    BOOL mz = program.kind == PROGRAM_MZ;
    BOOL given_handles = redirected();

    if (own) {
        SetConsoleTitleA(mz && given_handles ? path : name);
    }
    given.image = (const uint8_t *) program.address;
    given.image_size = program.size;
    given.mz = mz;
    given.tail = tail;
    given.environment = GetEnvironmentStrings();
    given.path = short_path;
    if (!v86_start(&vm)) {
        ExitProcess(EXIT_NO_MEGABYTE);
    }
    if (dos_load(&vm, &given, &loaded) != DosLoadOk) {
        ExitProcess(EXIT_NOT_LOADED);
    }
    if (given_handles && !mz) {
        host.handles.output = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE,
                                          FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0,
                                          0);
        host.handles.error = host.handles.output;
    } else {
        host.handles.output = GetStdHandle(STD_OUTPUT_HANDLE);
        host.handles.error = GetStdHandle(STD_ERROR_HANDLE);
    }
    host_os = dos_os;
    host_os.interrupt = on_dos_interrupt;
    /* The environment's header, which dos_load lays first, starts the chain. */
    if (!dos_memory_start(&vm, &host.memory, (uint16_t) (DOS_ENVIRONMENT_SEGMENT - 1U))) {
        ExitProcess(EXIT_NO_MEGABYTE);
    }
    dos_start(&vm, &dos, &host_os, &host, loaded.psp);
    if (!cpu_run(&vm, &loaded.regs)) {
        ExitProcess(EXIT_NOT_RUN);
    }
    if (dos.faulted) {
        RaiseException(exception_of(dos.fault_vector), EXCEPTION_NONCONTINUABLE, 0, 0);
    }
    if (own && (origin & ORIGIN_WINDOW) != 0 && !(mz && given_handles)) {
        linger(dos.exit_code);
    }
    ExitProcess(dos.exit_code);
}
