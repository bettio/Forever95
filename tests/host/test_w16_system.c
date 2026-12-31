/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * INT 2Fh as W16HOST answers a Windows program itself: how many CD-ROM drives
 * there are, which they are, and that SHARE and a network's redirector are
 * there (Q132DRV).
 */
#include "host_test.h"

#include "w16_system.h"

/* E: and G: are CDs' where @p context says so. */
static dos_drive_t cd_or_not(void *context, uint8_t drive)
{
    const bool *cds = context;

    return drive == 2                           ? DosDriveFixed
           : *cds && (drive == 4 || drive == 6) ? DosDriveForeign
                                                : DosDriveNone;
}

static const DosOs drives = {.drive_kind = cd_or_not};

static GuestRegs asked(bool cds, uint16_t ax, uint16_t bx, uint16_t cx, bool *answered_out)
{
    GuestRegs regs = {0};

    regs.eax = 0xABCD0000U | ax;
    regs.ebx = bx;
    regs.ecx = cx;
    *answered_out = w16_int2f(&drives, &cds, &regs);

    return regs;
}

static void test_cds(void)
{
    bool answered = false;
    GuestRegs regs = asked(true, 0x1500, 0, 9, &answered);

    host_expect("1500h", answered);
    host_expect_u32("AL FFh", regs.eax, 0xABCD15FFU);
    host_expect_u32("two drives", regs.ebx, 2);
    host_expect_u32("from E: on", regs.ecx, 4);
    regs = asked(true, 0x150B, 0, 6, &answered);
    host_expect_u32("150Bh: G: is one", regs.eax & 0xFFFF, 1);
    host_expect_u32("BX's mark", regs.ebx, 0xADAD);
    regs = asked(true, 0x150B, 0, 2, &answered);
    host_expect_u32("C: is none", regs.eax & 0xFFFF, 0);
    regs = asked(true, 0x150B, 0, 0x0104, &answered);
    host_expect_u32("nor is a number past Z:", regs.eax & 0xFFFF, 0);
    regs = asked(true, 0x150C, 0, 0, &answered);
    host_expect_u32("150Ch: 2.95", regs.ebx, 0x025F);

    regs = asked(false, 0x1500, 0, 9, &answered);
    host_expect("without a drive nothing is missing", answered);
    host_expect_u32("and nothing changes", regs.eax, 0xABCD1500U);
    host_expect_u32("no drive", regs.ebx, 0);
    host_expect_u32("no first one", regs.ecx, 9);
}

static void test_others(void)
{
    bool answered = false;

    host_expect_u32("SHARE", asked(false, 0x1000, 0, 0, &answered).eax & 0xFFFF, 0x10FF);
    host_expect_u32("a redirector", asked(false, 0x1100, 0, 0, &answered).eax & 0xFFFF, 0x11FF);
    (void) asked(true, 0x1510, 0, 4, &answered);
    host_expect("a request for a CD's driver is not answered", !answered);
}

void test_w16_system(void)
{
    test_cds();
    test_others();
}
