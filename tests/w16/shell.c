/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SHELL's ShellAbout from a 16-bit program, imported by name as FreeCell
 * imports it: the about box, closed by its OK, and what it answers.
 */
#include "kit.h"

const char w16_name[] = "W16SHELL";

int FAR PASCAL ShellAbout(HWND hWnd, LPCSTR szApp, LPCSTR szOtherStuff, HICON hIcon);

int w16_main(void)
{
    int answer = ShellAbout(NULL, "W16SHELL", "A 16-bit program's about box", NULL);

    w16_line("about");
    w16_dec("answer", answer);
    w16_flush();
    return 22;
}
