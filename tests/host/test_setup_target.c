/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "target.h"

#define MIB 2048U

static void expect(const char *what, const SetupTargetFacts *facts, setup_target_t wanted,
                   bool usable)
{
    setup_target_t target = setup_target_judge(facts);

    host_expect_u32(what, target, wanted);
    host_expect(what, setup_target_usable(target) == usable);
}

void test_setup_target(void)
{
    static const uint8_t blank[SETUP_MBR_SECTOR];
    uint8_t one[SETUP_MBR_SECTOR];
    uint8_t two[SETUP_MBR_SECTOR];
    SetupTargetFacts facts = {0, blank, false, 0, false, false};

    host_expect("target.record", setup_mbr_make(one, 0, 0, 64 * MIB, SETUP_MBR_FAT16_LBA,
                                                (SetupMbrGeometry) {16, 63}));
    memcpy(two, one, sizeof(two));
    two[462 + 4] = 0x83;

    expect("target.no_disk", &facts, SetupTargetNone, false);
    facts.sectors = SETUP_TARGET_LEAST;
    expect("target.empty", &facts, SetupTargetEmpty, true);
    facts.sectors--;
    expect("target.small", &facts, SetupTargetSmall, false);

    facts.sectors = 64 * MIB;
    facts.record = one;
    expect("target.not_formatted", &facts, SetupTargetUnread, false);
    facts.mounted = true;
    facts.volume_first = SETUP_MBR_FIRST;
    expect("target.volume", &facts, SetupTargetVolume, true);
    facts.system = true;
    expect("target.system", &facts, SetupTargetSystem, false);
    facts.fat12 = true;
    expect("target.fat12", &facts, SetupTargetUnread, false);
    facts.fat12 = false;
    facts.record = two;
    expect("target.two_partitions", &facts, SetupTargetOther, false);

    /* A volume over the whole disk, its first sector no partition table to change. */
    facts.record = blank;
    facts.volume_first = 0;
    facts.system = false;
    expect("target.no_partition", &facts, SetupTargetOther, false);

    host_expect_u32("target.type_64", setup_target_type(64 * MIB), SETUP_MBR_FAT16_LBA);
    host_expect_u32("target.type_512", setup_target_type(512 * MIB), SETUP_MBR_FAT16_LBA);
    host_expect_u32("target.type_513", setup_target_type(513 * MIB), SETUP_MBR_FAT32_LBA);
}
