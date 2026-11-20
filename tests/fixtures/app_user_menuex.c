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
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                               unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall InsertMenuItemA(void *hMenu, unsigned int uItem,
                                                   int fByPosition, const MENUITEMINFOA *lpmii);
__declspec(dllimport) int __stdcall SetMenuItemInfoA(void *hMenu, unsigned int uItem,
                                                    int fByPosition, const MENUITEMINFOA *lpmii);
__declspec(dllimport) unsigned int __stdcall GetMenuDefaultItem(void *hMenu, unsigned int fByPos,
                                                               unsigned int gmdiFlags);
__declspec(dllimport) int __stdcall SetMenuDefaultItem(void *hMenu, unsigned int uItem,
                                                      unsigned int fByPos);
__declspec(dllimport) int __stdcall CheckMenuRadioItem(void *hMenu, unsigned int idFirst,
                                                      unsigned int idLast, unsigned int idCheck,
                                                      unsigned int uFlags);
__declspec(dllimport) int __stdcall SetMenuItemBitmaps(void *hMenu, unsigned int uPosition,
                                                      unsigned int uFlags, void *hBitmapUnchecked,
                                                      void *hBitmapChecked);
__declspec(dllimport) long __stdcall GetMenuCheckMarkDimensions(void);
__declspec(dllimport) unsigned long __stdcall GetMenuContextHelpId(void *hMenu);
__declspec(dllimport) int __stdcall SetMenuContextHelpId(void *hMenu, unsigned long dwContextHelpId);

#define MF_BYPOSITION 0x0400
#define MF_BYCOMMAND 0x0000
#define MF_STRING 0x0000
#define MF_GRAYED 0x0001
#define MF_POPUP 0x0010
#define MIIM_CHECKMARKS 0x0008
#define MIIM_DATA 0x0020
#define MFS_DEFAULT 0x1000
#define GMDI_USEDISABLED 0x0001
#define GMDI_GOINTOPOPUPS 0x0002
#define NONE 0xFFFFFFFFUL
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

static void describe(MENUITEMINFOA *info, unsigned int mask, unsigned int type, unsigned int id,
                     void *submenu, const char *label)
{
    app_fill(info, 0, sizeof(*info));
    info->cbSize = sizeof(*info);
    info->fMask = mask;
    info->fType = type;
    info->wID = id;
    info->hSubMenu = submenu;
    info->dwItemData = 0xABCD;
    info->dwTypeData = (char *) label;
}

static unsigned int id_at(void *menu, unsigned int position)
{
    MENUITEMINFOA info;

    fill(&info, MIIM_ID);
    return GetMenuItemInfoA(menu, position, 1, &info) ? info.wID : NONE;
}

/* Q82MEX ins and set: where items go, what each mask gives, and what is refused. */
static unsigned long check_insert_and_set(void)
{
    unsigned long checks = 0;
    void *menu = CreatePopupMenu();
    void *sub = CreatePopupMenu();
    MENUITEMINFOA info;

    AppendMenuA(sub, MF_STRING, 399, "Inner");
    describe(&info, MIIM_TYPE | MIIM_ID, 0, 301, 0, "One");
    InsertMenuItemA(menu, 0, 1, &info);
    describe(&info, MIIM_TYPE | MIIM_ID, 0, 302, 0, "Far");
    InsertMenuItemA(menu, 99, 1, &info);
    describe(&info, MIIM_TYPE | MIIM_ID, 0, 303, 0, "Before");
    InsertMenuItemA(menu, 301, 0, &info);
    describe(&info, MIIM_TYPE | MIIM_ID, 0, 304, 0, "Nowhere");
    InsertMenuItemA(menu, 999, 0, &info);
    describe(&info, MIIM_TYPE | MIIM_ID | MIIM_SUBMENU, 0, 305, sub, "Sub");
    InsertMenuItemA(menu, 99, 1, &info);
    describe(&info, MIIM_ID, 0, 316, 0, "IdOnly");
    if (!InsertMenuItemA(menu, 99, 1, &info) && GetMenuItemCount(menu) == 5 &&
        id_at(menu, 0) == 303 && id_at(menu, 1) == 301 && id_at(menu, 2) == 302 &&
        id_at(menu, 3) == 304 && id_at(menu, 4) == 305 && GetSubMenu(menu, 4) == sub &&
        GetMenuState(menu, 4, MF_BYPOSITION) == 0x110) {
        checks |= APP_USER_MENUEX_INSERT;
    }

    /* The popup taken away leaves a command with its id; a missing item is refused. */
    describe(&info, MIIM_SUBMENU, 0, 0, 0, 0);
    if (SetMenuItemInfoA(menu, 305, 0, &info) && GetSubMenu(menu, 4) == 0 &&
        GetMenuState(menu, 4, MF_BYPOSITION) == 0 && id_at(menu, 4) == 305) {
        describe(&info, MIIM_STATE, 0, 0, 0, 0);
        info.fState = MFS_GRAYED;
        if (!SetMenuItemInfoA(menu, 99, 1, &info) && !SetMenuItemInfoA(menu, 999, 0, &info) &&
            SetMenuItemInfoA(menu, 301, 0, &info) && GetMenuState(menu, 1, MF_BYPOSITION) == 3) {
            checks |= APP_USER_MENUEX_SET;
        }
    }
    DestroyMenu(menu);
    DestroyMenu(sub);
    return checks;
}

