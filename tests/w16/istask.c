/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * IsTask: this program's task by its handle and by its selector, and what is
 * no task: nothing, a wild number, the program's instance and its module.
 */
#include "kit.h"

const char w16_name[] = "W16ISTSK";

int w16_main(void)
{
    HTASK task = GetCurrentTask();

    w16_line("task");
    w16_dec("own", IsTask(task) != 0);
    w16_dec("selector", IsTask((HTASK) ((WORD) task | 1)) != 0);
    w16_dec("null", IsTask(NULL) != 0);
    w16_dec("wild", IsTask((HTASK) 0x1234) != 0);
    w16_dec("instance", IsTask((HTASK) w16_init[5]) != 0);
    w16_dec("module", IsTask((HTASK) GetModuleHandle(w16_name)) != 0);
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
