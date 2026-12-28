/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The packet driver's basic and extended calls, for one Ethernet card. Windows
 * 95 has no such driver: a DOS program there needed an add-on that put one into
 * its DOS boxes.
 *
 * A frame is handed to the program as the mouse's events are: between two of
 * its instructions, with its interrupts on and none in service. Its receiver
 * is called twice, first for room (AX 0, CX the length) and then with the frame
 * in it (AX 1), and once alone when it gives no room.
 */
#include "packet.h"

#include <stddef.h>

#include "machine.h"

#define OFFSET_MASK 0xFFFFU
#define VECTOR 0x60U

/* What the driver says it is: revision 11 of 1.11, with the extended calls, an Ethernet card. */
#define VERSION 11U
#define HAS_EXTENDED 2U
#define CLASS_ETHERNET 1U
/* Any type of card will do, or this one, which is nobody's in the specification's list. */
#define TYPE_ANY 0xFFFFU
#define TYPE_OWN 0x0095U
#define ASKED_FROM_PROGRAM 0xFFU

#define ERROR_NONE 0U
#define ERROR_BAD_HANDLE 1U
#define ERROR_NO_CLASS 2U
#define ERROR_NO_TYPE 3U
#define ERROR_NO_NUMBER 4U
#define ERROR_BAD_TYPE 5U
#define ERROR_CANT_TERMINATE 7U
#define ERROR_BAD_MODE 8U
#define ERROR_NO_SPACE 9U
#define ERROR_TYPE_INUSE 10U
#define ERROR_BAD_COMMAND 11U
#define ERROR_CANT_SEND 12U
#define ERROR_CANT_SET 13U
#define ERROR_BAD_ADDRESS 14U
#define ERROR_CANT_RESET 15U

/* Which frames there are: none, this card's, everybody's too, some groups' too, all groups' too. */
#define MODE_OFF 1U
#define MODE_OWN 2U
#define MODE_EVERYBODY 3U
#define MODE_SOME_GROUPS 4U
#define MODE_ALL_GROUPS 5U
#define MODE_ALL 6U

/* A frame's header: whom it is for, whom it is from, and its type. */
#define FRAME_TYPE 12U
#define FRAME_HEADER 14U
#define TO_MANY 0x01U

/*
 * D000 INT 60h: jmp D00C; nop; "PKT DRVR", 0;
 * D00C hlt, PACKET_SERVICE_CALL; iret
 * D00F a frame has come: push ax, bx, cx, dx, si, di, bp, ds, es; hlt,
 *      PACKET_SERVICE_ASK; call far [cs:D034]; hlt, PACKET_SERVICE_GIVEN;
 *      jc D028; call far [cs:D034];
 * D028 hlt, PACKET_SERVICE_DONE; pop es, ds, bp, di, si, dx, cx, bx, ax; iret
 * D034 the receiver's address, written before each call
 * D038 the driver's name
 *
 * Programs look for the driver by the letters at its fourth byte.
 */
#define AT_ENTRY 0xD000U
#define AT_RECEIVER 0xD034U
#define AT_NAME 0xD038U
/* What a call points a program to: the frame it is asked about, the list of groups, the counts. */
#define AT_FRAME 0xD100U
#define AT_GROUPS 0xD700U
#define AT_COUNTS 0xDD00U
#define GROUPS_MAX ((AT_COUNTS - AT_GROUPS) / PACKET_ADDRESS)

/* clang-format off */
static const uint8_t rom[] = {
    0xEB, 0x0A, 0x90, 'P', 'K', 'T', ' ', 'D', 'R', 'V', 'R', 0x00,
    0xF4, PACKET_SERVICE_CALL, 0xCF,
    0x50, 0x53, 0x51, 0x52, 0x56, 0x57, 0x55, 0x1E, 0x06,
    0xF4, PACKET_SERVICE_ASK, 0x2E, 0xFF, 0x1E, 0x34, 0xD0,
    0xF4, PACKET_SERVICE_GIVEN, 0x72, 0x05, 0x2E, 0xFF, 0x1E, 0x34, 0xD0,
    0xF4, PACKET_SERVICE_DONE,
    0x07, 0x1F, 0x5D, 0x5F, 0x5E, 0x5A, 0x59, 0x5B, 0x58, 0xCF,
    0x00, 0x00, 0x00, 0x00,
    'F', 'o', 'r', 'e', 'v', 'e', 'r', '9', '5', 0x00,
};
/* clang-format on */

