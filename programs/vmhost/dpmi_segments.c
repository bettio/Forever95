/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The DPMI host's descriptors, INT 31h 0000h to 000Dh, as Windows 95 answered
 * D3SEL (ADR-337).
 *
 * A selector is known by its index alone, whatever privilege it asks for. One
 * the client was not given, or gave back, is refused by the calls that read
 * or change a descriptor, but 000Ch takes a free one and 0001h succeeds on
 * it; one past what the table covers is refused by all. The table covers a
 * page of descriptors at first and grows a page at a time.
 */
#include "dpmi_state.h"

#include <stddef.h>

#include "dos_calls.h"
#include "segments.h"

#define DESCRIPTOR_SIZE 8U
#define SELECTOR_TABLE 0x0004U
#define SELECTOR_PRIVILEGE 0x0003U
#define SELECTOR_NEXT 8U

/* A descriptor's high doubleword, and what the calls take of it. */
#define HIGH_BASE 0xFF0000FFU
#define HIGH_ACCESS 0x0000FF00U
#define HIGH_LIMIT 0x000F0000U
#define HIGH_RESERVED 0x00200000U
#define HIGH_BIG 0x00400000U
#define HIGH_GRANULAR 0x00800000U
#define HIGH_EXTENDED 0x00F00000U
#define HIGH_PRIVILEGE 0x00006000U
#define HIGH_PRIVILEGE_SHIFT 13U
/* A data segment that can be written, present, its privilege aside. */
#define HIGH_DATA 0x00009200U
#define ACCESS_SHIFT 8U
#define ACCESS_PRIVILEGE 0x60U
#define ACCESS_SEGMENT 0x10U
#define BYTE_LIMIT_MAX 0x000FFFFFU
#define PAGE_OFFSET 0x00000FFFU

/* The one descriptor of Windows 95's own table that every program reaches: the BIOS's data. */
#define BIOS_DATA_SELECTOR 0x0040U
#define BIOS_DATA_BASE 0x0400U
#define BIOS_DATA_LAST 0x02FFU

/* The doubleword CX:DX holds. */
static uint32_t long_of(const GuestRegs *regs)
{
    return ((regs->ecx & DPMI_WORD) << 16) | (regs->edx & DPMI_WORD);
}

static uint32_t base_of(CpuDescriptor descriptor)
{
    return (descriptor.low >> 16) | ((descriptor.high & 0xFFU) << 16) |
           (descriptor.high & 0xFF000000U);
}

static CpuDescriptor with_base(CpuDescriptor descriptor, uint32_t base)
{
    descriptor.low = (descriptor.low & DPMI_WORD) | (base << 16);
    descriptor.high =
        (descriptor.high & ~HIGH_BASE) | ((base >> 16) & 0xFFU) | (base & 0xFF000000U);

    return descriptor;
}

/* The limit in bytes, or in pages where it takes more than a byte count can say. */
static CpuDescriptor with_limit(CpuDescriptor descriptor, uint32_t limit)
{
    descriptor.high &= ~(HIGH_LIMIT | HIGH_GRANULAR);
    if (limit > BYTE_LIMIT_MAX) {
        limit >>= 12;
        descriptor.high |= HIGH_GRANULAR;
    }
    descriptor.low = (descriptor.low & ~DPMI_WORD) | (limit & DPMI_WORD);
    descriptor.high |= limit & HIGH_LIMIT;

    return descriptor;
}

/*
 * The descriptor put in the table. What the kernel does not take, only the
 * VM's own copy has: the reserved bit, which Windows 95 kept for 000Bh to
 * read back, and a segment of the system's privilege, which no program could
 * load anyway.
 */
static bool set_one(Vm *vm, uint16_t selector, CpuDescriptor descriptor)
{
    CpuDescriptor taken = {descriptor.low, descriptor.high & ~HIGH_RESERVED};

    if ((descriptor.high & HIGH_PRIVILEGE) != HIGH_PRIVILEGE) {
        cpu_segments_clear(vm, selector, 1);
    } else if (!cpu_segments_set(vm, selector, 1, &taken)) {
        return false;
    }
    vm->segments->entries[CPU_SELECTOR_INDEX(selector)] = descriptor;

    return true;
}

bool dpmi_describe(Vm *vm, uint16_t selector, uint32_t base, uint32_t limit, uint8_t access,
                   bool big)
{
    CpuDescriptor descriptor = {0, ((uint32_t) access << ACCESS_SHIFT) | (big ? HIGH_BIG : 0U)};

    return set_one(vm, selector, with_limit(with_base(descriptor, base), limit));
}

static void own(DpmiClient *client, uint32_t index, bool owned)
{
    uint32_t bit = 1U << (index % 32U);

    client->owned[index / 32U] =
        owned ? client->owned[index / 32U] | bit : client->owned[index / 32U] & ~bit;
}

