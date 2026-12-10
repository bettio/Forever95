/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's menus (ADR-283), in W16HOST's own Win32 calls. A menu from a
 * module's resources is its 16-bit template rewritten as Win32's and made
 * by LoadMenuIndirectA; a menu crosses through the host's map, an item's
 * id as a word.
 */

#include "w16_template.h"
#include "w16_win32.h"

#include "dos_calls.h"

#define RT_MENU16 4U
/* The largest Win32 template made: a 16-bit one twice its size, nearly (PROVISIONAL). */
#define MENU_TEMPLATE_MAX 8192U

static HMENU menu_arg(W16Host *host, GuestRegs *regs, uint32_t at)
{
    return (HMENU) (uintptr_t) w16_object32(host, W16HandleMenu, w16_arg16(host, regs, at));
}

static cpu_next_t answer_menu(W16Host *host, GuestRegs *regs, HMENU menu)
{
    w16_set_ax(regs, w16_object16(host, W16HandleMenu, (uint32_t) (uintptr_t) menu));

    return CpuGoOn;
}

HMENU w16_load_menu(W16Host *host, uint16_t instance, uint32_t name_far)
{
    static uint8_t rewritten[MENU_TEMPLATE_MAX];
    uint32_t length = 0;
    const uint8_t *template16 =
        w16_resource_bytes(host, instance, RT_MENU16, name_far, &length, NULL);

    if (template16 == NULL ||
        w16_menu_template(template16, length, rewritten, sizeof(rewritten)) == 0) {
        return NULL;
    }

    return LoadMenuIndirectA(rewritten);
}

/* LoadMenu(hInstance, lpMenuName). */
cpu_next_t u16_LoadMenu(W16Host *host, GuestRegs *regs)
{
    return answer_menu(host, regs,
                       w16_load_menu(host, w16_arg16(host, regs, 4), w16_arg32(host, regs, 0)));
}

cpu_next_t u16_GetMenu(W16Host *host, GuestRegs *regs)
{
    return answer_menu(host, regs, GetMenu(w16_hwnd_arg(host, regs, 0)));
}

/* SetMenu(hWnd, hMenu). */
cpu_next_t u16_SetMenu(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, SetMenu(w16_hwnd_arg(host, regs, 2), menu_arg(host, regs, 0)) ? 1U : 0U);

    return CpuGoOn;
}

/* GetSubMenu(hMenu, nPos). */
cpu_next_t u16_GetSubMenu(W16Host *host, GuestRegs *regs)
{
    return answer_menu(host, regs,
                       GetSubMenu(menu_arg(host, regs, 2), (int16_t) w16_arg16(host, regs, 0)));
}

/* EnableMenuItem(hMenu, uIDEnableItem, uEnable): the state before, -1 for no item. */
cpu_next_t u16_EnableMenuItem(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) EnableMenuItem(menu_arg(host, regs, 4), w16_arg16(host, regs, 2),
                                               w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* CheckMenuItem(hMenu, uIDCheckItem, uCheck): the check before, -1 for no item. */
cpu_next_t u16_CheckMenuItem(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) CheckMenuItem(menu_arg(host, regs, 4), w16_arg16(host, regs, 2),
                                              w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t u16_DrawMenuBar(W16Host *host, GuestRegs *regs)
{
    (void) DrawMenuBar(w16_hwnd_arg(host, regs, 0));

    return CpuGoOn;
}

cpu_next_t u16_DestroyMenu(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, DestroyMenu(menu_arg(host, regs, 0)) ? 1U : 0U);

    return CpuGoOn;
}

cpu_next_t u16_GetMenuItemCount(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetMenuItemCount(menu_arg(host, regs, 0)));

    return CpuGoOn;
}

/* GetMenuItemID(hMenu, nPos): -1 for a popup. */
cpu_next_t u16_GetMenuItemID(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetMenuItemID(menu_arg(host, regs, 2),
                                              (int16_t) w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* GetMenuState(hMenu, uId, uFlags): a popup's item count in the high byte. */
cpu_next_t u16_GetMenuState(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetMenuState(menu_arg(host, regs, 4), w16_arg16(host, regs, 2),
                                             w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* GetMenuString(hMenu, uIDItem, lpString, nMaxCount, uFlag). */
cpu_next_t u16_GetMenuString(W16Host *host, GuestRegs *regs)
{
    int size = (int16_t) w16_arg16(host, regs, 2);
    uint32_t far = w16_arg32(host, regs, 4);
    char *out = size > 0 ? cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                       (uint32_t) size, true)
                         : NULL;

    w16_set_ax(regs,
               (uint16_t) GetMenuStringA(menu_arg(host, regs, 10), w16_arg16(host, regs, 8), out,
                                         out != NULL ? size : 0, w16_arg16(host, regs, 0)));

    return CpuGoOn;
}
