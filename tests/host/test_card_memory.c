/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "card_memory.h"
#include "cpu_wc.h"
#include "vm.h"

/*
 * A CPU of the tests' own in cpu_wc.S's place (ADR-785): what CPUID says of
 * it, its range registers as its firmware left them, and a count of every
 * register it was asked for that it does not have, on which a real one stops.
 */
#define RANGES 8U
#define ALL_LINES 0xFFFFFF000ULL
#define UNCACHED 0ULL
#define COMBINING 1ULL
#define WRITE_BACK 6ULL
#define VALID 0x800ULL

#define MSR 0x00000020U
#define MTRR 0x00001000U
#define PAT 0x00010000U
#define VIRTUAL_MACHINE 0x80000000U

static CpuIdentity fake;
static uint64_t capability;
static uint64_t default_type;
static uint64_t pairs[RANGES][2];
static uint32_t faults;
static uint32_t types_set;
static uint32_t ranges_set;

void cpu_wc_identify(CpuIdentity *out)
{
    *out = fake;
}

uint64_t cpu_wc_msr_read(uint32_t msr)
{
    if ((fake.features & (MSR | MTRR)) != (MSR | MTRR)) {
        faults++;
        return 0;
    }
    if (msr == 0xFEU) {
        return capability;
    }
    if (msr == 0x2FFU) {
        return default_type;
    }
    if (msr >= 0x200U && msr < 0x200U + 2U * (capability & 0xFFU)) {
        return pairs[(msr - 0x200U) / 2U][msr % 2U];
    }
    faults++;

    return 0;
}

void cpu_wc_page_type_set(void)
{
    faults += (fake.features & (MSR | PAT)) != (MSR | PAT) ? 1U : 0U;
    types_set++;
}

void cpu_wc_range_set(uint32_t index, uint64_t base, uint64_t mask)
{
    bool there = (fake.features & (MSR | MTRR)) == (MSR | MTRR) && index < (capability & 0xFFU);
    /* A type of 1, the valid bit, and no other bit below a page or above the 36th. */
    bool sound = (base & ~(ALL_LINES | 0xFFU)) == 0 && (mask & ~(ALL_LINES | VALID)) == 0;

    if (!there || !sound || (pairs[index][1] & VALID) != 0) {
        faults++;
        return;
    }
    pairs[index][0] = base;
    pairs[index][1] = mask;
    ranges_set++;
}

/* A PC of the years of the Pentium II: everything uncached but its RAM, 256 MiB. */
static void fake_cpu(const char *vendor, uint32_t signature, uint32_t features)
{
    memset(&fake, 0, sizeof(fake));
    memcpy(fake.vendor, vendor, strlen(vendor));
    fake.signature = signature;
    fake.features = features;
    capability = 0x500U | RANGES;
    default_type = 0xC00U | UNCACHED;
    memset(pairs, 0, sizeof(pairs));
    pairs[0][0] = 0x00000000ULL | WRITE_BACK;
    pairs[0][1] = 0xFF0000000ULL | VALID;
    faults = 0;
    types_set = 0;
    ranges_set = 0;
}

static bool range_is(uint32_t index, uint64_t base, uint64_t size)
{
    return pairs[index][0] == (base | COMBINING) &&
           pairs[index][1] == ((ALL_LINES & ~(size - 1U)) | VALID);
}

#define CARD 0xE4000000U
#define MIB 0x00100000U

#define PENTIUM_PRO 0x00000619U
#define PENTIUM_II 0x00000634U
#define PENTIUM_III 0x00000683U
#define CORE_DUO 0x000006E8U
#define CORE_2 0x000006F6U
#define NEHALEM 0x000106A5U
#define PENTIUM_4 0x00000F29U
#define ATHLON 0x00000662U