/* Whether @p selector is one a client was given: an inner client may name its outer's. */
static bool given(const Dpmi *dpmi, uint16_t selector)
{
    uint32_t index = CPU_SELECTOR_INDEX(selector);

    if ((selector & SELECTOR_TABLE) == 0) {
        return false;
    }
    for (const DpmiClient *client = dpmi->client; client != NULL; client = client->outer) {
        if (((client->owned[index / 32U] >> (index % 32U)) & 1U) != 0) {
            return true;
        }
    }

    return false;
}

/* Whether @p selector names a place in the table that is not the host's own. */
static bool reachable(const Dpmi *dpmi, const Vm *vm, uint16_t selector)
{
    return (selector & SELECTOR_TABLE) != 0 && CPU_SELECTOR_INDEX(selector) < dpmi->covered &&
           (given(dpmi, selector) || !cpu_selector_taken(vm, selector));
}

bool dpmi_selectors_take(Dpmi *dpmi, Vm *vm, uint32_t count, uint16_t *first_out)
{
    uint32_t run = 0;

    for (uint32_t index = dpmi->free_from; index < CPU_SELECTORS; index++) {
        run = cpu_selector_taken(vm, CPU_SELECTOR(index)) ? 0 : run + 1U;
        if (run != count) {
            continue;
        }

        uint32_t first = index + 1U - count;

        if (!cpu_selectors_take(vm, CPU_SELECTOR(first), count)) {
            return false;
        }
        for (uint32_t at = first; at <= index; at++) {
            own(dpmi->client, at, true);
        }
        if (first == dpmi->free_from) {
            dpmi->free_from = index + 1U;
        }
        while (dpmi->covered <= index) {
            dpmi->covered += DPMI_TABLE_STEP;
        }
        *first_out = CPU_SELECTOR(first);
        return true;
    }

    return false;
}

void dpmi_selectors_give(Dpmi *dpmi, Vm *vm, uint16_t first, uint32_t count)
{
    uint32_t index = CPU_SELECTOR_INDEX(first);

    cpu_selectors_free(vm, first, count);
    for (DpmiClient *client = dpmi->client; client != NULL; client = client->outer) {
        for (uint32_t at = index; at < index + count; at++) {
            own(client, at, false);
        }
    }
    if (index >= DPMI_NAMED && index < dpmi->free_from) {
        dpmi->free_from = index;
    }
}

/* The free selector @p selector, asked for by its name, made the client's. */
static bool take_one(Dpmi *dpmi, Vm *vm, uint16_t selector)
{
    if (!cpu_selectors_take(vm, selector, 1)) {
        return false;
    }
    own(dpmi->client, CPU_SELECTOR_INDEX(selector), true);

    return true;
}

/* A selector just taken goes back when its descriptor was not @p set. */
static bool kept(Dpmi *dpmi, Vm *vm, uint16_t selector, bool set)
{
    if (!set) {
        dpmi_selectors_give(dpmi, vm, selector, 1);
    }

    return set;
}

/* From the end of the table's first page down, out of the way of the clients' own. */
bool dpmi_selector_own(Vm *vm, uint16_t *selector_out)
{
    for (uint32_t index = DPMI_TABLE_STEP; index-- > DPMI_NAMED;) {
        if (cpu_selectors_take(vm, CPU_SELECTOR(index), 1)) {
            *selector_out = CPU_SELECTOR(index);
            return true;
        }
    }

    return false;
}

bool dpmi_segment_selector(Dpmi *dpmi, Vm *vm, uint16_t paragraph, uint16_t *selector_out)
{
    DpmiClient *client = dpmi->client;
    DpmiSegment *segment = client->segments;

    while (segment != NULL && segment->paragraph != paragraph) {
        segment = segment->next;
    }
    if (segment != NULL) {
        *selector_out = segment->selector;
        return true;
    }
    segment = dpmi_take(dpmi, sizeof(*segment));
    if (segment == NULL) {
        return false;
    }
    if (!dpmi_selectors_take(dpmi, vm, 1, &segment->selector)) {
        dpmi_give(dpmi, segment);
        return false;
    }
    if (!dpmi_describe(vm, segment->selector, (uint32_t) paragraph << 4, DPMI_WORD, DPMI_DATA,
                       false)) {
        dpmi_selectors_give(dpmi, vm, segment->selector, 1);
        dpmi_give(dpmi, segment);
        return false;
    }
    segment->paragraph = paragraph;
    segment->next = client->segments;
    client->segments = segment;
    *selector_out = segment->selector;

    return true;
}

