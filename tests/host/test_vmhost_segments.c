/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "segments.h"
#include "vmhost_fake.h"

static VmhostFake fake;
static CpuSegments segments;
static Vm vm;

/* A block of @p size bytes from the fake's arena, and a selector of @p kind over it. */
static uint16_t segment_of(uint32_t size, uint32_t limit, cpu_segment_t kind, uint32_t *base_out)
{
    uint16_t selector = 0;
    uint32_t base = 0;

    if (!vm.backend->memory_reserve(&vm, size, &base) || !cpu_selectors_alloc(&vm, 1, &selector)) {
        return 0;
    }
    CpuDescriptor descriptor = cpu_descriptor(base, limit, kind);

    if (!cpu_segments_set(&vm, selector, 1, &descriptor)) {
        return 0;
    }
    if (base_out != NULL) {
        *base_out = base;
    }

    return selector;
}

/* Consecutive and lowest first, from index 1, so a huge block's tiles are 8 apart (W1 §3). */
static void test_allocation(void)
{
    uint16_t first = 0;
    uint16_t run = 0;
    uint16_t again = 0;

    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    host_expect("one", cpu_selectors_alloc(&vm, 1, &first));
    host_expect_u32("index 1, the table bit, privilege 3", first, 0x000F);
    host_expect("three", cpu_selectors_alloc(&vm, 3, &run));
    host_expect_u32("the next three", run, 0x0017);
    cpu_selectors_free(&vm, run, 3);
    host_expect("two", cpu_selectors_alloc(&vm, 2, &again));
    host_expect_u32("the lowest free run again", again, 0x0017);
    host_expect("none of none", !cpu_selectors_alloc(&vm, 0, &again));
    host_expect("not more than the table", !cpu_selectors_alloc(&vm, CPU_SELECTORS, &again));
    host_expect("the rest", cpu_selectors_alloc(&vm, CPU_SELECTORS - 4U, &again));
    host_expect_u32("from index 4", again, 0x0027);
    host_expect("then none", !cpu_selectors_alloc(&vm, 1, &again));
    cpu_selectors_free(&vm, CPU_SELECTOR(100), 2);
    host_expect("a freed pair", cpu_selectors_alloc(&vm, 2, &again));
    host_expect_u32("taken where it was", again, CPU_SELECTOR(100));
}

/* Each descriptor is the kernel's to allow, and a set takes all of them or none. */
static void test_sets(void)
{
    uint16_t pair = 0;
    uint32_t base = 0;
    CpuDescriptor descriptors[2];
    CpuDescriptor now;

    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    host_expect("reserved", vm.backend->memory_reserve(&vm, 0x2000, &base));
    host_expect("a pair", cpu_selectors_alloc(&vm, 2, &pair));
    descriptors[0] = cpu_descriptor(base, 0x0FFF, CpuSegmentCode16);
    descriptors[1] = cpu_descriptor(base + 0x1000, 0x0FFF, CpuSegmentData16);
    host_expect_u32("code FBh", (descriptors[0].high >> 8) & 0xFF, 0xFB);
    host_expect_u32("data F3h", (descriptors[1].high >> 8) & 0xFF, 0xF3);

    descriptors[1].high &= ~0x6000U;
    host_expect("privilege 0 refused", !cpu_segments_set(&vm, pair, 2, descriptors));
    host_expect("neither set", cpu_segment_get(&vm, pair, &now) && now.high == 0);
    host_expect_u32("the backend not asked", fake.sets, 0);

    descriptors[1] = cpu_descriptor(base + 0x1000, 0x0FFF, CpuSegmentData16);
    descriptors[1].high &= ~0x1000U;
    host_expect("a system descriptor refused", !cpu_segments_set(&vm, pair, 2, descriptors));
    descriptors[1] = cpu_descriptor(base + 0x1000, 0x0FFF, CpuSegmentData16);
    host_expect("a selector not taken refused",
                !cpu_segments_set(&vm, CPU_SELECTOR(50), 1, descriptors));
    host_expect("the table bit wanted", !cpu_segments_set(&vm, 0x0023, 1, descriptors));
    host_expect_u32("still not asked", fake.sets, 0);

    fake.refuse_sets = true;
    host_expect("the backend's refusal", !cpu_segments_set(&vm, pair, 2, descriptors));
    host_expect("nothing kept", cpu_segment_get(&vm, pair, &now) && now.high == 0);
    fake.refuse_sets = false;

    host_expect("both", cpu_segments_set(&vm, pair, 2, descriptors));
    host_expect_u32("in one call", fake.sets, 1);
    host_expect("the code kept", cpu_segment_get(&vm, pair, &now) &&
                                     now.low == descriptors[0].low &&
                                     now.high == descriptors[0].high);
    host_expect("the data kept", cpu_segment_get(&vm, (uint16_t) (pair + 8), &now) &&
                                     now.high == descriptors[1].high);
    cpu_segments_clear(&vm, pair, 2);
    host_expect("cleared", cpu_segment_get(&vm, pair, &now) && now.high == 0 && now.low == 0);
    host_expect_u32("by the backend too", fake.clears, 1);

    /* The whole of the address space, as a DOS extender's program has it (ADR-333). */
    descriptors[0] = cpu_descriptor(0, 0xFFFFFFFF, CpuSegmentData16);
    host_expect("from 0 to 4 GB", cpu_segments_set(&vm, pair, 1, descriptors));
    host_expect("in pages", cpu_segment_get(&vm, pair, &now) && now.low == 0x0000FFFF &&
                                now.high == 0x008FF300);
}

