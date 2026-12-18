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
 * The Background page (ADR-408), as V1 traced Windows 95's (SHOTSDP DP01):
 * - the pattern list: "(None)" and CONTROL.INI's [Patterns] names, sorted;
 *   the one whose bits WIN.INI's Pattern= holds chosen;
 * - the wallpaper list: "(None)" and the Windows folder's bitmaps by name
 *   without ".bmp", sorted; the kept wallpaper chosen, added when it lies
 *   elsewhere; Browse adds a file the Open box picks;
 * - Tile and Center, the kept choice set; Edit Pattern grayed (the Pattern
 *   Editor is not built: PROVISIONAL);
 * - every choice shown in the preview at once, and Apply enabled;
 * - Apply: the pattern by SPI_SETDESKPATTERN, the tiling as the Desktop key's
 *   and WIN.INI's TileWallpaper, the wallpaper by SPI_SETDESKWALLPAPER, each
 *   kept (SPIF_UPDATEINIFILE) and told (SPIF_SENDWININICHANGE).
 */

#include "desk.h"

#define LB_SETITEMDATA 0x019AU
#define BN_CLICKED 0
#define SPIF_UPDATEINIFILE 0x0001U
#define SPIF_SENDWININICHANGE 0x0002U
#define OFN_HIDEREADONLY 0x00000004UL
#define OFN_FILEMUSTEXIST 0x00001000UL
#define OFN_PATHMUSTEXIST 0x00000800UL
#define NONE_TEXT "(None)"
#define KEYS_SIZE 4096

typedef struct
{
    DWORD lStructSize;
    HWND hwndOwner;
    HINSTANCE hInstance;
    const char *lpstrFilter;
    char *lpstrCustomFilter;
    DWORD nMaxCustFilter;
    DWORD nFilterIndex;
    char *lpstrFile;
    DWORD nMaxFile;
    char *lpstrFileTitle;
    DWORD nMaxFileTitle;
    const char *lpstrInitialDir;
    const char *lpstrTitle;
    DWORD Flags;
    WORD nFileOffset;
    WORD nFileExtension;
    const char *lpstrDefExt;
    LPARAM lCustData;
    void *lpfnHook;
    const char *lpTemplateName;
} OPENFILENAMEA;

__declspec(dllimport) BOOL WINAPI GetOpenFileNameA(OPENFILENAMEA *ofn);

/* The page's choices, kept with the page's window. */
typedef struct
{
    DeskLook look;
    BOOL started;
} Background;

static Background *background_of(HWND page)
{
    return (Background *) GetWindowLongA(page, 8);
}

static int text_length(const char *text)
{
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static void copy_text(char *to, const char *from, int size)
{
    int index = 0;

    for (; from[index] != '\0' && index < size - 1; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

/* A path's file name without its ".bmp", as Windows 95's list names a bitmap. */
static void bitmap_name(const char *path, char *name, int size)
{
    const char *file = path;
    int length;

    for (const char *at = path; *at != '\0'; at++) {
        if (*at == '\\' || *at == ':') {
            file = at + 1;
        }
    }
    copy_text(name, file, size);
    length = text_length(name);
    if (length > 4 && lstrcmpiA(name + length - 4, ".bmp") == 0) {
        name[length - 4] = '\0';
    }
}

/* A wallpaper added with its whole path, kept as the item's data. */
static int add_wallpaper(HWND list, const char *path)
{
    char name[MAX_PATH];
    char *copy;
    int index;

    bitmap_name(path, name, sizeof(name));
    index = (int) SendMessageA(list, LB_FINDSTRINGEXACT, (WPARAM) -1, (LPARAM) name);
    if (index != LB_ERR) {
        return index;
    }
    index = (int) SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) name);
    copy = (char *) HeapAlloc(GetProcessHeap(), 0, (DWORD) text_length(path) + 1U);
    if (copy != 0 && index >= 0) {
        copy_text(copy, path, text_length(path) + 1);
        SendMessageA(list, LB_SETITEMDATA, (WPARAM) index, (LPARAM) copy);
    }

    return index;
}

static void fill_patterns(HWND page, const DeskLook *look)
{
    HWND list = GetDlgItem(page, ID_PATTERNS);
    char *keys = (char *) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, KEYS_SIZE);
    int chosen = 0;

    SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) NONE_TEXT);
    if (keys != 0) {
        GetPrivateProfileStringA("Patterns", 0, "", keys, KEYS_SIZE, "CONTROL.INI");
        for (char *key = keys; *key != '\0'; key += text_length(key) + 1) {
            if (lstrcmpiA(key, NONE_TEXT) != 0) {
                SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) key);
            }
        }
        HeapFree(GetProcessHeap(), 0, keys);
    }
    if (look->patterned) {
        char name[64];
        char bits[64];
        BYTE pattern[8];
        int count = (int) SendMessageA(list, 0x018BU /* LB_GETCOUNT */, 0, 0);

        for (int index = 1; index < count; index++) {
            BOOL same = TRUE;

            SendMessageA(list, LB_GETTEXT, (WPARAM) index, (LPARAM) name);
            GetPrivateProfileStringA("Patterns", name, "", bits, sizeof(bits), "CONTROL.INI");
            if (!desk_parse_pattern(bits, pattern)) {
                continue;
            }
            for (int row = 0; row < 8; row++) {
                same = same && pattern[row] == look->pattern[row];
            }
            if (same) {
                chosen = index;
                break;
            }
        }
    }
    SendMessageA(list, LB_SETCURSEL, (WPARAM) chosen, 0);
}

