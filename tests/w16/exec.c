/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * WinExec from a 16-bit program (W1: Q101EXEC): a 16-bit child's instance,
 * its path, and its usage 1 until it ends; a 32-bit child's, its path empty
 * and its usage 0 at once, while it still runs; a missing file and a missing
 * path. And a 16-bit child given a tail past 126 characters, which starts
 * (PROVISIONAL: W3 saw one refused when a 32-bit program asked, and never
 * asked from 16-bit code).
 */
#include "kit.h"

#define TEN "aaaaaaaaaa"
#define TAIL_160 TEN TEN TEN TEN TEN TEN TEN TEN TEN TEN TEN TEN TEN TEN TEN TEN

const char w16_name[] = "W16EXEC";

int w16_main(void)
{
    static char path[140];
    HINSTANCE h;
    UINT usage;
    long tries;
    int n;

    h = WinExec("W16CHILD.EXE", SW_SHOWNORMAL);
    n = GetModuleFileName(h, path, sizeof(path));
    usage = GetModuleUsage(h);
    w16_line("child16");
    w16_dec("h_ok", h >= 32);
    w16_dec("len", n);
    w16_text("path", path);
    w16_dec("usage_running", usage);
    w16_flush();
    _lclose(_lcreat("C:\\W16\\OUT\\GO.TXT", 0));
    for (tries = 0; tries < 200000L && GetModuleUsage(h) != 0; tries++) {
        Yield();
    }
    w16_line("child16_ended");
    w16_dec("usage", GetModuleUsage(h));
    w16_flush();

    h = WinExec("W16CHILD.EXE " TAIL_160, SW_SHOWNORMAL);
    w16_line("tail16");
    w16_dec("h_ok", h >= 32);
    w16_flush();
    for (tries = 0; tries < 200000L && h >= 32 && GetModuleUsage(h) != 0; tries++) {
        Yield();
    }

    h = WinExec("C:\\W16\\WAIT32.EXE", SW_SHOWNORMAL);
    path[0] = 'x';
    path[1] = '\0';
    n = GetModuleFileName(h, path, sizeof(path));
    w16_line("child32");
    w16_dec("h_ok", h >= 32);
    w16_dec("len", n);
    w16_dec("usage", GetModuleUsage(h));
    w16_flush();
    _lclose(_lcreat("C:\\W16\\OUT\\GO32.TXT", 0));

    w16_line("errors");
    w16_dec("missing_file", WinExec("C:\\W16\\NONE.EXE", SW_SHOWNORMAL));
    w16_dec("missing_path", WinExec("C:\\NONE\\NONE.EXE", SW_SHOWNORMAL));
    w16_flush();
    return 27;
}
