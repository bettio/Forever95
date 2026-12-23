/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "card_memory.h"

#include "cpu_wc.h"
#include "libk.h"
#include "vm.h"

/* CPUID leaf 1's EDX: model-specific registers, the range registers, the page attribute table. */
#define FEATURE_MSR 0x00000020U
#define FEATURE_RANGES 0x00001000U
#define FEATURE_PAGE_ATTRIBUTES 0x00010000U
/* Its ECX: a hypervisor says that this is a virtual machine. A CPU leaves the bit at zero. */
#define FEATURE_VIRTUAL_MACHINE 0x80000000U

#define MSR_RANGE_CAPABILITY 0xFEU
#define CAPABILITY_COUNT 0xFFU
#define CAPABILITY_COMBINING 0x400U
#define MSR_RANGE_BASE 0x200U
#define MSR_RANGE_DEFAULT 0x2FFU
#define RANGES_ENABLED 0x800U

#define RANGE_COMBINING 0x01U
#define RANGE_VALID 0x800U
/* The 36 address lines of the CPUs that are given a range, page by page. */
#define RANGE_LINES 0xFFFFFF000ULL

#define FAMILY_P6 6U
#define MODEL_CORE_2 15U

static CpuIdentity cpu;
static uint32_t page_flags;

static bool has(uint32_t features)
{
    return (cpu.features & features) == features;
}

bool card_memory_init(void)
{
    cpu_wc_identify(&cpu);
    if ((cpu.more_features & FEATURE_VIRTUAL_MACHINE) != 0) {
        cpu.features = 0;
    }
    page_flags = 0;
    if (has(FEATURE_MSR | FEATURE_PAGE_ATTRIBUTES)) {
        cpu_wc_page_type_set();
        page_flags = VmPageWriteCombined;
    }

    return page_flags != 0;
}

uint32_t card_memory_page_flags(void)
{
    return page_flags;
}

/*
 * Intel's family 6 before the Core 2. The first of them have no page attribute
 * table, and by an erratum of the later ones a page that says it is write
 * combined can stay uncached where the firmware's ranges are.
 */
static bool needs_range(void)
{
    uint32_t family = (cpu.signature >> 8) & 0xFU;
    uint32_t model = ((cpu.signature >> 4) & 0xFU) | ((cpu.signature >> 12) & 0xF0U);

    return has(FEATURE_MSR | FEATURE_RANGES) &&
           memcmp(cpu.vendor, "GenuineIntel", sizeof(cpu.vendor)) == 0 && family == FAMILY_P6 &&
           model < MODEL_CORE_2;
}

/* A register holds a power of two of bytes, on a boundary of its own size: the largest inside. */
static uint32_t register_part(uint32_t address, uint32_t size)
{
    uint32_t part = VM_PAGE_SIZE;

    while (part <= size / 2U && (address & (part * 2U - 1U)) == 0) {
        part *= 2U;
    }

    return part;
}

void card_memory_combine_range(uint32_t address, uint32_t size)
{
    if (!needs_range()) {
        return;
    }

    uint32_t capability = (uint32_t) cpu_wc_msr_read(MSR_RANGE_CAPABILITY);
    uint32_t count = capability & CAPABILITY_COUNT;
    uint32_t taken = count;
    uint64_t lines = RANGE_LINES & ~(uint64_t) (register_part(address, size) - 1U);

    if ((capability & CAPABILITY_COMBINING) == 0 ||
        (cpu_wc_msr_read(MSR_RANGE_DEFAULT) & RANGES_ENABLED) == 0) {
        return;
    }
    for (uint32_t i = 0; i < count; i++) {
        uint64_t base = cpu_wc_msr_read(MSR_RANGE_BASE + i * 2U);
        uint64_t mask = cpu_wc_msr_read(MSR_RANGE_BASE + i * 2U + 1U);

        if ((mask & RANGE_VALID) == 0) {
            taken = taken == count ? i : taken;
        } else if (((base ^ address) & mask & lines) == 0) {
            /* The firmware's, or this one, set before a driver that was started again. */
            return;
        }
    }
    if (taken != count) {
        cpu_wc_range_set(taken, address | RANGE_COMBINING, lines | RANGE_VALID);
    }
}
