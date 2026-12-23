/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * XMS 3.00 as Windows 95's DOS box answered D3XMS. Its driver is HIMEM.SYS,
 * version 3.95, with Windows' own memory behind it:
 *
 * - the largest block is never said to be more than 2048 KB, though a larger
 *   one is given when it is asked for;
 * - no block can be locked (ADh), so no program learns a linear address;
 * - blocks of no kilobytes are given, and count as handles;
 * - a move may be of any length, and one that starts inside a block and only
 *   runs past its end is told as a bad handle, not as a bad offset;
 * - there is no upper memory (B1h, B2h);
 * - the high memory area is DOS's from the start (91h);
 * - the A20 line is open at the start, each 05h needs its 06h, and the call
 *   that closes it succeeds whether or not it stays open for another.
 *
 * What differs. The amounts are what the machine has free, where Windows 95
 * counts on its swap file: a block larger than that is refused here (A0h) and
 * given there. The A20 line only keeps its count: nothing is mapped at the
 * megabyte's end either way, where Windows 95's memory wraps with it closed.
 * And the high memory area stays DOS's: Windows 95 lets any program give it
 * back (02h), though DOS's own code is there, which ends DOS for the box or
 * stops the whole machine.
 */
#include "xms.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#define OFFSET_MASK 0xFFFFU
#define KILOBYTE 1024U
#define PAGE_KILOBYTES 4U
/* The most kilobytes whose bytes 32 bits count. */
#define KILOBYTES_MOST 0x3FFFFFU

#define VERSION 0x0300U
#define REVISION 0x035FU
#define HMA_THERE 1U

/* What 08h and 88h call the largest block, at most. */
#define LARGEST_SAID 2048U
/* The first byte past the high memory area, from where 88h counts its highest address. */
#define EXTENDED_START 0x00110000U

#define ERROR_NONE 0x00U
#define ERROR_NOT_BUILT 0x80U
#define ERROR_HMA_TAKEN 0x91U
#define ERROR_NO_MEMORY 0xA0U
#define ERROR_NO_HANDLES 0xA1U
#define ERROR_HANDLE 0xA2U
#define ERROR_SOURCE 0xA3U
#define ERROR_SOURCE_OFFSET 0xA4U
#define ERROR_DESTINATION 0xA5U
#define ERROR_DESTINATION_OFFSET 0xA6U
#define ERROR_LENGTH 0xA7U
#define ERROR_NOT_LOCKED 0xAAU
#define ERROR_CANNOT_LOCK 0xADU
#define ERROR_NO_UPPER_MEMORY 0xB1U
#define ERROR_UPPER_SEGMENT 0xB2U

/* 0Bh's block at DS:SI: the length, then each end's handle and offset. */
#define MOVE_SIZE 16U
#define MOVE_SOURCE 4U
#define MOVE_DESTINATION 10U

/* A move goes through the host a piece at a time, which lets its two ends overlap. */
#define PIECE 4096U

static void set_word(uint32_t *reg, uint32_t value)
{
    *reg = (*reg & 0xFFFF0000U) | (value & OFFSET_MASK);
}

static void set_low_byte(uint32_t *reg, uint32_t value)
{
    *reg = (*reg & 0xFFFFFF00U) | (value & 0xFFU);
}

static void set_high_byte(uint32_t *reg, uint32_t value)
{
    *reg = (*reg & 0xFFFF00FFU) | ((value & 0xFFU) << 8);
}

/* AX 1 and BL 0, or AX 0 and the error. */
static void answer(GuestRegs *regs, uint8_t error)
{
    set_word(&regs->eax, error == ERROR_NONE ? 1U : 0U);
    set_low_byte(&regs->ebx, error);
}

/* A handle is its block's place, from 1 on: 0 names conventional memory in a move. */
static XmsBlock *block_of(DosXms *xms, uint32_t handle)
{
    uint32_t place = (handle & OFFSET_MASK) - 1U;

    return place < XMS_HANDLES && xms->blocks[place].taken ? &xms->blocks[place] : NULL;
}

