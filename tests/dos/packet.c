/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The packet driver of a DOS window (ADR-718), as a program with a TCP/IP of
 * its own uses it. It is looked for by its letters, asked what it is, and
 * called with what it is to refuse; then a small network is built on it: who
 * has an address, and does that one answer an echo request. The router is
 * asked so, and the PC that this program runs on, which is another machine to
 * it.
 *
 * With /N it only says whether there is a driver.
 */
#include "kit/kit.h"

const char dos_name[] = "PACKET";

#define ROOMS 16
#define ROOM_SIZE 1514
#define ETHERNET 1
#define ANY_TYPE 0xFFFFU
#define HEADER 14
#define TICKS_MAX 40
#define QUESTIONS_MAX 12
#define TICKS_A_QUESTION 18

extern volatile WORD packet_came;
extern volatile WORD packet_asked;
extern volatile WORD packet_refuses;
extern volatile WORD packet_seen[4];
extern volatile WORD packet_flags;
extern WORD packet_lengths[ROOMS];
extern WORD packet_handles[ROOMS];
extern BYTE packet_rooms[ROOMS][ROOM_SIZE];
void packet_ready(void);
void packet_receiver(void);
#pragma aux packet_came "packet_came_"
#pragma aux packet_asked "packet_asked_"
#pragma aux packet_refuses "packet_refuses_"
#pragma aux packet_seen "packet_seen_"
#pragma aux packet_flags "packet_flags_"
#pragma aux packet_lengths "packet_lengths_"
#pragma aux packet_handles "packet_handles_"
#pragma aux packet_rooms "packet_rooms_"
#pragma aux packet_ready "packet_ready_"
#pragma aux packet_receiver "packet_receiver_"

static BYTE vector;
static BYTE own[6];
static BYTE frame[ROOM_SIZE + 2];
static const BYTE own_ip[4] = {10, 9, 0, 77};
static const BYTE type_ip[2] = {0x08, 0x00};
static const BYTE type_arp[2] = {0x08, 0x06};
static WORD taken;
static DWORD sent;
static DWORD sent_bytes;

static void copy(BYTE *to, const BYTE *from, WORD count)
{
    while (count-- != 0) {
        *to++ = *from++;
    }
}

static int same(const BYTE *one, const BYTE *other, WORD count)
{
    while (count-- != 0) {
        if (*one++ != *other++) {
            return 0;
        }
    }

    return 1;
}

/* The driver by the letters at its fourth byte, from INT 60h to INT 80h. */
static int find(void)
{
    static const char letters[] = "PKT DRVR";
    WORD at;

    for (at = 0x60; at <= 0x80; at++) {
        WORD offset = dos_peekw(0, at * 4);
        WORD segment = dos_peekw(0, at * 4 + 2);
        WORD i = 0;

        while (i < sizeof(letters) && dos_peek(segment, offset + 3 + i) == (BYTE) letters[i]) {
            i++;
        }
        if (i == sizeof(letters)) {
            vector = (BYTE) at;
            return 1;
        }
    }

    return 0;
}

static void call(DosRegs *regs)
{
    dos_int(vector, regs);
}

/* What a call ends with: the error, or 0. */
static WORD error_of(const DosRegs *regs)
{
    return (regs->flags & DOS_CARRY) != 0 ? regs->dx >> 8 : 0;
}

static WORD simple(WORD ax, WORD bx, WORD cx)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.bx = bx;
    regs.cx = cx;
    regs.flags_in = DOS_CARRY;
    call(&regs);

    return error_of(&regs);
}

static WORD ask_for(BYTE class, WORD card, BYTE number, const BYTE *type, WORD length, WORD *handle)
{
    DosRegs regs;

    dos_regs(&regs, 0x0200 | class);
    regs.bx = card;
    regs.dx = number;
    regs.cx = length;
    regs.si = (WORD) type;
    regs.di = DOS_HANDLER(packet_receiver);
    regs.es = dos_cs();
    call(&regs);
    if (handle != 0) {
        *handle = regs.ax;
    }

    return error_of(&regs);
}

