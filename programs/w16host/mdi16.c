/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's windows within windows for 16-bit code: the default procedures of an
 * MDI frame and of its children, over USER32's, their messages converted as
 * DefWindowProc's are (msg16.c).
 */

#include "w16_win32.h"

/* DefFrameProc(hWnd, hWndMDIClient, msg, wParam, lParam). */
cpu_next_t u16_DefFrameProc(W16Host *host, GuestRegs *regs)
{
    const W16Message message16 = {w16_arg16(host, regs, 10), w16_arg16(host, regs, 6),
                                  w16_arg16(host, regs, 4), w16_arg32(host, regs, 0)};
    HWND client = w16_hwnd_arg(host, regs, 8);
    W16Converted converted;

    if (w16_message_to32(host, &message16, &converted) != W16MessageConverted) {
        return w16_unconvertible(host, message16.message);
    }

    const W16Message *m = &converted.message;

    w16_set_dx_ax(
        regs, w16_answer_to16(host, &message16,
                              (uint32_t) DefFrameProcA((HWND) (uintptr_t) m->hwnd, client,
                                                       m->message, m->wparam, (LPARAM) m->lparam),
                              &converted));
    w16_ask_icon((HWND) (uintptr_t) m->hwnd, m->message);

    return CpuGoOn;
}

/* DefMDIChildProc(hWnd, msg, wParam, lParam). */
cpu_next_t u16_DefMDIChildProc(W16Host *host, GuestRegs *regs)
{
    const W16Message message16 = {w16_arg16(host, regs, 8), w16_arg16(host, regs, 6),
                                  w16_arg16(host, regs, 4), w16_arg32(host, regs, 0)};
    W16Converted converted;

    if (w16_message_to32(host, &message16, &converted) != W16MessageConverted) {
        return w16_unconvertible(host, message16.message);
    }

    const W16Message *m = &converted.message;

    w16_set_dx_ax(
        regs, w16_answer_to16(host, &message16,
                              (uint32_t) DefMDIChildProcA((HWND) (uintptr_t) m->hwnd, m->message,
                                                          m->wparam, (LPARAM) m->lparam),
                              &converted));
    w16_ask_icon((HWND) (uintptr_t) m->hwnd, m->message);

    return CpuGoOn;
}

/* TranslateMDISysAccel(hWndClient, lpMsg): whether a key of the frame's was in the message. */
cpu_next_t u16_TranslateMDISysAccel(W16Host *host, GuestRegs *regs)
{
    MSG message;
    BOOL taken = w16_read_msg(host, w16_arg32(host, regs, 0), &message) &&
                 TranslateMDISysAccel(w16_hwnd_arg(host, regs, 4), &message);

    w16_set_ax(regs, taken ? 1U : 0U);

    return CpuGoOn;
}
