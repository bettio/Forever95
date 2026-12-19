/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "../../programs/ddraw/ddraw_chain.h"
#include "host_test.h"

/* What a program asks a chain to be: a game's own caps among the cases. */
#define ASKED_PRIMARY 0x00000200U
#define ASKED_COMPLEX 0x00000008U
#define ASKED_FLIP 0x00000010U
#define ASKED_3D 0x00002000U
#define ASKED (ASKED_PRIMARY | ASKED_COMPLEX | ASKED_FLIP | ASKED_3D)

static void test_caps(void)
{
    host_expect_u32("the front", ddraw_chain_caps(ASKED, 0), 0x0000E238);
    host_expect_u32("the back buffer", ddraw_chain_caps(ASKED, 1), 0x0000601C);
    host_expect_u32("a second back buffer", ddraw_chain_caps(ASKED, 2), 0x00006018);
    host_expect_u32("a third", ddraw_chain_caps(ASKED, 3), 0x00006018);
    host_expect_u32("no 3D asked", ddraw_chain_caps(ASKED_PRIMARY | ASKED_COMPLEX | ASKED_FLIP, 1),
                    0x0000401C);
    host_expect_u32("video memory asked", ddraw_chain_caps(ASKED | 0x4000U, 0), 0x0000E238);
    host_expect_u32("places asked are the chain's",
                    ddraw_chain_caps(ASKED | DDRAW_CHAIN_FRONTBUFFER | DDRAW_CHAIN_BACKBUFFER, 2),
                    0x00006018);
}

static void test_fits(void)
{
    const uint32_t screen = 640U * 480U * 4U;
    const uint32_t free = 4U * 1024U * 1024U - screen;

    host_expect("one back buffer", ddraw_chain_fits(1, screen, free));
    host_expect("two", ddraw_chain_fits(2, screen, free));
    host_expect("three do not", !ddraw_chain_fits(3, screen, free));
    host_expect("exactly the room left", ddraw_chain_fits(2, screen, 2U * screen));
    host_expect("a byte short", !ddraw_chain_fits(2, screen, 2U * screen - 1U));
    host_expect("no room", !ddraw_chain_fits(1, screen, 0));
    host_expect("a count that would wrap", !ddraw_chain_fits(0x80000001U, 2, 0xFFFFFFFFU));
    host_expect("no size", !ddraw_chain_fits(1, 0, free));
}

static void test_matches(void)
{
    host_expect("the back buffer", ddraw_chain_matches(0x0000601C, DDRAW_CHAIN_BACKBUFFER));
    host_expect("flip", ddraw_chain_matches(0x0000601C, ASKED_FLIP));
    host_expect("both", ddraw_chain_matches(0x0000601C, ASKED_FLIP | DDRAW_CHAIN_BACKBUFFER));
    host_expect("nothing asked", ddraw_chain_matches(0x00006018, 0));
    host_expect("not a back buffer", !ddraw_chain_matches(0x00006018, DDRAW_CHAIN_BACKBUFFER));
    host_expect("one of two",
                !ddraw_chain_matches(0x0000601C, DDRAW_CHAIN_FRONTBUFFER | ASKED_FLIP));
}

static void test_flipped(void)
{
    host_expect_u32("two: the front shows the back's", ddraw_chain_flipped(2, 0, 0), 1);
    host_expect_u32("two: the back the front's", ddraw_chain_flipped(2, 1, 0), 0);
    host_expect_u32("three: the front the first back's", ddraw_chain_flipped(3, 0, 0), 1);
    host_expect_u32("three: the first back the second's", ddraw_chain_flipped(3, 1, 0), 2);
    host_expect_u32("three: the last the front's", ddraw_chain_flipped(3, 2, 0), 0);
    host_expect_u32("to the second: the front", ddraw_chain_flipped(3, 0, 2), 2);
    host_expect_u32("to the second: it", ddraw_chain_flipped(3, 2, 2), 0);
    host_expect_u32("to the second: the first stays", ddraw_chain_flipped(3, 1, 2), 1);
    host_expect_u32("to the first of two", ddraw_chain_flipped(2, 1, 1), 0);
}

void test_ddraw_chain(void)
{
    test_caps();
    test_fits();
    test_matches();
    test_flipped();
}
