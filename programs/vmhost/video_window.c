/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The 64 KB at A000h in a graphics mode (ADR-364). Where a byte written is
 * a byte of the card's memory, that memory is there, and the program draws at
 * the processor's own speed: in the modes of 256 colours, and while a program
 * reads and writes one plane as it is. Any other way needs the card to see
 * each byte. The window is closed then, each access faults, and the
 * instruction is done here:
 * - moves and strings of them by this file, a repeated one as a whole;
 * - any other by the processor, on a piece of memory made to look like what
 *   it would have read, whose bytes the card then takes.
 */
#include "video_window.h"

#include "decode16.h"
#include "vga_memory.h"

#define PAGE_FAULT 14U
#define DEBUG_EXCEPTION 1U
#define PIXEL_LINEAR 0xA0000U
#define PIXEL_MEMORY 0x10000U
#define WORD_MASK 0xFFFFU

/* The memory an instruction is tried on: the card's last 64 KB, which no mode with planes shows. */
#define TRIED_AT (VGA_CARD_MEMORY - PIXEL_MEMORY)

#define PORT_SEQUENCER_DATA 0x3C5U
#define PORT_GRAPHICS_DATA 0x3CFU
#define PORT_COLOURS_FIRST 0x3C6U
#define PORT_COLOURS_LAST 0x3C9U

/* The rounds of a repeated instruction done at a time: a program's timer waits meanwhile. */
#define ROUNDS_MAX 0x10000U
#define ELEMENT_MAX 4U

static uint8_t closed_read(void *context, uint32_t at)
{
    Video *video = context;

    return vga_read(&video->card, video->memory, at);
}

static void closed_write(void *context, uint32_t at, uint8_t value)
{
    Video *video = context;

    video->drawn = true;
    vga_write(&video->card, video->memory, at, value);
}

static const CpuClosed closed_window = {PIXEL_LINEAR, PIXEL_MEMORY, closed_read, closed_write};

bool video_window_at(Video *video, uint32_t offset)
{
    if (video->window == offset) {
        return true;
    }
    if (!video->host->window(video->context, offset)) {
        return false;
    }
    video->window = offset;
    video->vm->closed = offset == VIDEO_WINDOW_CLOSED ? &closed_window : NULL;
    video->vm->closed_context = video;

    return true;
}

void video_window_follow(Video *video)
{
    uint32_t plane;

    if (!vga_shows_graphics(&video->card) || video_memory(video) == NULL ||
        vga_has_cga(&video->card)) {
        (void) video_window_at(video, VIDEO_WINDOW_OWN);
    } else if (!vga_has_planes(&video->card)) {
        (void) video_window_at(video, 0);
    } else if (vga_is_plain(&video->card, &plane)) {
        (void) video_window_at(video, plane * VGA_PLANE_SIZE);
    } else {
        (void) video_window_at(video, VIDEO_WINDOW_CLOSED);
    }
}

void video_port_written(Video *video, uint16_t port)
{
    if (port >= PORT_COLOURS_FIRST && port <= PORT_COLOURS_LAST) {
        return;
    }
    video->drawn = true;
    if ((port == PORT_SEQUENCER_DATA || port == PORT_GRAPHICS_DATA) && !video->card.large.shown) {
        video_window_follow(video);
    }
}

static uint16_t segment_value(const GuestRegs *regs, decode16_segment_t segment)
{
    switch (segment) {
    case Decode16Es:
        return regs->es;
    case Decode16Cs:
        return regs->cs;
    case Decode16Ss:
        return regs->ss;
    case Decode16Fs:
        return regs->fs;
    case Decode16Gs:
        return regs->gs;
    default:
        return regs->ds;
    }
}

static bool copy_in(Vm *vm, const GuestRegs *regs, const Decode16Operand *operand, uint8_t *bytes)
{
    return cpu_read(vm, segment_value(regs, operand->segment), operand->offset, bytes,
                    operand->size);
}

static bool copy_out(Vm *vm, const GuestRegs *regs, const Decode16Operand *operand,
                     const uint8_t *bytes)
{
    return cpu_write(vm, segment_value(regs, operand->segment), operand->offset, bytes,
                     operand->size);
}

