/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A DPMI client's memory, as Windows 95 answered D3MEM (ADR-339): DOS memory
 * by 0100h to 0102h, blocks past the megabyte by 0501h to 0503h, their
 * amounts by 0500h, what 0600h to 0703h say of a paging there is none of
 * here, physical memory by 0800h, and DOS's own 48h, 49h and 4Ah, which give
 * a client memory past the megabyte, known by its selector.
 *
 * What differs. The amounts are what the machine has free, where Windows 95
 * counts on its swap file. 0800h reaches the megabyte, and for the BIOS's
 * copy below 4 GB the DOS box's own ROM, where Windows 95 took any range. And
 * 49h gives a 16-bit client's block back after a 4Ah that failed, which it
 * refused there.
 */
#include "dpmi_state.h"

#include <stddef.h>

#include "dos_calls.h"
#include "dos_memory.h"

#define KILOBYTE 1024U
#define PAGE_SIZE 4096U
#define PARAGRAPH 16U
#define SEGMENT_SIZE 0x10000U
#define SELECTOR_NEXT 8U

/* 0500h's answer: twelve doublewords, of which Windows 95 leaves the last three at -1. */
#define AMOUNTS 12U
#define AMOUNTS_SIZE (AMOUNTS * 4U)
#define AMOUNT_NONE 0xFFFFFFFFU

#define ERROR_NOT_ENOUGH_MEMORY 8U
#define ERROR_INVALID_BLOCK 9U
/* What 48h gives a 16-bit client at most: FFFFh only asks how much there is (D3MEM). */
#define PARAGRAPHS_MOST 0xFFFEU

/* The BIOS's 64 KB as the processor finds them at its reset, and where the megabyte has them. */
#define ROM_HIGH 0xFFFF0000U
#define ROM_LOW 0x000F0000U

typedef enum
{
    /* 0100h's: a block of DOS's own chain. */
    DpmiMemoryDos,
    /* 0501h's, known by its address. */
    DpmiMemoryBlock,
    /* INT 21h 48h's, known by its first selector. */
    DpmiMemoryProgram
} dpmi_memory_t;

struct DpmiMemory
{
    DpmiMemory *next;
    dpmi_memory_t kind;
    uint32_t linear;
    /* The bytes it takes, in whole pages past the megabyte; and those its selectors cover. */
    uint32_t size;
    uint32_t covers;
    /* Its selectors, one after the other from the first: none for 0501h's. */
    uint16_t selector;
    uint32_t selectors;
};

/* A doubleword in two registers' words. */
static uint32_t pair(uint32_t high, uint32_t low)
{
    return ((high & DPMI_WORD) << 16) | (low & DPMI_WORD);
}

static void answer_pair(uint32_t *high, uint32_t *low, uint32_t value)
{
    dos_set_word(high, (uint16_t) (value >> 16));
    dos_set_word(low, (uint16_t) (value & DPMI_WORD));
}

/* The whole pages @p size bytes take: 0 for none, and for more than an address can say. */
static uint32_t whole_pages(uint32_t size)
{
    return (size + PAGE_SIZE - 1U) & ~(PAGE_SIZE - 1U);
}

/* The bytes the clients may still have: what is free, inside the settings' limit. */
static uint32_t bytes_free(const Dpmi *dpmi, Vm *vm)
{
    uint32_t free = vm->backend->memory_free(vm) & ~(PAGE_SIZE - 1U);
    uint32_t held = 0;

    if (dpmi->amounts.limit == DPMI_NO_LIMIT) {
        return free;
    }
    for (const DpmiClient *client = dpmi->client; client != NULL; client = client->outer) {
        for (const DpmiMemory *memory = client->memory; memory != NULL; memory = memory->next) {
            held += memory->kind == DpmiMemoryDos ? 0U : memory->size / KILOBYTE;
        }
    }

    uint32_t left = held < dpmi->amounts.limit ? dpmi->amounts.limit - held : 0;

    return free / KILOBYTE < left ? free : left * KILOBYTE;
}

static DpmiMemory *memory_note(Dpmi *dpmi, dpmi_memory_t kind, uint32_t linear, uint32_t size)
{
    DpmiMemory *memory = dpmi_take(dpmi, sizeof(*memory));

    if (memory != NULL) {
        memory->kind = kind;
        memory->linear = linear;
        memory->size = size;
        memory->next = dpmi->client->memory;
        dpmi->client->memory = memory;
    }

    return memory;
}

