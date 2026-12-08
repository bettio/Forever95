/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The one ring test every trap path asks. A frame from virtual-8086 mode
 * carries a real-mode paragraph in CS, so each of its four low-bit values is
 * tried: only EFLAGS.VM can say such a frame came from outside the kernel.
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "trap_frame.h"

#define EFLAGS_IF 0x202U

static TrapFrame frame_with(uint32_t cs, uint32_t eflags)
{
    TrapFrame frame;

    memset(&frame, 0, sizeof(frame));
    frame.cs = cs;
    frame.eflags = eflags;
    frame.user_esp = 0x0063FE00U;
    return frame;
}

void test_trap_frame(void)
{
    TrapFrame kernel = frame_with(0x08U, EFLAGS_IF);
    TrapFrame program = frame_with(0x1BU, EFLAGS_IF);

    host_expect("a kernel frame is the kernel's", !trap_frame_from_user(&kernel));
    host_expect("a kernel frame is not V86", !trap_frame_from_v86(&kernel));
    host_expect_u32("a kernel frame's size", trap_frame_size(&kernel), TRAP_FRAME_SIZE);
    host_expect_u32("a kernel frame's stack goes on at the user_esp slot",
                    trap_frame_interrupted_esp(&kernel), (uint32_t) (uintptr_t) &kernel.user_esp);

    host_expect("a flat ring 3 frame is a program's", trap_frame_from_user(&program));
    host_expect_u32("a flat frame's size", trap_frame_size(&program), 76);
    host_expect_u32("a ring 3 frame's stack is user_esp", trap_frame_interrupted_esp(&program),
                    0x0063FE00U);

    /* The kernel's data selector with VM clear is still the kernel. */
    TrapFrame kernel_data = frame_with(0x10U, EFLAGS_IF);
    host_expect("CS 0x10 without VM is the kernel's", !trap_frame_from_user(&kernel_data));

    for (uint32_t low = 0; low < 4; low++) {
        TrapFrame v86 = frame_with(0x1000U | low, EFLAGS_IF | TRAP_FRAME_EFLAGS_VM);
        char label[64];

        snprintf(label, sizeof(label), "a V86 frame with CS low bits %u is a program's", low);
        host_expect(label, trap_frame_from_user(&v86));
        snprintf(label, sizeof(label), "a V86 frame with CS low bits %u is V86", low);
        host_expect(label, trap_frame_from_v86(&v86));
        snprintf(label, sizeof(label), "a V86 frame with CS low bits %u is 92 bytes", low);
        host_expect_u32(label, trap_frame_size(&v86), 92);
    }

    host_expect_u32("the V86 frame's ES above user_ss", TRAP_FRAME_V86_ES, TRAP_FRAME_USER_SS + 4U);
    host_expect_u32("the V86 frame's GS last", TRAP_FRAME_V86_GS + 4U, TRAP_FRAME_V86_SIZE);
}
