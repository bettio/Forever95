/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's and KEYBOARD's calls that need no window: AnsiNext and AnsiPrev,
 * AnsiUpper of a string and of a character, AnsiLowerBuff, lstrcmp and
 * lstrcmpi, OEM and ANSI text, the screen's width, a registered message
 * whatever its case, the tick count, and a message to HWND_BROADCAST.
 */
#include "kit.h"

const char w16_name[] = "W16USER";

int w16_main(void)
{
    static char text[] = "abc";
    static char buffer[] = "XYZ";
    static char oem[] = "\x82";
    static char ansi[] = "\xE9";
    LPSTR at = text;
    UINT first;
    UINT second;

    w16_line("ansinext");
    w16_dec("on", AnsiNext(at) == at + 1);
    w16_dec("at_end", AnsiNext(at + 3) == at + 3);
    w16_dec("prev", AnsiPrev(at, at + 2) == at + 1);
    w16_dec("prev_start", AnsiPrev(at, at) == at);
    w16_flush();
    AnsiUpper(text);
    w16_line("case");
    w16_text("upper", text);
    w16_hex("char", LOWORD((DWORD) AnsiUpper((LPSTR) MAKELP(0, 'q'))), 4);
    w16_dec("lowerbuff", AnsiLowerBuff(buffer, 2));
    w16_text("buffer", buffer);
    w16_flush();
    w16_line("compare");
    w16_dec("less", lstrcmp("abc", "abd") < 0);
    w16_dec("same_ignoring_case", lstrcmpi("ABC", "abc") == 0);
    w16_flush();
    OemToAnsi(oem, oem);
    AnsiToOem(ansi, ansi);
    w16_line("codepage");
    w16_hex("oem82_to_ansi", (BYTE) oem[0], 2);
    w16_hex("ansiE9_to_oem", (BYTE) ansi[0], 2);
    w16_flush();
    first = RegisterWindowMessage("W16HelloMessage");
    second = RegisterWindowMessage("w16hellomessage");
    w16_line("user");
    w16_dec("screen_width", GetSystemMetrics(SM_CXSCREEN));
    w16_dec("message_registered", first >= 0xC000 && first == second);
    w16_dec("ticks", GetTickCount() != 0);
    w16_dec("broadcast", (int) SendMessage((HWND) 0xFFFF, first, 0, 0L));
    w16_flush();
    return 30;
}