static void fill_wallpapers(HWND page, const DeskLook *look)
{
    HWND list = GetDlgItem(page, ID_WALLPAPERS);
    char folder[MAX_PATH];
    char path[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE search;
    int folder_length;
    int chosen = 0;

    SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) NONE_TEXT);
    folder_length = (int) GetWindowsDirectoryA(folder, sizeof(folder));
    copy_text(path, folder, sizeof(path));
    copy_text(path + folder_length, "\\*.BMP", (int) sizeof(path) - folder_length);
    search = FindFirstFileA(path, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            copy_text(path + folder_length + 1, found.cFileName,
                      (int) sizeof(path) - folder_length - 1);
            add_wallpaper(list, path);
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    if (look->wallpaper[0] != '\0') {
        chosen = add_wallpaper(list, look->wallpaper);
    }
    SendMessageA(list, LB_SETCURSEL, (WPARAM) (chosen >= 0 ? chosen : 0), 0);
}

/* The look the page's choices make, as the preview shows it and Apply sets it. */
static void chosen_look(HWND page, DeskLook *look)
{
    HWND patterns = GetDlgItem(page, ID_PATTERNS);
    HWND wallpapers = GetDlgItem(page, ID_WALLPAPERS);
    int pattern = (int) SendMessageA(patterns, LB_GETCURSEL, 0, 0);
    int wallpaper = (int) SendMessageA(wallpapers, LB_GETCURSEL, 0, 0);
    char name[64];
    char bits[64];

    look->patterned = FALSE;
    if (pattern > 0) {
        SendMessageA(patterns, LB_GETTEXT, (WPARAM) pattern, (LPARAM) name);
        GetPrivateProfileStringA("Patterns", name, "", bits, sizeof(bits), "CONTROL.INI");
        look->patterned = desk_parse_pattern(bits, look->pattern);
    }
    look->wallpaper[0] = '\0';
    if (wallpaper > 0) {
        const char *path =
            (const char *) SendMessageA(wallpapers, LB_GETITEMDATA, (WPARAM) wallpaper, 0);

        if (path != 0 && path != (const char *) LB_ERR) {
            copy_text(look->wallpaper, path, sizeof(look->wallpaper));
        }
    }
    look->tiled = IsDlgButtonChecked(page, ID_TILE) != 0;
}

static void show_choice(HWND page)
{
    DeskLook look;

    chosen_look(page, &look);
    SendMessageA(GetDlgItem(page, ID_PREVIEW), DESK_PREVIEW_SHOW, 0, (LPARAM) &look);
}

static void changed(HWND page)
{
    show_choice(page);
    SendMessageA(GetParent(page), PSM_CHANGED, (WPARAM) page, 0);
}

