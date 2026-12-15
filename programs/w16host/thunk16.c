/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KERNEL's generic thunks (513-518, ADR-297): a 16-bit program loads a
 * 32-bit DLL into its host's process, finds its calls and calls them, its
 * 16:16 pointers made flat where it asks. The 32-bit code runs on the host's
 * own stack, and nothing it calls reaches 16-bit code.
 */

#include "w16_handlers.h"

#include <stdint.h>

#include "w16_win32.h"

#define CPEX_DEST_CDECL 0x80000000U
/* The most arguments a call carries, as Windows documents it. */
#define THUNK_ARGUMENTS 32U
#define GENERAL_PROTECTION 13U

/*
 * @p proc called with @p count arguments, the first lowest, stdcall or
 * cdecl alike: ESP is put back from ESI, which the callee keeps.
 */
static uint32_t call32(uint32_t proc, const uint32_t *arguments, uint32_t count)
{
    uint32_t result;

    __asm__ __volatile__("movl %%esp, %%esi\n\t"
                         "1:\n\t"
                         "testl %%ecx, %%ecx\n\t"
                         "jz 2f\n\t"
                         "decl %%ecx\n\t"
                         "pushl (%%edx,%%ecx,4)\n\t"
                         "jmp 1b\n\t"
                         "2:\n\t"
                         "call *%%eax\n\t"
                         "movl %%esi, %%esp\n\t"
                         : "=a"(result), "+c"(count), "+d"(arguments)
                         : "0"(proc)
                         : "esi", "memory", "cc");

    return result;
}

/* A 16:16 pointer made flat, as the thunks convert one: 0 for 0:0, or for one naming nothing. */
static uint32_t flat_of(W16Host *host, uint32_t far)
{
    return (uint32_t) (uintptr_t) cpu_host_at(host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, 1,
                                              false);
}

/* A call the program made that no thunk can carry ends it, as a fault in KERNEL32 would. */
static cpu_next_t refused(W16Host *host)
{
    host->dos.faulted = true;
    host->dos.fault_vector = GENERAL_PROTECTION;

    return CpuStop;
}

/* LoadLibraryEx32W(lpszLibFile, hFile, dwFlags): the 32-bit module, or 0. */
cpu_next_t k16_LoadLibraryEx32W(W16Host *host, GuestRegs *regs)
{
    uint32_t flags = w16_arg32(host, regs, 0);
    uint32_t file = w16_arg32(host, regs, 4);
    uint32_t name_far = w16_arg32(host, regs, 8);
    uint32_t length = 0;
    const char *name =
        cpu_string_at(host->vm, (uint16_t) (name_far >> 16), name_far & 0xFFFFU, &length);

    w16_set_dx_ax(regs, name != 0 ? (uint32_t) (uintptr_t) LoadLibraryExA(
                                        name, (HANDLE) (uintptr_t) file, flags)
                                  : 0);

    return CpuGoOn;
}

/* FreeLibrary32W(hLibModule): whether it was freed. */
cpu_next_t k16_FreeLibrary32W(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs,
               FreeLibrary((HINSTANCE) (uintptr_t) w16_arg32(host, regs, 0)) ? 1U : 0U);

    return CpuGoOn;
}

/* GetProcAddress32W(hModule, lpszProc): the call's flat address, by name or by ordinal, or 0. */
cpu_next_t k16_GetProcAddress32W(W16Host *host, GuestRegs *regs)
{
    uint32_t name_far = w16_arg32(host, regs, 0);
    uint32_t module = w16_arg32(host, regs, 4);
    uint32_t length = 0;
    const char *name =
        (name_far >> 16) == 0
            ? (const char *) (uintptr_t) (name_far & 0xFFFFU)
            : cpu_string_at(host->vm, (uint16_t) (name_far >> 16), name_far & 0xFFFFU, &length);

    w16_set_dx_ax(regs, name != 0 ? (uint32_t) (uintptr_t) GetProcAddress(
                                        (HINSTANCE) (uintptr_t) module, name)
                                  : 0);

    return CpuGoOn;
}

/*
 * GetVDMPointer32W(lpAddress, fMode): a protected-mode far pointer made
 * flat. A real-mode one answers 0: a task here has no first megabyte
 * (PROVISIONAL: B8).
 */
cpu_next_t k16_GetVDMPointer32W(W16Host *host, GuestRegs *regs)
{
    uint16_t mode = w16_arg16(host, regs, 0);

    w16_set_dx_ax(regs, mode != 0 ? flat_of(host, w16_arg32(host, regs, 2)) : 0);

    return CpuGoOn;
}

/*
 * CallProc32W(p1, ..., pn, lpProcAddress32, fAddressConvert, nParams): a
 * Pascal call that drops its 12 + 4n bytes. pn lies lowest past the three,
 * the mask's bit 0 converts it, and the 32-bit function is called stdcall,
 * p1 first.
 */
cpu_next_t k16_CallProc32W(W16Host *host, GuestRegs *regs)
{
    uint32_t count = w16_arg32(host, regs, 0);
    uint32_t convert = w16_arg32(host, regs, 4);
    uint32_t proc = w16_arg32(host, regs, 8);
    uint32_t arguments[THUNK_ARGUMENTS];

    if (count > THUNK_ARGUMENTS || proc == 0) {
        return refused(host);
    }
    for (uint32_t i = 0; i < count; i++) {
        uint32_t value = w16_arg32(host, regs, 12U + 4U * i);

        arguments[count - 1U - i] = (convert & (1U << i)) != 0 ? flat_of(host, value) : value;
    }
    w16_set_dx_ax(regs, call32(proc, arguments, count));

    return cpu_far_return(host->vm, regs, 12U + 4U * count) ? CpuGoOn : CpuStop;
}

/*
 * _CallProcEx32W(nParams, fAddressConvert, lpProcAddress32, p1, ...): cdecl,
 * so p1 lies lowest past the three and the mask's bit 0 converts it; the
 * 32-bit function is called cdecl or stdcall as nParams' high bit says.
 */
cpu_next_t k16__CallProcEx32W(W16Host *host, GuestRegs *regs)
{
    uint32_t count = w16_arg32(host, regs, 0) & ~CPEX_DEST_CDECL;
    uint32_t convert = w16_arg32(host, regs, 4);
    uint32_t proc = w16_arg32(host, regs, 8);
    uint32_t arguments[THUNK_ARGUMENTS];

    if (count > THUNK_ARGUMENTS || proc == 0) {
        return refused(host);
    }
    for (uint32_t i = 0; i < count; i++) {
        uint32_t value = w16_arg32(host, regs, 12U + 4U * i);

        arguments[i] = (convert & (1U << i)) != 0 ? flat_of(host, value) : value;
    }
    w16_set_dx_ax(regs, call32(proc, arguments, count));

    return CpuGoOn;
}
