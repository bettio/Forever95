/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The M17 program. It is linked to load where the kernel already is, so it can
 * only run if the loader moved it, and it checks from the inside that every
 * kind of absolute address it holds moved with it. The verdict is its exit
 * status (ADR-029).
 *
 * Every call it makes goes through an IAT slot named by an absolute address in
 * the code, so a program that was not relocated does not get as far as a
 * wrong verdict: its first call jumps through the kernel's own memory.
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void *hModule, char *lpFilename,
                                                                 unsigned long nSize);

/* The base the image is linked for. The build pins it, and verify checks it. */
#define PREFERRED_BASE 0x00100000UL

#define ALLOCATION_GRANULARITY 0x10000UL

/* Where ImageBase sits: e_lfanew, then the signature, file header and field. */
#define LFANEW_OFFSET 0x3C
#define OPTIONAL_IMAGE_BASE_OFFSET (4 + 20 + 28)

/* The linker's name for the first byte of the image, which is its load base. */
extern const unsigned char __ImageBase[];

static const char relocated_text[] = "RELOCATED";

/*
 * A pointer the linker writes into .data, which only a relocation corrects.
 * volatile, so the compiler reads it from the image rather than folding it
 * into the code, where it would be a different relocation.
 */
static const char *volatile text_table[] = {relocated_text};

static unsigned long checks;

static int stack_balanced = 1;

static unsigned long before_call;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/*
 * The one comparison that trusts no other relocation. The call pushes where the
 * code is actually running, and the immediate is where the linker put the same
 * instruction, corrected only if its relocation was applied.
 */
static int code_relocated(void)
{
    unsigned long running;
    unsigned long linked;

    __asm__ __volatile__("call 1f\n"
                         "1: popl %0\n"
                         "movl $1b, %1"
                         : "=&r"(running), "=r"(linked));

    return running == linked;
}

static unsigned long read_u32(const unsigned char *at)
{
    return (unsigned long) at[0] | ((unsigned long) at[1] << 8) | ((unsigned long) at[2] << 16) |
           ((unsigned long) at[3] << 24);
}

void mainCRTStartup(void)
{
    /* First, while nothing has been called that could have gone wrong instead. */
    if (code_relocated()) {
        checks |= APP_RELOC_CODE;
    }

    const unsigned char *base = __ImageBase;
    unsigned long load_base = (unsigned long) base;

    if (text_table[0] == relocated_text) {
        checks |= APP_RELOC_DATA;
    }

    if (load_base != PREFERRED_BASE && (load_base % ALLOCATION_GRANULARITY) == 0) {
        checks |= APP_RELOC_IMAGE_BASE;
    }

    unsigned long header_base = read_u32(base + read_u32(base + LFANEW_OFFSET) +
                                         OPTIONAL_IMAGE_BASE_OFFSET);

    if (header_base == PREFERRED_BASE) {
        checks |= APP_RELOC_HEADER;
    }

    char module[64];
    unsigned long length = CALL(GetModuleFileNameA((void *) base, module, sizeof(module)));

    if (length != 0 && app_text_equal(module, "C:\\APP.EXE")) {
        checks |= APP_RELOC_MODULE_HANDLE;
    }

    void *out = CALL(GetStdHandle(STD_OUTPUT_HANDLE));
    int written = CALL(app_write_text(out, text_table[0]));
    int ended = CALL(app_write(out, "\r\n", 2));

    if (stack_balanced && written && ended) {
        checks |= APP_RELOC_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
