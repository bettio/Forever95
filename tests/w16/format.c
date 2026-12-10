/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * wsprintf and wvsprintf as a 16-bit program calls them: numbers a word
 * unless 'l', strings far pointers, widths, padding, signs, hex, what
 * they answer.
 */
#include "kit.h"

const char w16_name[] = "W16FMT";

int w16_main(void)
{
    static char text[128];
    static int arguments[3] = {-5, 255, 42};
    int length;

    length = wsprintf(text, "%d|%u|%x|%X|%5d|%-4d|%05u", -7, 65535u, 0xBEEF, 0xBEEF, 12, 3, 42);
    w16_line("words");
    w16_text("text", text);
    w16_dec("length", length);
    w16_flush();
    length = wsprintf(text, "%ld|%lu|%lx|%#x", -70000L, 70000UL, 0x12345678UL, 0x1F);
    w16_line("longs");
    w16_text("text", text);
    w16_dec("length", length);
    w16_flush();
    length = wsprintf(text, "%s|%c|%.3s|%6s|%-6s|%%", (LPSTR) "far", 'Z', (LPSTR) "abcdef",
                      (LPSTR) "r", (LPSTR) "l");
    w16_line("strings");
    w16_text("text", text);
    w16_dec("length", length);
    w16_flush();
    length = wvsprintf(text, "%d %u %x", (LPSTR) arguments);
    w16_line("wvsprintf");
    w16_text("text", text);
    w16_dec("length", length);
    w16_flush();
    return 31;
}
