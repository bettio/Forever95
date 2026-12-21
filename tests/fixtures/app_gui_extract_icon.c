/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The icon extractor: SHELL.EXE's icon taken from its file, as a shell
 * takes another program's (ADR-189): counted, taken by its place at
 * SM_CXICON's size, and both sizes at once; numbers it does not have; a name that is no
 * program, a module that is not one (a text file), and a place past the last. It reports in
 * its exit status (ADR-029).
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

__declspec(dllimport) void *__stdcall ExtractIconA(void *hInst, const char *lpszExeFileName,
                                                  unsigned int nIconIndex);
__declspec(dllimport) unsigned int __stdcall ExtractIconExA(const char *lpszFile, int nIconIndex,
                                                           void **phiconLarge, void **phiconSmall,
                                                           unsigned int nIcons);
__declspec(dllimport) int __stdcall GetIconInfo(void *hIcon, ICONINFO *piconinfo);
__declspec(dllimport) int __stdcall DestroyIcon(void *hIcon);
__declspec(dllimport) int __stdcall GetObjectA(void *h, int c, void *pv);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);

void mainCRTStartup(void);

/* The icon's colour picture is @p size square, and it is let go. */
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
    DeleteObject(info.hbmColor);
    DeleteObject(info.hbmMask);

    return fits && DestroyIcon(icon);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *large = 0;
    void *small = 0;

    /* SHELL.EXE's fourteen groups: its own, the desktop's three, the Start menu's and the Control Panel's. */
    if (ExtractIconA(0, "SHELL.EXE", (unsigned int) -1) == (void *) 14 &&
        ExtractIconExA("SHELL.EXE", -1, 0, 0, 0) == 14) {
        checks |= APP_EXTRACT_COUNT;
    }
    /* By its place, bare or in the root of C:, as CreateProcessA finds a program. */
    if (sized(ExtractIconA(0, "SHELL.EXE", 0), 32) &&
        sized(ExtractIconA(0, "C:\\SHELL.EXE", 0), 32)) {
        checks |= APP_EXTRACT_FIRST;
    }
    /*
     * Below -1 an index is a group's number, which -1, the count, cannot
     * name: SHELL.EXE's groups are 1 to 14, so 2 gives one and 15 and 16 none.
     */
    if (sized(ExtractIconA(0, "SHELL.EXE", (unsigned int) -2L), 32) &&
        ExtractIconA(0, "SHELL.EXE", (unsigned int) -15L) == 0 &&
        ExtractIconA(0, "SHELL.EXE", (unsigned int) -16L) == 0 &&
        ExtractIconExA("SHELL.EXE", -15, &large, &small, 1) == 0) {
        checks |= APP_EXTRACT_NUMBERED;
    }
    if (ExtractIconExA("SHELL.EXE", 0, &large, &small, 1) == 1 && sized(large, 32) &&
        sized(small, 16)) {
        checks |= APP_EXTRACT_BOTH;
    }
    if (ExtractIconA(0, "NOWHERE.EXE", 0) == 0 && ExtractIconExA("NOWHERE.EXE", -1, 0, 0, 0) == 0 &&
        ExtractIconA(0, "SHELL.TXT", 0) == (void *) 1 && ExtractIconA(0, "SHELL.EXE", 14) == 0) {
        checks |= APP_EXTRACT_NONE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