static uint32_t handles_free(const DosXms *xms)
{
    uint32_t count = 0;

    for (uint32_t i = 0; i < XMS_HANDLES; i++) {
        count += xms->blocks[i].taken ? 0U : 1U;
    }

    return count;
}

/* The kilobytes the program may still have: what is free, inside its settings' limit. */
static uint32_t kilobytes_free(const DosXms *xms, Vm *vm)
{
    uint32_t free = vm->backend->memory_free(vm) / KILOBYTE;
    uint32_t held = 0;

    if (xms->limit == XMS_NO_LIMIT) {
        return free;
    }
    for (uint32_t i = 0; i < XMS_HANDLES; i++) {
        held += xms->blocks[i].taken ? xms->blocks[i].kilobytes : 0U;
    }

    uint32_t left = held < xms->limit ? xms->limit - held : 0;

    return free < left ? free : left;
}

static uint32_t largest_said(uint32_t kilobytes)
{
    return kilobytes < LARGEST_SAID ? kilobytes : LARGEST_SAID;
}

static bool take_memory(Vm *vm, uint32_t kilobytes, uint32_t *linear_out)
{
    *linear_out = 0;

    return kilobytes == 0 || cpu_memory_take(vm, kilobytes * KILOBYTE, linear_out);
}

static void give_memory(Vm *vm, uint32_t linear)
{
    if (linear != 0) {
        vm->backend->memory_release(vm, linear);
    }
}

/* 09h and 89h: a block of @p kilobytes, its handle in DX. */
static void allocate(DosXms *xms, Vm *vm, GuestRegs *regs, uint32_t kilobytes)
{
    uint32_t place = 0;
    uint32_t linear;

    while (place < XMS_HANDLES && xms->blocks[place].taken) {
        place++;
    }
    if (place == XMS_HANDLES) {
        answer(regs, ERROR_NO_HANDLES);
        return;
    }
    if (kilobytes > KILOBYTES_MOST || kilobytes > kilobytes_free(xms, vm) ||
        !take_memory(vm, kilobytes, &linear)) {
        answer(regs, ERROR_NO_MEMORY);
        return;
    }
    xms->blocks[place].taken = true;
    xms->blocks[place].linear = linear;
    xms->blocks[place].kilobytes = kilobytes;
    set_word(&regs->edx, place + 1U);
    answer(regs, ERROR_NONE);
}

static void free_block(DosXms *xms, Vm *vm, GuestRegs *regs)
{
    XmsBlock *block = block_of(xms, regs->edx);

    if (block == NULL) {
        answer(regs, ERROR_HANDLE);
        return;
    }
    give_memory(vm, block->linear);
    block->taken = false;
    answer(regs, ERROR_NONE);
}

/* @p size bytes from one linear address to another, which may overlap. */
static bool copy(Vm *vm, uint32_t to, uint32_t from, uint32_t size)
{
    static uint8_t piece[PIECE];
    bool backwards = to > from;

    for (uint32_t done = 0; done < size;) {
        uint32_t count = size - done < PIECE ? size - done : PIECE;
        uint32_t at = backwards ? size - done - count : done;

        if (!vm->backend->read(vm, from + at, piece, count) ||
            !vm->backend->write(vm, to + at, piece, count)) {
            return false;
        }
        done += count;
    }

    return true;
}

/* 0Fh and 8Fh: the block's first bytes kept, its handle too. */
static void resize(DosXms *xms, Vm *vm, GuestRegs *regs, uint32_t kilobytes)
{
    XmsBlock *block = block_of(xms, regs->edx);
    uint32_t linear;

    if (block == NULL) {
        answer(regs, ERROR_HANDLE);
        return;
    }
    if (kilobytes == block->kilobytes) {
        answer(regs, ERROR_NONE);
        return;
    }
    if (kilobytes > KILOBYTES_MOST ||
        (kilobytes > block->kilobytes &&
         kilobytes - block->kilobytes > kilobytes_free(xms, vm)) ||
        !take_memory(vm, kilobytes, &linear)) {
        answer(regs, ERROR_NO_MEMORY);
        return;
    }

    uint32_t kept = kilobytes < block->kilobytes ? kilobytes : block->kilobytes;

    if (!copy(vm, linear, block->linear, kept * KILOBYTE)) {
        give_memory(vm, linear);
        answer(regs, ERROR_NO_MEMORY);
        return;
    }
    give_memory(vm, block->linear);
    block->linear = linear;
    block->kilobytes = kilobytes;
    answer(regs, ERROR_NONE);
}

