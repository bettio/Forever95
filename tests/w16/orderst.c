/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* Libraries that need libraries, imported by the program: in which order they were started. */
#include "kit.h"

const char w16_name[] = "W16ORDST";

void FAR PASCAL W16OrdTold(LPCSTR program, LPSTR out);
void FAR PASCAL W16OrdA(void);

int w16_main(void)
{
    char order[40];

    W16OrdTold(w16_name, order);
    w16_line("static");
    w16_text("order", order);
    w16_dec("a", GetModuleUsage(GetModuleHandle("W16ORDA")));
    w16_dec("b", GetModuleUsage(GetModuleHandle("W16ORDB")));
    w16_dec("c", GetModuleUsage(GetModuleHandle("W16ORDC")));
    w16_dec("r", GetModuleUsage(GetModuleHandle("W16ORDR")));
    w16_flush();
    W16OrdA();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