/* An address is inside its segment's limit, up for code and data, down for expand-down data. */
static void test_limits(void)
{
    uint32_t base = 0;
    uint32_t linear = 0;
    uint16_t data;
    uint16_t down;
    uint16_t huge;

    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    data = segment_of(0x1000, 0xFF, CpuSegmentData16, &base);
    host_expect("made", data != 0);
    host_expect("the last byte", cpu_segment_linear(&vm, data, 0xFF, 1, &linear));
    host_expect_u32("at its base", linear, base + 0xFF);
    host_expect("a word over the limit refused", !cpu_segment_linear(&vm, data, 0xFF, 2, &linear));
    host_expect("past the limit refused", !cpu_segment_linear(&vm, data, 0x100, 1, &linear));
    host_expect("a wrap refused", !cpu_segment_linear(&vm, data, 0xFFFFFFFFU, 2, &linear));

    CpuDescriptor expand_down = cpu_descriptor(base, 0x0FFF, CpuSegmentData16);

    expand_down.high |= 0x0400U;
    host_expect("a selector", cpu_selectors_alloc(&vm, 1, &down));
    host_expect("expand-down", cpu_segments_set(&vm, down, 1, &expand_down));
    host_expect("at its limit refused", !cpu_segment_linear(&vm, down, 0x0FFF, 1, &linear));
    host_expect("just past it", cpu_segment_linear(&vm, down, 0x1000, 1, &linear));
    host_expect("up to FFFFh", cpu_segment_linear(&vm, down, 0xFFFF, 1, &linear));
    host_expect("not past FFFFh", !cpu_segment_linear(&vm, down, 0xFFFF, 2, &linear));

    huge = segment_of(100000, 99999, CpuSegmentData16, &base);
    host_expect("a huge block's first tile", huge != 0);
    host_expect("reached past 64 KiB", cpu_segment_linear(&vm, huge, 0x10000, 4, &linear));
    host_expect_u32("all of it", linear, base + 0x10000);

    host_expect("a GDT selector refused", !cpu_segment_linear(&vm, 0x0023, 0, 1, &linear));
    host_expect("an empty one refused", !cpu_segment_linear(&vm, CPU_SELECTOR(900), 0, 1, &linear));
    host_expect("one past the table refused", !cpu_segment_linear(&vm, 0xFFFF, 0, 1, &linear));
}

/* Copies and the host's pointers through a selector, and none in real mode. */
static void test_memory(void)
{
    uint32_t base = 0;
    uint8_t byte = 0;
    uint16_t data;
    uint16_t code;

    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    data = segment_of(0x1000, 0x0FFF, CpuSegmentData16, &base);
    code = segment_of(0x1000, 0x0FFF, CpuSegmentCode16, NULL);
    host_expect("a word written", cpu_write16(&vm, data, 0x10, 0xBEEF));
    host_expect_u32("where the descriptor says",
                    fake.arena[base - VMHOST_FAKE_ARENA_BASE + 0x10] |
                        (fake.arena[base - VMHOST_FAKE_ARENA_BASE + 0x11] << 8),
                    0xBEEF);
    host_expect("read through code", cpu_read(&vm, code, 0, &byte, 1));

    uint8_t *pointer = cpu_host_at(&vm, data, 0x10, 2, true);

    host_expect("a pointer to write through",
                pointer == &fake.arena[base - VMHOST_FAKE_ARENA_BASE + 0x10]);
    host_expect("not into code", cpu_host_at(&vm, code, 0, 1, true) == NULL);
    host_expect("code read", cpu_host_at(&vm, code, 0, 1, false) != NULL);
    host_expect("not past the limit", cpu_host_at(&vm, data, 0x0FFF, 2, false) == NULL);

    memcpy(&fake.arena[base - VMHOST_FAKE_ARENA_BASE + 0x20], "SETUP.INS", 10);

    uint32_t length = 0;
    const char *text = cpu_string_at(&vm, data, 0x20, &length);

    host_expect("a string", text != NULL);
    host_expect_u32("its length", length, 9);
    host_expect_string("its text", text != NULL ? text : "", "SETUP.INS");
    memset(&fake.arena[base - VMHOST_FAKE_ARENA_BASE + 0xFF0], 'x', 0x10);
    host_expect("no NUL before the end", cpu_string_at(&vm, data, 0xFF0, &length) == NULL);

    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("no pointer in real mode", cpu_host_at(&vm, 0x0100, 0, 1, false) == NULL);
    host_expect("real mode reads paragraphs still", cpu_read(&vm, 0x0100, 0, &byte, 1));
}