static uint32_t doubleword(const uint8_t *bytes)
{
    return bytes[0] | ((uint32_t) bytes[1] << 8) | ((uint32_t) bytes[2] << 16) |
           ((uint32_t) bytes[3] << 24);
}

/*
 * One end of a move: a handle and an offset into its block, or handle 0 and
 * a real-mode address. @p bad_handle and @p bad_offset are the errors that
 * end's are. Windows 95 answered the first of a destination that began inside
 * its block and ran past the end (PROVISIONAL for a source, and for
 * conventional memory's end).
 */
static uint8_t move_end(DosXms *xms, const uint8_t *end, uint32_t size, uint8_t bad_handle,
                        uint8_t bad_offset, uint32_t *linear_out)
{
    uint32_t handle = end[0] | ((uint32_t) end[1] << 8);
    uint32_t offset = doubleword(end + 2);

    if (handle == 0) {
        uint32_t linear = ((offset >> 16) << 4) + (offset & OFFSET_MASK);

        if (linear > CPU_MEMORY_SIZE || size > CPU_MEMORY_SIZE - linear) {
            return bad_offset;
        }
        *linear_out = linear;
        return ERROR_NONE;
    }

    const XmsBlock *block = block_of(xms, handle);

    if (block == NULL) {
        return bad_handle;
    }

    uint32_t bytes = block->kilobytes * KILOBYTE;

    if (offset > bytes) {
        return bad_offset;
    }
    if (size > bytes - offset) {
        return bad_handle;
    }
    *linear_out = block->linear + offset;

    return ERROR_NONE;
}

/* 0Bh, which leaves BL as it was when it went well. */
static void move(DosXms *xms, Vm *vm, GuestRegs *regs)
{
    uint8_t request[MOVE_SIZE];
    uint32_t from = 0;
    uint32_t to = 0;

    if (!cpu_read(vm, regs->ds, regs->esi & OFFSET_MASK, request, sizeof(request))) {
        answer(regs, ERROR_LENGTH);
        return;
    }

    uint32_t size = doubleword(request);
    uint8_t error = move_end(xms, request + MOVE_SOURCE, size, ERROR_SOURCE, ERROR_SOURCE_OFFSET,
                             &from);

    if (error == ERROR_NONE) {
        error = move_end(xms, request + MOVE_DESTINATION, size, ERROR_DESTINATION,
                         ERROR_DESTINATION_OFFSET, &to);
    }
    if (error == ERROR_NONE && !copy(vm, to, from, size)) {
        error = ERROR_LENGTH;
    }
    if (error != ERROR_NONE) {
        answer(regs, error);
        return;
    }
    set_word(&regs->eax, 1);
}

/* 0Eh and 8Eh: no locks in BH, the handles left, the size in kilobytes. */
static void information(DosXms *xms, GuestRegs *regs, bool wide)
{
    const XmsBlock *block = block_of(xms, regs->edx);

    if (block == NULL) {
        answer(regs, ERROR_HANDLE);
        return;
    }
    set_word(&regs->eax, 1);
    set_high_byte(&regs->ebx, 0);
    if (wide) {
        set_low_byte(&regs->ebx, ERROR_NONE);
        set_word(&regs->ecx, handles_free(xms));
        regs->edx = block->kilobytes;
    } else {
        set_low_byte(&regs->ebx, handles_free(xms));
        set_word(&regs->edx, block->kilobytes > OFFSET_MASK ? OFFSET_MASK : block->kilobytes);
    }
}