static void memory_forget(Dpmi *dpmi, DpmiMemory *memory)
{
    DpmiMemory **link = &dpmi->client->memory;

    while (*link != memory) {
        link = &(*link)->next;
    }
    *link = memory->next;
    dpmi_give(dpmi, memory);
}

/* @p size bytes past the megabyte, in whole pages; NULL when they are not to be had. */
static DpmiMemory *block_take(Dpmi *dpmi, Vm *vm, dpmi_memory_t kind, uint32_t size)
{
    uint32_t bytes = whole_pages(size);
    uint32_t linear;
    DpmiMemory *memory;

    if (bytes == 0 || bytes > bytes_free(dpmi, vm) || !cpu_memory_take(vm, bytes, &linear)) {
        return NULL;
    }
    memory = memory_note(dpmi, kind, linear, bytes);
    if (memory == NULL) {
        vm->backend->memory_release(vm, linear);
    }

    return memory;
}

static void block_give(Dpmi *dpmi, Vm *vm, DpmiMemory *memory)
{
    vm->backend->memory_release(vm, memory->linear);
    memory_forget(dpmi, memory);
}

/*
 * One that shrinks stays where it is; one that grows goes to another place
 * with what it held (D3MEM), and needs room for both until it has.
 */
static bool block_resize(const Dpmi *dpmi, Vm *vm, DpmiMemory *memory, uint32_t size)
{
    uint32_t bytes = whole_pages(size);
    uint32_t linear;

    if (bytes == 0) {
        return false;
    }
    if (bytes <= memory->size) {
        vm->backend->memory_shrink(vm, memory->linear, bytes);
        memory->size = bytes;
        return true;
    }
    if (bytes - memory->size > bytes_free(dpmi, vm) || bytes > vm->backend->memory_free(vm) ||
        !cpu_memory_take(vm, bytes, &linear)) {
        return false;
    }
    if (!cpu_memory_copy(vm, linear, memory->linear, memory->size)) {
        vm->backend->memory_release(vm, linear);
        return false;
    }
    vm->backend->memory_release(vm, memory->linear);
    memory->linear = linear;
    memory->size = bytes;

    return true;
}

/* A 16-bit client has a selector for each 64 KB of a block: its offsets reach no further. */
static uint32_t selectors_for(const DpmiClient *client, uint32_t covers)
{
    return client->wide || covers == 0 ? 1U : (covers + SEGMENT_SIZE - 1U) / SEGMENT_SIZE;
}

/* The first of a block's selectors covers all of it, each other one its own 64 KB. */
static bool cover(Vm *vm, const DpmiMemory *memory)
{
    for (uint32_t at = 0; at < memory->selectors; at++) {
        uint32_t from = at * SEGMENT_SIZE;
        uint32_t size = memory->covers - from;

        if (at != 0 && size > SEGMENT_SIZE) {
            size = SEGMENT_SIZE;
        }
        if (!dpmi_describe(vm, (uint16_t) (memory->selector + at * SELECTOR_NEXT),
                           memory->linear + from, size == 0 ? 0 : size - 1U, DPMI_DATA, false)) {
            return false;
        }
    }

    return true;
}

static bool selectors_make(Dpmi *dpmi, Vm *vm, DpmiMemory *memory, uint32_t covers)
{
    uint32_t count = selectors_for(dpmi->client, covers);

    if (!dpmi_selectors_take(dpmi, vm, count, &memory->selector)) {
        return false;
    }
    memory->selectors = count;
    memory->covers = covers;
    if (!cover(vm, memory)) {
        dpmi_selectors_give(dpmi, vm, memory->selector, count);
        return false;
    }

    return true;
}

/* The selectors after a resize, over the block where it is now: what it needs no more goes back. */
static bool selectors_follow(Dpmi *dpmi, Vm *vm, DpmiMemory *memory, uint32_t covers)
{
    uint32_t count = selectors_for(dpmi->client, covers);

    if (count < memory->selectors) {
        dpmi_selectors_give(dpmi, vm, (uint16_t) (memory->selector + count * SELECTOR_NEXT),
                            memory->selectors - count);
        memory->selectors = count;
    }
    memory->covers = covers;

    return cover(vm, memory);
}