static WORD send(WORD length)
{
    DosRegs regs;

    dos_regs(&regs, 0x0400);
    regs.si = (WORD) frame;
    regs.cx = length;
    call(&regs);
    if (error_of(&regs) == 0) {
        sent++;
        sent_bytes += length;
    }

    return error_of(&regs);
}

static WORD address_into(WORD handle, BYTE *to, WORD room, WORD *length)
{
    DosRegs regs;

    dos_regs(&regs, 0x0600);
    regs.bx = handle;
    regs.di = (WORD) to;
    regs.cx = room;
    call(&regs);
    *length = regs.cx;

    return error_of(&regs);
}

/* The next frame there is, or NULL after @p most ticks. */
static BYTE *next_frame(WORD most, WORD *length, WORD *handle)
{
    WORD ticks;

    for (ticks = 0; ticks < most && packet_came == taken; ticks++) {
        dos_wait(1);
    }
    if (packet_came == taken) {
        return 0;
    }
    *length = packet_lengths[taken % ROOMS];
    *handle = packet_handles[taken % ROOMS];

    return packet_rooms[taken++ % ROOMS];
}

static void begin_frame(const BYTE *to, const BYTE *type)
{
    WORD i;

    for (i = 0; i < 80; i++) {
        frame[i] = 0;
    }
    copy(frame, to, 6);
    copy(frame + 6, own, 6);
    copy(frame + 12, type, 2);
}

/* The answer from @p ip among what comes, as others ask everybody too. */
static BYTE *answer_from(const BYTE *ip, WORD *length, WORD *handle)
{
    BYTE *came;

    do {
        came = next_frame(TICKS_A_QUESTION, length, handle);
    } while (came != 0 && (!same(came + 12, type_arp, 2) || came[HEADER + 7] != 2 ||
                           !same(came + HEADER + 14, ip, 4)));

    return came;
}

/*
 * Who has @p ip: its hardware address in @p found. It is asked again each
 * second, as the PC may not have its own address yet.
 */
