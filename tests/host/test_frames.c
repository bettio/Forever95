/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "frames.h"
#include "physmap.h"

#define MIB (1024U * 1024U)
#define RAM_FRAMES 16U
#define RAM_SIZE (RAM_FRAMES * PHYS_FRAME_SIZE)

/* Stands in for physical memory from 1 MiB, the lowest address phys manages. */
static uint8_t ram[RAM_SIZE] __attribute__((aligned(4096)));

static void with_ram(PhysAllocator *allocator)
{
    PhysRange usable = {1 * MIB, RAM_SIZE};

    memset(ram, 0xA5, sizeof(ram));
    physmap_set_offset((uintptr_t) ram - 1 * MIB);
    phys_init(allocator);
    phys_add_usable_range(allocator, usable);
}

static bool is_zero(const uint8_t *bytes, size_t size)
{
    for (size_t i = 0; i < size; i++) {
        if (bytes[i] != 0) {
            return false;
        }
    }

    return true;
}

static void test_alloc(void)
{
    PhysAllocator allocator;
    uint32_t frame;

    with_ram(&allocator);
    host_expect_u32("every frame free", (uint32_t) frame_free_count(&allocator), RAM_FRAMES);

    host_expect("allocated", frame_alloc(&allocator, &frame) == PhysOk);
    host_expect_u32("highest fit", frame, 1 * MIB + RAM_SIZE - PHYS_FRAME_SIZE);
    host_expect("page aligned", (frame & (PHYS_FRAME_SIZE - 1)) == 0);
    host_expect("zeroed through the direct map", is_zero(phys_to_virt(frame), PHYS_FRAME_SIZE));
    host_expect("only that frame zeroed", ram[RAM_SIZE - PHYS_FRAME_SIZE - 1] == 0xA5);
    host_expect_u32("one frame fewer", (uint32_t) frame_free_count(&allocator), RAM_FRAMES - 1);

    frame_free(&allocator, frame);
    host_expect_u32("given back", (uint32_t) frame_free_count(&allocator), RAM_FRAMES);
    host_expect_u32("one range again", (uint32_t) phys_available_count(&allocator), 1);

    physmap_set_offset(0);
}

static void test_exhaustion(void)
{
    PhysAllocator allocator;
    uint32_t frames[RAM_FRAMES];
    uint32_t extra;

    with_ram(&allocator);

    bool all = true;
    for (size_t i = 0; i < RAM_FRAMES; i++) {
        all = all && frame_alloc(&allocator, &frames[i]) == PhysOk;
    }

    host_expect("every frame allocated", all);
    host_expect("none left", frame_alloc(&allocator, &extra) == PhysNoMemory);

    for (size_t i = 0; i < RAM_FRAMES; i++) {
        frame_free(&allocator, frames[i]);
    }

    host_expect_u32("all given back", (uint32_t) frame_free_count(&allocator), RAM_FRAMES);

    physmap_set_offset(0);
}

/* A table that grows from one frame to two, is refused more than there is, and is given back. */
static void test_table_room(void)
{
    PhysAllocator allocator;
    size_t size = 0;
    size_t unchanged = 77;

    with_ram(&allocator);

    uint8_t *table = frame_table_room(NULL, 0, 100, &size, &allocator);

    host_expect_u32("a hundred bytes take a frame", (uint32_t) size, PHYS_FRAME_SIZE);
    host_expect("zeroed", is_zero(table, PHYS_FRAME_SIZE));
    memset(table, 0x5A, PHYS_FRAME_SIZE);

    uint8_t *grown = frame_table_room(table, size, size + 1, &size, &allocator);

    host_expect_u32("a byte more takes two", (uint32_t) size, 2U * PHYS_FRAME_SIZE);
    host_expect("what it held", grown[0] == 0x5A && grown[PHYS_FRAME_SIZE - 1] == 0x5A);
    host_expect("zero past that", is_zero(grown + PHYS_FRAME_SIZE, PHYS_FRAME_SIZE));
    host_expect_u32("the first frame given back", (uint32_t) frame_free_count(&allocator),
                    RAM_FRAMES - 2);

    host_expect("more than there is", frame_table_room(grown, size, (size_t) RAM_SIZE + 1,
                                                       &unchanged, &allocator) == NULL);
    host_expect("changes nothing", unchanged == 77 && grown[0] == 0x5A);
    host_expect_u32("and keeps its frames", (uint32_t) frame_free_count(&allocator),
                    RAM_FRAMES - 2);

    host_expect("given back",
                frame_table_room(grown, PHYS_FRAME_SIZE + 1U, 0, &unchanged, &allocator) == NULL);
    host_expect_u32("whole frames, by the rows it held", (uint32_t) frame_free_count(&allocator),
                    RAM_FRAMES);

    physmap_set_offset(0);
}

void test_frames(void)
{
    test_alloc();
    test_exhaustion();
    test_table_room();
}
