/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The packet driver of the DOS host (ADR-718) over a card of the test's own:
 * whose a frame is, which are heard in each mode, what each call leaves with an
 * error, and what is left when the program with the card ends in the middle of
 * its receiver. run.dos_packet has the rest, from a DOS program's side.
 */
#include <stdlib.h>
#include <string.h>

#include "host_test.h"
#include "machine.h"
#include "packet.h"
#include "vmhost_fake.h"

#define PROGRAM 0x1234U
#define OTHER_PROGRAM 0x2345U
#define DATA 0x3000U
#define STACK 0x4000U
#define ROOM 0x5000U
#define FRAMES_MAX 8U

static Vm vm;
static VmhostFake fake;
static DosPacket packet;

static struct
{
    bool open;
    bool refuses;
    bool cannot_send;
    uint32_t opened;
    uint32_t closed;
    uint32_t sent;
    uint32_t pieces;
    uint16_t program;
    uint8_t frames[FRAMES_MAX][PACKET_FRAME_MAX];
    uint32_t lengths[FRAMES_MAX];
    uint32_t first;
    uint32_t count;
} card;

static bool packet_test_open(void *context, uint8_t address[PACKET_ADDRESS])
{
    static const uint8_t own[PACKET_ADDRESS] = {2, 0x95, 0, 0x12, 0x34, 0x56};

    (void) context;
    if (card.refuses) {
        return false;
    }
    memcpy(address, own, sizeof(own));
    card.open = true;
    card.opened++;

    return true;
}

static void packet_test_close(void *context)
{
    (void) context;
    card.open = false;
    card.closed++;
}

static bool packet_test_send(void *context, const uint8_t *frame, uint32_t length)
{
    (void) context;
    (void) frame;
    card.sent += length;

    return !card.cannot_send;
}

static uint32_t packet_test_waiting(void *context, const uint8_t **frame)
{
    (void) context;
    *frame = card.frames[card.first];

    return card.first < card.count ? card.lengths[card.first] : 0;
}

static void packet_test_taken(void *context)
{
    (void) context;
    card.first++;
}

static void *packet_test_allocate(void *context, uint32_t size)
{
    (void) context;
    card.pieces++;

    return malloc(size);
}

static void packet_test_release(void *context, void *memory)
{
    (void) context;
    card.pieces--;
    free(memory);
}

static uint16_t packet_test_program(void *context)
{
    (void) context;

    return card.program;
}

static const PacketCard packet_test_card = {
    packet_test_open,    packet_test_close,   packet_test_send,
    packet_test_waiting, packet_test_taken,   packet_test_allocate,
    packet_test_release, packet_test_program, NULL};

static void packet_begin(void)
{
    vmhost_fake_start(&vm, &fake, NULL, 0);
    memset(&card, 0, sizeof(card));
    card.program = PROGRAM;
    host_expect("laid", packet_start(&packet, &vm, &packet_test_card));
}

/* INT 60h with @p regs: its error, 0 for none, from the flags its IRET would take back. */
static uint32_t packet_int(GuestRegs *regs)
{
    uint16_t flags = 0;

    regs->ss = STACK;
    regs->esp = 0x0100U;
    (void) cpu_write16(&vm, STACK, 0x0104U, 0x0202U);
    packet_service(&packet, &vm, regs, PACKET_SERVICE_CALL);
    (void) cpu_read16(&vm, STACK, 0x0104U, &flags);
    host_expect_u32("the other flags stay", flags & ~1U, 0x0202U);

    return (flags & 1U) != 0 ? (regs->edx >> 8) & 0xFFU : 0;
}

static uint32_t packet_simple(uint32_t ax, uint32_t bx, uint32_t cx)
{
    GuestRegs regs = {.eax = ax, .ebx = bx, .ecx = cx, .ds = DATA, .es = DATA};

    return packet_int(&regs);
}

/* A handle for frames of @p length bytes of @p type, or 0. */
static uint32_t packet_ask(uint16_t type, uint32_t length, uint16_t receiver)
{
    const uint8_t bytes[2] = {(uint8_t) (type >> 8), (uint8_t) type};
    GuestRegs regs = {.eax = 0x0201U,
                      .ebx = 0xFFFFU,
                      .ecx = length,
                      .esi = 0x10U,
                      .edi = receiver,
                      .ds = DATA,
                      .es = 0x6000U};

    (void) cpu_write(&vm, DATA, 0x10U, bytes, sizeof(bytes));

    return packet_int(&regs) == 0 ? regs.eax & 0xFFFFU : 0;
}