static int who_has(const char *name, const BYTE *ip, BYTE *found)
{
    static const BYTE everybody[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    static const BYTE question[8] = {0, 1, 8, 0, 6, 4, 0, 1};
    WORD length;
    WORD handle;
    WORD error;
    WORD questions = 0;
    BYTE *came;

    begin_frame(everybody, type_arp);
    copy(frame + HEADER, question, sizeof(question));
    copy(frame + HEADER + 8, own, 6);
    copy(frame + HEADER + 14, own_ip, 4);
    copy(frame + HEADER + 24, ip, 4);
    do {
        error = send(42);
        came = answer_from(ip, &length, &handle);
    } while (error == 0 && came == 0 && ++questions < QUESTIONS_MAX);
    dos_line("who_has");
    dos_text("name", name);
    dos_dec("error", error);
    dos_dec("came", came != 0);
    if (came != 0) {
        dos_dec("handle", handle);
        dos_dec("long_enough", length >= 42);
        dos_dec("to_us", same(came, own, 6));
        dos_bytes("type", dos_ds(), (WORD) (came + 12), 2);
        dos_dec("answer", came[HEADER + 7]);
        dos_bytes("ip", dos_ds(), (WORD) (came + HEADER + 14), 4);
        dos_bytes("at", dos_ds(), (WORD) (came + HEADER + 8), 6);
        copy(found, came + HEADER + 8, 6);
    }
    dos_flush();

    return came != 0;
}

static WORD sum_of(const BYTE *bytes, WORD count)
{
    DWORD sum = 0;
    WORD i;

    for (i = 0; i + 1 < count; i += 2) {
        sum += (WORD) (bytes[i] << 8) | bytes[i + 1];
    }
    while (sum > 0xFFFFUL) {
        sum = (sum & 0xFFFFUL) + (sum >> 16);
    }

    return (WORD) ~sum;
}

#define ICMP 1
#define UDP 17

/* A packet from @p ip: others send theirs to everybody, the PC's DHCP among them. */
static int is_from(const BYTE *came, const BYTE *ip)
{
    return same(came + 12, type_ip, 2) && same(came + HEADER + 12, ip, 4) &&
           same(came, own, 6);
}

#define ECHO_BYTES 32
#define ECHO_LENGTH (HEADER + 20 + 8 + ECHO_BYTES)

static WORD send_echo(const BYTE *hardware, const BYTE *ip, BYTE sequence)
{
    BYTE *header = frame + HEADER;
    BYTE *echo = header + 20;
    WORD i;
    WORD sum;

    begin_frame(hardware, type_ip);
    header[0] = 0x45;
    header[3] = 20 + 8 + ECHO_BYTES;
    header[5] = sequence;
    header[8] = 64;
    header[9] = ICMP;
    copy(header + 12, own_ip, 4);
    copy(header + 16, ip, 4);
    sum = sum_of(header, 20);
    header[10] = (BYTE) (sum >> 8);
    header[11] = (BYTE) sum;
    echo[0] = 8;
    echo[4] = 0x95;
    echo[7] = sequence;
    for (i = 0; i < ECHO_BYTES; i++) {
        echo[8 + i] = (BYTE) (sequence + i);
    }
    sum = sum_of(echo, 8 + ECHO_BYTES);
    echo[2] = (BYTE) (sum >> 8);
    echo[3] = (BYTE) sum;

    return send(ECHO_LENGTH);
}

static void echo_line(const char *name, const BYTE *hardware, const BYTE *ip, BYTE sequence)
{
    WORD error = send_echo(hardware, ip, sequence);
    WORD length;
    WORD handle;
    BYTE *came;

    do {
        came = next_frame(TICKS_MAX, &length, &handle);
    } while (came != 0 && !is_from(came, ip));
    dos_line("echo");
    dos_text("name", name);
    dos_dec("error", error);
    dos_dec("came", came != 0);
    if (came != 0) {
        BYTE *echo = came + HEADER + 20;

        dos_dec("handle", handle);
        dos_dec("length", length);
        dos_dec("from", same(came + 6, hardware, 6));
        dos_dec("kind", echo[0]);
        dos_dec("ours", echo[4] == 0x95 && echo[7] == sequence);
        dos_dec("bytes", same(echo + 8, frame + HEADER + 28, ECHO_BYTES));
        dos_dec("sum", sum_of(echo, 8 + ECHO_BYTES) == 0);
    }
    dos_flush();
}

#define BURST 6
#define BURST_PORT 86
#define SPIN_COUNTS 800000UL

static WORD timer_count(void)
{
    WORD count;

    dos_out(0x43, 0);
    count = dos_in(0x40);

    return count | dos_in(0x40) << 8;
}

/* Time goes by with the interrupts off, by the timer's own count: a third of a second at least. */
static void spin(void)
{
    DWORD passed = 0;
    WORD last = timer_count();

    while (passed < SPIN_COUNTS) {
        WORD now = timer_count();

        passed += (WORD) (last - now);
        last = now;
    }
}

/*
 * What a download does to a busy program: a word goes out, one datagram comes
 * back, nothing for a while, and then six at once, which wait in the card. The
 * program sends something before it takes them, and none is lost.
 */
static void burst_line(const BYTE *hardware, const BYTE *ip)
{
    BYTE *header = frame + HEADER;
    WORD came = 0;
    WORD echoes = 0;
    WORD in_order = 1;
    WORD held = 0;
    WORD length;
    WORD handle;
    WORD sum;
    BYTE *frame_came;

    begin_frame(hardware, type_ip);
    header[0] = 0x45;
    header[3] = 20 + 8 + 2;
    header[8] = 64;
    header[9] = UDP;
    copy(header + 12, own_ip, 4);
    copy(header + 16, ip, 4);
    sum = sum_of(header, 20);
    header[10] = (BYTE) (sum >> 8);
    header[11] = (BYTE) sum;
    header[20] = 0x20;
    header[23] = BURST_PORT;
    header[25] = 8 + 2;
    (void) send(60);
    while ((came <= BURST || echoes == 0) &&
           (frame_came = next_frame(TICKS_MAX, &length, &handle)) != 0) {
        if (!is_from(frame_came, ip)) {
            continue;
        }
        if (frame_came[HEADER + 9] == ICMP) {
            echoes++;
            continue;
        }
        in_order = in_order && frame_came[HEADER + 28] == (BYTE) came;
        if (came++ == 0) {
            dos_wait(1);
            dos_cli();
            held = packet_came;
            spin();
            held = packet_came == held;
            (void) send_echo(hardware, ip, 100);
            dos_sti();
        }
    }
    dos_line("burst");
    dos_dec("came", came);
    dos_dec("held", held);
    dos_dec("in_order", in_order);
    dos_dec("echoes", echoes);
    dos_flush();
}

static void errors_line(const char *tag, const WORD *errors, WORD count)
{
    static const char *const keys[] = {"a", "b", "c", "d", "e", "f", "g", "h"};
    WORD i;

    dos_line(tag);
    for (i = 0; i < count; i++) {
        dos_dec(keys[i], errors[i]);
    }
    dos_flush();
}

static void info_line(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x01FF);
    call(&regs);
    dos_line("info");
    dos_dec("error", error_of(&regs));
    dos_dec("version", regs.bx);
    dos_dec("class", regs.cx >> 8);
    dos_dec("number", regs.cx & 0xFF);
    dos_hex("type", regs.dx, 4);
    dos_dec("has", regs.ax & 0xFF);
    dos_ftext("name", regs.ds, regs.si, 16);
    dos_flush();
}

