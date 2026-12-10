/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KEYBOARD's code pages: text between Windows' ANSI and the OEM code page,
 * through the system's own tables, as USER32's OemToChar and CharToOem have
 * them.
 */

#include "w16_handlers.h"

#include "dos_calls.h"

#define PIECE 256U
/* What AnsiToOem and OemToAnsi answer, whatever they meet. */
#define ALWAYS 0xFFFFU

/*
 * @p count bytes from @p from into @p to, converted, or with @p count 0 a
 * string, its NUL too: in pieces through the program's memory.
 */
static void convert(W16Host *host, uint32_t from, uint32_t to, uint32_t count, bool string,
                    bool to_ansi)
{
    uint8_t piece[PIECE];
    bool ended = false;

    while (!ended && (string || count != 0)) {
        uint32_t size = string ? 1U : (count < PIECE ? count : PIECE);

        if (string) {
            uint32_t length = 0;

            if (cpu_string_at(host->vm, (uint16_t) (from >> 16), from & DOS_OFFSET_MASK, &length) ==
                NULL) {
                return;
            }
            size = length + 1U < PIECE ? length + 1U : PIECE;
            ended = length + 1U <= PIECE;
        }
        if (!cpu_read(host->vm, (uint16_t) (from >> 16), from & DOS_OFFSET_MASK, piece, size)) {
            return;
        }
        host->os->convert(host->os_context, piece, size, to_ansi);
        if (!cpu_write(host->vm, (uint16_t) (to >> 16), to & DOS_OFFSET_MASK, piece, size)) {
            return;
        }
        from += size;
        to += size;
        if (!string) {
            count -= size;
        }
    }
}

/* AnsiToOem(lpAnsiStr, lpOemStr) and OemToAnsi(lpOemStr, lpAnsiStr). */
cpu_next_t kb16_AnsiToOem(W16Host *host, GuestRegs *regs)
{
    convert(host, w16_arg32(host, regs, 4), w16_arg32(host, regs, 0), 0, true, false);
    w16_set_ax(regs, ALWAYS);

    return CpuGoOn;
}

cpu_next_t kb16_OemToAnsi(W16Host *host, GuestRegs *regs)
{
    convert(host, w16_arg32(host, regs, 4), w16_arg32(host, regs, 0), 0, true, true);
    w16_set_ax(regs, ALWAYS);

    return CpuGoOn;
}

/* AnsiToOemBuff and OemToAnsiBuff (lpSource, lpDest, nLength). */
cpu_next_t kb16_AnsiToOemBuff(W16Host *host, GuestRegs *regs)
{
    convert(host, w16_arg32(host, regs, 6), w16_arg32(host, regs, 2), w16_arg16(host, regs, 0),
            false, false);

    return CpuGoOn;
}

cpu_next_t kb16_OemToAnsiBuff(W16Host *host, GuestRegs *regs)
{
    convert(host, w16_arg32(host, regs, 6), w16_arg32(host, regs, 2), w16_arg16(host, regs, 0),
            false, true);

    return CpuGoOn;
}