static uint32_t value_of(const uint8_t *bytes, uint32_t size)
{
    uint32_t value = 0;

    for (uint32_t at = 0; at < size; at++) {
        value |= (uint32_t) bytes[at] << (8U * at);
    }

    return value;
}

static void bytes_of(uint32_t value, uint8_t *bytes)
{
    for (uint32_t at = 0; at < ELEMENT_MAX; at++) {
        bytes[at] = (uint8_t) (value >> (8U * at));
    }
}

/* The low @p size bytes of @p reg, or the byte @p shift up, are @p value's. */
static void set_part(uint32_t *reg, uint32_t size, uint32_t shift, uint32_t value)
{
    uint32_t mask = size == 1 ? 0xFFU : (size == 2 ? WORD_MASK : 0xFFFFFFFFU);

    *reg = (*reg & ~(mask << shift)) | ((value & mask) << shift);
}

/* Register @p number of @p size bytes: from 4 on, a byte one is a high byte of the first four. */
static uint32_t *register_of(GuestRegs *regs, uint32_t number, uint32_t size, uint32_t *shift_out)
{
    uint32_t *const registers[] = {&regs->eax, &regs->ecx, &regs->edx, &regs->ebx,
                                   &regs->esp, &regs->ebp, &regs->esi, &regs->edi};

    *shift_out = size == 1 && number >= 4U ? 8U : 0U;

    return registers[size == 1 ? number & 3U : number];
}

static void go_past(Vm *vm, GuestRegs *regs, const Decode16Instruction *instruction)
{
    uint32_t next = regs->eip + instruction->length;

    regs->eip = cpu_segment_big(vm, regs->cs) ? next : next & WORD_MASK;
}

/* An index register one element on, as wide as the instruction's addresses are. */
static void step_index(uint32_t *reg, uint32_t mask, uint32_t by)
{
    *reg = (*reg & ~mask) | ((*reg + by) & mask);
}

/* MOVS, STOS and LODS, for as many rounds as they have. */
static bool do_string(Vm *vm, GuestRegs *regs, Decode16Instruction *instruction, uint8_t opcode)
{
    bool loads = (opcode & ~1U) == 0xACU;
    bool stores = (opcode & ~1U) == 0xAAU;
    uint32_t mask = instruction->address32 ? 0xFFFFFFFFU : WORD_MASK;
    uint32_t rounds = instruction->repeat ? regs->ecx & mask : 1U;
    uint32_t left = rounds > ROUNDS_MAX ? ROUNDS_MAX : rounds;
    uint32_t size = instruction->operands[0].size;
    uint32_t by = (regs->eflags & CPU_FLAG_DIRECTION) != 0 ? 0U - size : size;
    Decode16Operand *from = &instruction->operands[0];
    Decode16Operand *to = &instruction->operands[instruction->operand_count - 1U];
    bool moved = false;
    uint8_t bytes[ELEMENT_MAX];

    bytes_of(regs->eax, bytes);
    for (; left != 0; left--) {
        if ((!stores && !copy_in(vm, regs, from, bytes)) ||
            (!loads && !copy_out(vm, regs, to, bytes))) {
            return moved;
        }
        if (loads) {
            set_part(&regs->eax, size, 0, value_of(bytes, size));
        } else {
            step_index(&regs->edi, mask, by);
            to->offset = regs->edi & mask;
        }
        if (!stores) {
            step_index(&regs->esi, mask, by);
            from->offset = regs->esi & mask;
        }
        if (instruction->repeat) {
            step_index(&regs->ecx, mask, 0U - 1U);
        }
        moved = true;
        rounds--;
    }
    if (rounds == 0) {
        go_past(vm, regs, instruction);
    }

    return true;
}

