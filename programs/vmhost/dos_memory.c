/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOS's memory as Windows 95's DOS box keeps it (D1MEM; PROVISIONAL, one
 * sample). Each block has a paragraph before it, its arena header: 'M' when
 * more follow and 'Z' for the last, its owner's PSP (0 when free) and its
 * size in paragraphs.
 *
 * Free blocks are not joined when they are freed, only when 48h or 4Ah
 * walks past them. A resize that cannot be met leaves its block as large as
 * it could be, and answers that size. Last fit takes the highest free block
 * that is large enough and carves from its top.
 */
#include "dos_memory.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "dos_calls.h"

#define ARENA_MORE 'M'
#define ARENA_LAST 'Z'
#define ARENA_FREE 0U
#define ARENA_HEADER 5U
#define SEGMENT_MAX 0xFFFFU

#define FIT_MASK 0x03U
#define FIT_FIRST 0U
#define FIT_BEST 1U
#define FIT_LAST 2U
/*
 * 5801h also takes "upper memory first" and "upper memory only", which ask
 * for memory there is none of here: kept, read back by 5800h, and met from
 * conventional memory.
 */
#define STRATEGY_VALID_BITS 0x00C3U
#define STRATEGY_HIGH_BOTH 0x00C0U

#define ERROR_INVALID_FUNCTION 1U
#define ERROR_ARENA_TRASHED 7U
#define ERROR_NOT_ENOUGH_MEMORY 8U
#define ERROR_INVALID_BLOCK 9U

typedef struct
{
    uint8_t kind;
    uint16_t owner;
    uint16_t size;
} Arena;

static uint8_t ah_of(const GuestRegs *regs)
{
    return (uint8_t) ((regs->eax >> 8) & 0xFFU);
}

static uint8_t al_of(const GuestRegs *regs)
{
    return (uint8_t) (regs->eax & 0xFFU);
}

/* The header at @p segment, false when there is none: neither 'M' nor 'Z'. */
static bool read_arena(Vm *vm, uint16_t segment, Arena *arena)
{
    uint8_t bytes[ARENA_HEADER];

    if (!cpu_low_read(vm, segment, 0, bytes, sizeof(bytes))) {
        return false;
    }
    arena->kind = bytes[0];
    arena->owner = (uint16_t) (bytes[1] | (bytes[2] << 8));
    arena->size = (uint16_t) (bytes[3] | (bytes[4] << 8));

    return arena->kind == ARENA_MORE || arena->kind == ARENA_LAST;
}

/* Only the kind, owner and size, as DOS writes a header: the name bytes stay as they were. */
static bool write_arena(Vm *vm, uint16_t segment, const Arena *arena)
{
    uint8_t bytes[ARENA_HEADER] = {
        arena->kind,
        (uint8_t) (arena->owner & 0xFFU),
        (uint8_t) (arena->owner >> 8),
        (uint8_t) (arena->size & 0xFFU),
        (uint8_t) (arena->size >> 8),
    };

    return cpu_low_write(vm, segment, 0, bytes, sizeof(bytes));
}

/* The header after the block at @p segment, false when it would wrap past the megabyte's end. */
static bool next_of(uint16_t segment, const Arena *arena, uint16_t *next_out)
{
    uint32_t next = (uint32_t) segment + 1U + arena->size;

    if (next > SEGMENT_MAX) {
        return false;
    }
    *next_out = (uint16_t) next;

    return true;
}

/*
 * @p arena, at @p segment, grown over the free blocks right after it: the
 * caller writes it back. False with error 7 when the chain is broken there.
 */
static bool take_free_after(Vm *vm, uint16_t segment, Arena *arena, uint16_t *error_out)
{
    while (arena->kind == ARENA_MORE) {
        uint16_t next;
        Arena after;

        if (!next_of(segment, arena, &next) || !read_arena(vm, next, &after)) {
            *error_out = ERROR_ARENA_TRASHED;
            return false;
        }
        if (after.owner != ARENA_FREE) {
            break;
        }
        arena->size = (uint16_t) (arena->size + 1U + after.size);
        arena->kind = after.kind;
    }

    return true;
}