_Static_assert(AT_NAME - AT_ENTRY + 10U == sizeof(rom), "the ROM is laid as its addresses say");
_Static_assert(AT_FRAME + PACKET_FRAME_MAX <= AT_GROUPS, "a frame fits before the list");

static void set_word(uint32_t *reg, uint32_t value)
{
    *reg = (*reg & ~(uint32_t) OFFSET_MASK) | (value & OFFSET_MASK);
}

static bool same(const uint8_t *one, const uint8_t *other, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        if (one[i] != other[i]) {
            return false;
        }
    }

    return true;
}

bool packet_start(DosPacket *packet, Vm *vm, const PacketCard *card)
{
    packet->card = card;
    packet->handles = NULL;
    packet->mode = MODE_EVERYBODY;
    packet->groups = 0;
    packet->counts = (PacketCounts) {0};
    packet->in_call = false;

    return cpu_low_write(vm, MACHINE_ROM_SEGMENT, AT_ENTRY, rom, sizeof(rom)) &&
           cpu_low_write16(vm, 0, VECTOR * 4U, AT_ENTRY) &&
           cpu_low_write16(vm, 0, VECTOR * 4U + 2U, MACHINE_ROM_SEGMENT);
}

bool packet_open(const DosPacket *packet)
{
    return packet->handles != NULL;
}

static PacketHandle *find(const DosPacket *packet, uint32_t number)
{
    PacketHandle *handle = packet->handles;

    while (handle != NULL && handle->number != (number & OFFSET_MASK)) {
        handle = handle->next;
    }

    return handle;
}

/* Never 0, and the lowest that no other has. */
static uint16_t free_number(const DosPacket *packet)
{
    uint16_t number = 1;

    while (find(packet, number) != NULL) {
        number++;
    }

    return number;
}

static void forget(DosPacket *packet, PacketHandle *handle)
{
    PacketHandle **at = &packet->handles;

    while (*at != handle) {
        at = &(*at)->next;
    }
    *at = handle->next;
    packet->card->release(packet->card->context, handle);
    if (packet->handles == NULL) {
        packet->card->close(packet->card->context);
        packet->mode = MODE_EVERYBODY;
        packet->groups = 0;
    }
}

void packet_program_ends(DosPacket *packet, uint16_t psp)
{
    PacketHandle *handle = packet->handles;

    while (handle != NULL) {
        PacketHandle *next = handle->next;

        if (handle->program == psp) {
            /* Its receiver may have been under way, and does not come back. */
            packet->in_call = packet->in_call && handle->number != packet->to;
            forget(packet, handle);
        }
        handle = next;
    }
}

/* Two types are one where the shorter is the other's beginning: no type at all is every one. */
static bool type_taken(const DosPacket *packet, const uint8_t *type, uint32_t length)
{
    for (const PacketHandle *one = packet->handles; one != NULL; one = one->next) {
        if (same(one->type, type, length < one->type_length ? length : one->type_length)) {
            return true;
        }
    }

    return false;
}