static void browse(HWND page)
{
    OPENFILENAMEA box;
    char file[MAX_PATH];
    char filter[96];
    char title[64];
    int length;

    for (unsigned long at = 0; at < sizeof(box); at++) {
        ((char *) &box)[at] = 0;
    }
    file[0] = '\0';
    /* "Bitmaps", NUL, "*.bmp", NUL, NUL: the string table holds it with '|' between. */
    length = LoadStringA(desk_instance, DESK_STRING_BITMAPS, filter, sizeof(filter) - 1);
    filter[length + 1] = '\0';
    for (int at = 0; at < length; at++) {
        if (filter[at] == '|') {
            filter[at] = '\0';
        }
    }
    LoadStringA(desk_instance, DESK_STRING_BROWSE, title, sizeof(title));
    box.lStructSize = sizeof(box);
    box.hwndOwner = page;
    box.lpstrFilter = filter;
    box.nFilterIndex = 1;
    box.lpstrFile = file;
    box.nMaxFile = sizeof(file);
    box.lpstrTitle = title;
    box.Flags = OFN_HIDEREADONLY | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameA(&box)) {
        HWND list = GetDlgItem(page, ID_WALLPAPERS);

        SendMessageA(list, LB_SETCURSEL, (WPARAM) add_wallpaper(list, file), 0);
        changed(page);
    }
}

static void apply(HWND page)
{
    DeskLook look;
    char bits[64];
    int length = 0;
    HKEY key;
    const char *tile = IsDlgButtonChecked(page, ID_TILE) != 0 ? "1" : "0";

    chosen_look(page, &look);
    bits[0] = '\0';
    if (look.patterned) {
        for (int row = 0; row < 8; row++) {
            char digits[4];
            int count = 0;
            unsigned int value = look.pattern[row];

            do {
                digits[count++] = (char) ('0' + value % 10U);
                value /= 10U;
            } while (value != 0);
            if (row != 0) {
                bits[length++] = ' ';
            }
            while (count > 0) {
                bits[length++] = digits[--count];
            }
        }
        bits[length] = '\0';
    }
    SystemParametersInfoA(SPI_SETDESKPATTERN, 0, look.patterned ? bits : (char *) NONE_TEXT,
                          SPIF_UPDATEINIFILE | SPIF_SENDWININICHANGE);
    WriteProfileStringA("Desktop", "TileWallpaper", tile);
    if (RegCreateKeyA(HKEY_CURRENT_USER, "Control Panel\\Desktop", &key) == ERROR_SUCCESS) {
        RegSetValueExA(key, "TileWallpaper", 0, REG_SZ, (const BYTE *) tile, 2);
        RegCloseKey(key);
    }
    SystemParametersInfoA(SPI_SETDESKWALLPAPER, 0,
                          look.wallpaper[0] != '\0' ? look.wallpaper : (char *) NONE_TEXT,
                          SPIF_UPDATEINIFILE | SPIF_SENDWININICHANGE);
}

BOOL WINAPI desk_background_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_INITDIALOG: {
        Background *background =
            (Background *) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(Background));

        if (background != 0) {
            SetWindowLongA(page, 8, (LONG) background);
            desk_current_look(&background->look);
            fill_patterns(page, &background->look);
            fill_wallpapers(page, &background->look);
            CheckRadioButton(page, ID_CENTER, ID_TILE,
                             background->look.tiled ? ID_TILE : ID_CENTER);
            show_choice(page);
            background->started = TRUE;
        }
        return TRUE;
    }
    case WM_COMMAND: {
        int id = LOWORD(wparam);
        int code = HIWORD(wparam);

        if ((id == ID_PATTERNS || id == ID_WALLPAPERS) && code == LBN_SELCHANGE) {
            changed(page);
            return TRUE;
        }
        if ((id == ID_TILE || id == ID_CENTER) && code == BN_CLICKED) {
            CheckRadioButton(page, ID_CENTER, ID_TILE, id);
            changed(page);
            return TRUE;
        }
        if (id == ID_BROWSE && code == BN_CLICKED) {
            browse(page);
            return TRUE;
        }
        return FALSE;
    }
    case WM_NOTIFY: {
        const NMHDR *header = (const NMHDR *) lparam;

        if (header->code == PSN_APPLY) {
            apply(page);
            SetWindowLongA(page, DWL_MSGRESULT, PSNRET_NOERROR);
            return TRUE;
        }
        return FALSE;
    }
    case WM_DESTROY: {
        HWND list = GetDlgItem(page, ID_WALLPAPERS);
        int count = (int) SendMessageA(list, 0x018BU /* LB_GETCOUNT */, 0, 0);

        for (int index = 0; index < count; index++) {
            void *path = (void *) SendMessageA(list, LB_GETITEMDATA, (WPARAM) index, 0);

            if (path != 0 && path != (void *) LB_ERR) {
                HeapFree(GetProcessHeap(), 0, path);
            }
        }
        HeapFree(GetProcessHeap(), 0, background_of(page));
        return FALSE;
    }
    }

    return FALSE;
}