static void refused_lines(void)
{
    WORD errors[8];

    errors[0] = simple(0x0100, 0, 0);
    errors[1] = simple(0x2A00, 0, 0);
    errors[2] = simple(0x0300, 1, 0);
    errors[3] = ask_for(11, ANY_TYPE, 0, type_ip, 2, 0);
    errors[4] = ask_for(ETHERNET, 54, 0, type_ip, 2, 0);
    errors[5] = ask_for(ETHERNET, ANY_TYPE, 1, type_ip, 2, 0);
    errors[6] = ask_for(ETHERNET, ANY_TYPE, 0, type_ip, 9, 0);
    begin_frame(own, type_ip);
    errors[7] = send(60);
    errors_line("refused", errors, 8);
}

static void address_line(WORD handle)
{
    WORD errors[3];
    WORD length;

    errors[0] = address_into(handle + 7, own, 6, &length);
    errors[1] = address_into(handle, own, 5, &length);
    errors[2] = address_into(handle, own, 16, &length);
    errors_line("address_errors", errors, 3);
    dos_line("address");
    dos_dec("length", length);
    dos_bytes("own", dos_ds(), (WORD) own, 6);
    dos_flush();
}

static WORD mode_of(WORD handle)
{
    DosRegs regs;

    dos_regs(&regs, 0x1500);
    regs.bx = handle;
    call(&regs);

    return regs.ax;
}

static void modes_line(WORD handle)
{
    WORD found[8];

    found[0] = mode_of(handle);
    found[1] = simple(0x1400, handle, 0);
    found[2] = simple(0x1400, handle, 7);
    found[3] = simple(0x1400, handle, 5);
    found[4] = mode_of(handle);
    found[5] = simple(0x1400, handle, 3);
    found[6] = mode_of(handle);
    errors_line("modes", found, 7);
}

static void groups_line(WORD handle)
{
    static BYTE groups[12] = {0x01, 0x00, 0x5E, 0, 0, 1, 0x01, 0x00, 0x5E, 0, 0, 5};
    DosRegs regs;

    (void) handle;
    dos_line("groups");
    dos_regs(&regs, 0x1600);
    regs.di = (WORD) groups;
    regs.cx = 7;
    call(&regs);
    dos_dec("odd", error_of(&regs));
    regs.ax = 0x1600;
    regs.di = (WORD) own;
    regs.es = dos_ds();
    regs.cx = 6;
    call(&regs);
    dos_dec("none", error_of(&regs));
    regs.ax = 0x1600;
    regs.di = (WORD) groups;
    regs.es = dos_ds();
    regs.cx = 12;
    call(&regs);
    dos_dec("two", error_of(&regs));
    dos_regs(&regs, 0x1700);
    call(&regs);
    dos_dec("error", error_of(&regs));
    dos_dec("length", regs.cx);
    dos_bytes("list", regs.es, regs.di, 12);
    dos_flush();
}

