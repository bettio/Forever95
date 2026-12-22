/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * A volume's lock against Windows 95's: who gets one, in the order Q111VW2W
 * asked for them, what it answers when it is given back, and what it leaves
 * its owner and another program at each level (Q111LOCK, Q111LV0 to Q111LV4,
 * and Microsoft's table for levels 2 and 3).
 */

#include "host_test.h"

#include <string.h>

#include "volume_lock.h"

#define OWNER 7U
#define OTHER 9U

static VolumeLock lock;

static void start(void)
{
    memset(&lock, 0, sizeof(lock));
}

/* Taken by the owner with no file open; the level after, as 70h tells it. */
static bool take(uint32_t level, uint32_t permissions)
{
    return volume_lock_take(&lock, OWNER, level, permissions, false);
}

static uint32_t left_after_giving(void)
{
    return volume_lock_give(&lock, OWNER) ? volume_lock_level(&lock) : 0xDEADU;
}

/* Q111VW2W's phases, line by line. */
static void check_order(void)
{
    start();
    host_expect_u32("no lock, no level", volume_lock_level(&lock), VOLUME_LOCK_NO_LEVEL);
    host_expect("level 0", take(0, 0));
    host_expect_u32("is level 0", volume_lock_level(&lock), 0);
    host_expect_u32("and leaves none", left_after_giving(), VOLUME_LOCK_NO_LEVEL);

    host_expect("levels 1, 2 and 3 in order", take(1, 0) && take(2, 0) && take(3, 0));
    host_expect_u32("are level 3", volume_lock_level(&lock), 3);
    host_expect("there is no fourth", !take(4, 0));
    host_expect_u32("3 leaves 2", left_after_giving(), 2);
    host_expect_u32("2 leaves 1", left_after_giving(), 1);
    host_expect_u32("1 leaves none", left_after_giving(), VOLUME_LOCK_NO_LEVEL);
    host_expect("one too many is refused", !volume_lock_give(&lock, OWNER));

    host_expect("not level 2 first", !take(2, 0));
    host_expect("nor level 3", !take(3, 0));
    host_expect("nor level 4", !take(4, 0));
    host_expect_u32("and nothing is locked", volume_lock_level(&lock), VOLUME_LOCK_NO_LEVEL);

    host_expect("level 1 once", take(1, 0) && !take(1, 0));
    host_expect("not 3 over 1", !take(3, 0));
    host_expect("nor 0 over 1", !take(0, 0) && !take(0, VOLUME_LOCK_FORMATTING));
    host_expect_u32("one lock to give back", left_after_giving(), VOLUME_LOCK_NO_LEVEL);

    host_expect("not 1 over 0", take(0, 0) && !take(1, 0));
    host_expect("nor 0 twice with no permission", !take(0, 0));
    host_expect_u32("still level 0", volume_lock_level(&lock), 0);
    host_expect_u32("given back once", left_after_giving(), VOLUME_LOCK_NO_LEVEL);
}

static void check_permissions(void)
{
    for (uint32_t permissions = 0; permissions <= 4; permissions++) {
        start();
        host_expect("level 1 with any permission", take(1, permissions));
        host_expect_u32("keeps two bits of it", volume_lock_permissions(&lock), permissions & 3U);
    }

    start();
    host_expect("not the formatting lock first", !take(0, VOLUME_LOCK_FORMATTING));
    host_expect("but over level 0", take(0, 0) && take(0, VOLUME_LOCK_FORMATTING));
    host_expect_u32("still level 0", volume_lock_level(&lock), 0);
    host_expect_u32("for formatting", volume_lock_permissions(&lock), VOLUME_LOCK_FORMATTING);
    host_expect("not a third time", !take(0, VOLUME_LOCK_FORMATTING));
    host_expect_u32("the first back leaves level 0", left_after_giving(), 0);
    host_expect_u32("with no permission", volume_lock_permissions(&lock), 0);
    host_expect("which formats no more", !volume_lock_formatting(&lock));
    host_expect_u32("the second leaves none", left_after_giving(), VOLUME_LOCK_NO_LEVEL);
}

static void check_others(void)
{
    uint32_t changed = 0xEE;

    start();
    host_expect("no level 0 over an open file", !volume_lock_take(&lock, OWNER, 0, 0, true));
    host_expect("but level 1", volume_lock_take(&lock, OWNER, 1, 0, true));
    host_expect("one program at a time", !volume_lock_take(&lock, OTHER, 1, 0, false) &&
                                             !volume_lock_take(&lock, OTHER, 2, 0, false) &&
                                             !volume_lock_take(&lock, OTHER, 0, 0, false));
    host_expect("another cannot give it back", !volume_lock_give(&lock, OTHER));
    host_expect("nor ask its flag", !volume_lock_flag(&lock, OTHER, &changed) && changed == 0xEE);
    host_expect_u32("it is as it was", volume_lock_level(&lock), 1);
    host_expect("its owner's flag", volume_lock_flag(&lock, OWNER, &changed) && changed == 0);
    host_expect_u32("given back", left_after_giving(), VOLUME_LOCK_NO_LEVEL);
    host_expect("no lock, no flag", !volume_lock_flag(&lock, OWNER, &changed));
    host_expect("then another may", volume_lock_take(&lock, OTHER, 1, 0, false));
}

/* Q111LOCK lockflag: 2, 3, 0 and 1 at level 1's permissions 0 to 3, and 0 when asked again. */
static void check_flag(void)
{
    uint32_t changed;

    start();
    (void) take(1, VOLUME_LOCK_WRITES);
    volume_lock_used(&lock, OWNER, VolumeLockUseWrite);
    host_expect("the owner's write is no change",
                volume_lock_flag(&lock, OWNER, &changed) && changed == 0);
    volume_lock_used(&lock, OTHER, VolumeLockUseRead);
    host_expect("nor another's read", volume_lock_flag(&lock, OWNER, &changed) && changed == 0);
    volume_lock_used(&lock, OTHER, VolumeLockUseMap);
    host_expect("its mapping is",
                volume_lock_flag(&lock, OWNER, &changed) && changed == VOLUME_LOCK_MAPPED);
    volume_lock_used(&lock, OTHER, VolumeLockUseWrite);
    volume_lock_used(&lock, OTHER, VolumeLockUseMap);
    host_expect("and both", volume_lock_flag(&lock, OWNER, &changed) && changed == 3);
    host_expect("asked, it forgets", volume_lock_flag(&lock, OWNER, &changed) && changed == 0);
    volume_lock_used(&lock, OTHER, VolumeLockUseWrite);
    (void) volume_lock_give(&lock, OWNER);
    (void) take(1, 0);
    host_expect("a new lock starts anew", volume_lock_flag(&lock, OWNER, &changed) && changed == 0);
}

typedef struct
{
    const char *what;
    uint32_t level;
    uint32_t permissions;
    /* To another program: a read, a write, a mapping, a raw read; then its owner's mapping. */
    volume_lock_verdict_t others[4];
    volume_lock_verdict_t owner_maps;
} Rule;

#define ALLOWS VolumeLockAllows
#define HOLDS VolumeLockHolds
#define ALL VolumeLockRefusesAll
#define WRITE VolumeLockRefusesWrite
#define MAP VolumeLockRefusesMap

static const Rule rules[] = {
    {"level 0", 0, 0, {ALL, ALL, ALL, ALL}, ALLOWS},
    {"level 1", 1, 0, {ALLOWS, WRITE, ALLOWS, ALLOWS}, ALLOWS},
    {"level 1, writes", 1, 1, {ALLOWS, ALLOWS, ALLOWS, ALLOWS}, ALLOWS},
    {"level 1, no mapping", 1, 2, {ALLOWS, WRITE, MAP, ALLOWS}, MAP},
    {"level 1, writes, no mapping", 1, 3, {ALLOWS, ALLOWS, MAP, ALLOWS}, MAP},
    {"level 2", 2, 0, {ALLOWS, WRITE, ALLOWS, ALLOWS}, ALLOWS},
    {"level 2, writes", 2, 1, {ALLOWS, HOLDS, ALLOWS, ALLOWS}, ALLOWS},
    {"level 2, no mapping", 2, 2, {ALLOWS, WRITE, MAP, ALLOWS}, MAP},
    {"level 3", 3, 0, {HOLDS, WRITE, HOLDS, HOLDS}, ALLOWS},
    {"level 3, writes", 3, 1, {HOLDS, HOLDS, HOLDS, HOLDS}, ALLOWS},
    {"level 3, no mapping", 3, 2, {HOLDS, WRITE, MAP, HOLDS}, MAP},
};

static void check_rules(void)
{
    static const volume_lock_use_t uses[] = {VolumeLockUseRead, VolumeLockUseWrite,
                                             VolumeLockUseMap, VolumeLockUseRawRead};

    for (size_t i = 0; i < sizeof(rules) / sizeof(rules[0]); i++) {
        const Rule *rule = &rules[i];
        bool right = true;

        start();
        if (rule->level == 0) {
            (void) take(0, 0);
        }
        for (uint32_t level = 1; level <= rule->level; level++) {
            (void) take(level, level == 1 ? rule->permissions : 0);
        }
        for (size_t use = 0; use < sizeof(uses) / sizeof(uses[0]); use++) {
            right = right && volume_lock_judge(&lock, OTHER, uses[use]) == rule->others[use];
        }
        host_expect(rule->what, right);
        host_expect("the owner reads and writes, files and sectors",
                    volume_lock_judge(&lock, OWNER, VolumeLockUseRead) == ALLOWS &&
                        volume_lock_judge(&lock, OWNER, VolumeLockUseWrite) == ALLOWS &&
                        volume_lock_judge(&lock, OWNER, VolumeLockUseRawRead) == ALLOWS &&
                        volume_lock_judge(&lock, OWNER, VolumeLockUseRawWrite) == ALLOWS);
        host_expect("the owner's mapping",
                    volume_lock_judge(&lock, OWNER, VolumeLockUseMap) == rule->owner_maps);
        host_expect("no other writes sectors",
                    volume_lock_judge(&lock, OTHER, VolumeLockUseRawWrite) == WRITE);
    }

    start();
    host_expect("with no lock files are free",
                volume_lock_judge(&lock, OTHER, VolumeLockUseRead) == ALLOWS &&
                    volume_lock_judge(&lock, OTHER, VolumeLockUseWrite) == ALLOWS &&
                    volume_lock_judge(&lock, OTHER, VolumeLockUseMap) == ALLOWS &&
                    volume_lock_judge(&lock, OTHER, VolumeLockUseRawRead) == ALLOWS);
    host_expect("but sectors are not written",
                volume_lock_judge(&lock, OWNER, VolumeLockUseRawWrite) == WRITE);

    (void) take(0, 0);
    (void) take(0, VOLUME_LOCK_FORMATTING);
    host_expect("formatting, its owner has no files",
                volume_lock_judge(&lock, OWNER, VolumeLockUseRead) == VolumeLockRefusesFormatting &&
                    volume_lock_judge(&lock, OWNER, VolumeLockUseWrite) ==
                        VolumeLockRefusesFormatting);
    host_expect("but the sectors",
                volume_lock_judge(&lock, OWNER, VolumeLockUseRawRead) == ALLOWS &&
                    volume_lock_judge(&lock, OWNER, VolumeLockUseRawWrite) == ALLOWS);
    host_expect("and others what level 0 leaves them",
                volume_lock_judge(&lock, OTHER, VolumeLockUseRead) == ALL &&
                    volume_lock_judge(&lock, OTHER, VolumeLockUseRawRead) == ALL);
}

void test_volume_lock(void)
{
    check_order();
    check_permissions();
    check_others();
    check_flag();
    check_rules();
}