/* 48h: @p wanted paragraphs for @p owner, by the strategy's fit. */
static bool allocate(Vm *vm, const DosMemory *memory, uint16_t owner, uint16_t wanted,
                     uint16_t *block_out, uint16_t *largest_out, uint16_t *error_out)
{
    uint16_t fit = memory->strategy & FIT_MASK;
    uint16_t segment = memory->first;
    uint16_t largest = 0;
    bool found = false;
    uint16_t chosen = 0;
    Arena free_block = {0};

    for (;;) {
        Arena arena;

        if (!read_arena(vm, segment, &arena)) {
            *error_out = ERROR_ARENA_TRASHED;
            return false;
        }
        if (arena.owner == ARENA_FREE) {
            if (!take_free_after(vm, segment, &arena, error_out) ||
                !write_arena(vm, segment, &arena)) {
                return false;
            }
            if (arena.size > largest) {
                largest = arena.size;
            }
            if (arena.size >= wanted &&
                (!found || fit == FIT_LAST || (fit == FIT_BEST && arena.size < free_block.size))) {
                found = true;
                chosen = segment;
                free_block = arena;
            }
        }
        if (arena.kind == ARENA_LAST) {
            break;
        }
        if (!next_of(segment, &arena, &segment)) {
            *error_out = ERROR_ARENA_TRASHED;
            return false;
        }
    }

    if (!found) {
        *largest_out = largest;
        *error_out = ERROR_NOT_ENOUGH_MEMORY;
        return false;
    }

    if (free_block.size == wanted) {
        free_block.owner = owner;
        *block_out = (uint16_t) (chosen + 1U);
        return write_arena(vm, chosen, &free_block);
    }

    /* Split: the rest keeps a header of its own, even when nothing is left behind it. */
    uint16_t rest = (uint16_t) (free_block.size - wanted - 1U);
    Arena low = {ARENA_MORE, ARENA_FREE, rest};
    Arena high = {free_block.kind, owner, wanted};
    uint16_t high_at = (uint16_t) (chosen + 1U + rest);

    if (fit != FIT_LAST) {
        low.owner = owner;
        low.size = wanted;
        high.owner = ARENA_FREE;
        high.size = rest;
        high_at = (uint16_t) (chosen + 1U + wanted);
    }
    *block_out = (uint16_t) ((fit == FIT_LAST ? high_at : chosen) + 1U);

    return write_arena(vm, chosen, &low) && write_arena(vm, high_at, &high);
}

/* 49h: the owner cleared, and nothing joined. */
static bool release(Vm *vm, uint16_t block, uint16_t *error_out)
{
    uint16_t header = (uint16_t) (block - 1U);
    Arena arena;

    if (!read_arena(vm, header, &arena)) {
        *error_out = ERROR_INVALID_BLOCK;
        return false;
    }
    arena.owner = ARENA_FREE;

    return write_arena(vm, header, &arena);
}

/*
 * 4Ah: the block with every free block after it is as large as it can be.
 * Asked for more, it stays that large and answers 8 with that size; asked
 * for less, what is left over is a free block of its own.
 */
static bool resize(Vm *vm, uint16_t block, uint16_t wanted, uint16_t *largest_out,
                   uint16_t *error_out)
{
    uint16_t header = (uint16_t) (block - 1U);
    Arena arena;

    if (!read_arena(vm, header, &arena)) {
        *error_out = ERROR_INVALID_BLOCK;
        return false;
    }
    if (!take_free_after(vm, header, &arena, error_out)) {
        return false;
    }
    if (wanted > arena.size) {
        *largest_out = arena.size;
        *error_out = ERROR_NOT_ENOUGH_MEMORY;
        (void) write_arena(vm, header, &arena);
        return false;
    }
    if (arena.size == wanted) {
        return write_arena(vm, header, &arena);
    }

    Arena kept = {ARENA_MORE, arena.owner, wanted};
    Arena rest = {arena.kind, ARENA_FREE, (uint16_t) (arena.size - wanted - 1U)};

    return write_arena(vm, header, &kept) &&
           write_arena(vm, (uint16_t) (header + 1U + wanted), &rest);
}

static bool strategy_valid(uint16_t strategy)
{
    return (strategy & ~STRATEGY_VALID_BITS) == 0 && (strategy & FIT_MASK) != FIT_MASK &&
           (strategy & STRATEGY_HIGH_BOTH) != STRATEGY_HIGH_BOTH;
}

/* 58h: the strategy read and set; no upper memory to link. */
static void strategy_call(DosMemory *memory, GuestRegs *regs)
{
    uint16_t asked = (uint16_t) (regs->ebx & DOS_OFFSET_MASK);

    switch (al_of(regs)) {
    case 0x00:
        dos_set_word(&regs->eax, memory->strategy);
        (void) dos_succeed(regs);
        return;
    case 0x01:
        if (!strategy_valid(asked)) {
            (void) dos_fail(regs, ERROR_INVALID_FUNCTION);
            return;
        }
        memory->strategy = asked;
        (void) dos_succeed(regs);
        return;
    /* Upper memory is not linked: AL 0. */
    case 0x02:
        regs->eax &= ~(uint32_t) 0xFFU;
        (void) dos_succeed(regs);
        return;
    default:
        (void) dos_fail(regs, ERROR_INVALID_FUNCTION);
        return;
    }
}