/* A 16-bit client's block never grows to 64 KB or past it, whatever its size was (D3MEM). */
static bool may_cover(const DpmiClient *client, const DpmiMemory *memory, uint32_t covers)
{
    return client->wide || covers <= memory->covers || covers < SEGMENT_SIZE;
}

static DpmiMemory *selected(const DpmiClient *client, dpmi_memory_t kind, uint32_t selector)
{
    DpmiMemory *memory = client->memory;

    while (memory != NULL &&
           (memory->kind != kind || memory->selector != (uint16_t) (selector & DPMI_WORD))) {
        memory = memory->next;
    }

    return memory;
}

/* A block's selectors given back, null from now on where @p regs hold one. */
static void selectors_end(Dpmi *dpmi, Vm *vm, GuestRegs *regs, const DpmiMemory *memory)
{
    for (uint32_t at = 0; at < memory->selectors; at++) {
        dpmi_selector_end(dpmi, vm, regs, (uint16_t) (memory->selector + at * SELECTOR_NEXT));
    }
}

/* DOS's refusal, and what it had at most: the two DOS answers INT 31h passes on. */
static bool dos_refused(GuestRegs *regs, uint16_t error, uint16_t largest)
{
    dos_set_word(&regs->eax, error);
    dos_set_word(&regs->ebx, largest);

    return false;
}

/* 0100h: BX paragraphs of DOS's memory, their segment in AX and their first selector in DX. */
static bool dos_block_take(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    uint32_t bytes = (regs->ebx & DPMI_WORD) * PARAGRAPH;
    uint16_t segment = 0;
    uint16_t largest = 0;
    uint16_t error = 0;

    if (!dos_memory_allocate(vm, dpmi->memory, dpmi->dos->psp, (uint16_t) (regs->ebx & DPMI_WORD),
                             &segment, &largest, &error)) {
        return dos_refused(regs, error, largest);
    }

    DpmiMemory *memory =
        memory_note(dpmi, DpmiMemoryDos, (uint32_t) segment * PARAGRAPH, bytes);

    if (memory == NULL || !selectors_make(dpmi, vm, memory, bytes)) {
        if (memory != NULL) {
            memory_forget(dpmi, memory);
        }
        (void) dos_memory_release(vm, segment);
        return false;
    }
    dos_set_word(&regs->eax, segment);
    dos_set_word(&regs->edx, memory->selector);

    return true;
}

/* 0101h, the block of the selector in DX. */
static bool dos_block_give(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    DpmiMemory *memory = selected(dpmi->client, DpmiMemoryDos, regs->edx);

    if (memory == NULL) {
        return false;
    }
    (void) dos_memory_release(vm, (uint16_t) (memory->linear / PARAGRAPH));
    selectors_end(dpmi, vm, regs, memory);
    memory_forget(dpmi, memory);

    return true;
}

/* 0102h: the block of the selector in DX made BX paragraphs. AX is its segment (D3MEM). */
static bool dos_block_resize(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    DpmiMemory *memory = selected(dpmi->client, DpmiMemoryDos, regs->edx);
    uint32_t bytes = (regs->ebx & DPMI_WORD) * PARAGRAPH;
    uint16_t segment;
    uint16_t largest = 0;
    uint16_t error = 0;

    if (memory == NULL || !may_cover(dpmi->client, memory, bytes)) {
        return false;
    }
    segment = (uint16_t) (memory->linear / PARAGRAPH);
    if (!dos_memory_resize(vm, segment, (uint16_t) (regs->ebx & DPMI_WORD), &largest, &error)) {
        return dos_refused(regs, error, largest);
    }
    memory->size = bytes;
    dos_set_word(&regs->eax, segment);

    return selectors_follow(dpmi, vm, memory, bytes);
}

/*
 * 0500h, into ES:(E)DI: the largest block in bytes, then in pages the most
 * that can be had unlocked and locked, the whole address space, what is
 * unlocked and what is free, the machine's memory, the address space still
 * free, and the swap file, which there is none of.
 */