static void counts_line(WORD handle)
{
    DWORD counts[7];
    DosRegs regs;
    WORD i;

    dos_regs(&regs, 0x1800);
    regs.bx = handle;
    call(&regs);
    dos_line("counts");
    dos_dec("error", error_of(&regs));
    for (i = 0; i < 7; i++) {
        counts[i] = dos_peekw(regs.ds, regs.si + i * 4) |
                    (DWORD) dos_peekw(regs.ds, regs.si + i * 4 + 2) << 16;
    }
    dos_dec("in", counts[0] == packet_came);
    dos_dec("out", counts[1] == sent);
    dos_dec("bytes_in", counts[2] > sent_bytes / 2);
    dos_dec("bytes_out", counts[3] == sent_bytes);
    dos_dec("errors_in", counts[4]);
    dos_dec("errors_out", counts[5]);
    dos_dec("lost", counts[6]);
    dos_flush();
}

/* No room is given: the frame is lost, and the receiver not called again for it. */
static void refusing_line(const BYTE *hardware, const BYTE *ip)
{
    WORD length;
    WORD handle;
    WORD ticks;
    BYTE *came;

    /* The two bytes of the type, as a word of this processor's. */
    packet_refuses = type_ip[0];
    (void) send_echo(hardware, ip, 9);
    for (ticks = 0; ticks < TICKS_MAX && packet_asked == 0; ticks++) {
        dos_wait(1);
    }
    dos_wait(2);
    do {
        came = next_frame(1, &length, &handle);
    } while (came != 0 && !is_from(came, ip));
    dos_line("refusing");
    dos_dec("asked", packet_asked);
    dos_dec("came", came != 0);
    dos_dec("length", packet_seen[1]);
    dos_dec("ahead", packet_seen[2]);
    dos_hex("type", packet_seen[3], 4);
    dos_dec("interrupts", (packet_flags & DOS_INTERRUPT) != 0);
    dos_flush();
    packet_refuses = 0;
}

int dos_main(void)
{
    static const BYTE router[4] = {10, 9, 0, 1};
    static const BYTE this_pc[4] = {10, 9, 0, 15};
    static BYTE router_at[6];
    static BYTE this_pc_at[6];
    WORD errors[8];
    WORD ip = 0;
    WORD arp = 0;
    int found = find();

    dos_line("driver");
    dos_dec("found", found);
    dos_hex("vector", vector, 2);
    dos_flush();
    if (!found || dos_flag('N')) {
        dos_end(0);
        return 0;
    }
    packet_ready();
    info_line();
    refused_lines();

    errors[0] = ask_for(ETHERNET, ANY_TYPE, 0, type_ip, 2, &ip);
    errors[1] = ask_for(ETHERNET, 0x0095, 0, type_arp, 2, &arp);
    errors[2] = ask_for(ETHERNET, ANY_TYPE, 0, type_ip, 2, 0);
    errors[3] = ask_for(ETHERNET, ANY_TYPE, 0, type_ip, 1, 0);
    errors[4] = ask_for(ETHERNET, ANY_TYPE, 0, type_ip, 0, 0);
    errors[5] = ip;
    errors[6] = arp;
    errors_line("types", errors, 7);
    address_line(ip);
    modes_line(ip);
    groups_line(ip);

    if (who_has("router", router, router_at)) {
        echo_line("router", router_at, router, 1);
        echo_line("router", router_at, router, 2);
        burst_line(router_at, router);
        refusing_line(router_at, router);
    }
    if (who_has("this_pc", this_pc, this_pc_at)) {
        echo_line("this_pc", this_pc_at, this_pc, 3);
    }
    counts_line(ip);

    errors[0] = simple(0x0500, ip, 0);
    errors[1] = simple(0x0700, ip, 0);
    errors[2] = simple(0x1900, ip, 6);
    errors[3] = simple(0x0300, arp, 0);
    errors[4] = simple(0x0300, arp, 0);
    errors[5] = simple(0x0700, ip, 0);
    errors[6] = simple(0x0300, ip, 0);
    errors[7] = send(60);
    errors_line("endings", errors, 8);
    /* The next to open the card has the first one's number and address again. */
    errors[0] = ask_for(ETHERNET, ANY_TYPE, 0, type_ip, 0, &ip);
    errors[1] = ip;
    errors[2] = simple(0x0300, ip, 0);
    errors_line("again", errors, 3);
    dos_end(0);

    return 0;
}