/* 02h: AL the class, BX the type of card, DL its number, DS:SI and CX the frames' type, ES:DI. */
static uint8_t access_type(DosPacket *packet, Vm *vm, GuestRegs *regs)
{
    const PacketCard *card = packet->card;
    uint32_t length = regs->ecx & OFFSET_MASK;
    uint16_t type = (uint16_t) regs->ebx;
    uint8_t wanted[PACKET_TYPE_MAX];
    PacketHandle *handle;

    if ((regs->eax & 0xFFU) != CLASS_ETHERNET) {
        return ERROR_NO_CLASS;
    }
    if (type != TYPE_ANY && type != TYPE_OWN) {
        return ERROR_NO_TYPE;
    }
    if ((regs->edx & 0xFFU) != 0) {
        return ERROR_NO_NUMBER;
    }
    if (length > sizeof(wanted) ||
        (length != 0 &&
         !cpu_low_read(vm, regs->ds, (uint16_t) (regs->esi & OFFSET_MASK), wanted, length))) {
        return ERROR_BAD_TYPE;
    }
    if (type_taken(packet, wanted, length)) {
        return ERROR_TYPE_INUSE;
    }
    handle = card->allocate(card->context, sizeof(*handle));
    if (handle == NULL) {
        return ERROR_NO_SPACE;
    }
    if (packet->handles == NULL && !card->open(card->context, packet->address)) {
        card->release(card->context, handle);
        return ERROR_NO_SPACE;
    }
    handle->number = free_number(packet);
    handle->program = card->program(card->context);
    handle->segment = regs->es;
    handle->offset = (uint16_t) (regs->edi & OFFSET_MASK);
    handle->type_length = length;
    for (uint32_t i = 0; i < length; i++) {
        handle->type[i] = wanted[i];
    }
    handle->next = packet->handles;
    packet->handles = handle;
    set_word(&regs->eax, handle->number);

    return ERROR_NONE;
}

/* 04h: DS:SI the frame, CX its length. */
static uint8_t send(DosPacket *packet, Vm *vm, const GuestRegs *regs)
{
    static uint8_t frame[PACKET_FRAME_MAX];
    uint32_t length = regs->ecx & OFFSET_MASK;

    if (packet->handles == NULL || length < FRAME_HEADER || length > sizeof(frame) ||
        !cpu_low_read(vm, regs->ds, (uint16_t) (regs->esi & OFFSET_MASK), frame, length) ||
        !packet->card->send(packet->card->context, frame, length)) {
        packet->counts.errors_out++;
        return ERROR_CANT_SEND;
    }
    packet->counts.packets_out++;
    packet->counts.bytes_out += length;

    return ERROR_NONE;
}

/* 06h: this card's address into ES:DI, whose room CX is. */
static uint8_t give_address(const DosPacket *packet, Vm *vm, GuestRegs *regs)
{
    if ((regs->ecx & OFFSET_MASK) < PACKET_ADDRESS ||
        !cpu_low_write(vm, regs->es, (uint16_t) (regs->edi & OFFSET_MASK), packet->address,
                       PACKET_ADDRESS)) {
        return ERROR_NO_SPACE;
    }
    set_word(&regs->ecx, PACKET_ADDRESS);

    return ERROR_NONE;
}

/* 16h: the groups' addresses at ES:DI, CX bytes of them. */
static uint8_t take_groups(DosPacket *packet, Vm *vm, const GuestRegs *regs)
{
    uint32_t length = regs->ecx & OFFSET_MASK;
    uint8_t group[PACKET_ADDRESS];

    if (length % PACKET_ADDRESS != 0) {
        return ERROR_BAD_ADDRESS;
    }
    if (length / PACKET_ADDRESS > GROUPS_MAX) {
        return ERROR_NO_SPACE;
    }
    for (uint32_t at = 0; at < length; at += PACKET_ADDRESS) {
        if (!cpu_low_read(vm, regs->es, (uint16_t) (regs->edi + at), group, sizeof(group)) ||
            (group[0] & TO_MANY) == 0 ||
            !cpu_low_write(vm, MACHINE_ROM_SEGMENT, (uint16_t) (AT_GROUPS + at), group,
                           sizeof(group))) {
            return ERROR_BAD_ADDRESS;
        }
    }
    packet->groups = length / PACKET_ADDRESS;

    return ERROR_NONE;
}