static bool amounts(const Dpmi *dpmi, Vm *vm, const GuestRegs *regs)
{
    uint32_t largest = bytes_free(dpmi, vm);
    uint32_t pages = largest / PAGE_SIZE;
    uint32_t machine = dpmi->amounts.machine / (PAGE_SIZE / KILOBYTE);
    const uint32_t fields[AMOUNTS] = {largest, pages, pages, machine,     pages,       pages,
                                      machine, pages, 0,     AMOUNT_NONE, AMOUNT_NONE, AMOUNT_NONE};
    uint8_t bytes[AMOUNTS_SIZE];

    for (uint32_t at = 0; at < AMOUNTS_SIZE; at++) {
        bytes[at] = (uint8_t) (fields[at / 4U] >> (8U * (at % 4U)));
    }

    return cpu_write(vm, regs->es, cpu_offset(vm, regs->edi), bytes, sizeof(bytes));
}

/* A block's address in BX:CX, and its handle in SI:DI, which is the address again (D3MEM). */
static bool answer_block(GuestRegs *regs, const DpmiMemory *memory)
{
    answer_pair(&regs->ebx, &regs->ecx, memory->linear);
    answer_pair(&regs->esi, &regs->edi, memory->linear);

    return true;
}

static DpmiMemory *handled_block(const DpmiClient *client, uint32_t handle)
{
    DpmiMemory *memory = client->memory;

    while (memory != NULL && (memory->kind != DpmiMemoryBlock || memory->linear != handle)) {
        memory = memory->next;
    }

    return memory;
}

/* 0500h to 0503h; the others of DPMI 1.0 Windows 95 does not have either. */
static bool blocks_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    uint32_t size = pair(regs->ebx, regs->ecx);
    DpmiMemory *memory = handled_block(dpmi->client, pair(regs->esi, regs->edi));

    switch (regs->eax & 0xFFU) {
    case 0x00:
        return amounts(dpmi, vm, regs);
    case 0x01:
        memory = block_take(dpmi, vm, DpmiMemoryBlock, size);
        return memory != NULL && answer_block(regs, memory);
    case 0x02:
        if (memory == NULL) {
            return false;
        }
        block_give(dpmi, vm, memory);
        return true;
    case 0x03:
        return memory != NULL && block_resize(dpmi, vm, memory, size) && answer_block(regs, memory);
    default:
        return false;
    }
}

/*
 * Whether the guest has memory at @p linear: its megabyte, or a block of its
 * own. What is closed of the megabyte is there too, and is not read: that
 * would go through the card, and change the bytes it holds.
 */
static bool there(Vm *vm, uint32_t linear)
{
    const CpuClosed *closed = vm->closed;
    uint8_t byte;

    return (closed != NULL && linear - closed->linear < closed->size) ||
           vm->backend->read(vm, linear, &byte, 1);
}

/*
 * 0600h to 0604h and 0700h to 0703h, over SI:DI bytes at BX:CX. Nothing is
 * paged out here, so what is asked is done already: only which addresses
 * each takes is Windows 95's. PROVISIONAL: a range is looked at by its first
 * and its last byte.
 */
static bool paging_call(Vm *vm, GuestRegs *regs)
{
    uint32_t linear = pair(regs->ebx, regs->ecx);
    uint32_t size = pair(regs->esi, regs->edi);
    uint32_t last = linear + size - 1U;
    bool ours = size == 0 || (last >= linear && there(vm, linear) && there(vm, last));

    switch (regs->eax & DPMI_WORD) {
    case 0x0600:
    case 0x0601:
        return ours;
    /* A real-mode program's memory, which these two let be paged, is DOS's alone. */
    case 0x0602:
    case 0x0603:
        return ours && linear < CPU_MEMORY_SIZE;
    case 0x0604:
        answer_pair(&regs->ebx, &regs->ecx, PAGE_SIZE);
        return true;
    case 0x0702:
    case 0x0703:
        return ours && linear >= CPU_MEMORY_SIZE;
    default:
        return false;
    }
}

/*
 * 0800h: the physical SI:DI bytes at BX:CX as linear memory, and there is no
 * 0801h (D3MEM). Of a device's memory a program may ask for more than there
 * is: it has the start of it, and what it finds past the end is a fault.
 */
static bool physical_call(const Dpmi *dpmi, GuestRegs *regs)
{
    uint32_t address = pair(regs->ebx, regs->ecx);
    uint32_t size = pair(regs->esi, regs->edi);
    uint32_t device = 0;

    if ((regs->eax & 0xFFU) != 0) {
        return false;
    }
    if (address >= CPU_MEMORY_SIZE && dpmi->os->device != NULL) {
        device = dpmi->os->device(dpmi->os_context, address);
    }
    if (device != 0) {
        answer_pair(&regs->ebx, &regs->ecx, device);
        return true;
    }
    if (address >= ROM_HIGH) {
        address -= ROM_HIGH - ROM_LOW;
    }
    if (address >= CPU_MEMORY_SIZE || size > CPU_MEMORY_SIZE - address) {
        return false;
    }
    answer_pair(&regs->ebx, &regs->ecx, address);

    return true;
}

