/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The descriptors a program may put in its own table, and the selectors a
 * frame may go back to ring 3 with (ADR-267): each rule tried at its edge.
 */

#include "host_test.h"

#include "ldt_check.h"

/* Access bytes: present, DPL 3, code or data. */
#define CODE_READABLE 0xFAU
#define CODE_NOT_PRESENT 0x7AU
#define CODE_EXECUTE_ONLY 0xF8U
#define CODE_CONFORMING 0xFEU
#define DATA_WRITABLE 0xF2U
#define DATA_READ_ONLY 0xF0U
#define DATA_EXPAND_DOWN 0xF6U
#define DATA_RING0 0x92U
#define DATA_NOT_PRESENT 0x72U
#define SYSTEM_LDT 0xE2U
#define CALL_GATE 0xECU

/* Flags nibble: granularity, 32-bit, the reserved bit. */
#define FLAGS_16BIT 0x0U
#define FLAGS_32BIT 0x4U
#define FLAGS_GRANULAR_32BIT 0xCU
#define FLAGS_RESERVED 0x2U

static LdtDescriptor make(uint32_t base, uint32_t limit, uint32_t access, uint32_t flags)
{
    LdtDescriptor descriptor;

    descriptor.low = (limit & 0xFFFFU) | (base << 16);
    descriptor.high = ((base >> 16) & 0xFFU) | (access << 8) | (limit & 0xF0000U) | (flags << 20) |
                      (base & 0xFF000000U);

    return descriptor;
}

/* What a table may hold: any code or data at privilege 3, wherever it lies and however far it
 * reaches. */
static void test_allowed(void)
{
    host_expect("16-bit readable code",
                ldt_descriptor_allowed(make(0x400000U, 0xFFFFU, CODE_READABLE, FLAGS_16BIT)));
    host_expect("16-bit data",
                ldt_descriptor_allowed(make(0x400000U, 0xFFFFU, DATA_WRITABLE, FLAGS_16BIT)));
    host_expect("the low megabyte's",
                ldt_descriptor_allowed(make(0x000400U, 0x2FFU, DATA_WRITABLE, FLAGS_16BIT)));
    host_expect("4 GiB from 0",
                ldt_descriptor_allowed(make(0U, 0xFFFFFU, DATA_WRITABLE, FLAGS_GRANULAR_32BIT)));
    host_expect("a base where the kernel is, whose pages keep it out",
                ldt_descriptor_allowed(make(0xC0000000U, 0xFFFFU, DATA_WRITABLE, FLAGS_16BIT)));
    host_expect("one that wraps at 4 GiB",
                ldt_descriptor_allowed(make(0xFFFFFFFFU, 0xFFFFU, DATA_WRITABLE, FLAGS_16BIT)));
    host_expect_u32("a granular limit counts pages",
                    ldt_descriptor_limit(make(0x400000U, 1U, DATA_WRITABLE, FLAGS_GRANULAR_32BIT)),
                    0x1FFFU);
    host_expect_u32("the base from its three pieces",
                    ldt_descriptor_base(make(0x12345678U, 0xFU, DATA_WRITABLE, FLAGS_16BIT)),
                    0x12345678U);
    host_expect("one that is not present",
                ldt_descriptor_allowed(make(0x400000U, 0xFFU, DATA_NOT_PRESENT, 0)));
    host_expect("conforming code",
                ldt_descriptor_allowed(make(0x400000U, 0xFFFFU, CODE_CONFORMING, 0)));
    host_expect("the bit the 386 reserves, which it does not read",
                ldt_descriptor_allowed(make(0x400000U, 0xFFFFU, DATA_WRITABLE, FLAGS_RESERVED)));
    host_expect("16-bit expand-down data",
                ldt_descriptor_allowed(make(0x400000U, 0x0FFFU, DATA_EXPAND_DOWN, FLAGS_16BIT)));
    host_expect("32-bit expand-down data",
                ldt_descriptor_allowed(make(0x400000U, 0x0FFFU, DATA_EXPAND_DOWN, FLAGS_32BIT)));
    host_expect("not ring 0 data", !ldt_descriptor_allowed(make(0x400000U, 0xFFU, DATA_RING0, 0)));
    host_expect("nor a system descriptor",
                !ldt_descriptor_allowed(make(0x400000U, 0xFFU, SYSTEM_LDT, 0)));
    host_expect("nor a call gate", !ldt_descriptor_allowed(make(0x400000U, 0xFFU, CALL_GATE, 0)));
    host_expect("nor an empty entry", !ldt_descriptor_allowed(make(0, 0, 0, 0)));
}

/* What each register may be loaded with, and what only the present bit keeps out. */
static void test_loadable(void)
{
    LdtDescriptor code = make(0x400000U, 0x0FFFU, CODE_READABLE, FLAGS_16BIT);
    host_expect("CS at its limit", ldt_code_loadable(code, 0x0FFFU));
    host_expect("CS past its limit", !ldt_code_loadable(code, 0x1000U));
    host_expect("CS with data", !ldt_code_loadable(make(0x400000U, 0xFFFFU, DATA_WRITABLE, 0), 0));
    host_expect("SS with writable data",
                ldt_stack_loadable(make(0x400000U, 0xFFFFU, DATA_WRITABLE, 0)));
    host_expect("SS with read-only data",
                !ldt_stack_loadable(make(0x400000U, 0xFFFFU, DATA_READ_ONLY, 0)));
    host_expect("SS with code", !ldt_stack_loadable(code));
    host_expect("DS with readable code", ldt_data_loadable(code));
    host_expect("DS with execute-only code",
                !ldt_data_loadable(make(0x400000U, 0xFFFFU, CODE_EXECUTE_ONLY, 0)));
    host_expect("DS with read-only data",
                ldt_data_loadable(make(0x400000U, 0xFFFFU, DATA_READ_ONLY, 0)));

    LdtDescriptor absent_code = make(0x400000U, 0x0FFFU, CODE_NOT_PRESENT, FLAGS_16BIT);
    LdtDescriptor absent_data = make(0x400000U, 0x0FFFU, DATA_NOT_PRESENT, FLAGS_16BIT);

    host_expect("CS not present", !ldt_code_loadable(absent_code, 0));
    host_expect("but for that bit", ldt_code_loadable(ldt_descriptor_as_present(absent_code), 0));
    host_expect("SS not present", !ldt_stack_loadable(absent_data));
    host_expect("but for its bit", ldt_stack_loadable(ldt_descriptor_as_present(absent_data)));
    host_expect("DS not present", !ldt_data_loadable(absent_data));
    host_expect("the bit does not make an empty entry code",
                !ldt_code_loadable(ldt_descriptor_as_present(make(0, 0, 0, 0)), 0));
}

void test_ldt_check(void)
{
    test_allowed();
    test_loadable();
}