/* Q82MEX default: the default by position and command, grayed, and inside a popup. */
static unsigned long check_default(void)
{
    void *menu = CreatePopupMenu();
    void *sub = CreatePopupMenu();
    int good;

    AppendMenuA(sub, MF_STRING, 551, "Inner1");
    AppendMenuA(sub, MF_STRING, 552, "Inner2");
    AppendMenuA(menu, MF_STRING, 501, "D1");
    AppendMenuA(menu, MF_STRING, 502, "D2");
    AppendMenuA(menu, MF_STRING | MF_GRAYED, 503, "D3");
    AppendMenuA(menu, MF_POPUP, (unsigned int) sub, "D5");
    good = GetMenuDefaultItem(menu, 1, 0) == NONE;
    good = good && SetMenuDefaultItem(menu, 502, 0) && GetMenuDefaultItem(menu, 1, 0) == 1 &&
           GetMenuDefaultItem(menu, 0, 0) == 502;
    good = good && SetMenuDefaultItem(menu, 2, 1) && GetMenuDefaultItem(menu, 1, 0) == NONE &&
           GetMenuDefaultItem(menu, 1, GMDI_USEDISABLED) == 2;
    good = good && SetMenuDefaultItem(sub, 1, 1) && SetMenuDefaultItem(menu, 3, 1) &&
           GetMenuDefaultItem(menu, 1, 0) == 3 &&
           GetMenuDefaultItem(menu, 0, 0) == (unsigned int) sub &&
           GetMenuDefaultItem(menu, 0, GMDI_GOINTOPOPUPS) == 552 &&
           GetMenuState(menu, 3, MF_BYPOSITION) == 0x210;
    good = good && SetMenuDefaultItem(menu, (unsigned int) -1, 1) &&
           GetMenuDefaultItem(menu, 1, GMDI_USEDISABLED) == NONE &&
           !SetMenuDefaultItem(menu, 99, 1) && !SetMenuDefaultItem(0, 0, 1);
    DestroyMenu(menu);
    return good ? APP_USER_MENUEX_DEFAULT : 0;
}

static int radio_reads(void *menu, unsigned int position, unsigned int state)
{
    return GetMenuState(menu, position, MF_BYPOSITION) == state;
}

/* Q82MEX radio: one checked with its bullet, the rest unchecked keeping theirs. */
static unsigned long check_radio(void)
{
    void *menu = CreatePopupMenu();
    unsigned int index;
    int good;

    for (index = 0; index < 5; index++) {
        AppendMenuA(menu, MF_STRING, 601 + index, "R");
    }
    good = CheckMenuRadioItem(menu, 0, 4, 2, MF_BYPOSITION) && radio_reads(menu, 2, 0x208) &&
           radio_reads(menu, 1, 0);
    good = good && CheckMenuRadioItem(menu, 601, 605, 604, MF_BYCOMMAND) &&
           radio_reads(menu, 2, 0x200) && radio_reads(menu, 3, 0x208);
    good = good && !CheckMenuRadioItem(menu, 0, 2, 4, MF_BYPOSITION) &&
           !CheckMenuRadioItem(menu, 3, 1, 2, MF_BYPOSITION) && radio_reads(menu, 3, 0x208);
    good = good && CheckMenuRadioItem(menu, 3, 9, 4, MF_BYPOSITION) &&
           radio_reads(menu, 3, 0x200) && radio_reads(menu, 4, 0x208) &&
           !CheckMenuRadioItem(0, 0, 4, 1, MF_BYPOSITION);
    DestroyMenu(menu);
    return good ? APP_USER_MENUEX_RADIO : 0;
}

/* Q82MEX bitmaps and help: either picture may be NULL; help ids as set; the check mark's size. */
static unsigned long check_marks(void)
{
    void *menu = CreatePopupMenu();
    MENUITEMINFOA info;
    int good;

    AppendMenuA(menu, MF_STRING, 701, "M1");
    AppendMenuA(menu, MF_STRING, 702, "M2");
    good = SetMenuItemBitmaps(menu, 702, MF_BYCOMMAND, (void *) 0x1234, 0) &&
           !SetMenuItemBitmaps(menu, 99, MF_BYPOSITION, 0, 0);
    fill(&info, MIIM_CHECKMARKS);
    good = good && GetMenuItemInfoA(menu, 1, 1, &info) && info.hbmpChecked == 0 &&
           info.hbmpUnchecked == (void *) 0x1234;
    good = good && GetMenuContextHelpId(menu) == 0 && SetMenuContextHelpId(menu, 4321) &&
           GetMenuContextHelpId(menu) == 4321 && !SetMenuContextHelpId(0, 77) &&
           GetMenuContextHelpId(0) == 0 && GetMenuCheckMarkDimensions() == 0x000D000DL;
    DestroyMenu(menu);
    return good ? APP_USER_MENUEX_MARKS : 0;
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

    /* The template's help ids, the bar's and each popup's. */
    if (bar != 0 && GetMenuContextHelpId(bar) == 900 && GetMenuContextHelpId(file) == 1001 &&
        GetMenuContextHelpId(GetSubMenu(file, 7)) == 1007) {
        checks |= APP_USER_MENUEX_HELP_IDS;
    }
    if (bar != 0) {
        DestroyMenu(bar);
    }

    checks |= check_insert_and_set();
    checks |= check_default();
    checks |= check_radio();
    checks |= check_marks();

    /* A later version and no template answer NULL, the error kept. */
    build(2);
    SetLastError(SENTINEL);
    if (LoadMenuIndirectA(store) == 0 && LoadMenuIndirectA(0) == 0 &&
        GetLastError() == SENTINEL) {
        checks |= APP_USER_MENUEX_REFUSED;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
