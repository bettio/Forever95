/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Extended menus as Windows 95 reads them (Q82MEX): a MENUEX template in the
 * program's memory, through LoadMenuIndirectA, and what GetMenuItemInfoA
 * answers about its items. It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned int cbSize;
    unsigned int fMask;
    unsigned int fType;
    unsigned int fState;
    unsigned int wID;
    void *hSubMenu;
    void *hbmpChecked;
    void *hbmpUnchecked;
    unsigned long dwItemData;
    char *dwTypeData;
    unsigned int cch;
} MENUITEMINFOA;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void *__stdcall LoadMenuIndirectA(const void *lpMenuTemplate);
__declspec(dllimport) int __stdcall GetMenuItemInfoA(void *hMenu, unsigned int uItem,
                                                    int fByPosition, MENUITEMINFOA *lpmii);
__declspec(dllimport) int __stdcall GetMenuItemCount(void *hMenu);
__declspec(dllimport) unsigned int __stdcall GetMenuState(void *hMenu, unsigned int uId,
                                                         unsigned int uFlags);
__declspec(dllimport) void *__stdcall GetSubMenu(void *hMenu, int nPos);
__declspec(dllimport) int __stdcall DestroyMenu(void *hMenu);

#define MF_BYPOSITION 0x0400
#define MIIM_STATE 0x0001
#define MIIM_ID 0x0002
#define MIIM_SUBMENU 0x0004
#define MIIM_TYPE 0x0010
#define MIIM_STRING 0x0040
#define MFT_RADIOCHECK 0x0200
#define MFT_SEPARATOR 0x0800
#define MFS_CHECKED 0x0008
#define MFS_GRAYED 0x0003
#define MENUEX_POPUP 0x01
#define MENUEX_END 0x80
#define FILL 0xCDCDCDCDUL
#define SENTINEL 0x5EED

static unsigned long store[128];
static unsigned long length;

static void word(unsigned long value)
{
    unsigned char *bytes = (unsigned char *) store;

    bytes[length] = (unsigned char) value;
    bytes[length + 1] = (unsigned char) (value >> 8);
    length += 2;
}

static void dword(unsigned long value)
{
    word(value & 0xFFFF);
    word(value >> 16);
}

static void text(const char *characters)
{
    for (; *characters != '\0'; characters++) {
        word((unsigned char) *characters);
    }
    word(0);
}

static void item(unsigned long type, unsigned long state, unsigned long id, unsigned long info,
                 const char *label, unsigned long help)
{
    dword(type);
    dword(state);
    dword(id);
    word(info);
    text(label);
    if (length & 2) {
        word(0);
    }
    if (info & MENUEX_POPUP) {
        dword(help);
    }
}

/* Q82MEX's bar: File (a popup with help id 1001), Plain, and Help right-justified. */
static void build(unsigned long version)
{
    app_fill(store, 0, sizeof(store));
    length = 0;
    word(version);
    word(4);
    dword(900);
    item(0, 0, 100, MENUEX_POPUP, "&File", 1001);
    item(MFT_RADIOCHECK, MFS_CHECKED, 101, 0, "&Radio A", 0);
    item(MFT_RADIOCHECK, 0, 102, 0, "Radio &B", 0);
    item(MFT_SEPARATOR, 0, 0, 0, "", 0);
    item(0, 0x1000, 103, 0, "&Default", 0);
    item(0, MFS_GRAYED, 104, 0, "&Grayed", 0);
    item(0, 0x80, 105, 0, "Hi&lite", 0);
    item(0x40, 0, 106, 0, "Brea&k", 0);
    item(0, 0, 107, MENUEX_POPUP | MENUEX_END, "&Sub", 1007);
    item(0, 0, 108, MENUEX_END, "Sub &One", 0);
    item(0, 0, 110, 0, "&Plain", 0);
    item(0x4000, 0, 111, MENUEX_END, "&Help", 0);
}

static void fill(MENUITEMINFOA *info, unsigned int mask)
{
    app_fill(info, 0xCD, sizeof(*info));
    info->cbSize = sizeof(*info);
    info->fMask = mask;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    MENUITEMINFOA info;
    char label[16];
    void *bar;
    void *file;

    build(1);
    bar = LoadMenuIndirectA(store);
    file = bar != 0 ? GetSubMenu(bar, 0) : 0;
    if (length == 360 && bar != 0 && GetMenuItemCount(bar) == 3 && file != 0 &&
        GetMenuItemCount(file) == 8 && GetMenuState(bar, 0, MF_BYPOSITION) == 0x810) {
        checks |= APP_USER_MENUEX_LOADS;
    }

    /* The radio item, the line and File's own id, each as asked. */
    fill(&info, MIIM_TYPE | MIIM_STATE | MIIM_ID);
    info.dwTypeData = label;
    info.cch = sizeof(label);
    if (file != 0 && GetMenuItemInfoA(file, 0, 1, &info) && info.fType == MFT_RADIOCHECK &&
        info.fState == MFS_CHECKED && info.wID == 101 && info.cch == 8 &&
        app_text_equal(label, "&Radio A")) {
        fill(&info, MIIM_TYPE | MIIM_STATE);
        if (GetMenuItemInfoA(file, 2, 1, &info) && info.fType == MFT_SEPARATOR &&
            info.fState == 3 && info.dwTypeData == 0 && info.cch == 0) {
            fill(&info, MIIM_ID | MIIM_SUBMENU);
            if (GetMenuItemInfoA(bar, 0, 1, &info) && info.wID == 100 && info.hSubMenu == file) {
                checks |= APP_USER_MENUEX_ITEMS;
            }
        }
    }

    /* What is not asked for comes back cut to 16 bits; a later mask is refused. */
    fill(&info, 0);
    if (bar != 0 && GetMenuItemInfoA(bar, 0, 1, &info) && info.fType == 0 &&
        info.fState == 0xCDCD && info.wID == 0xCDCD && (unsigned long) info.hSubMenu == 0xCDCD &&
        (unsigned long) info.hbmpChecked == 0xCDCD && info.dwItemData == FILL && info.cch == FILL) {
        fill(&info, MIIM_STRING);
        if (!GetMenuItemInfoA(bar, 0, 1, &info) && info.fState == 0xCDCD) {
            checks |= APP_USER_MENUEX_CUT;
        }
    }

    /* By command, a popup item is found by its own id. */
    fill(&info, MIIM_ID | MIIM_TYPE);
    info.dwTypeData = label;
    info.cch = sizeof(label);
    if (bar != 0 && GetMenuItemInfoA(bar, 107, 0, &info) && info.wID == 107 &&
        app_text_equal(label, "&Sub")) {
        checks |= APP_USER_MENUEX_BY_COMMAND;
    }
    if (bar != 0) {
        DestroyMenu(bar);
    }

    /* A later version, no template and one cut short answer NULL, the error kept. */
    build(2);
    SetLastError(SENTINEL);
    if (LoadMenuIndirectA(store) == 0 && LoadMenuIndirectA(0) == 0 &&
        GetLastError() == SENTINEL) {
        checks |= APP_USER_MENUEX_REFUSED;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