bool dos_memory_allocate(Vm *vm, const DosMemory *memory, uint16_t owner, uint16_t paragraphs,
                         uint16_t *block_out, uint16_t *largest_out, uint16_t *error_out)
{
    *largest_out = 0;

    return allocate(vm, memory, owner, paragraphs, block_out, largest_out, error_out);
}

bool dos_memory_resize(Vm *vm, uint16_t block, uint16_t paragraphs, uint16_t *largest_out,
                       uint16_t *error_out)
{
    return resize(vm, block, paragraphs, largest_out, error_out);
}

bool dos_memory_release(Vm *vm, uint16_t block)
{
    uint16_t error = 0;

    return release(vm, block, &error);
}

bool dos_memory_size(Vm *vm, uint16_t block, uint16_t *paragraphs_out)
{
    Arena arena;

    if (!read_arena(vm, (uint16_t) (block - 1U), &arena)) {
        return false;
    }
    *paragraphs_out = arena.size;

    return true;
}

bool dos_memory_own(Vm *vm, uint16_t block, uint16_t owner)
{
    Arena arena;

    if (!read_arena(vm, (uint16_t) (block - 1U), &arena)) {
        return false;
    }
    arena.owner = owner;

    return write_arena(vm, (uint16_t) (block - 1U), &arena);
}

void dos_memory_release_owned(Vm *vm, const DosMemory *memory, uint16_t owner)
{
    uint16_t segment = memory->first;

    /* A chain is at most a header a paragraph: no walk goes further, a broken chain included. */
    for (uint32_t walked = 0; walked <= SEGMENT_MAX; walked++) {
        Arena arena;

        if (!read_arena(vm, segment, &arena)) {
            return;
        }
        if (arena.owner == owner) {
            arena.owner = ARENA_FREE;
            (void) write_arena(vm, segment, &arena);
        }
        if (arena.kind == ARENA_LAST || !next_of(segment, &arena, &segment)) {
            return;
        }
    }
}

/*
 * What a command interpreter may follow from 52h's list at its start: three
 * records in DOS's data, each naming the next, and from the last a block with
 * room for the batch file it reads, the file's time and date and its place in
 * it. Here the block is written to only (PROVISIONAL, B8: what Windows 95's
 * records hold and what reads the block).
 */
#define LIST_BUFFERS 0x12U
#define BUFFERS_AT 0x0100U
#define BUFFERS_SECOND 0x13U
#define SECOND_AT 0x0120U
#define SECOND_THIRD 0x04U
#define THIRD_AT 0x0130U
#define THIRD_BATCH 0x20U
#define BATCH_AT 0x0160U
#define BATCH_SIZE 0x10U

static bool lay_batch_chain(Vm *vm)
{
    static const uint8_t zeros[BATCH_SIZE] = {0};

    return cpu_low_write16(vm, DOS_LIST_SEGMENT, DOS_LIST_OFFSET + LIST_BUFFERS, BUFFERS_AT) &&
           cpu_low_write16(vm, DOS_LIST_SEGMENT, DOS_LIST_OFFSET + LIST_BUFFERS + 2U,
                           DOS_LIST_SEGMENT) &&
           cpu_low_write16(vm, DOS_LIST_SEGMENT, BUFFERS_AT + BUFFERS_SECOND, SECOND_AT) &&
           cpu_low_write16(vm, DOS_LIST_SEGMENT, SECOND_AT + SECOND_THIRD, THIRD_AT) &&
           cpu_low_write16(vm, DOS_LIST_SEGMENT, THIRD_AT + THIRD_BATCH, BATCH_AT) &&
           cpu_low_write16(vm, DOS_LIST_SEGMENT, THIRD_AT + THIRD_BATCH + 2U, DOS_LIST_SEGMENT) &&
           cpu_low_write(vm, DOS_LIST_SEGMENT, BATCH_AT, zeros, sizeof(zeros));
}

/*
 * What a program walks from 52h's list. The first device is there itself, NUL's
 * header, whose link is the chain's end: a program looks for a driver by its
 * name along the chain, and there is none in memory here, CON and the others
 * being the host's. The word at 66h is the first header of upper memory,
 * none: a program that counts memory by the arenas takes all of them from
 * that one on for upper memory. Windows 95's list has devices after NUL, and no
 * upper memory either (MEM, D3).
 */
#define LIST_NUL 0x22U
#define LIST_EXTENDED 0x45U
#define LIST_UPPER 0x66U
#define NO_UPPER_MEMORY 0xFFFFU

