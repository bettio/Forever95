/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A library's WEP that stops: W16WEP loads W16WEPL.DLL and returns. At the
 * task's end the library's WEP writes its line and calls an unbuilt entry,
 * which ends the task there with the host's 104h, the WEPs not run again.
 */
#include "kit.h"

const char w16_name[] = "W16WEP";

int w16_main(void)
{
    HINSTANCE h = LoadLibrary("W16WEPL.DLL");

    w16_line("loaded");
    w16_dec("h_ok", h >= (HINSTANCE) 32);
    w16_flush();
    return 16;
}
