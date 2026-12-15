/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SHELL, the 16-bit module of Windows 95's SHELL.DLL: its entries answered by
 * SHELL32's.
 */

#include "w16_handlers.h"

/*
 * ShellAbout(hWnd, szApp, szOtherStuff, hIcon): SHELL32's about box, its
 * owner and icon the ones the 16-bit handles name; TRUE once it is closed.
 */
cpu_next_t sh16_ShellAbout(W16Host *host, GuestRegs *regs)
{
    uint16_t window = w16_arg16(host, regs, 10);
    uint32_t app_far = w16_arg32(host, regs, 6);
    uint32_t other_far = w16_arg32(host, regs, 2);
    uint16_t icon = w16_arg16(host, regs, 0);
    uint32_t length = 0;
    const char *app =
        cpu_string_at(host->vm, (uint16_t) (app_far >> 16), app_far & 0xFFFFU, &length);
    const char *other =
        cpu_string_at(host->vm, (uint16_t) (other_far >> 16), other_far & 0xFFFFU, &length);

    w16_set_ax(regs, (uint16_t) host->os->shell_about(
                         host->os_context, window != 0 ? w16_window32(host, window) : 0,
                         app != NULL ? app : "", other,
                         icon != 0 ? w16_object32(host, W16HandleIcon, icon) : 0));

    return CpuGoOn;
}