bool dpmi_memory_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    switch (regs->eax & DPMI_WORD) {
    case 0x0100:
        return dos_block_take(dpmi, vm, regs);
    case 0x0101:
        return dos_block_give(dpmi, vm, regs);
    case 0x0102:
        return dos_block_resize(dpmi, vm, regs);
    default:
        break;
    }
    switch ((regs->eax & DPMI_WORD) >> 8) {
    case 0x05:
        return blocks_call(dpmi, vm, regs);
    case 0x06:
    case 0x07:
        return paging_call(vm, regs);
    case 0x08:
        return physical_call(dpmi, regs);
    default:
        return false;
    }
}

static uint32_t paragraphs_most(const Vm *vm)
{
    return cpu_is_wide(vm) ? AMOUNT_NONE / PARAGRAPH : PARAGRAPHS_MOST;
}

static bool too_large(const Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    uint32_t paragraphs = bytes_free(dpmi, vm) / PARAGRAPH;

    if (paragraphs > paragraphs_most(vm)) {
        paragraphs = paragraphs_most(vm);
    }
    cpu_answer(vm, &regs->ebx, paragraphs);
    (void) dos_fail(regs, ERROR_NOT_ENOUGH_MEMORY);

    return true;
}

/* 48h: the block's selector in AX. PROVISIONAL: a block of no paragraphs has a page. */
static bool program_take(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    uint32_t paragraphs = cpu_offset(vm, regs->ebx);
    uint32_t bytes = paragraphs * PARAGRAPH;
    DpmiMemory *memory = NULL;

    if (paragraphs <= paragraphs_most(vm)) {
        memory = block_take(dpmi, vm, DpmiMemoryProgram, bytes == 0 ? 1U : bytes);
    }
    if (memory == NULL) {
        return too_large(dpmi, vm, regs);
    }
    if (!selectors_make(dpmi, vm, memory, bytes)) {
        block_give(dpmi, vm, memory);
        return too_large(dpmi, vm, regs);
    }
    dos_set_word(&regs->eax, memory->selector);
    (void) dos_succeed(regs);

    return true;
}

static bool program_resize(Dpmi *dpmi, Vm *vm, GuestRegs *regs, DpmiMemory *memory)
{
    uint32_t paragraphs = cpu_offset(vm, regs->ebx);
    uint32_t bytes = paragraphs * PARAGRAPH;

    if (paragraphs > paragraphs_most(vm) || !may_cover(dpmi->client, memory, bytes) ||
        !block_resize(dpmi, vm, memory, bytes == 0 ? 1U : bytes) ||
        !selectors_follow(dpmi, vm, memory, bytes)) {
        return too_large(dpmi, vm, regs);
    }
    (void) dos_succeed(regs);

    return true;
}

bool dpmi_program_memory(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    uint32_t function = (regs->eax >> 8) & 0xFFU;
    DpmiMemory *memory = selected(dpmi->client, DpmiMemoryProgram, regs->es);

    if (function == 0x48U) {
        return program_take(dpmi, vm, regs);
    }
    if (function != 0x49U && function != 0x4AU) {
        return false;
    }
    if (memory == NULL) {
        (void) dos_fail(regs, ERROR_INVALID_BLOCK);
        return true;
    }
    if (function == 0x4AU) {
        return program_resize(dpmi, vm, regs, memory);
    }
    selectors_end(dpmi, vm, regs, memory);
    block_give(dpmi, vm, memory);
    (void) dos_succeed(regs);

    return true;
}

void dpmi_memory_end(Dpmi *dpmi, Vm *vm)
{
    while (dpmi->client->memory != NULL) {
        DpmiMemory *memory = dpmi->client->memory;

        /* DOS takes its own back with the rest of the program's. */
        if (memory->kind == DpmiMemoryDos) {
            memory_forget(dpmi, memory);
        } else {
            block_give(dpmi, vm, memory);
        }
    }
}
