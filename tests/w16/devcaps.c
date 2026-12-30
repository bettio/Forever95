/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * GetDeviceCaps: what the display says of itself, by every number that is
 * documented and does not depend on the driver's depth, for the screen and
 * for a bitmap's DC; and for no DC.
 */
#include "kit.h"

const char w16_name[] = "W16CAPS";

static void caps(const char *tag, HDC dc)
{
    w16_line(tag);
    w16_dec("technology", GetDeviceCaps(dc, TECHNOLOGY));
    w16_dec("planes", GetDeviceCaps(dc, PLANES));
    w16_hex("curves", (WORD) GetDeviceCaps(dc, CURVECAPS), 4);
    w16_hex("lines", (WORD) GetDeviceCaps(dc, LINECAPS), 4);
    w16_hex("polygons", (WORD) GetDeviceCaps(dc, POLYGONALCAPS), 4);
    w16_hex("text", (WORD) GetDeviceCaps(dc, TEXTCAPS), 4);
    w16_flush();
    w16_line(tag);
    w16_dec("clip", GetDeviceCaps(dc, CLIPCAPS));
    w16_dec("aspect_x", GetDeviceCaps(dc, ASPECTX));
    w16_dec("aspect_y", GetDeviceCaps(dc, ASPECTY));
    w16_dec("aspect_xy", GetDeviceCaps(dc, ASPECTXY));
    w16_dec("inch_x", GetDeviceCaps(dc, LOGPIXELSX));
    w16_dec("inch_y", GetDeviceCaps(dc, LOGPIXELSY));
    w16_dec("palette", GetDeviceCaps(dc, SIZEPALETTE));
    w16_flush();
    w16_line(tag);
    w16_dec("brushes", GetDeviceCaps(dc, NUMBRUSHES));
    w16_dec("pens", GetDeviceCaps(dc, NUMPENS));
    w16_dec("colors", GetDeviceCaps(dc, NUMCOLORS));
    w16_hex("raster", (WORD) GetDeviceCaps(dc, RASTERCAPS), 4);
    w16_dec("past", GetDeviceCaps(dc, 110));
    w16_flush();
}

int w16_main(void)
{
    HDC screen = GetDC(NULL);
    HDC memory = CreateCompatibleDC(screen);

    caps("screen", screen);
    caps("memory", memory);
    caps("none", NULL);
    DeleteDC(memory);
    ReleaseDC(NULL, screen);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