static void packet_comes(const uint8_t to[PACKET_ADDRESS], uint16_t type, uint32_t length)
{
    uint8_t *frame = card.frames[card.count];

    memset(frame, 0x5A, length);
    memcpy(frame, to, PACKET_ADDRESS);
    frame[12] = (uint8_t) (type >> 8);
    frame[13] = (uint8_t) type;
    card.lengths[card.count++] = length;
}

static const uint8_t to_own[PACKET_ADDRESS] = {2, 0x95, 0, 0x12, 0x34, 0x56};
static const uint8_t to_all[PACKET_ADDRESS] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static const uint8_t to_group[PACKET_ADDRESS] = {1, 0, 0x5E, 0, 0, 5};
static const uint8_t to_other_group[PACKET_ADDRESS] = {1, 0, 0x5E, 0, 0, 6};

/* The ROM's routine as far as the receiver's answer: ES:DI, and whether it is called again. */
static bool packet_receive(uint16_t segment, uint16_t offset, GuestRegs *regs)
{
    packet_entered(&packet);
    memset(regs, 0, sizeof(*regs));
    regs->eflags = 0x0602U;
    packet_service(&packet, &vm, regs, PACKET_SERVICE_ASK);
    regs->es = segment;
    regs->edi = offset;
    packet_service(&packet, &vm, regs, PACKET_SERVICE_GIVEN);

    return (regs->eflags & CPU_FLAG_CARRY) == 0;
}

static void test_packet_handles(void)
{
    GuestRegs regs;
    uint16_t word = 0;

    packet_begin();
    (void) cpu_read16(&vm, 0, 0x60U * 4U, &word);
    host_expect_u32("INT 60h is the ROM's", word, 0xD000U);
    host_expect("nothing is open", !packet_open(&packet) && !packet_due(&packet, &vm));
    card.refuses = true;
    host_expect_u32("a card that does not open", packet_ask(0x0800U, 2, 1), 0);
    host_expect_u32("leaves nothing", card.pieces, 0);
    card.refuses = false;

    uint32_t ip = packet_ask(0x0800U, 2, 0x0111U);
    uint32_t arp = packet_ask(0x0806U, 2, 0x0222U);

    host_expect("two types", ip == 1 && arp == 2 && card.opened == 1U && packet_open(&packet));
    host_expect_u32("the first byte alone is both's", packet_ask(0x0800U, 1, 3), 0);
    host_expect_u32("every type too", packet_ask(0, 0, 3), 0);
    host_expect_u32("another is not", packet_ask(0x8137U, 2, 0x0333U), 3);
    host_expect_u32("a handle back", packet_simple(0x0300U, 1, 0), 0);
    host_expect_u32("is nobody's", packet_simple(0x0600U, 1, 6), 1);
    host_expect_u32("and the next one's number", packet_ask(0x0800U, 2, 0x0111U), 1);
    host_expect_u32("the card stays open", card.closed, 0);

    packet_comes(to_own, 0x0806U, 60);
    packet_comes(to_own, 0x0900U, 60);
    packet_comes(to_own, 0x0800U, 61);
    host_expect("a frame of somebody's", packet_due(&packet, &vm));
    host_expect("room for it", packet_receive(ROOM, 0x20U, &regs));
    host_expect("the second call", (regs.eax & 0xFFFFU) == 1U && regs.ebx == arp &&
                                       regs.ecx == 60U && regs.ds == ROOM && regs.esi == 0x20U);
    host_expect_u32("goes forwards", regs.eflags, 0x0202U);
    (void) cpu_read16(&vm, 0xF000U, 0xD034U, &word);
    host_expect_u32("to its receiver", word, 0x0222U);
    (void) cpu_read16(&vm, ROOM, 0x20U + 14U, &word);
    host_expect_u32("the frame is there", word, 0x5A5AU);
    host_expect("one at a time", !packet_due(&packet, &vm));
    packet_service(&packet, &vm, &regs, PACKET_SERVICE_DONE);
    host_expect("nobody's is left out", packet_due(&packet, &vm) && card.first == 2U);
    host_expect("no room for it", !packet_receive(0, 0, &regs));
    packet_service(&packet, &vm, &regs, PACKET_SERVICE_DONE);
    host_expect("it is gone", !packet_due(&packet, &vm) && card.first == 3U);

    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x1800U;
    regs.ebx = arp;
    host_expect_u32("the counts", packet_int(&regs), 0);

    PacketCounts counts;

    (void) cpu_read(&vm, (uint16_t) regs.ds, regs.esi, &counts, sizeof(counts));
    host_expect("one in, one lost",
                counts.packets_in == 1U && counts.bytes_in == 60U && counts.packets_lost == 1U);
}