/* 08h and 88h. */
static void amounts(DosXms *xms, Vm *vm, GuestRegs *regs, bool wide)
{
    uint32_t total = kilobytes_free(xms, vm);

    set_low_byte(&regs->ebx, ERROR_NONE);
    if (!wide) {
        set_word(&regs->eax, largest_said(total));
        set_word(&regs->edx, total > OFFSET_MASK ? OFFSET_MASK : total);
        return;
    }
    regs->eax = largest_said(total);
    regs->edx = total;
    /*
     * The highest address, from the limit in pages and not from the memory
     * there is: with no limit its -1 is counted as a page, and the address
     * falls below the start.
     */
    regs->ecx = EXTENDED_START - 1U +
                (xms->limit == XMS_NO_LIMIT ? 0U - PAGE_KILOBYTES : xms->limit) * KILOBYTE;
}

static void a20_open(DosXms *xms)
{
    xms->a20_openings++;
}

static void a20_close(DosXms *xms)
{
    if (xms->a20_openings != 0) {
        xms->a20_openings--;
    }
}

void xms_start(DosXms *xms, uint32_t limit)
{
    for (uint32_t i = 0; i < XMS_HANDLES; i++) {
        xms->blocks[i].taken = false;
    }
    xms->limit = limit;
    /* DOS, which lives in the high memory area, opened it. */
    xms->a20_openings = 1;
    xms->a20_global = false;
}

void xms_call(DosXms *xms, Vm *vm, GuestRegs *regs)
{
    switch ((regs->eax >> 8) & 0xFFU) {
    case 0x00:
        set_word(&regs->eax, VERSION);
        set_word(&regs->ebx, REVISION);
        set_word(&regs->edx, HMA_THERE);
        return;
    case 0x01:
        answer(regs, ERROR_HMA_TAKEN);
        return;
    /* Answered as Windows 95 answers it, and nothing given back: see above. */
    case 0x02:
        answer(regs, ERROR_NONE);
        return;
    case 0x03:
        if (!xms->a20_global) {
            xms->a20_global = true;
            a20_open(xms);
        }
        answer(regs, ERROR_NONE);
        return;
    case 0x04:
        if (xms->a20_global) {
            xms->a20_global = false;
            a20_close(xms);
        }
        answer(regs, ERROR_NONE);
        return;
    case 0x05:
        a20_open(xms);
        answer(regs, ERROR_NONE);
        return;
    case 0x06:
        a20_close(xms);
        answer(regs, ERROR_NONE);
        return;
    case 0x07:
        set_word(&regs->eax, xms->a20_openings != 0 ? 1U : 0U);
        set_low_byte(&regs->ebx, ERROR_NONE);
        return;
    case 0x08:
        amounts(xms, vm, regs, false);
        return;
    case 0x09:
        allocate(xms, vm, regs, regs->edx & OFFSET_MASK);
        return;
    case 0x0A:
        free_block(xms, vm, regs);
        return;
    case 0x0B:
        move(xms, vm, regs);
        return;
    case 0x0C:
        answer(regs, block_of(xms, regs->edx) == NULL ? ERROR_HANDLE : ERROR_CANNOT_LOCK);
        return;
    case 0x0D:
        answer(regs, block_of(xms, regs->edx) == NULL ? ERROR_HANDLE : ERROR_NOT_LOCKED);
        return;
    case 0x0E:
        information(xms, regs, false);
        return;
    case 0x0F:
        resize(xms, vm, regs, regs->ebx & OFFSET_MASK);
        return;
    case 0x10:
        answer(regs, ERROR_NO_UPPER_MEMORY);
        return;
    case 0x11:
    case 0x12:
        answer(regs, ERROR_UPPER_SEGMENT);
        return;
    case 0x88:
        amounts(xms, vm, regs, true);
        return;
    case 0x89:
        allocate(xms, vm, regs, regs->edx);
        return;
    case 0x8E:
        information(xms, regs, true);
        return;
    case 0x8F:
        resize(xms, vm, regs, regs->ebx);
        return;
    default:
        answer(regs, ERROR_NOT_BUILT);
        return;
    }
}
