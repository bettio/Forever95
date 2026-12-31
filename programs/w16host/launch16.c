/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SHELL's calls that open a file with the program it belongs to, over
 * SHELL32's. What they answer is an instance only by its type: above 32 it
 * was opened, below that the number says why not (gui.w16_launch).
 */

#include "w16_win32.h"

#include "dos_calls.h"

/* ShellExecute(hwnd, lpszOp, lpszFile, lpszParams, lpszDir, wShowCmd). */
cpu_next_t sh16_ShellExecute(W16Host *host, GuestRegs *regs)
{
    HINSTANCE answer = ShellExecuteA(
        w16_hwnd_arg(host, regs, 18), w16_name_at(host, w16_arg32(host, regs, 14)),
        w16_name_at(host, w16_arg32(host, regs, 10)), w16_name_at(host, w16_arg32(host, regs, 6)),
        w16_name_at(host, w16_arg32(host, regs, 2)), (int16_t) w16_arg16(host, regs, 0));

    w16_set_ax(regs, (uint16_t) (uintptr_t) answer);

    return CpuGoOn;
}

/* FindExecutable(lpszFile, lpszDir, lpszResult): the program's path as far as it goes, for nothing
 * says how much room there is. */
cpu_next_t sh16_FindExecutable(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    char found[MAX_PATH] = "";
    HINSTANCE answer = FindExecutableA(w16_name_at(host, w16_arg32(host, regs, 8)),
                                       w16_name_at(host, w16_arg32(host, regs, 4)), found);

    if (far != 0) {
        (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, found,
                         (uint32_t) lstrlenA(found) + 1U);
    }
    w16_set_ax(regs, (uint16_t) (uintptr_t) answer);

    return CpuGoOn;
}
