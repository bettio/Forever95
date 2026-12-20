/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The icons of a 16-bit module's file, as a shell takes them (ADR-515):
 * C:\W16ICONS.EXE's two groups, the named SUN (demo.icon) and 7 (res.icon),
 * counted, taken by their places in the module's resource table and by
 * number, at both sizes, and through SHGetFileInfoA; each picture drawn on
 * white and told apart by two pixels its art decides, a corner the screen
 * shows through and its middle. A module with no icon (C:\W16HELLO.EXE)
 * counts none. It reports in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    int fIcon;
    unsigned long xHotspot;
    unsigned long yHotspot;
    void *hbmMask;
    void *hbmColor;
} ICONINFO;

typedef struct
{
    long bmType;
    long bmWidth;
    long bmHeight;
    long bmWidthBytes;
    unsigned short bmPlanes;
    unsigned short bmBitsPixel;
    void *bmBits;
} BITMAP;

typedef struct
{
    void *hIcon;
    int iIcon;
    unsigned long dwAttributes;
    char szDisplayName[260];
    char szTypeName[80];
} SHFILEINFOA;

__declspec(dllimport) void *__stdcall ExtractIconA(void *hInst, const char *lpszExeFileName,
                                                  unsigned int nIconIndex);
__declspec(dllimport) unsigned int __stdcall ExtractIconExA(const char *lpszFile, int nIconIndex,
                                                           void **phiconLarge, void **phiconSmall,
                                                           unsigned int nIcons);
__declspec(dllimport) unsigned long __stdcall SHGetFileInfoA(const char *pszPath,
                                                            unsigned long dwFileAttributes,
                                                            SHFILEINFOA *psfi,
                                                            unsigned int cbFileInfo,
                                                            unsigned int uFlags);
__declspec(dllimport) int __stdcall GetIconInfo(void *hIcon, ICONINFO *piconinfo);
__declspec(dllimport) int __stdcall DestroyIcon(void *hIcon);
__declspec(dllimport) int __stdcall DrawIconEx(void *hdc, int xLeft, int yTop, void *hIcon,
                                              int cxWidth, int cyWidth, unsigned int istepIfAniCur,
                                              void *hbrFlickerFreeDraw, unsigned int diFlags);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall GetObjectA(void *h, int c, void *pv);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int x, int y, int w, int h,
                                          unsigned long rop);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);

#define ICONS "C:\\W16ICONS.EXE"
#define NO_ICONS "C:\\W16HELLO.EXE"
#define DI_NORMAL 0x0003U
#define WHITENESS 0x00FF0062UL
#define SHGFI_ICON 0x0100U
#define WHITE 0x00FFFFFFUL
#define BLUE 0x00FF0000UL
#define YELLOW 0x0000FFFFUL
/* The pictures this module holds, as picture_of tells them apart. */
#define NO_PICTURE 0
#define RES_PICTURE 1
#define DEMO_PICTURE 2

void mainCRTStartup(void);

/*
 * Which picture @p icon shows, drawn at @p size on white: res.icon's (blue in
 * its middle), demo.icon's (yellow there), or neither. Both leave their
 * corner to the screen.
 */
static int picture_of(void *icon, int size)
{
    void *screen = GetDC(0);
    void *dc = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, size, size);
    void *old = SelectObject(dc, bitmap);
    int picture = NO_PICTURE;

    (void) PatBlt(dc, 0, 0, size, size, WHITENESS);
    if (icon != 0 && DrawIconEx(dc, 0, 0, icon, size, size, 0, 0, DI_NORMAL) &&
        GetPixel(dc, 0, 0) == WHITE) {
        unsigned long middle = GetPixel(dc, size / 2, size / 2);

        picture = middle == BLUE ? RES_PICTURE : middle == YELLOW ? DEMO_PICTURE : NO_PICTURE;
    }
    (void) SelectObject(dc, old);
    (void) DeleteObject(bitmap);
    (void) DeleteDC(dc);
    (void) ReleaseDC(0, screen);

    return picture;
}

/* The icon's colour picture is @p size square. */
static int sized(void *icon, long size)
{
    ICONINFO info;
    BITMAP picture;
    int fits;

    if (icon == 0 || !GetIconInfo(icon, &info)) {
        return 0;
    }
    fits = info.fIcon && GetObjectA(info.hbmColor, sizeof(picture), &picture) &&
           picture.bmWidth == size && picture.bmHeight == size;
    (void) DeleteObject(info.hbmColor);
    (void) DeleteObject(info.hbmMask);

    return fits;
}

/* The picture an icon shows at @p size, if it is that size; the icon let go. */
static int taken(void *icon, long size)
{
    int picture = sized(icon, size) ? picture_of(icon, (int) size) : NO_PICTURE;

    if (icon != 0) {
        (void) DestroyIcon(icon);
    }

    return picture;
}

void mainCRTStartup(void)
{
    static SHFILEINFOA info;
    unsigned long checks = 0;
    void *large[2] = {0, 0};
    void *small[2] = {0, 0};
    int first = taken(ExtractIconA(0, ICONS, 0), 32);
    int second = taken(ExtractIconA(0, ICONS, 1), 32);

    if (ExtractIconA(0, ICONS, (unsigned int) -1) == (void *) 2 &&
        ExtractIconExA(ICONS, -1, 0, 0, 0) == 2) {
        checks |= APP_W16_EXTRACT_COUNT;
    }
    /* By its place in the table, whichever order the linker wrote them in; none past them. */
    if (first != NO_PICTURE && second != NO_PICTURE && first != second &&
        ExtractIconA(0, ICONS, 2) == 0) {
        checks |= APP_W16_EXTRACT_PLACES;
    }
    /* Below -1 an index is a group's number: 7 is res.icon's, and there is no 8. */
    if (taken(ExtractIconA(0, ICONS, (unsigned int) -7L), 32) == RES_PICTURE &&
        ExtractIconA(0, ICONS, (unsigned int) -8L) == 0) {
        checks |= APP_W16_EXTRACT_NUMBERED;
    }
    if (ExtractIconExA(ICONS, 0, large, small, 2) == 2 && taken(large[0], 32) == first &&
        taken(large[1], 32) == second && taken(small[0], 16) == first &&
        taken(small[1], 16) == second) {
        checks |= APP_W16_EXTRACT_BOTH;
    }
    if (SHGetFileInfoA(ICONS, 0, &info, sizeof(info), SHGFI_ICON) != 0 && first != NO_PICTURE &&
        taken(info.hIcon, 32) == first) {
        checks |= APP_W16_EXTRACT_FILE_INFO;
    }
    if (ExtractIconA(0, NO_ICONS, (unsigned int) -1) == 0 && ExtractIconA(0, NO_ICONS, 0) == 0 &&
        ExtractIconExA(NO_ICONS, 0, large, 0, 1) == 0) {
        checks |= APP_W16_EXTRACT_NONE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