static void test_card_memory_pages(void)
{
    static const struct
    {
        const char *what;
        const char *vendor;
        uint32_t signature;
        uint32_t features;
        bool combined;
    } cpus[] = {
        {"a Pentium III", "GenuineIntel", PENTIUM_III, MSR | MTRR | PAT, true},
        {"a Pentium Pro", "GenuineIntel", PENTIUM_PRO, MSR | MTRR, false},
        {"an Athlon", "AuthenticAMD", ATHLON, MSR | MTRR | PAT, true},
        {"a CPU with no CPUID", "", 0, 0, false},
        {"a Pentium", "GenuineIntel", 0x00000525U, MSR, false},
        {"a table without its register", "GenuineIntel", PENTIUM_4, PAT | MTRR, false},
    };

    for (size_t i = 0; i < sizeof(cpus) / sizeof(cpus[0]); i++) {
        fake_cpu(cpus[i].vendor, cpus[i].signature, cpus[i].features);

        bool made = card_memory_init();

        host_expect(cpus[i].what,
                    made == cpus[i].combined && types_set == (cpus[i].combined ? 1U : 0U) &&
                        card_memory_page_flags() == (made ? VmPageWriteCombined : 0U) &&
                        faults == 0);
    }
}

/* A CPU with all of it, in a virtual machine: nothing is asked of it. */
static void test_card_memory_virtual_machine(void)
{
    fake_cpu("GenuineIntel", PENTIUM_III, MSR | MTRR | PAT);
    fake.more_features = VIRTUAL_MACHINE;

    bool made = card_memory_init();

    card_memory_combine_range(CARD, 8U * MIB);
    host_expect("nothing in a virtual machine", !made && card_memory_page_flags() == 0 &&
                                                    types_set == 0 && ranges_set == 0 &&
                                                    faults == 0);

    fake_cpu("GenuineIntel", PENTIUM_III, MSR | MTRR | PAT);
    fake.more_features = ~VIRTUAL_MACHINE;
    made = card_memory_init();
    card_memory_combine_range(CARD, 8U * MIB);
    host_expect("whatever else a CPU says beside it", made && types_set == 1U && ranges_set == 1U);
}

static void test_card_memory_who_needs_a_range(void)
{
    static const struct
    {
        const char *what;
        const char *vendor;
        uint32_t signature;
        uint32_t features;
        bool needs;
    } cpus[] = {
        {"no range without CPUID", "", 0, 0, false},
        {"no range for a Pentium", "GenuineIntel", 0x00000525U, MSR, false},
        {"a range for a Pentium Pro", "GenuineIntel", PENTIUM_PRO, MSR | MTRR, true},
        {"a range for a Pentium II", "GenuineIntel", PENTIUM_II, MSR | MTRR, true},
        {"a range for a Pentium III", "GenuineIntel", PENTIUM_III, MSR | MTRR | PAT, true},
        {"a range for a Core Duo", "GenuineIntel", CORE_DUO, MSR | MTRR | PAT, true},
        {"no range for a Core 2", "GenuineIntel", CORE_2, MSR | MTRR | PAT, false},
        {"no range for a later model", "GenuineIntel", NEHALEM, MSR | MTRR | PAT, false},
        {"no range for a Pentium 4", "GenuineIntel", PENTIUM_4, MSR | MTRR | PAT, false},
        {"no range for an Athlon", "AuthenticAMD", ATHLON, MSR | MTRR | PAT, false},
        {"no range for a C3", "CentaurHauls", 0x00000673U, MSR | MTRR, false},
        {"no range without the registers", "GenuineIntel", PENTIUM_III, MSR | PAT, false},
    };

    for (size_t i = 0; i < sizeof(cpus) / sizeof(cpus[0]); i++) {
        fake_cpu(cpus[i].vendor, cpus[i].signature, cpus[i].features);
        (void) card_memory_init();
        card_memory_combine_range(CARD, 8U * MIB);
        host_expect(cpus[i].what, faults == 0 && ranges_set == (cpus[i].needs ? 1U : 0U) &&
                                      (!cpus[i].needs || range_is(1, CARD, 8U * MIB)));
    }
}

static void pentium_ii(void)
{
    fake_cpu("GenuineIntel", PENTIUM_II, MSR | MTRR);
    (void) card_memory_init();
}

