/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG13 program. It calls KERNEL32 without its import table: it reads the
 * DLL at 0xBFF70000 the way a program that looks up its own entry points
 * would, finds four exports by name in its export table, and calls them. What
 * it reaches is the thunk each export names, so every call goes through the
 * syscall gate, and the program checks what a __stdcall caller is owed on
 * the way back: the result in EAX, EBX, ESI, EDI and EBP as they were, and
 * exactly the arguments gone from its stack (ADR-029, ADR-057).
 *
 * GetStdHandle is imported as well, so the handle the thunk returns can be
 * compared with the one the import table's own call returns. SetLastError
 * and GetLastError are imported too, and called the ordinary way: the value
 * set has to be the one GetLastError returns and the one the thread block
 * holds at FS:[0x0C], which the kernel writes on the program's behalf.
 */

#include "app_checks.h"

__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define STD_OUTPUT_HANDLE ((unsigned long) -11)
#define ERROR_INVALID_HANDLE 6

/* A code no entry point sets, so reading it back can only mean it was stored. */
#define PROGRAM_ERROR 0x20001234UL
#define TEB_LAST_ERROR 0x0C

#define KERNEL32_BASE ((const unsigned char *) 0xBFF70000)

typedef unsigned long(__stdcall *GetLastErrorThunk)(void);
typedef int(__stdcall *WriteFileThunk)(void *hFile, const void *lpBuffer,
                                        unsigned long nNumberOfBytesToWrite,
                                        unsigned long *lpNumberOfBytesWritten, void *lpOverlapped);
typedef void(__stdcall *ExitProcessThunk)(unsigned int uExitCode);

static unsigned long checks;

static unsigned long read_u32(const unsigned char *at)
{
    return (unsigned long) at[0] | ((unsigned long) at[1] << 8) | ((unsigned long) at[2] << 16) |
           ((unsigned long) at[3] << 24);
}

static unsigned read_u16(const unsigned char *at)
{
    return (unsigned) at[0] | ((unsigned) at[1] << 8);
}

static int names_equal(const unsigned char *actual, const char *expected)
{
    unsigned long index = 0;

    while (expected[index] != '\0') {
        if (actual[index] != (unsigned char) expected[index]) {
            return 0;
        }
        index++;
    }

    return actual[index] == '\0';
}

/* The export table, located once: its name, ordinal and address arrays. */
static const unsigned char *export_names;
static const unsigned char *export_ordinals;
static const unsigned char *export_functions;
static unsigned long export_count;

static int find_export_table(void)
{
    const unsigned char *image = KERNEL32_BASE;

    if (image[0] != 'M' || image[1] != 'Z') {
        return 0;
    }

    const unsigned char *pe = image + read_u32(image + 0x3C);
    if (pe[0] != 'P' || pe[1] != 'E' || pe[2] != 0 || pe[3] != 0) {
        return 0;
    }

    /* The export directory is the optional header's first data directory. */
    const unsigned char *directory = image + read_u32(pe + 24 + 96);

    export_count = read_u32(directory + 24);
    export_functions = image + read_u32(directory + 28);
    export_names = image + read_u32(directory + 32);
    export_ordinals = image + read_u32(directory + 36);

    return export_count != 0;
}

static void *find_export(const char *name)
{
    for (unsigned long index = 0; index < export_count; index++) {
        if (names_equal(KERNEL32_BASE + read_u32(export_names + 4 * index), name)) {
            unsigned ordinal = read_u16(export_ordinals + 2 * index);

            return (void *) (KERNEL32_BASE + read_u32(export_functions + 4 * ordinal));
        }
    }

    return 0;
}

/*
 * Calls a one-argument __stdcall function with EBX, ESI, EDI and EBP set to
 * known values, and reports which of them survived and whether ESP came back
 * to where it was: bits 0 to 3 for the four registers, bit 4 for the stack.
 * Only assembly can say this; compiled code would save the registers itself.
 */
unsigned long probe_saved_esp;
unsigned long probe_result;

unsigned long call_preserving(void *function, unsigned long argument);

__asm__(".text\n"
        ".globl _call_preserving\n"
        "_call_preserving:\n"
        "    pushl %ebp\n"
        "    pushl %ebx\n"
        "    pushl %esi\n"
        "    pushl %edi\n"
        "    movl 20(%esp), %eax\n"
        "    movl 24(%esp), %ecx\n"
        "    movl %esp, _probe_saved_esp\n"
        "    movl $0x11111111, %ebx\n"
        "    movl $0x22222222, %esi\n"
        "    movl $0x33333333, %edi\n"
        "    movl $0x44444444, %ebp\n"
        "    pushl %ecx\n"
        "    call *%eax\n"
        "    movl %eax, _probe_result\n"
        "    xorl %eax, %eax\n"
        "    cmpl $0x11111111, %ebx\n"
        "    jne 1f\n"
        "    orl $1, %eax\n"
        "1:  cmpl $0x22222222, %esi\n"
        "    jne 2f\n"
        "    orl $2, %eax\n"
        "2:  cmpl $0x33333333, %edi\n"
        "    jne 3f\n"
        "    orl $4, %eax\n"
        "3:  cmpl $0x44444444, %ebp\n"
        "    jne 4f\n"
        "    orl $8, %eax\n"
        "4:  cmpl _probe_saved_esp, %esp\n"
        "    jne 5f\n"
        "    orl $16, %eax\n"
        "5:  movl _probe_saved_esp, %esp\n"
        "    popl %edi\n"
        "    popl %esi\n"
        "    popl %ebx\n"
        "    popl %ebp\n"
        "    ret\n");

