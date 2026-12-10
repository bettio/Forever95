/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "segments.h"
#include "vmhost_fake.h"
#include "w16_handlers.h"
#include "w16_ne.h"
#include "w16_ne_image.h"

static VmhostFake fake;
static CpuSegments segments;
static W16Global global;
static W16Host host;
static W16Ne ne;
static Vm vm;
static uint8_t file[2048];

/* Strings 16 to 31: "Hello", none, "abc", and none after. */
static const uint8_t block[] = {5, 'H', 'e', 'l', 'l', 'o', 0, 3, 'a', 'b', 'c', 0,
                                0, 0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0};

/* A program with a string table, and a 4 KiB segment for its stack and a buffer at 100h. */
static uint16_t start(void)
{
    static const uint8_t code[] = {0xCB};
    NeImageSpec spec;
    uint16_t segment = 0;
    uint32_t base = 0;

    memset(&spec, 0, sizeof(spec));
    spec.name = "W16STRS";
    spec.flags = W16_NE_MULTIPLE_DATA;
    spec.cs = 1;
    spec.segments[0] = (NeImageSegment) {0, code, sizeof(code), sizeof(code), NULL, 0};
    spec.segment_count = 1;
    spec.resources[0] = (NeImageResource) {0x8006, 0x8002, block, sizeof(block)};
    spec.resource_count = 1;
    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    memset(&global, 0, sizeof(global));
    memset(&host, 0, sizeof(host));
    w16_global_start(&global, &vm);
    host.vm = &vm;
    host.global = &global;
    host.ne =
        w16_ne_read(file, ne_image_build(&spec, file, sizeof(file)), &ne) == W16NeOk ? &ne : NULL;
    vm.callouts_context = &host;
    if (vm.backend->memory_reserve(&vm, 0x1000, &base) && cpu_selectors_alloc(&vm, 1, &segment)) {
        CpuDescriptor descriptor = cpu_descriptor(base, 0x0FFF, CpuSegmentData16);

        (void) cpu_segments_set(&vm, segment, 1, &descriptor);
    }

    return segment;
}

/* LoadString(0, id, segment:100h, size) as a Pascal caller makes it; its answer and the text. */
static uint16_t load(uint16_t segment, uint16_t id, uint16_t size, char *text)
{
    GuestRegs regs;
    static const char fill[8] = "xxxxxxx";

    memset(&regs, 0, sizeof(regs));
    regs.ss = segment;
    regs.esp = 0x0800;
    (void) cpu_write(&vm, segment, 0x100, fill, sizeof(fill));
    (void) cpu_push16(&vm, &regs, 0);
    (void) cpu_push16(&vm, &regs, id);
    (void) cpu_push16(&vm, &regs, segment);
    (void) cpu_push16(&vm, &regs, 0x100);
    (void) cpu_push16(&vm, &regs, size);
    (void) cpu_push16(&vm, &regs, 0x0017);
    (void) cpu_push16(&vm, &regs, 0x1234);
    (void) u16_LoadString(&host, &regs);
    (void) cpu_read(&vm, segment, 0x100, text, 8);

    return (uint16_t) (regs.eax & 0xFFFFU);
}

/* LoadString from the module's string tables, sixteen counted strings a resource. */
static void test_load_string(void)
{
    uint16_t segment = start();
    char text[8];

    host_expect("an NE with a string table", host.ne != NULL);
    host_expect_u32("string 16", load(segment, 16, 32, text), 5);
    host_expect("is Hello", memcmp(text, "Hello", 6) == 0);
    host_expect_u32("string 18", load(segment, 18, 32, text), 3);
    host_expect("is abc", memcmp(text, "abc", 4) == 0);
    host_expect_u32("string 17 is empty", load(segment, 17, 32, text), 0);
    host_expect("and NUL-ended", text[0] == '\0');
    host_expect_u32("cut to the buffer", load(segment, 16, 3, text), 2);
    host_expect("He and a NUL", memcmp(text, "He", 3) == 0);
    host_expect_u32("none in a block not there", load(segment, 40, 32, text), 0);
}

void test_w16_user(void)
{
    test_load_string();
}
