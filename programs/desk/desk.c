/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * DESK.CPL (ADR-408), ours: the Control Panel's Display applet, a property
 * sheet laid out as Windows 95's "Display Properties" (V1): Background and
 * Settings work, Screen Saver and Appearance are drawn with their controls
 * grayed. Windows 95's own DESK.CPL needs 16-bit code and cannot run here;
 * this one runs over our COMCTL32 or Windows 95's.
 */

#include "desk.h"

#define CPL_INIT 1U
#define CPL_GETCOUNT 2U
#define CPL_INQUIRE 3U
#define CPL_DBLCLK 5U
#define CPL_STOP 6U
#define CPL_EXIT 7U
#define CPL_STARTWPARMS 10U
#define PSP_DEFAULT 0x0000UL
#define PSH_PROPTITLE 0x0001UL
#define PSH_PROPSHEETPAGE 0x0008UL
#define PAGES 4

typedef struct
{
    int idIcon;
    int idName;
    int idInfo;
    LONG lData;
} CPLINFO;

typedef struct
{
    DWORD dwSize;
    DWORD dwFlags;
    HINSTANCE hInstance;
    const char *pszTemplate;
    HICON hIcon;
    const char *pszTitle;
    void *pfnDlgProc;
    LPARAM lParam;
    void *pfnCallback;
    UINT *pcRefParent;
} PROPSHEETPAGEA;

typedef struct
{
    DWORD dwSize;
    DWORD dwFlags;
    HWND hwndParent;
    HINSTANCE hInstance;
    HICON hIcon;
    const char *pszCaption;
    UINT nPages;
    UINT nStartPage;
    const PROPSHEETPAGEA *ppsp;
    void *pfnCallback;
} PROPSHEETHEADERA;

__declspec(dllimport) int WINAPI PropertySheetA(const PROPSHEETHEADERA *header);
__declspec(dllimport) void WINAPI InitCommonControls(void);

HINSTANCE desk_instance;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        desk_instance = instance;
        InitCommonControls();
        return desk_register_preview() && desk_register_look();
    }
    if (reason == DLL_PROCESS_DETACH) {
        /* The shell loads applets to list them, and lets them go (ADR-409). */
        UnregisterClassA("BackgroundPreview", instance);
        UnregisterClassA("LookPreview", instance);
    }

    return TRUE;
}

/* Display Properties on page @p start, named as Windows 95's: "Display" and PSH_PROPTITLE. */
static int show_sheet(HWND owner, int start)
{
    static const int templates[PAGES] = {DESK_PAGE_BACKGROUND, DESK_PAGE_SAVER,
                                         DESK_PAGE_APPEARANCE, DESK_PAGE_SETTINGS};
    void *procedures[PAGES] = {(void *) desk_background_page, (void *) desk_grayed_page,
                               (void *) desk_grayed_page, (void *) desk_settings_page};
    PROPSHEETPAGEA pages[PAGES];
    PROPSHEETHEADERA header;

    for (int index = 0; index < PAGES; index++) {
        for (unsigned long at = 0; at < sizeof(pages[index]); at++) {
            ((char *) &pages[index])[at] = 0;
        }
        pages[index].dwSize = sizeof(pages[index]);
        pages[index].dwFlags = PSP_DEFAULT;
        pages[index].hInstance = desk_instance;
        pages[index].pszTemplate = (const char *) (DWORD) templates[index];
        pages[index].pfnDlgProc = procedures[index];
    }
    for (unsigned long at = 0; at < sizeof(header); at++) {
        ((char *) &header)[at] = 0;
    }
    header.dwSize = sizeof(header);
    header.dwFlags = PSH_PROPSHEETPAGE | PSH_PROPTITLE;
    header.hwndParent = owner;
    header.hInstance = desk_instance;
    header.pszCaption = "Display";
    header.nPages = PAGES;
    header.nStartPage = start >= 0 && start < PAGES ? (UINT) start : 0;
    header.ppsp = pages;

    return PropertySheetA(&header);
}

/*
 * One applet, Display, opened by CPL_DBLCLK, or by CPL_STARTWPARMS on the
 * page its digit names (Windows 95's "CONTROL.EXE DESK.CPL,,3").
 */
LONG WINAPI CPlApplet(HWND owner, UINT message, LPARAM first, LPARAM second)
{
    (void) first;
    switch (message) {
    case CPL_INIT:
        return TRUE;
    case CPL_GETCOUNT:
        return 1;
    case CPL_INQUIRE: {
        CPLINFO *info = (CPLINFO *) second;

        if (info != 0) {
            info->idIcon = DESK_ICON;
            info->idName = DESK_STRING_NAME;
            info->idInfo = DESK_STRING_INFO;
            info->lData = 0;
        }
        return 0;
    }
    case CPL_DBLCLK:
        show_sheet(owner, 0);
        return 0;
    case CPL_STARTWPARMS: {
        const char *page = (const char *) second;

        show_sheet(owner, page != 0 && page[0] >= '0' && page[0] <= '9' ? page[0] - '0' : 0);
        return TRUE;
    }
    case CPL_STOP:
    case CPL_EXIT:
        return 0;
    }

    return 0;
}

BOOL desk_parse_pattern(const char *text, BYTE pattern[8])
{
    int count = 0;

    for (;;) {
        unsigned int value = 0;
        int digits = 0;

        while (*text == ' ') {
            text++;
        }
        if (*text == '\0') {
            return count == 8;
        }
        while (*text >= '0' && *text <= '9' && digits < 4) {
            value = value * 10U + (unsigned int) (*text - '0');
            text++;
            digits++;
        }
        if (digits == 0 || value > 255U || count == 8 || (*text != ' ' && *text != '\0')) {
            return FALSE;
        }
        pattern[count++] = (BYTE) value;
    }
}

void desk_current_look(DeskLook *look)
{
    char text[MAX_PATH];
    HKEY key;
    DWORD size = sizeof(look->wallpaper);
    DWORD type = 0;

    GetProfileStringA("Desktop", "Pattern", "", text, sizeof(text));
    look->patterned = desk_parse_pattern(text, look->pattern);
    look->wallpaper[0] = '\0';
    /* With no TileWallpaper kept, a picture is tiled, as USER32 lays it. */
    look->tiled = TRUE;
    if (RegOpenKeyA(HKEY_CURRENT_USER, "Control Panel\\Desktop", &key) == ERROR_SUCCESS) {
        if (RegQueryValueExA(key, "Wallpaper", 0, &type, (BYTE *) look->wallpaper, &size) !=
                ERROR_SUCCESS ||
            type != REG_SZ) {
            look->wallpaper[0] = '\0';
        }
        size = sizeof(text);
        if (RegQueryValueExA(key, "TileWallpaper", 0, &type, (BYTE *) text, &size) ==
                ERROR_SUCCESS &&
            type == REG_SZ) {
            look->tiled = text[0] != '0' && text[0] != '\0';
        }
        RegCloseKey(key);
    }
    if (lstrcmpiA(look->wallpaper, "(None)") == 0) {
        look->wallpaper[0] = '\0';
    }
}
