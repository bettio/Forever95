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
 * What DDRAW.DLL asks the system about the screen, all of it here
 * (ADR-483): the mode the display is in and the sizes it can take. Setting a
 * mode and giving the desktop its own back come with exclusive mode's
 * screen, through the same seam.
 */

#include "directdraw.h"

#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define BITSPIXEL 12
#define PLANES 14

/* Windows 95's DEVMODEA: its size, and where the screen's is. */
#define DEVMODE_BYTES 148
#define DEVMODE_WIDTH_AT 108
#define DEVMODE_HEIGHT_AT 112

/* As many sizes as a mode list holds, two depths each. */
#define SIZES_MAX (DDRAW_MODES_MAX / 2U)

static DWORD read32(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8) | ((DWORD) at[2] << 16) | ((DWORD) at[3] << 24);
}

void directdraw_display_mode(DdrawMode *mode)
{
    HDC screen = GetDC(NULL);

    mode->width = (uint32_t) GetSystemMetrics(SM_CXSCREEN);
    mode->height = (uint32_t) GetSystemMetrics(SM_CYSCREEN);
    mode->bits = 32;
    mode->refresh = 0;
    if (screen != NULL) {
        mode->bits = (uint32_t) (GetDeviceCaps(screen, BITSPIXEL) * GetDeviceCaps(screen, PLANES));
        ReleaseDC(NULL, screen);
    }
}

/* The sizes USER32 lists for the display, or the screen's own when it lists none. */
uint32_t directdraw_display_modes(DdrawMode *modes, uint32_t capacity)
{
    uint32_t widths[SIZES_MAX];
    uint32_t heights[SIZES_MAX];
    BYTE devmode[DEVMODE_BYTES];
    uint32_t sizes = 0;

    for (DWORD index = 0; sizes < SIZES_MAX; index++) {
        if (!EnumDisplaySettingsA(NULL, index, devmode)) {
            break;
        }
        widths[sizes] = read32(devmode + DEVMODE_WIDTH_AT);
        heights[sizes] = read32(devmode + DEVMODE_HEIGHT_AT);
        sizes++;
    }
    if (sizes == 0) {
        DdrawMode current;

        directdraw_display_mode(&current);
        widths[0] = current.width;
        heights[0] = current.height;
        sizes = 1;
    }
    return ddraw_modes_list(widths, heights, sizes, modes, capacity);
}
