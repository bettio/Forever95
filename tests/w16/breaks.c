/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What ends a line for DrawText: a CR, an LF, and either with the other after
 * it, as one end; the same two again are another.
 */
#include "kit.h"

const char w16_name[] = "W16BREAK";

int w16_main(void)
{
    static const char *const texts[] = {"a\r\nb",  "a\n\rb",     "a\rb",       "a\nb",  "a\r\r\nb",
                                        "a\n\nb", "a\r\n\r\nb", "a\n\r\n\rb", "a\n\r", "a\n\r\nb"};
    static const char *const names[] = {"cr_lf",   "lf_cr",       "cr",          "lf",       "cr_cr_lf",
                                        "lf_lf", "cr_lf_twice", "lf_cr_twice", "at_the_end", "lf_cr_lf"};
    HDC screen = GetDC(NULL);
    HDC hdc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 60, 100);
    HBITMAP was = SelectObject(hdc, bitmap);
    int index;

    for (index = 0; index < sizeof(texts) / sizeof(texts[0]); index++) {
        RECT rc;
        int lowest;

        PatBlt(hdc, 0, 0, 60, 100, WHITENESS);
        SetRect(&rc, 0, 0, 60, 100);
        w16_line("text");
        w16_text("ends", names[index]);
        w16_dec("height", DrawText(hdc, texts[index], -1, &rc, DT_CALCRECT));
        w16_dec("bottom", rc.bottom);
        SetRect(&rc, 0, 0, 60, 100);
        w16_dec("drawn", DrawText(hdc, texts[index], lstrlen(texts[index]), &rc, DT_LEFT));
        for (lowest = 99; lowest > 0; lowest--) {
            int found = 0;
            int x;

            for (x = 0; x < 10; x++) {
                found |= GetPixel(hdc, x, lowest) == 0L;
            }
            if (found) {
                break;
            }
        }
        w16_dec("lowest", lowest);
        w16_flush();
    }
    SelectObject(hdc, was);
    DeleteObject(bitmap);
    DeleteDC(hdc);
    ReleaseDC(NULL, screen);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