bool dpmi_selector_paragraph(const Vm *vm, uint16_t selector, uint16_t *paragraph_out)
{
    CpuDescriptor descriptor;

    if (!cpu_selector_taken(vm, selector) || !cpu_segment_get(vm, selector, &descriptor)) {
        return false;
    }

    uint32_t base = base_of(descriptor);

    if (base % 16U != 0 || base / 16U > DPMI_WORD) {
        return false;
    }
    *paragraph_out = (uint16_t) (base / 16U);

    return true;
}

/* The host's to give again, so 0001h leaves it: 0002h's, and the one DOS's pointers come with. */
static bool is_segment_selector(const Dpmi *dpmi, uint16_t selector)
{
    for (const DpmiClient *client = dpmi->client; client != NULL; client = client->outer) {
        if (client->low_selector != 0 &&
            CPU_SELECTOR_INDEX(client->low_selector) == CPU_SELECTOR_INDEX(selector)) {
            return true;
        }
        for (const DpmiSegment *segment = client->segments; segment != NULL;
             segment = segment->next) {
            if (CPU_SELECTOR_INDEX(segment->selector) == CPU_SELECTOR_INDEX(selector)) {
                return true;
            }
        }
    }

    return false;
}

/* 0000h: AX is 0 when there are none, or none was asked for. */
static bool allocate(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    uint32_t count = regs->ecx & DPMI_WORD;
    uint16_t first;

    dos_set_word(&regs->eax, 0);
    if (count == 0 || !dpmi_selectors_take(dpmi, vm, count, &first)) {
        return false;
    }
    for (uint32_t at = 0; at < count; at++) {
        if (!dpmi_describe(vm, (uint16_t) (first + at * SELECTOR_NEXT), 0, 0, DPMI_DATA, false)) {
            dpmi_selectors_give(dpmi, vm, first, count);
            return false;
        }
    }
    dos_set_word(&regs->eax, first);

    return true;
}

static void forget(uint16_t *selector, uint32_t index)
{
    if ((*selector & SELECTOR_TABLE) != 0 && CPU_SELECTOR_INDEX(*selector) == index) {
        *selector = 0;
    }
}

void dpmi_selector_end(Dpmi *dpmi, Vm *vm, GuestRegs *regs, uint16_t selector)
{
    uint32_t index = CPU_SELECTOR_INDEX(selector);

    dpmi_selectors_give(dpmi, vm, selector, 1);
    forget(&regs->ds, index);
    forget(&regs->es, index);
    forget(&regs->fs, index);
    forget(&regs->gs, index);
}

/* 0001h. One of 0002h's is not given back, since 0002h gives it again for its paragraph. */
static bool release(Dpmi *dpmi, Vm *vm, GuestRegs *regs, uint16_t selector)
{
    if (!reachable(dpmi, vm, selector)) {
        return false;
    }
    if (given(dpmi, selector) && !is_segment_selector(dpmi, selector)) {
        dpmi_selector_end(dpmi, vm, regs, selector);
    }

    return true;
}

/*
 * 000Ah: a data segment over what the selector covers, whatever that is: not
 * null and inside its table is all that is asked of it. It has its source's
 * privilege, which the answer asks for too, so the alias of a system's
 * segment or of a free selector is one the program cannot load. PROVISIONAL:
 * what a selector of the system's own table covers, but the BIOS's data's, is
 * nothing.
 */
static bool alias(Dpmi *dpmi, Vm *vm, GuestRegs *regs, uint16_t selector)
{
    CpuDescriptor from = {0, 0};
    uint16_t made;

    if ((selector & ~SELECTOR_PRIVILEGE) == 0) {
        return false;
    }
    if ((selector & ~SELECTOR_PRIVILEGE) == BIOS_DATA_SELECTOR) {
        from = cpu_descriptor(BIOS_DATA_BASE, BIOS_DATA_LAST, CpuSegmentData16);
    } else if ((selector & SELECTOR_TABLE) != 0) {
        if (CPU_SELECTOR_INDEX(selector) >= dpmi->covered) {
            return false;
        }
        (void) cpu_segment_get(vm, selector, &from);
    }
    from.high = (from.high & (HIGH_BASE | HIGH_LIMIT | HIGH_BIG | HIGH_GRANULAR | HIGH_PRIVILEGE)) |
                HIGH_DATA;
    if (!dpmi_selectors_take(dpmi, vm, 1, &made) ||
        !kept(dpmi, vm, made, set_one(vm, made, from))) {
        return false;
    }
    dos_set_word(&regs->eax,
                 (uint16_t) ((made & ~SELECTOR_PRIVILEGE) |
                             ((from.high >> HIGH_PRIVILEGE_SHIFT) & SELECTOR_PRIVILEGE)));

    return true;
}