/* Which of a frame to this card, to everybody and to two groups are heard, a bit each. */
static uint32_t packet_heard(uint32_t handle, uint32_t mode)
{
    static const uint8_t *const to[] = {to_own, to_all, to_group, to_other_group};
    uint32_t heard = 0;

    host_expect_u32("a mode", packet_simple(0x1400U, handle, mode), 0);
    for (uint32_t i = 0; i < 4U; i++) {
        card.first = 0;
        card.count = 0;
        packet_comes(to[i], 0x0800U, 60);
        heard |= packet_due(&packet, &vm) ? 1U << i : 0;
    }

    return heard;
}

static void test_packet_modes(void)
{
    packet_begin();

    uint32_t handle = packet_ask(0, 0, 0x0111U);
    GuestRegs regs = {.eax = 0x1600U, .ecx = 6, .edi = 0x40U, .es = DATA};

    host_expect("every type", handle == 1U);
    (void) cpu_write(&vm, DATA, 0x40U, to_group, sizeof(to_group));
    host_expect_u32("a list of one group", packet_int(&regs), 0);
    host_expect_u32("off", packet_heard(handle, 1), 0x0U);
    host_expect_u32("its own", packet_heard(handle, 2), 0x1U);
    host_expect_u32("everybody's", packet_heard(handle, 3), 0x3U);
    host_expect_u32("the list's", packet_heard(handle, 4), 0x7U);
    host_expect_u32("all groups'", packet_heard(handle, 5), 0xFU);
    host_expect_u32("all", packet_heard(handle, 6), 0xFU);
    host_expect_u32("no such mode", packet_simple(0x1400U, handle, 7), 8);
    host_expect_u32("reset", packet_simple(0x0700U, handle, 0), 0);
    host_expect("is as at first", packet.mode == 3U && packet.groups == 0);
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x1600U;
    regs.ecx = 6U * 257U;
    regs.es = DATA;
    host_expect_u32("too many groups", packet_int(&regs), 9);
    card.cannot_send = true;
    host_expect_u32("a frame that does not go", packet_simple(0x0400U, 0, 60), 12);
    card.cannot_send = false;
    host_expect_u32("one that does", packet_simple(0x0400U, 0, 1514), 0);
    host_expect_u32("too long", packet_simple(0x0400U, 0, 1515), 12);
    host_expect_u32("too short", packet_simple(0x0400U, 0, 13), 12);
}

static void test_packet_ends(void)
{
    GuestRegs regs;

    packet_begin();
    host_expect_u32("one program's", packet_ask(0x0800U, 2, 0x0111U), 1);
    card.program = OTHER_PROGRAM;
    host_expect_u32("and another's", packet_ask(0x0806U, 2, 0x0222U), 2);
    packet_comes(to_own, 0x0806U, 60);
    packet_comes(to_own, 0x0800U, 60);
    host_expect("the other's frame", packet_due(&packet, &vm));
    packet_entered(&packet);
    memset(&regs, 0, sizeof(regs));
    packet_service(&packet, &vm, &regs, PACKET_SERVICE_ASK);
    packet_program_ends(&packet, OTHER_PROGRAM);
    host_expect("ends in its receiver", card.closed == 0 && card.pieces == 1U);
    host_expect("the first goes on, its frame next", packet_due(&packet, &vm) && packet.to == 1U);
    packet_entered(&packet);
    packet_program_ends(&packet, OTHER_PROGRAM);
    host_expect("nothing more of it", !packet_due(&packet, &vm) && card.pieces == 1U);
    packet_program_ends(&packet, PROGRAM);
    host_expect("the last closes the card",
                card.closed == 1U && card.pieces == 0 && !packet_open(&packet));
    host_expect_u32("and it opens anew", packet_ask(0x0800U, 2, 0x0111U), 1);
    host_expect("with no call under way", packet_due(&packet, &vm));
    host_expect_u32("a receiver that gives its handle back", packet_simple(0x0300U, 1, 0), 0);
    host_expect("is not called again", !packet_receive(ROOM, 0, &regs));
}

void test_vmhost_packet(void)
{
    test_packet_handles();
    test_packet_modes();
    test_packet_ends();
}
