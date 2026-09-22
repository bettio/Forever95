/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdt.h"

#include "libk.h"

#define GDT_ENTRIES_LEN 4

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)

/* Present, ring 0, code/data segment. */
#define ACCESS_PRESENT_RING0 0x90
#define ACCESS_CODE_SEGMENT 0x1A
#define ACCESS_DATA_SEGMENT 0x12

/* 4 KiB granularity with a 32-bit default operand size. */
#define FLAGS_GRANULAR_32BIT 0xC0

/* Byte granularity with a 32-bit default operand size. */
#define FLAGS_BYTE_32BIT 0x40

typedef struct
{
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t base_middle;
    uint8_t access;
    uint8_t flags_and_limit_high;
    uint8_t base_high;
} GdtEntry;

_Static_assert(sizeof(GdtEntry) == 8, "GDT descriptors are 8 bytes");

typedef struct
{
    uint16_t limit;
    uint32_t base;
} __attribute__((packed)) GdtRegister;

_Static_assert(sizeof(GdtRegister) == 6, "GDTR is a 6 byte operand");

/*
 * The kernel selectors are the ones the protected-runtime ABI freezes, so a
 * change here is a change to that ABI and has to go through an ADR. The thread
 * selector is where it has always been until ring 3 arrives and the whole
 * table is renumbered at once (ADR-047).
 */
_Static_assert(GDT_SELECTOR_KERNEL_CODE == 0x08 && GDT_SELECTOR_KERNEL_DATA == 0x10,
               "kernel selectors are frozen by PRABI-1");
_Static_assert(GDT_SELECTOR_THREAD_DATA / sizeof(GdtEntry) < GDT_ENTRIES_LEN,
               "every selector has a slot in the table");

static GdtEntry gdt_entries[GDT_ENTRIES_LEN];

static void set_entry(size_t index, uint32_t base, uint32_t limit, uint8_t access, uint8_t flags)
{
    gdt_entries[index].limit_low = (uint16_t) (limit & 0xFFFFU);
    gdt_entries[index].base_low = (uint16_t) (base & 0xFFFFU);
    gdt_entries[index].base_middle = (uint8_t) ((base >> 16) & 0xFFU);
    gdt_entries[index].access = access;
    gdt_entries[index].flags_and_limit_high = (uint8_t) (((limit >> 16) & 0x0FU) | (flags & 0xF0U));
    gdt_entries[index].base_high = (uint8_t) ((base >> 24) & 0xFFU);
}

static void load(void)
{
    GdtRegister gdtr;
    gdtr.limit = (uint16_t) (sizeof(gdt_entries) - 1);
    gdtr.base = (uint32_t) (uintptr_t) gdt_entries;

    __asm__ __volatile__("lgdt %0" : : "m"(gdtr));

    /*
     * A far jump is the only way to make CS adopt the new descriptor; the data
     * selectors are reloaded by hand afterwards.
     */
    __asm__ __volatile__(
        "ljmp $" STRINGIFY(
            GDT_SELECTOR_KERNEL_CODE) ", $1f\n"
                                      "1:\n"
                                      "mov $" STRINGIFY(
                                          GDT_SELECTOR_KERNEL_DATA) ", %%eax\n"
                                                                    "mov %%eax, %%ds\n"
                                                                    "mov %%eax, %%es\n"
                                                                    "mov %%eax, %%ss\n"
                                                                    "mov %%eax, %%gs\n"
        :
        :
        : "eax", "memory");
}

void gdt_init(void)
{
    memset(gdt_entries, 0, sizeof(gdt_entries));

    set_entry(GDT_SELECTOR_KERNEL_CODE / sizeof(GdtEntry), 0, 0xFFFFF,
              ACCESS_PRESENT_RING0 | ACCESS_CODE_SEGMENT, FLAGS_GRANULAR_32BIT);
    set_entry(GDT_SELECTOR_KERNEL_DATA / sizeof(GdtEntry), 0, 0xFFFFF,
              ACCESS_PRESENT_RING0 | ACCESS_DATA_SEGMENT, FLAGS_GRANULAR_32BIT);

    /* The thread-data descriptor spans nothing until a thread block exists. */
    set_entry(GDT_SELECTOR_THREAD_DATA / sizeof(GdtEntry), 0, 0,
              ACCESS_PRESENT_RING0 | ACCESS_DATA_SEGMENT, FLAGS_BYTE_32BIT);

    load();
}

void gdt_set_thread_data(uint32_t base, uint32_t size)
{
    uint32_t limit = (size == 0) ? 0 : size - 1;

    set_entry(GDT_SELECTOR_THREAD_DATA / sizeof(GdtEntry), base, limit,
              ACCESS_PRESENT_RING0 | ACCESS_DATA_SEGMENT, FLAGS_BYTE_32BIT);

    load();
}

void gdt_load_thread_selector(void)
{
    __asm__ __volatile__("mov %0, %%fs" : : "r"((uint16_t) GDT_SELECTOR_THREAD_DATA));
}

void gdt_clear_thread_selector(void)
{
    __asm__ __volatile__("mov %0, %%fs" : : "r"((uint16_t) GDT_SELECTOR_NULL));
}

bool gdt_is_installed(void)
{
    GdtRegister gdtr;
    __asm__ __volatile__("sgdt %0" : "=m"(gdtr));

    return gdtr.base == (uint32_t) (uintptr_t) gdt_entries &&
           gdtr.limit == (uint16_t) (sizeof(gdt_entries) - 1);
}
