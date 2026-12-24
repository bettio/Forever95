/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The size of the screen while a picture has all of it. Windows 95 gave a DOS
 * program's picture the whole screen by the mode the program asked for. The
 * driver here has one depth, and lists sizes: the smallest that holds the
 * picture makes it as large as can be with every pixel the same size. As
 * CDS_FULLSCREEN has it, the other windows stay where they are, and find the
 * old size again afterwards.
 */
#include "dosview.h"

/* DEVMODEA as Windows 95 lays it out: its size, and where the display's fields are. */
#define DEVMODE_BYTES 148
#define DEVMODE_SIZE_AT 36
#define DEVMODE_FIELDS_AT 40
#define DEVMODE_BITS_AT 104
#define DEVMODE_WIDTH_AT 108
#define DEVMODE_HEIGHT_AT 112
#define DM_PELSWIDTH 0x00080000UL
#define DM_PELSHEIGHT 0x00100000UL
#define TRUE_COLOUR 32UL

#define CDS_FULLSCREEN 0x00000004UL
#define DISP_CHANGE_SUCCESSFUL 0L

__declspec(dllimport) BOOL WINAPI EnumDisplaySettingsA(const char *lpszDeviceName, DWORD iModeNum,
                                                       void *lpDevMode);
__declspec(dllimport) LONG WINAPI ChangeDisplaySettingsA(void *lpDevMode, DWORD dwFlags);

/* A mode, in whole double words, as its fields are read; static, for no C runtime zeroes it. */
static DWORD mode[DEVMODE_BYTES / sizeof(DWORD)];

/* The screen's own size, while it has another. */
static int own_width;
static int own_height;

static DWORD *field(int at)
{
    return &mode[at / (int) sizeof(DWORD)];
}

static BOOL set_size(int width, int height)
{
    *field(DEVMODE_SIZE_AT) = DEVMODE_BYTES;
    *field(DEVMODE_FIELDS_AT) = DM_PELSWIDTH | DM_PELSHEIGHT;
    *field(DEVMODE_WIDTH_AT) = (DWORD) width;
    *field(DEVMODE_HEIGHT_AT) = (DWORD) height;

    return ChangeDisplaySettingsA(mode, CDS_FULLSCREEN) == DISP_CHANGE_SUCCESSFUL;
}

/* The listed size with the fewest pixels that holds @p width by @p height; FALSE for none. */
static BOOL smallest_for(int width, int height, int *width_out, int *height_out)
{
    BOOL found = FALSE;

    for (DWORD index = 0; EnumDisplaySettingsA(0, index, mode); index++) {
        int across = (int) *field(DEVMODE_WIDTH_AT);
        int down = (int) *field(DEVMODE_HEIGHT_AT);

        if (*field(DEVMODE_BITS_AT) == TRUE_COLOUR && across >= width && down >= height &&
            (!found || across * down < *width_out * *height_out)) {
            *width_out = across;
            *height_out = down;
            found = TRUE;
        }
    }

    return found;
}

/* A screen whose driver lists no such size keeps its own: a picture too large for it is cut. */
void screen_take(int width, int height)
{
    int now_width = GetSystemMetrics(SM_CXSCREEN);
    int now_height = GetSystemMetrics(SM_CYSCREEN);
    int new_width = 0;
    int new_height = 0;

    if (!smallest_for(width, height, &new_width, &new_height) ||
        (new_width == now_width && new_height == now_height)) {
        return;
    }
    if (set_size(new_width, new_height) && own_width == 0) {
        own_width = now_width;
        own_height = now_height;
    }
}

void screen_give_back(void)
{
    if (own_width != 0) {
        (void) set_size(own_width, own_height);
        own_width = 0;
        own_height = 0;
    }
}
