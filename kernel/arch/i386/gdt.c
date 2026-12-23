/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdt.h"

#include "libk.h"

#define GDT_ENTRIES_LEN 9

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)

/* Present code/data segments, for ring 0 and for ring 3. */
#define ACCESS_PRESENT_RING0 0x90
#define ACCESS_PRESENT_RING3 0xF0
#define ACCESS_CODE_SEGMENT 0x1A
#define ACCESS_DATA_SEGMENT 0x12

/* Present, ring 0, available 32-bit TSS: a system descriptor, not code/data. */
#define ACCESS_TASK_STATE 0x89

/* Present, ring 0, an LDT: a system descriptor only LLDT loads. */
#define ACCESS_LOCAL_TABLE 0x82

/* A TSS descriptor has neither granularity nor an operand size. */
#define FLAGS_SYSTEM 0x00

/* 4 KiB granularity with a 32-bit default operand size. */
#define FLAGS_GRANULAR_32BIT 0xC0

/* Byte granularity with a 32-bit default operand size. */
#define FLAGS_BYTE_32BIT 0x40

/* The same with a 16-bit one. */
#define FLAGS_BYTE_16BIT 0x00

/* Marked as loaded already, which Windows 95's reads (D3ENTRY: F3h). */
#define ACCESS_ACCESSED 0x01

#define BIOS_DATA_BASE 0x400U
#define BIOS_DATA_SIZE 0x300U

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
 * Every selector is the one the protected-runtime ABI freezes, so a change
 * here is a change to that ABI and has to go through an ADR (ADR-047,
 * ADR-058).
 */
_Static_assert(GDT_SELECTOR_KERNEL_CODE == 0x08 && GDT_SELECTOR_KERNEL_DATA == 0x10 &&
                   GDT_SELECTOR_USER_CODE == 0x1B && GDT_SELECTOR_USER_DATA == 0x23 &&
                   GDT_SELECTOR_TASK_STATE == 0x28 && GDT_SELECTOR_THREAD_DATA == 0x33,
               "selectors are frozen by PRABI-1");
_Static_assert(GDT_SELECTOR_LDT == 0x38, "the LDT's descriptor follows them (ADR-267)");
_Static_assert(GDT_SELECTOR_BIOS_DATA == 0x40, "Windows 95's selector for the BIOS's data");
_Static_assert(GDT_SELECTOR_BIOS_DATA / sizeof(GdtEntry) < GDT_ENTRIES_LEN,
               "every selector has a slot in the table");

static GdtEntry gdt_entries[GDT_ENTRIES_LEN];

static size_t index_of(uint32_t selector)
{
    return selector / sizeof(GdtEntry);
}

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
     * selectors are reloaded by hand afterwards. GS is the null selector, as
     * everywhere in the kernel (ADR-352): every thread switch comes through
     * here, and a thread switched to inside the kernel goes on with what it
     * finds.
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
                                                                    "xor %%eax, %%eax\n"
                                                                    "mov %%eax, %%gs\n"
        :
        :
        : "eax", "memory");
}

void gdt_init(void)
{
    memset(gdt_entries, 0, sizeof(gdt_entries));

    set_entry(index_of(GDT_SELECTOR_KERNEL_CODE), 0, 0xFFFFF,
              ACCESS_PRESENT_RING0 | ACCESS_CODE_SEGMENT, FLAGS_GRANULAR_32BIT);
    set_entry(index_of(GDT_SELECTOR_KERNEL_DATA), 0, 0xFFFFF,
              ACCESS_PRESENT_RING0 | ACCESS_DATA_SEGMENT, FLAGS_GRANULAR_32BIT);
    set_entry(index_of(GDT_SELECTOR_USER_CODE), 0, 0xFFFFF,
              ACCESS_PRESENT_RING3 | ACCESS_CODE_SEGMENT, FLAGS_GRANULAR_32BIT);
    set_entry(index_of(GDT_SELECTOR_USER_DATA), 0, 0xFFFFF,
              ACCESS_PRESENT_RING3 | ACCESS_DATA_SEGMENT, FLAGS_GRANULAR_32BIT);

    /*
     * The thread-data descriptor spans nothing until a thread block exists.
     * It is ring 3 because the program loads it; the kernel can load it too.
     */
    set_entry(index_of(GDT_SELECTOR_THREAD_DATA), 0, 0, ACCESS_PRESENT_RING3 | ACCESS_DATA_SEGMENT,
              FLAGS_BYTE_32BIT);
    set_entry(index_of(GDT_SELECTOR_BIOS_DATA), BIOS_DATA_BASE, BIOS_DATA_SIZE - 1U,
              ACCESS_PRESENT_RING3 | ACCESS_DATA_SEGMENT | ACCESS_ACCESSED, FLAGS_BYTE_16BIT);

    load();

    /*
     * The LDT's slot stays empty until a process has a table, and no table is
     * in use: a program's selector naming one finds none (ADR-267).
     */
    __asm__ __volatile__("lldt %w0" : : "r"((uint16_t) GDT_SELECTOR_NULL));
}

void gdt_install_task_state(uint32_t base, uint32_t size)
{
    set_entry(index_of(GDT_SELECTOR_TASK_STATE), base, size - 1, ACCESS_TASK_STATE, FLAGS_SYSTEM);

    load();

    __asm__ __volatile__("ltr %w0" : : "r"((uint16_t) GDT_SELECTOR_TASK_STATE));
}

/*
 * Only the thread-data entry is rewritten. Loading the task register marked
 * the TSS descriptor busy in this table, and reloading the table as it stands
 * keeps it that way, which is what the CPU expects of the task it is running.
 */
void gdt_set_thread_data(uint32_t base, uint32_t size)
{
    uint32_t limit = (size == 0) ? 0 : size - 1;

    set_entry(index_of(GDT_SELECTOR_THREAD_DATA), base, limit,
              ACCESS_PRESENT_RING3 | ACCESS_DATA_SEGMENT, FLAGS_BYTE_32BIT);

    load();
}

/*
 * LLDT reads the descriptor from the table in memory, so no LGDT is needed;
 * LDTR keeps what it read, so it is loaded again whenever the table moves.
 */
void gdt_set_local_table(uint32_t base, uint32_t size)
{
    if (size == 0) {
        memset(&gdt_entries[index_of(GDT_SELECTOR_LDT)], 0, sizeof(GdtEntry));
        __asm__ __volatile__("lldt %w0" : : "r"((uint16_t) GDT_SELECTOR_NULL) : "memory");
        return;
    }

    set_entry(index_of(GDT_SELECTOR_LDT), base, size - 1U, ACCESS_LOCAL_TABLE, FLAGS_SYSTEM);
    __asm__ __volatile__("lldt %w0" : : "r"((uint16_t) GDT_SELECTOR_LDT) : "memory");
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