static void test_card_memory_what_a_range_holds(void)
{
    pentium_ii();
    card_memory_combine_range(CARD, 0x00280000U);
    host_expect("the largest power of two inside 2.5 MiB", range_is(1, CARD, 2U * MIB));

    pentium_ii();
    card_memory_combine_range(CARD + MIB, 8U * MIB);
    host_expect("no more than the address is a boundary of", range_is(1, CARD + MIB, MIB));

    pentium_ii();
    card_memory_combine_range(CARD + 0x3000U, 0x3000U);
    host_expect("a page", range_is(1, CARD + 0x3000U, 0x1000U));
    host_expect_u32("nothing else touched", faults, 0);
}

static void test_card_memory_which_register(void)
{
    pentium_ii();
    pairs[1][0] = 0x10000000ULL | WRITE_BACK;
    pairs[1][1] = 0xFF8000000ULL | VALID;
    pairs[3][0] = 0x18000000ULL | WRITE_BACK;
    pairs[3][1] = 0xFFC000000ULL | VALID;
    card_memory_combine_range(CARD, 4U * MIB);
    host_expect("the first that is free", ranges_set == 1U && range_is(2, CARD, 4U * MIB));

    card_memory_combine_range(CARD, 4U * MIB);
    host_expect("once, for a driver started again", ranges_set == 1U);

    pentium_ii();
    for (uint32_t i = 1; i < RANGES; i++) {
        pairs[i][0] = ((uint64_t) i << 28) | WRITE_BACK;
        pairs[i][1] = 0xFF0000000ULL | VALID;
    }
    card_memory_combine_range(CARD, 4U * MIB);
    host_expect("none when all are taken", ranges_set == 0 && faults == 0);
    pairs[RANGES - 1U][1] = 0;
    card_memory_combine_range(CARD, 4U * MIB);
    host_expect("the last when it alone is free",
                ranges_set == 1U && range_is(RANGES - 1U, CARD, 4U * MIB));

    pentium_ii();
    capability = 0x500U | 1U;
    card_memory_combine_range(CARD, 4U * MIB);
    host_expect("none past those the CPU has", ranges_set == 0 && faults == 0);
}

static void test_card_memory_where_none_may_be(void)
{
    /* As firmware that caches everything but a hole for the cards leaves it. */
    pentium_ii();
    default_type = 0xC00U | WRITE_BACK;
    pairs[0][0] = 0xC0000000ULL | UNCACHED;
    pairs[0][1] = 0xFC0000000ULL | VALID;
    card_memory_combine_range(CARD, 4U * MIB);
    host_expect("none inside an uncached range", ranges_set == 0);

    pentium_ii();
    pairs[1][0] = (CARD + 3U * MIB) | UNCACHED;
    pairs[1][1] = 0xFFFFFF000ULL | VALID;
    card_memory_combine_range(CARD, 4U * MIB);
    host_expect("none about an uncached page", ranges_set == 0);

    pentium_ii();
    pairs[1][0] = (CARD + 4U * MIB) | UNCACHED;
    pairs[1][1] = 0xFFFFFF000ULL | VALID;
    card_memory_combine_range(CARD, 4U * MIB);
    host_expect("one that ends where an uncached page starts",
                ranges_set == 1U && range_is(2, CARD, 4U * MIB));

    pentium_ii();
    capability = 0x100U | RANGES;
    card_memory_combine_range(CARD, 4U * MIB);
    host_expect("none where a range cannot say write combining", ranges_set == 0);

    pentium_ii();
    default_type = 0x400U;
    card_memory_combine_range(CARD, 4U * MIB);
    host_expect("none where the firmware left the ranges off", ranges_set == 0);
    host_expect_u32("no register asked for that is not there", faults, 0);
}

void test_card_memory(void)
{
    test_card_memory_pages();
    test_card_memory_virtual_machine();
    test_card_memory_who_needs_a_range();
    test_card_memory_what_a_range_holds();
    test_card_memory_which_register();
    test_card_memory_where_none_may_be();
}