/* MOV between memory and a register, or of a constant into memory. */
static bool do_move(Vm *vm, GuestRegs *regs, const Decode16Instruction *instruction,
                    const uint8_t *code)
{
    const Decode16Operand *operand = &instruction->operands[0];
    uint8_t opcode = code[instruction->prefix_bytes];
    /* A0h to A3h are the accumulator's, and go the other way round. */
    bool accumulator = (opcode & 0xFCU) == 0xA0U;
    bool loads = accumulator ? (opcode & 2U) == 0 : (opcode & 2U) != 0;
    uint32_t number = accumulator ? 0 : (code[instruction->prefix_bytes + 1U] >> 3) & 7U;
    uint32_t shift;
    uint32_t *reg = register_of(regs, number, operand->size, &shift);
    uint8_t bytes[ELEMENT_MAX];

    if ((opcode & ~1U) == 0xC6U) {
        if (!copy_out(vm, regs, operand, &code[instruction->length - operand->size])) {
            return false;
        }
    } else if (loads) {
        if (!copy_in(vm, regs, operand, bytes)) {
            return false;
        }
        set_part(reg, operand->size, shift, value_of(bytes, operand->size));
    } else {
        bytes_of(*reg >> shift, bytes);
        if (!copy_out(vm, regs, operand, bytes)) {
            return false;
        }
    }
    go_past(vm, regs, instruction);

    return true;
}

/* The bytes of @p operand that are in the window, into the memory it is tried on or out of it. */
static bool try_operand(Video *video, Vm *vm, const GuestRegs *regs,
                        const Decode16Operand *operand, bool done)
{
    uint8_t *tried = &video->memory[TRIED_AT];
    bool found = false;
    uint32_t linear;

    if (!cpu_segment_linear(vm, segment_value(regs, operand->segment), operand->offset,
                            operand->size, &linear)) {
        return false;
    }
    for (uint32_t byte = 0; byte < operand->size; byte++) {
        uint32_t at = linear + byte - PIXEL_LINEAR;

        if (at >= PIXEL_MEMORY) {
            continue;
        }
        found = true;
        if (!done && operand->read) {
            tried[at] = closed_read(video, at);
        } else if (done && operand->write) {
            closed_write(video, at, tried[at]);
        }
    }

    return found;
}

/* The one instruction run by the processor, on memory in the window's place. */
static bool do_other(Video *video, Vm *vm, GuestRegs *regs, const Decode16Instruction *instruction,
                     CpuEvent *event)
{
    GuestRegs before = *regs;
    CpuEvent ended = *event;
    cpu_step_t step;
    bool found = false;

    for (uint32_t i = 0; i < instruction->operand_count; i++) {
        found = try_operand(video, vm, &before, &instruction->operands[i], false) || found;
    }
    if (!found || !video->host->window(video->context, TRIED_AT)) {
        return false;
    }
    regs->eflags |= CPU_FLAG_TRAP;
    step = vm->backend->step(vm, regs, &ended);
    regs->eflags = (regs->eflags & ~(uint32_t) CPU_FLAG_TRAP) | (before.eflags & CPU_FLAG_TRAP);
    (void) video->host->window(video->context, VIDEO_WINDOW_CLOSED);
    if (step == CpuStepFault && ended.vector != DEBUG_EXCEPTION) {
        *event = ended;
        return false;
    }
    /* The time it had was over before it ran, perhaps: it faults again then. */
    if (step == CpuStepFault) {
        for (uint32_t i = 0; i < instruction->operand_count; i++) {
            (void) try_operand(video, vm, &before, &instruction->operands[i], true);
        }
    }

    return true;
}

bool video_window_fault(Video *video, Vm *vm, CpuEvent *event, GuestRegs *regs)
{
    Decode16Instruction instruction;
    uint8_t code[DECODE16_INSTRUCTION_MAX];

    if (video->window != VIDEO_WINDOW_CLOSED || event->vector != PAGE_FAULT ||
        event->address - PIXEL_LINEAR >= PIXEL_MEMORY || !decode_at(vm, regs, &instruction) ||
        !cpu_read(vm, regs->cs, cpu_offset(vm, regs->eip), code, instruction.length)) {
        return false;
    }

    uint8_t opcode = code[instruction.prefix_bytes];

    switch (opcode & ~1U) {
    case 0xA4U:
    case 0xAAU:
    case 0xACU:
        if (do_string(vm, regs, &instruction, opcode)) {
            return true;
        }
        break;
    case 0x88U:
    case 0x8AU:
    case 0xA0U:
    case 0xA2U:
    case 0xC6U:
        if (do_move(vm, regs, &instruction, code)) {
            return true;
        }
        break;
    default:
        break;
    }

    return do_other(video, vm, regs, &instruction, event);
}
