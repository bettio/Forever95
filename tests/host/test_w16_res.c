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

#define RT_RCDATA 10U

static VmhostFake fake;
static CpuSegments segments;
static W16Global global;
static W16Host host;
static W16Ne ne;
static Vm vm;
static uint8_t file[2048];

static const uint8_t first[] = {'r', 'e', 's', 'o', 'u', 'r', 'c', 'e', ' ', '5'};
static const uint8_t second[] = {1, 2, 3};

/* A program with two RCDATA resources, 5 and 6, and a 4 KiB segment for a stack at 800h. */
static uint16_t start(void)
{
    static const uint8_t code[] = {0xCB};
    NeImageSpec spec;
    uint16_t segment = 0;
    uint32_t base = 0;

    memset(&spec, 0, sizeof(spec));
    spec.name = "W16RES";
    spec.flags = W16_NE_MULTIPLE_DATA;
    spec.cs = 1;
    spec.segments[0] = (NeImageSegment) {0, code, sizeof(code), sizeof(code), NULL, 0};
    spec.segment_count = 1;
    spec.resources[0] = (NeImageResource) {0x8000 | RT_RCDATA, 0x8005, first, sizeof(first)};
    spec.resources[1] = (NeImageResource) {0x8000 | RT_RCDATA, 0x8006, second, sizeof(second)};
    spec.resource_count = 2;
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

/* Pushes @p words as a Pascal caller does, then the return address, and runs @p handler. */
static uint32_t call(uint16_t segment, W16Handler handler, const uint16_t *words, uint32_t count)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.ss = segment;
    regs.esp = 0x0800;
    for (uint32_t at = 0; at < count; at++) {
        (void) cpu_push16(&vm, &regs, words[at]);
    }
    (void) cpu_push16(&vm, &regs, 0x0017);
    (void) cpu_push16(&vm, &regs, 0x1234);
    (void) handler(&host, &regs);

    return (regs.eax & 0xFFFFU) | ((regs.edx & 0xFFFFU) << 16);
}

/* FindResource(0, MAKEINTRESOURCE(id), RT_RCDATA). */
static uint16_t find(uint16_t segment, uint16_t id)
{
    const uint16_t words[] = {0, 0, id, 0, RT_RCDATA};

    return (uint16_t) call(segment, k16_FindResource, words, 5);
}

/*
 * The same resource answers the same handle however often it is found, so
 * no handle runs out; a handle reads its resource's bytes, and one that
 * names no entry reads nothing.
 */
static void test_find_resource(void)
{
    uint16_t segment = start();
    uint16_t handle;
    uint16_t again;
    uint8_t bytes[16];

    host_expect("an NE with two resources", host.ne != NULL);
    handle = find(segment, 5);
    host_expect("resource 5 found", handle != 0);
    again = handle;
    for (uint32_t time = 0; time < 40U && again == handle; time++) {
        again = find(segment, 5);
    }
    host_expect_u32("the 41st find answers the first's handle", again, handle);
    host_expect("resource 6 has a handle of its own", find(segment, 6) != handle);
    host_expect_u32("resource 7 is not there", find(segment, 7), 0);

    const uint16_t size_words[] = {0, handle};

    host_expect_u32("its size, padded to 16 bytes",
                    call(segment, k16_SizeofResource, size_words, 2), 16);

    uint16_t block = (uint16_t) call(segment, k16_LoadResource, size_words, 2);
    const uint16_t lock_words[] = {block};
    uint32_t far = call(segment, k16_LockResource, lock_words, 1);

    host_expect("loaded", block != 0 && far != 0);
    memset(bytes, 0, sizeof(bytes));
    (void) cpu_read(&vm, (uint16_t) (far >> 16), far & 0xFFFFU, bytes, sizeof(first));
    host_expect("its bytes", memcmp(bytes, first, sizeof(first)) == 0);

    const uint16_t bad_words[] = {0, (uint16_t) (handle + 2U)};

    host_expect_u32("a handle naming no entry loads nothing",
                    call(segment, k16_LoadResource, bad_words, 2), 0);
    host_expect_u32("and has no size", call(segment, k16_SizeofResource, bad_words, 2), 0);
}

void test_w16_res(void)
{
    test_find_resource();
}