/*
 * Guest code goes on only from code it can run, on a 16-bit stack with room
 * for the backend's resume below SP; a data selector cleared meanwhile is
 * made null, as the kernel and Windows' KERNEL make one (ADR-267).
 */
static void test_resume_check(void)
{
    GuestRegs regs = {0};
    uint16_t code;
    uint16_t data;
    uint16_t stack;
    uint16_t big;

    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    code = segment_of(0x1000, 0x0FFF, CpuSegmentCode16, NULL);
    data = segment_of(0x1000, 0x0FFF, CpuSegmentData16, NULL);
    stack = segment_of(0x1000, 0x0FFF, CpuSegmentData16, NULL);
    regs.cs = code;
    regs.eip = 0x0100;
    regs.ss = stack;
    regs.esp = 0x0800;
    regs.ds = data;
    regs.es = data;
    regs.fs = 0;
    regs.gs = 0x0003;
    regs.eflags = 0xFFFFFFFFU;
    host_expect("goes on", cpu_resume_check(&vm, &regs));
    host_expect_u32("DS kept", regs.ds, data);
    host_expect_u32("a null GS kept null", regs.gs, 0x0003);
    host_expect_u32("the flags kept to the arithmetic ones and DF", regs.eflags, CPU_RESUME_FLAGS);

    cpu_segments_clear(&vm, data, 1);
    host_expect("goes on still", cpu_resume_check(&vm, &regs));
    host_expect_u32("the cleared DS made null", regs.ds, 0);
    host_expect_u32("ES too", regs.es, 0);

    regs.eip = 0x1000;
    host_expect("IP past the code refused", !cpu_resume_check(&vm, &regs));
    regs.eip = 0x0100;
    regs.cs = stack;
    host_expect("CS of data refused", !cpu_resume_check(&vm, &regs));
    regs.cs = 0x001B;
    host_expect("the flat CS refused", !cpu_resume_check(&vm, &regs));
    regs.cs = code;
    regs.ss = code;
    host_expect("SS of code refused", !cpu_resume_check(&vm, &regs));
    regs.ss = stack;
    regs.esp = 0x00AB0017U;
    host_expect("no room below SP refused", !cpu_resume_check(&vm, &regs));
    regs.esp = 0x00AB0018U;
    host_expect("room for the resume", cpu_resume_check(&vm, &regs));

    CpuDescriptor wide = cpu_descriptor(0x00500000, 0x0FFF, CpuSegmentData16);

    wide.high |= 0x00400000U;
    host_expect("a selector", cpu_selectors_alloc(&vm, 1, &big));
    host_expect("a 32-bit stack set", cpu_segments_set(&vm, big, 1, &wide));
    regs.ss = big;
    host_expect("a 32-bit SS refused", !cpu_resume_check(&vm, &regs));
}

/* Selectors asked for by name, and the 32-bit descriptors. */
static void test_taken(void)
{
    uint16_t first = 0;
    CpuDescriptor code = cpu_descriptor(0x12345678U, 0xFFFFFFFFU, CpuSegmentCode32);
    CpuDescriptor data = cpu_descriptor(0x12345678U, 0x1234U, CpuSegmentData32);

    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    host_expect("0 to 15 taken", cpu_selectors_take(&vm, CPU_SELECTOR(0), 16));
    host_expect("the last of them", cpu_selector_taken(&vm, CPU_SELECTOR(15)));
    host_expect("whatever its privilege bits", cpu_selector_taken(&vm, CPU_SELECTOR(15) & 0xFFFCU));
    host_expect("not the next", !cpu_selector_taken(&vm, CPU_SELECTOR(16)));
    host_expect("nor one of the other table's", !cpu_selector_taken(&vm, 0x0008));
    host_expect("the first given is the next",
                cpu_selectors_alloc(&vm, 1, &first) && first == CPU_SELECTOR(16));
    host_expect("a run with a taken one refused", !cpu_selectors_take(&vm, CPU_SELECTOR(15), 1));
    host_expect("whole", !cpu_selectors_take(&vm, CPU_SELECTOR(12), 8) &&
                             !cpu_selector_taken(&vm, CPU_SELECTOR(17)));
    host_expect("the table's last", cpu_selectors_take(&vm, CPU_SELECTOR(CPU_SELECTORS - 1U), 1));
    host_expect("past it refused", !cpu_selectors_take(&vm, CPU_SELECTOR(CPU_SELECTORS - 1U), 2));

    host_expect_u32("flat code: limit and base", code.low, 0x5678FFFFU);
    host_expect_u32("Big, page-granular, FBh", code.high, 0x12CFFB34U);
    host_expect_u32("Big data: limit and base", data.low, 0x56781234U);
    host_expect_u32("byte-granular, F3h", data.high, 0x1240F334U);
}

void test_vmhost_segments(void)
{
    test_allocation();
    test_sets();
    test_limits();
    test_memory();
    test_resume_check();
    test_taken();
}
