/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* KERNEL's strings and copies, its error mode, debug strings and Yield. */

#include "w16_handlers.h"

#include <stddef.h>

#include "dos_calls.h"

#define PIECE 256U
#define TILE_STEP (8UL << 16)

/* A far pointer @p count bytes on, a huge one: past 64 KiB into the next tile, 8 selectors on. */
static uint32_t huge_add(uint32_t far, uint32_t count)
{
    uint32_t offset = (far & DOS_OFFSET_MASK) + count;

    return (far & 0xFFFF0000UL) + (offset >> 16) * TILE_STEP + (offset & DOS_OFFSET_MASK);
}

/* @p count bytes from @p from to @p to, both huge, through the program's memory in pieces. */
static bool copy_huge(W16Host *host, uint32_t to, uint32_t from, uint32_t count)
{
    uint8_t piece[PIECE];

    while (count != 0) {
        uint32_t room_from = 0x10000U - (from & DOS_OFFSET_MASK);
        uint32_t room_to = 0x10000U - (to & DOS_OFFSET_MASK);
        uint32_t size = count < PIECE ? count : PIECE;

        size = size < room_from ? size : room_from;
        size = size < room_to ? size : room_to;
        if (!cpu_read(host->vm, (uint16_t) (from >> 16), from & DOS_OFFSET_MASK, piece, size) ||
            !cpu_write(host->vm, (uint16_t) (to >> 16), to & DOS_OFFSET_MASK, piece, size)) {
            return false;
        }
        from = huge_add(from, size);
        to = huge_add(to, size);
        count -= size;
    }

    return true;
}

/* A string's bytes before its NUL, or 0 for one that cannot be read. */
static uint32_t length_at(W16Host *host, uint32_t far)
{
    uint32_t length = 0;

    if (cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length) == NULL) {
        return 0;
    }

    return length;
}

/* lstrcpy(lpString1, lpString2): the copy, its NUL too; lpString1 back. */
cpu_next_t k16_lstrcpy(W16Host *host, GuestRegs *regs)
{
    uint32_t to = w16_arg32(host, regs, 4);
    uint32_t from = w16_arg32(host, regs, 0);

    (void) copy_huge(host, to, from, length_at(host, from) + 1U);
    w16_set_dx_ax(regs, to);

    return CpuGoOn;
}

/* lstrcat(lpString1, lpString2): lpString2 after lpString1's text; lpString1 back. */
cpu_next_t k16_lstrcat(W16Host *host, GuestRegs *regs)
{
    uint32_t to = w16_arg32(host, regs, 4);
    uint32_t from = w16_arg32(host, regs, 0);

    (void) copy_huge(host, huge_add(to, length_at(host, to)), from, length_at(host, from) + 1U);
    w16_set_dx_ax(regs, to);

    return CpuGoOn;
}

/* lstrcpyn(lpString1, lpString2, iMaxLength): at most iMaxLength - 1 bytes and a NUL. */
cpu_next_t k16_lstrcpyn(W16Host *host, GuestRegs *regs)
{
    uint32_t to = w16_arg32(host, regs, 6);
    uint32_t from = w16_arg32(host, regs, 2);
    int16_t most = (int16_t) w16_arg16(host, regs, 0);

    if (most > 0) {
        uint32_t length = length_at(host, from);
        uint32_t count = length < (uint32_t) (most - 1) ? length : (uint32_t) (most - 1);

        if (copy_huge(host, to, from, count)) {
            (void) cpu_write(host->vm, (uint16_t) (huge_add(to, count) >> 16),
                             huge_add(to, count) & DOS_OFFSET_MASK, "", 1);
        }
    }
    w16_set_dx_ax(regs, to);

    return CpuGoOn;
}

/* hmemcpy(hpvDest, hpvSource, cbCopy): huge pointers, past 64 KiB through the next tiles. */
cpu_next_t k16_hmemcpy(W16Host *host, GuestRegs *regs)
{
    (void) copy_huge(host, w16_arg32(host, regs, 8), w16_arg32(host, regs, 4),
                     w16_arg32(host, regs, 0));

    return CpuGoOn;
}

/* IsDBCSLeadByte(bTestChar): no byte leads in Windows 95's American code page. */
cpu_next_t k16_IsDBCSLeadByte(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_ax(regs, 0);

    return CpuGoOn;
}

/* SetErrorMode(wMode): the task's mode before (PROVISIONAL: kept, not yet heeded). */
cpu_next_t k16_SetErrorMode(W16Host *host, GuestRegs *regs)
{
    uint16_t before = host->error_mode;

    host->error_mode = w16_arg16(host, regs, 0);
    w16_set_ax(regs, before);

    return CpuGoOn;
}

/* OutputDebugString(lpOutputString): to the system's debug output, as KERNEL32's. */
cpu_next_t k16_OutputDebugString(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint32_t length = 0;
    const char *text =
        cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length);

    if (text != NULL) {
        host->os->debug_string(host->os_context, text);
    }

    return CpuGoOn;
}

/* Yield(): the processor to the others, the task being its process's only one. */
cpu_next_t k16_Yield(W16Host *host, GuestRegs *regs)
{
    (void) regs;
    host->os->yield(host->os_context);

    return CpuGoOn;
}

/* DirectedYield(hTask): to every other, for no process can be named here. */
cpu_next_t k16_DirectedYield(W16Host *host, GuestRegs *regs)
{
    return k16_Yield(host, regs);
}
