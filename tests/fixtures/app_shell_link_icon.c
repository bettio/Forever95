/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A shortcut's picture (Q85SHL2): SHGetFileInfoA answers for C:\LINKS\Readme.lnk
 * the icon of the document it points to with SHELL32's arrow laid over its
 * bottom left corner, and SHGFI_LINKOVERLAY lays the arrow over the
 * document's own icon the same way. A link to a program is the program's
 * picture with the arrow, not a document's. Each icon is drawn on a filled
 * square and read back pixel by pixel.
 */

#include "app_checks.h"

#define SHGFI_ICON 0x00000100U
#define SHGFI_LINKOVERLAY 0x00008000U
#define SIDE 32
#define BACKGROUND 0x00808000UL

typedef struct
{
    void *hIcon;
    int iIcon;
    unsigned long dwAttributes;
    char szDisplayName[260];
    char szTypeName[80];
} SHFILEINFOA;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) unsigned long __stdcall SHGetFileInfoA(const char *pszPath,
                                                            unsigned long dwFileAttributes,
                                                            SHFILEINFOA *psfi,
                                                            unsigned int cbFileInfo,
                                                            unsigned int uFlags);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall DrawIcon(void *hDC, int X, int Y, void *hIcon);
__declspec(dllimport) int __stdcall DestroyIcon(void *hIcon);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);

static unsigned long pixels[5][SIDE * SIDE];

/* The icon of @p path, with @p flags, drawn on the background and read back into @p out. */
static int drawn(const char *path, unsigned int flags, unsigned long *out)
{
    SHFILEINFOA info;
    void *screen = GetDC(0);
    void *memory = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, SIDE, SIDE);
    void *brush = CreateSolidBrush(BACKGROUND);
    void *old = SelectObject(memory, bitmap);
    RECT square = {0, 0, SIDE, SIDE};
    int made;

    info.hIcon = 0;
    made = SHGetFileInfoA(path, 0, &info, sizeof(info), SHGFI_ICON | flags) != 0 &&
               info.hIcon != 0;

    FillRect(memory, &square, brush);
    if (made) {
        DrawIcon(memory, 0, 0, info.hIcon);
        DestroyIcon(info.hIcon);
    }
    for (int y = 0; y < SIDE; y++) {
        for (int x = 0; x < SIDE; x++) {
            out[y * SIDE + x] = GetPixel(memory, x, y);
        }
    }
    SelectObject(memory, old);
    DeleteObject(bitmap);
    DeleteObject(brush);
    DeleteDC(memory);
    ReleaseDC(0, screen);

    return made;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    int link = drawn("C:\\LINKS\\Readme.lnk", 0, pixels[0]);
    int document = drawn("C:\\LINKS\\README.TXT", 0, pixels[1]);
    int overlaid = drawn("C:\\LINKS\\README.TXT", SHGFI_LINKOVERLAY, pixels[2]);
    int tool_link = drawn("C:\\LINKS\\Tool.lnk", 0, pixels[3]);
    int tool = drawn("C:\\LINKS\\TOOL.EXE", SHGFI_LINKOVERLAY, pixels[4]);
    int tool_same = 1;
    int tool_differs = 0;
    int same_above = 1;
    int arrow_differs = 0;
    int flag_same = 1;

    /* Above the arrow's square the link is the document; in it they differ. */
    for (int y = 0; y < SIDE; y++) {
        for (int x = 0; x < SIDE; x++) {
            unsigned long here = pixels[0][y * SIDE + x];

            if (y < SIDE - 12 || x > 12) {
                same_above = same_above && here == pixels[1][y * SIDE + x];
            } else if (here != pixels[1][y * SIDE + x]) {
                arrow_differs = 1;
            }
            flag_same = flag_same && here == pixels[2][y * SIDE + x];
            tool_same = tool_same && pixels[3][y * SIDE + x] == pixels[4][y * SIDE + x];
            tool_differs = tool_differs || pixels[3][y * SIDE + x] != here;
        }
    }
    if (link && document && same_above && arrow_differs) {
        checks |= APP_SHELL_LINK_ICON_PICTURE;
    }
    /* The document's own icon with SHGFI_LINKOVERLAY: the link's, arrow and all. */
    if (link && overlaid && flag_same && arrow_differs) {
        checks |= APP_SHELL_LINK_ICON_FLAG;
    }

    if (tool_link && tool && tool_same && tool_differs) {
        checks |= APP_SHELL_LINK_ICON_TARGET;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