/* A call about a handle in BX. */
static uint8_t handle_call(DosPacket *packet, Vm *vm, GuestRegs *regs, uint8_t function)
{
    PacketHandle *handle = find(packet, regs->ebx);

    if (handle == NULL) {
        return ERROR_BAD_HANDLE;
    }
    switch (function) {
    case 0x03:
        forget(packet, handle);
        return ERROR_NONE;
    case 0x05:
        return ERROR_CANT_TERMINATE;
    case 0x06:
        return give_address(packet, vm, regs);
    case 0x07:
        if (packet->handles->next != NULL) {
            return ERROR_CANT_RESET;
        }
        packet->mode = MODE_EVERYBODY;
        packet->groups = 0;
        return ERROR_NONE;
    case 0x14:
        if ((regs->ecx & OFFSET_MASK) < MODE_OFF || (regs->ecx & OFFSET_MASK) > MODE_ALL) {
            return ERROR_BAD_MODE;
        }
        packet->mode = (uint16_t) regs->ecx;
        return ERROR_NONE;
    case 0x15:
        set_word(&regs->eax, packet->mode);
        return ERROR_NONE;
    default:
        (void) cpu_low_write(vm, MACHINE_ROM_SEGMENT, AT_COUNTS, &packet->counts,
                             sizeof(packet->counts));
        regs->ds = MACHINE_ROM_SEGMENT;
        set_word(&regs->esi, AT_COUNTS);
        return ERROR_NONE;
    }
}

static uint8_t call(DosPacket *packet, Vm *vm, GuestRegs *regs)
{
    uint8_t function = (uint8_t) (regs->eax >> 8);

    switch (function) {
    case 0x01:
        if ((regs->eax & 0xFFU) != ASKED_FROM_PROGRAM) {
            return ERROR_BAD_COMMAND;
        }
        set_word(&regs->ebx, VERSION);
        set_word(&regs->ecx, CLASS_ETHERNET << 8);
        set_word(&regs->edx, TYPE_OWN);
        regs->ds = MACHINE_ROM_SEGMENT;
        set_word(&regs->esi, AT_NAME);
        regs->eax = (regs->eax & 0xFFFFFF00U) | HAS_EXTENDED;
        return ERROR_NONE;
    case 0x02:
        return access_type(packet, vm, regs);
    case 0x04:
        return send(packet, vm, regs);
    case 0x03:
    case 0x05:
    case 0x06:
    case 0x07:
    case 0x14:
    case 0x15:
    case 0x18:
        return handle_call(packet, vm, regs, function);
    case 0x16:
        return take_groups(packet, vm, regs);
    case 0x17:
        regs->es = MACHINE_ROM_SEGMENT;
        set_word(&regs->edi, AT_GROUPS);
        set_word(&regs->ecx, packet->groups * PACKET_ADDRESS);
        return ERROR_NONE;
    case 0x19:
        return ERROR_CANT_SET;
    default:
        return ERROR_BAD_COMMAND;
    }
}

/* INT 60h itself: the carry of the flags that its IRET takes back tells of an error in DH. */
static void serve_call(DosPacket *packet, Vm *vm, GuestRegs *regs)
{
    uint8_t error = call(packet, vm, regs);
    uint32_t flags_at = cpu_offset(vm, regs->esp + 4U);
    uint16_t flags = 0;

    if (error != ERROR_NONE) {
        regs->edx = (regs->edx & 0xFFFF00FFU) | (uint32_t) error << 8;
    }
    (void) cpu_read16(vm, regs->ss, flags_at, &flags);
    flags = (uint16_t) (error != ERROR_NONE ? flags | CPU_FLAG_CARRY : flags & ~CPU_FLAG_CARRY);
    (void) cpu_write16(vm, regs->ss, flags_at, flags);
}

static bool in_groups(const DosPacket *packet, Vm *vm, const uint8_t *address)
{
    uint8_t group[PACKET_ADDRESS];

    for (uint32_t i = 0; i < packet->groups; i++) {
        if (cpu_low_read(vm, MACHINE_ROM_SEGMENT, (uint16_t) (AT_GROUPS + i * PACKET_ADDRESS),
                         group, sizeof(group)) &&
            same(group, address, sizeof(group))) {
            return true;
        }
    }

    return false;
}