#define PRESERVED_ALL 0x0F
#define STACK_RESTORED 0x10

static unsigned long app_stack_pointer(void)
{
    unsigned long esp;

    __asm__ __volatile__("movl %%esp, %0" : "=r"(esp));

    return esp;
}

static unsigned long last_error_slot(void)
{
    unsigned long value;

    __asm__ __volatile__("movl %%fs:%c1, %0" : "=r"(value) : "i"(TEB_LAST_ERROR));

    return value;
}

static int set_last_error_is_stored(void)
{
    unsigned long before = app_stack_pointer();

    SetLastError(PROGRAM_ERROR);

    unsigned long after = app_stack_pointer();

    return before == after && GetLastError() == PROGRAM_ERROR &&
           last_error_slot() == PROGRAM_ERROR;
}

/*
 * The one thread there is yields: nothing else is waiting, so the call comes
 * straight back, with every register but EAX as it was (ADR-060).
 */
static int yield_alone_returns(void)
{
    unsigned long id = 0xF005UL;
    unsigned long ebx = 0x0B0B0B0BUL;
    unsigned long ecx = 0x0C0C0C0CUL;
    unsigned long edx = 0x0D0D0D0DUL;
    unsigned long esi = 0x51515151UL;
    unsigned long edi = 0xD1D1D1D1UL;
    unsigned long before = app_stack_pointer();

    __asm__ __volatile__("int $0x30"
                         : "+a"(id), "+b"(ebx), "+c"(ecx), "+d"(edx), "+S"(esi), "+D"(edi)
                         :
                         : "memory", "cc");

    return app_stack_pointer() == before && ebx == 0x0B0B0B0BUL && ecx == 0x0C0C0C0CUL &&
           edx == 0x0D0D0D0DUL && esi == 0x51515151UL && edi == 0xD1D1D1D1UL;
}

static const char message[] = "SYSCALL-THUNKS\r\n";

void mainCRTStartup(void)
{
    void *get_std_handle = 0;
    WriteFileThunk write_file = 0;
    GetLastErrorThunk get_last_error = 0;
    ExitProcessThunk exit_process = 0;

    if (find_export_table()) {
        get_std_handle = find_export("GetStdHandle");
        write_file = (WriteFileThunk) find_export("WriteFile");
        get_last_error = (GetLastErrorThunk) find_export("GetLastError");
        exit_process = (ExitProcessThunk) find_export("ExitProcess");
    }

    if (get_std_handle == 0 || write_file == 0 || get_last_error == 0 || exit_process == 0) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }

    checks |= APP_SYSCALL_IMAGE;

    unsigned long probe = call_preserving(get_std_handle, STD_OUTPUT_HANDLE);
    void *output = (void *) probe_result;

    if (output == GetStdHandle(STD_OUTPUT_HANDLE) && output != 0) {
        checks |= APP_SYSCALL_RESULT;
    }
    if ((probe & PRESERVED_ALL) == PRESERVED_ALL) {
        checks |= APP_SYSCALL_PRESERVED;
    }

    unsigned long written = 0;
    unsigned long before = app_stack_pointer();
    int wrote = write_file(output, message, sizeof(message) - 1, &written, 0);
    unsigned long after = app_stack_pointer();

    if (wrote && written == sizeof(message) - 1) {
        checks |= APP_SYSCALL_WRITE;
    }

    /* A refused call sets the error the next thunk reads back, both through the gate. */
    int refused = write_file((void *) 2, message, sizeof(message) - 1, &written, 0);

    if (!refused && get_last_error() == ERROR_INVALID_HANDLE) {
        checks |= APP_SYSCALL_LAST_ERROR;
    }

    if (set_last_error_is_stored()) {
        checks |= APP_SYSCALL_SET_LAST_ERROR;
    }

    if (yield_alone_returns()) {
        checks |= APP_SYSCALL_YIELD_ALONE;
    }

    if ((probe & STACK_RESTORED) != 0 && before == after) {
        checks |= APP_SYSCALL_STACK_BALANCE;
    }

    exit_process(APP_CHECKS_STATUS(checks));
}