/* 000Bh: the descriptor's eight bytes into ES:(E)DI. */
static bool give_descriptor(Vm *vm, const GuestRegs *regs, uint16_t selector)
{
    CpuDescriptor descriptor;
    uint8_t bytes[DESCRIPTOR_SIZE];

    if (!cpu_segment_get(vm, selector, &descriptor)) {
        return false;
    }
    for (uint32_t at = 0; at < 4U; at++) {
        bytes[at] = (uint8_t) (descriptor.low >> (8U * at));
        bytes[4U + at] = (uint8_t) (descriptor.high >> (8U * at));
    }

    return cpu_write(vm, regs->es, cpu_offset(vm, regs->edi), bytes, sizeof(bytes));
}

/*
 * 000Ch: eight bytes from ES:(E)DI, a segment of privilege 3, present or
 * not, and nothing else asked of them. A selector that was free is the
 * client's from then on.
 */
static bool take_descriptor(Dpmi *dpmi, Vm *vm, const GuestRegs *regs, uint16_t selector)
{
    CpuDescriptor descriptor = {0, 0};
    uint8_t bytes[DESCRIPTOR_SIZE];

    if (!reachable(dpmi, vm, selector) ||
        !cpu_read(vm, regs->es, cpu_offset(vm, regs->edi), bytes, sizeof(bytes)) ||
        (bytes[5] & (ACCESS_SEGMENT | ACCESS_PRIVILEGE)) != (ACCESS_SEGMENT | ACCESS_PRIVILEGE)) {
        return false;
    }
    for (uint32_t at = 0; at < 4U; at++) {
        descriptor.low |= (uint32_t) bytes[at] << (8U * at);
        descriptor.high |= (uint32_t) bytes[4U + at] << (8U * at);
    }
    if (given(dpmi, selector)) {
        return set_one(vm, selector, descriptor);
    }

    return take_one(dpmi, vm, selector) &&
           kept(dpmi, vm, selector, set_one(vm, selector, descriptor));
}

/* 000Dh: one of the first sixteen, by its name, while it is free. */
static bool take_named(Dpmi *dpmi, Vm *vm, uint16_t selector)
{
    return CPU_SELECTOR_INDEX(selector) < DPMI_NAMED && take_one(dpmi, vm, selector) &&
           kept(dpmi, vm, selector, dpmi_describe(vm, selector, 0, 0, DPMI_DATA, false));
}

bool dpmi_segments_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    uint16_t selector = (uint16_t) (regs->ebx & DPMI_WORD);
    CpuDescriptor descriptor = {0, 0};
    uint32_t value = long_of(regs);
    uint32_t rights = regs->ecx & DPMI_WORD;
    uint16_t answer;

    if (given(dpmi, selector)) {
        (void) cpu_segment_get(vm, selector, &descriptor);
    }
    switch (regs->eax & 0xFFU) {
    case 0x00:
        return allocate(dpmi, vm, regs);
    case 0x01:
        return release(dpmi, vm, regs, selector);
    case 0x02:
        if (!dpmi_segment_selector(dpmi, vm, selector, &answer)) {
            return false;
        }
        dos_set_word(&regs->eax, answer);
        return true;
    case 0x03:
        dos_set_word(&regs->eax, SELECTOR_NEXT);
        return true;
    /* DPMI 0.9 has no such functions, and Windows 95 takes them and does nothing. */
    case 0x04:
    case 0x05:
        return true;
    case 0x06:
        if (!given(dpmi, selector)) {
            return false;
        }
        dos_set_word(&regs->ecx, (uint16_t) (base_of(descriptor) >> 16));
        dos_set_word(&regs->edx, (uint16_t) base_of(descriptor));
        return true;
    case 0x07:
        return given(dpmi, selector) && set_one(vm, selector, with_base(descriptor, value));
    /* A limit counted in pages ends where one does. */
    case 0x08:
        return given(dpmi, selector) &&
               (value <= BYTE_LIMIT_MAX || (value & PAGE_OFFSET) == PAGE_OFFSET) &&
               set_one(vm, selector, with_limit(descriptor, value));
    /* CL the access byte, made privilege 3; CH's upper half the limit's byte's. */
    case 0x09:
        descriptor.high = (descriptor.high & ~(HIGH_ACCESS | HIGH_EXTENDED)) |
                          (((rights & 0xFFU) | ACCESS_PRIVILEGE) << ACCESS_SHIFT) |
                          ((rights << 8) & HIGH_EXTENDED);
        return given(dpmi, selector) && (rights & ACCESS_SEGMENT) != 0 &&
               set_one(vm, selector, descriptor);
    case 0x0A:
        return alias(dpmi, vm, regs, selector);
    case 0x0B:
        return given(dpmi, selector) && give_descriptor(vm, regs, selector);
    case 0x0C:
        return take_descriptor(dpmi, vm, regs, selector);
    case 0x0D:
        return take_named(dpmi, vm, selector);
    default:
        return false;
    }
}
