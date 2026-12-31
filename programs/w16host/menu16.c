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
#define RT_ACCELERATOR16 9U
/* An NE accelerator table's entry: its flags (the last one's with 80h), key and command. */
#define ACCEL16_BYTES 5U
#define ACCEL16_LAST 0x80U
/* At most as many entries as a table of USER32's keeps. */
#define ACCELS 128U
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

/* The menu of a 16-bit template, which ends within @p length bytes; NULL for none. */
static HMENU menu_of(const uint8_t *template16, uint32_t length)
{
    static uint8_t rewritten[MENU_TEMPLATE_MAX];

    if (template16 == NULL ||
        w16_menu_template(template16, length, rewritten, sizeof(rewritten)) == 0) {
        return NULL;
    }

    return LoadMenuIndirectA(rewritten);
}

HMENU w16_load_menu(W16Host *host, uint16_t instance, uint32_t name_far)
{
    uint32_t length = 0;
    const uint8_t *template16 =
        w16_resource_bytes(host, instance, RT_MENU16, name_far, &length, NULL);

    return menu_of(template16, length);
}

HMENU w16_load_menu_called(W16Host *host, uint16_t instance, const char *name, uint16_t number)
{
    uint32_t length = 0;
    const uint8_t *template16 =
        w16_resource_called(host, instance, RT_MENU16, name,
                            name != NULL ? (uint32_t) lstrlenA(name) : 0, number, &length);

    return menu_of(template16, length);
}

/* LoadMenu(hInstance, lpMenuName). */
cpu_next_t u16_LoadMenu(W16Host *host, GuestRegs *regs)
{
    return answer_menu(host, regs,
                       w16_load_menu(host, w16_arg16(host, regs, 4), w16_arg32(host, regs, 0)));
}

/* LoadMenuIndirect(lpMenuTemplate): the template where the program has it, which is taken to reach
 * to its segment's end. */
cpu_next_t u16_LoadMenuIndirect(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint32_t offset = far & DOS_OFFSET_MASK;
    uint32_t end = w16_segment_size(host, (uint16_t) (far >> 16));

    return answer_menu(host, regs,
                       offset < end ? menu_of(cpu_host_at(host->vm, (uint16_t) (far >> 16), offset,
                                                          end - offset, false),
                                              end - offset)
                                    : NULL);
}

/* SetMenuItemBitmaps(hMenu, uPosition, uFlags, hbmUnchecked, hbmChecked). */
cpu_next_t u16_SetMenuItemBitmaps(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, SetMenuItemBitmaps(menu_arg(host, regs, 8), w16_arg16(host, regs, 6),
                                        w16_arg16(host, regs, 4),
                                        (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, 2),
                                        (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, 0))
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

/*
 * EndMenu(): the menu that is open goes from the screen, every level of it,
 * once its loop runs on. STAND-IN: USER32 lacks the call. Its loop ends at
 * F10, so that is pressed, once a menu; the program hears it let go.
 */
cpu_next_t u16_EndMenu(W16Host *host, GuestRegs *regs)
{
    (void) regs;
    if (host->menus_open != 0) {
        host->menus_open = 0;
        keybd_event(VK_F10, 0, 0, 0);
        keybd_event(VK_F10, 0, KEYEVENTF_KEYUP, 0);
    }

    return CpuGoOn;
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

/*
 * LoadAccelerators(hInstance, lpTableName): the module's table, its 5-byte
 * entries made USER32's ACCELs, in one table of the process's; 0 when the
 * module has none. PROVISIONAL: each call makes a table, where Windows 95
 * hands back the resource it loaded the first time.
 */
cpu_next_t u16_LoadAccelerators(W16Host *host, GuestRegs *regs)
{
    uint32_t length = 0;
    const uint8_t *bytes = w16_resource_bytes(host, w16_arg16(host, regs, 4), RT_ACCELERATOR16,
                                              w16_arg32(host, regs, 0), &length, NULL);
    ACCEL entries[ACCELS];
    uint32_t count = 0;
    HACCEL table = 0;

    for (uint32_t at = 0; bytes != NULL && at + ACCEL16_BYTES <= length && count < ACCELS;
         at += ACCEL16_BYTES) {
        entries[count].fVirt = (BYTE) (bytes[at] & ~ACCEL16_LAST);
        entries[count].key = (WORD) (bytes[at + 1] | bytes[at + 2] << 8);
        entries[count].cmd = (WORD) (bytes[at + 3] | bytes[at + 4] << 8);
        count++;
        if ((bytes[at] & ACCEL16_LAST) != 0) {
            break;
        }
    }
    if (count != 0) {
        table = CreateAcceleratorTableA(entries, (int) count);
    }
    w16_set_ax(regs,
               table != 0 ? w16_object16(host, W16HandleAccel, (uint32_t) (uintptr_t) table) : 0U);

    return CpuGoOn;
}

/* TranslateAccelerator(hWnd, hAccTable, lpMsg): USER32's, over the table LoadAccelerators made. */
cpu_next_t u16_TranslateAccelerator(W16Host *host, GuestRegs *regs)
{
    MSG msg;
    HWND window = (HWND) (uintptr_t) w16_window32(host, w16_arg16(host, regs, 6));
    HACCEL table =
        (HACCEL) (uintptr_t) w16_object32(host, W16HandleAccel, w16_arg16(host, regs, 4));

    w16_set_ax(regs, w16_read_msg(host, w16_arg32(host, regs, 0), &msg) &&
                             TranslateAcceleratorA(window, table, &msg) != 0
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

/* TrackPopupMenu(hMenu, uFlags, x, y, nReserved, hWnd, lprc). */
cpu_next_t u16_TrackPopupMenu(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    RECT rect;
    bool inside = far != 0 && w16_read_rect(host, far, &rect);

    w16_set_ax(regs, (uint16_t) TrackPopupMenu(menu_arg(host, regs, 14), w16_arg16(host, regs, 12),
                                               (int16_t) w16_arg16(host, regs, 10),
                                               (int16_t) w16_arg16(host, regs, 8), 0,
                                               w16_hwnd_arg(host, regs, 4), inside ? &rect : NULL));

    return CpuGoOn;
}