/* Whether the mode lets it through; the card gives this one's, everybody's and all groups'. */
static bool is_heard(const DosPacket *packet, Vm *vm)
{
    static const uint8_t everybody[PACKET_ADDRESS] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    const uint8_t *to = packet->frame;

    if ((to[0] & TO_MANY) == 0) {
        return packet->mode >= MODE_OWN;
    }
    if (same(to, everybody, sizeof(everybody))) {
        return packet->mode >= MODE_EVERYBODY;
    }

    return packet->mode >= MODE_ALL_GROUPS ||
           (packet->mode == MODE_SOME_GROUPS && in_groups(packet, vm, to));
}

static const PacketHandle *whose(const DosPacket *packet)
{
    const PacketHandle *handle = packet->handles;

    while (handle != NULL && (FRAME_TYPE + handle->type_length > packet->length ||
                              !same(packet->frame + FRAME_TYPE, handle->type,
                                    handle->type_length))) {
        handle = handle->next;
    }

    return handle;
}

bool packet_due(DosPacket *packet, Vm *vm)
{
    const PacketCard *card = packet->card;

    if (packet->handles == NULL || packet->in_call) {
        return false;
    }
    while ((packet->length = card->waiting(card->context, &packet->frame)) != 0) {
        const PacketHandle *handle =
            packet->length >= FRAME_HEADER && is_heard(packet, vm) ? whose(packet) : NULL;

        if (handle != NULL) {
            packet->to = handle->number;
            return true;
        }
        card->taken(card->context);
    }

    return false;
}

void packet_entered(DosPacket *packet)
{
    packet->in_call = true;
}

/* What the receiver has in both calls; the bytes at DS:SI. */
static void call_with(const DosPacket *packet, GuestRegs *regs, uint32_t flag, uint16_t segment,
                      uint32_t offset)
{
    set_word(&regs->eax, flag);
    set_word(&regs->ebx, packet->to);
    set_word(&regs->ecx, packet->length);
    set_word(&regs->esi, offset);
    regs->ds = segment;
    regs->eflags &= ~(uint32_t) (CPU_FLAG_CARRY | CPU_FLAG_DIRECTION);
}

static void ask_for_room(const DosPacket *packet, Vm *vm, GuestRegs *regs)
{
    const PacketHandle *handle = find(packet, packet->to);

    if (handle == NULL) {
        return;
    }
    (void) cpu_low_write16(vm, MACHINE_ROM_SEGMENT, AT_RECEIVER, handle->offset);
    (void) cpu_low_write16(vm, MACHINE_ROM_SEGMENT, AT_RECEIVER + 2U, handle->segment);
    (void) cpu_low_write(vm, MACHINE_ROM_SEGMENT, AT_FRAME, packet->frame, packet->length);
    call_with(packet, regs, 0, MACHINE_ROM_SEGMENT, AT_FRAME);
    set_word(&regs->edx, packet->length);
}

/* ES:DI is the room, or none: with the carry set the second call is left out. */
static void fill_room(DosPacket *packet, Vm *vm, GuestRegs *regs)
{
    uint16_t offset = (uint16_t) (regs->edi & OFFSET_MASK);

    if (find(packet, packet->to) == NULL || (regs->es == 0 && offset == 0) ||
        !cpu_low_write(vm, regs->es, offset, packet->frame, packet->length)) {
        packet->counts.packets_lost++;
        regs->eflags |= CPU_FLAG_CARRY;
    } else {
        packet->counts.packets_in++;
        packet->counts.bytes_in += packet->length;
        call_with(packet, regs, 1, regs->es, offset);
    }
    if (packet->handles != NULL) {
        packet->card->taken(packet->card->context);
    }
}

void packet_service(DosPacket *packet, Vm *vm, GuestRegs *regs, uint8_t service)
{
    switch (service) {
    case PACKET_SERVICE_CALL:
        serve_call(packet, vm, regs);
        break;
    case PACKET_SERVICE_ASK:
        ask_for_room(packet, vm, regs);
        break;
    case PACKET_SERVICE_GIVEN:
        fill_room(packet, vm, regs);
        break;
    default:
        packet->in_call = false;
        break;
    }
}