static bool lay_devices(Vm *vm)
{
    /* The next header, FFFF:FFFF for none; a character device, NUL; no routines; its name. */
    static const uint8_t nul[] = {0xFF, 0xFF, 0xFF, 0xFF, 0x04, 0x80, 0x00, 0x00, 0x00,
                                  0x00, 'N',  'U',  'L',  ' ',  ' ',  ' ',  ' ',  ' '};

    return cpu_low_write(vm, DOS_LIST_SEGMENT, DOS_LIST_OFFSET + LIST_NUL, nul, sizeof(nul)) &&
           cpu_low_write16(vm, DOS_LIST_SEGMENT, DOS_LIST_OFFSET + LIST_UPPER, NO_UPPER_MEMORY);
}

/*
 * What a resident program swaps to call DOS from an interrupt: the critical
 * error's flag, then the InDOS flag 34h names, then what DOS keeps of the
 * call under way. Both flags are always 0: a call is done before the program
 * goes on, and one that waits for a key is made again, so DOS can be entered
 * whenever an interrupt comes. PROVISIONAL: Windows 95's sizes are not
 * measured; these are MS-DOS's least.
 */
#define SWAP_AT 0x0180U
#define SWAP_SIZE 0x1AU
#define SWAP_IN_DOS 1U

static bool lay_swap(Vm *vm)
{
    static const uint8_t zeros[SWAP_SIZE] = {0};

    return cpu_low_write(vm, DOS_LIST_SEGMENT, SWAP_AT, zeros, sizeof(zeros));
}

bool dos_memory_extended(Vm *vm, uint32_t kilobytes)
{
    /* PROVISIONAL: what Windows 95 says of more than the word holds is not measured. */
    return cpu_low_write16(vm, DOS_LIST_SEGMENT, DOS_LIST_OFFSET + LIST_EXTENDED,
                           (uint16_t) (kilobytes > SEGMENT_MAX ? SEGMENT_MAX : kilobytes));
}

bool dos_memory_start(Vm *vm, DosMemory *memory, uint16_t first)
{
    memory->first = first;
    memory->strategy = FIT_FIRST;

    return cpu_low_write16(vm, DOS_LIST_SEGMENT, DOS_LIST_OFFSET - 2U, first) && lay_devices(vm) &&
           lay_batch_chain(vm) && lay_swap(vm);
}

bool dos_memory_call(Vm *vm, DosMemory *memory, uint16_t owner, GuestRegs *regs)
{
    uint16_t error = 0;
    uint16_t block = 0;
    uint16_t largest = 0;
    uint16_t es = regs->es;
    uint16_t bx = (uint16_t) (regs->ebx & DOS_OFFSET_MASK);

    switch (ah_of(regs)) {
    case 0x48:
        if (!allocate(vm, memory, owner, bx, &block, &largest, &error)) {
            break;
        }
        dos_set_word(&regs->eax, block);
        (void) dos_succeed(regs);
        return true;
    /* AX is the block's header, as Windows 95 left it. */
    case 0x49:
        if (!release(vm, es, &error)) {
            break;
        }
        dos_set_word(&regs->eax, (uint16_t) (es - 1U));
        (void) dos_succeed(regs);
        return true;
    case 0x4A:
        if (!resize(vm, es, bx, &largest, &error)) {
            break;
        }
        dos_set_word(&regs->eax, es);
        (void) dos_succeed(regs);
        return true;
    /* The list of lists: its first header, the devices, the chain to COMMAND.COM's batch block. */
    case 0x52:
        regs->es = DOS_LIST_SEGMENT;
        dos_set_word(&regs->ebx, DOS_LIST_OFFSET);
        return true;
    case 0x58:
        strategy_call(memory, regs);
        return true;
    case 0x34:
        regs->es = DOS_LIST_SEGMENT;
        dos_set_word(&regs->ebx, SWAP_AT + SWAP_IN_DOS);
        return true;
    /* 5D06h: the area, and what of it to keep in a call and always. */
    case 0x5D:
        if (al_of(regs) != 0x06) {
            return false;
        }
        regs->ds = DOS_LIST_SEGMENT;
        dos_set_word(&regs->esi, SWAP_AT);
        dos_set_word(&regs->ecx, SWAP_SIZE);
        dos_set_word(&regs->edx, SWAP_SIZE);
        (void) dos_succeed(regs);
        return true;
    default:
        return false;
    }

    if (error == ERROR_NOT_ENOUGH_MEMORY) {
        dos_set_word(&regs->ebx, largest);
    }
    (void) dos_fail(regs, error);

    return true;
}
