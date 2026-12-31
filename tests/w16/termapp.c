/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * TOOLHELP's TerminateApp: the program ends itself, with no box and without a
 * return, whatever it has open; its exit code is FFh.
 */
#include "kit.h"
#include <toolhelp.h>

const char w16_name[] = "W16TERM";

int w16_main(void)
{
    w16_line("before");
    w16_dec("task", IsTask(GetCurrentTask()) != 0);
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();
    TerminateApp(GetCurrentTask(), NO_UAE_BOX);
    w16_line("after");
    w16_flush();

    return 0;
}
