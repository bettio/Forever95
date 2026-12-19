/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SetCooperativeLevel's rules: the normal level with no window or a real
 * one, exclusive mode only full screen with a window and one owner, and the
 * flags that never go together.
 */

#include "host_test.h"

#include "ddraw_level.h"

#define NORMAL DDRAW_LEVEL_NORMAL
#define EXCLUSIVE (DDRAW_LEVEL_EXCLUSIVE | DDRAW_LEVEL_FULLSCREEN)

static void test_normal(void)
{
    host_expect_u32("no window", ddraw_level_check(NORMAL, false, false, false), DdrawLevelTaken);
    host_expect_u32("a window", ddraw_level_check(NORMAL, true, true, false), DdrawLevelTaken);
    host_expect_u32("not a window", ddraw_level_check(NORMAL, true, false, false),
                    DdrawLevelInvalid);
    host_expect_u32("while another is exclusive", ddraw_level_check(NORMAL, true, true, true),
                    DdrawLevelTaken);
    host_expect_u32("no window changes",
                    ddraw_level_check(NORMAL | DDRAW_LEVEL_NOWINDOWCHANGES, false, false, false),
                    DdrawLevelTaken);
    host_expect_u32("reboot",
                    ddraw_level_check(NORMAL | DDRAW_LEVEL_ALLOWREBOOT, true, true, false),
                    DdrawLevelTaken);
}

static void test_exclusive(void)
{
    host_expect_u32("full screen", ddraw_level_check(EXCLUSIVE, true, true, false),
                    DdrawLevelTaken);
    host_expect_u32("mode X",
                    ddraw_level_check(EXCLUSIVE | DDRAW_LEVEL_ALLOWMODEX, true, true, false),
                    DdrawLevelTaken);
    host_expect_u32("no window", ddraw_level_check(EXCLUSIVE, false, false, false),
                    DdrawLevelInvalid);
    host_expect_u32("not a window", ddraw_level_check(EXCLUSIVE, true, false, false),
                    DdrawLevelInvalid);
    host_expect_u32("held by another", ddraw_level_check(EXCLUSIVE, true, true, true),
                    DdrawLevelExclusiveHeld);
    host_expect_u32("not full screen", ddraw_level_check(DDRAW_LEVEL_EXCLUSIVE, true, true, false),
                    DdrawLevelInvalid);
}

static void test_together(void)
{
    host_expect_u32("no level", ddraw_level_check(0, true, true, false), DdrawLevelInvalid);
    host_expect_u32("full screen alone",
                    ddraw_level_check(DDRAW_LEVEL_FULLSCREEN, true, true, false),
                    DdrawLevelInvalid);
    host_expect_u32("both levels", ddraw_level_check(NORMAL | EXCLUSIVE, true, true, false),
                    DdrawLevelInvalid);
    host_expect_u32("normal full screen",
                    ddraw_level_check(NORMAL | DDRAW_LEVEL_FULLSCREEN, true, true, false),
                    DdrawLevelInvalid);
    host_expect_u32("mode X at normal",
                    ddraw_level_check(NORMAL | DDRAW_LEVEL_ALLOWMODEX, true, true, false),
                    DdrawLevelInvalid);
    host_expect_u32("a flag of no one's", ddraw_level_check(NORMAL | 0x20U, true, true, false),
                    DdrawLevelInvalid);
}

void test_ddraw_level(void)
{
    test_normal();
    test_exclusive();
    test_together();
}
