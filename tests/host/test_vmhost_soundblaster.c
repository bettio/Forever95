/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The Sound Blaster 16 a DOS program finds (soundblaster.c), on the PC's own
 * interrupts and DMA channels, with a memory, a time and ears of the test's:
 * what the signal processor and the mixer answer, every way to play and what
 * is heard of it to the frame, when each interrupt comes and that the next
 * one waits for its program, a rate that is not the way out's, and a PC
 * without a card.
 */
#include "host_test.h"

#include <string.h>

#include "soundblaster.h"
#include "vmhost_fake.h"

#define HEARD_SIZE 40000U
#define LINE 5U
#define VECTOR 0x0DU
#define BUFFER 0x31000U
#define WORDS_BUFFER 0x40000U
/* Block after block, and one, from memory; into it. */
#define ONCE 0x48U
#define AGAIN 0x58U
#define INPUT 0x44U
#define STEPS_MOST 10U

/* The way out: whether it can be had, the frames it is short of, and what it was given. */
typedef struct
{
    bool present;
    bool refuses;
    uint32_t asked;
    uint32_t opened;
    uint32_t closed;
    int32_t due;
    int16_t left[HEARD_SIZE];
    int16_t right[HEARD_SIZE];
    uint32_t count;
} Ears;

static Ears ears;
static VmhostFake fake;
static Vm vm;
static Pc pc;
static Dma dma;
static SoundBlaster card;

static bool ears_present(void *context)
{
    Ears *own = context;

    own->asked++;

    return own->present;
}

static bool ears_open(void *context)
{
    Ears *own = context;

    own->opened++;

    return !own->refuses;
}

static int32_t ears_due(void *context)
{
    return ((Ears *) context)->due;
}

static void ears_play(void *context, const int16_t *frames, uint32_t count)
{
    Ears *own = context;

    host_expect("no more than there is room for", own->count + count <= HEARD_SIZE);
    for (uint32_t i = 0; i < count; i++) {
        own->left[own->count] = frames == NULL ? 0 : frames[i * 2U];
        own->right[own->count] = frames == NULL ? 0 : frames[i * 2U + 1U];
        own->count++;
    }
    own->due -= (int32_t) count;
}

static void ears_close(void *context)
{
    ((Ears *) context)->closed++;
}

static const SoundBlasterHost ears_host = {ears_present, ears_open, ears_due, ears_play,
                                           ears_close};

static uint8_t in(uint16_t port)
{
    uint8_t value = 0;

    host_expect("a port of the card's or the controllers'",
                soundblaster_port_in(&card, port, &value));

    return value;
}

static void out(uint16_t port, uint8_t value)
{
    host_expect("a port of the card's or the controllers'",
                soundblaster_port_out(&card, port, value));
}

static void tell(uint8_t value)
{
    out(0x22C, value);
}

static void tell_word(uint8_t command, uint16_t value)
{
    tell(command);
    tell((uint8_t) value);
    tell((uint8_t) (value >> 8));
}

static uint8_t mixer(uint8_t number)
{
    out(0x224, number);

    return in(0x225);
}

static void set_mixer(uint8_t number, uint8_t value)
{
    out(0x224, number);
    out(0x225, value);
}

/* The rate given as 41h takes it, its high byte first. */
static void set_rate(uint16_t rate)
{
    tell(0x41);
    tell((uint8_t) (rate >> 8));
    tell((uint8_t) rate);
}

static void start(void)
{
    vmhost_fake_start(&vm, &fake, NULL, 0);
    memset(&ears, 0, sizeof(ears));
    ears.present = true;
    memset(&card, 0xA5, sizeof(card));
    pc_start(&pc, 0);
    host_expect("the card's line let through", pc_port_out(&pc, 0x21, 0x00, 0));
    dma_start(&dma);
    soundblaster_start(&card, &ears_host, &ears, &pc, &dma, &vm);
    set_rate(22050);
}

/* Channel 1 on the bytes at BUFFER, or channel 5 on the words at WORDS_BUFFER. */
static void set_bytes(uint8_t mode, uint16_t count)
{
    out(0x0A, 0x05);
    out(0x0B, (uint8_t) (mode | 1U));
    out(0x0C, 0);
    out(0x02, (uint8_t) BUFFER);
    out(0x02, (uint8_t) (BUFFER >> 8));
    out(0x03, (uint8_t) (count - 1U));
    out(0x03, (uint8_t) ((count - 1U) >> 8));
    out(0x83, (uint8_t) (BUFFER >> 16));
    out(0x0A, 0x01);
}

static void set_words(uint8_t mode, uint16_t count)
{
    out(0xD4, 0x05);
    out(0xD6, (uint8_t) (mode | 1U));
    out(0xD8, 0);
    out(0xC4, (uint8_t) (WORDS_BUFFER / 2U));
    out(0xC4, (uint8_t) (WORDS_BUFFER / 2U >> 8));
    out(0xC6, (uint8_t) (count - 1U));
    out(0xC6, (uint8_t) ((count - 1U) >> 8));
    out(0x8B, (uint8_t) (WORDS_BUFFER >> 16));
    out(0xD4, 0x01);
}

/* Byte n of the program's: never silence, and another one 200 places on. */
static uint8_t byte_of(uint32_t number)
{
    return (uint8_t) (1U + number % 100U);
}

static int16_t heard_as(uint32_t number)
{
    return (int16_t) ((byte_of(number) - 128) * 256);
}

static void fill(uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        fake.memory[BUFFER + i] = byte_of(i);
    }
}

/* So many frames more are due, and the host has a step. */
static void pass(uint32_t frames)
{
    ears.due += (int32_t) frames;
    soundblaster_run(&card);
}

/* The program's handler: it begins, reads the card's interrupt away, and ends. */
static void handler_begins(void)
{
    uint8_t vector = 0;

    host_expect("an interrupt is pending", pc_pending(&pc, &vector));
    host_expect_u32("the card's", vector, VECTOR);
    pc_acknowledge(&pc);
}

static void handler_ends(void)
{
    (void) pc_port_out(&pc, 0x20, 0x20, 0);
}

static bool pending(void)
{
    uint8_t vector;

    return pc_pending(&pc, &vector);
}

static void handle(void)
{
    handler_begins();
    (void) in(0x22E);
    handler_ends();
}

/* What was heard from @p at on: @p count of the program's bytes from @p number on. */
static void expect_bytes(const char *what, uint32_t at, uint32_t count, uint32_t number)
{
    uint32_t wrong = 0;

    for (uint32_t i = 0; i < count; i++) {
        wrong +=
            ears.left[at + i] != heard_as(number + i) || ears.right[at + i] != heard_as(number + i);
    }
    host_expect_u32(what, wrong, 0);
}

static void expect_silence(const char *what, uint32_t at, uint32_t count)
{
    uint32_t wrong = 0;

    for (uint32_t i = 0; i < count; i++) {
        wrong += ears.left[at + i] != 0 || ears.right[at + i] != 0;
    }
    host_expect_u32(what, wrong, 0);
}

static void test_none(void)
{
    start();
    ears.present = false;
    out(0x226, 1);
    out(0x226, 0);
    for (uint16_t port = 0x220; port < 0x230; port++) {
        host_expect_u32("no card answers", in(port), 0xFF);
    }
    tell(0xF2);
    host_expect("nor interrupts", !pending());
    host_expect("the DMA controllers are there all the same", in(0x08) == 0);
    host_expect_u32("nothing was opened", ears.opened, 0);

    uint8_t value;

    host_expect("not the card's ports", !soundblaster_port_in(&card, 0x210, &value) &&
                                            !soundblaster_port_in(&card, 0x230, &value) &&
                                            !soundblaster_port_out(&card, 0x388, 0));
}

static void test_processor(void)
{
    static const char copyright[] = "COPYRIGHT (C) CREATIVE TECHNOLOGY LTD, 1992.";

    start();
    host_expect_u32("nothing to read", in(0x22E), 0x7F);
    host_expect_u32("a command would be taken", in(0x22C), 0x7F);
    tell(0xE1);
    out(0x226, 1);
    host_expect_u32("not in a reset, which forgets what it owed", in(0x22C), 0xFF);
    host_expect_u32("nor is it done", in(0x22E), 0x7F);
    tell(0xE1);
    out(0x226, 0);
    host_expect_u32("an answer waits", in(0x22E), 0xFF);
    host_expect_u32("the reset's", in(0x22A), 0xAA);
    host_expect_u32("and no other", in(0x22E), 0x7F);
    host_expect_u32("the last one again", in(0x22A), 0xAA);
    out(0x226, 0);
    host_expect_u32("the reset let go twice is one", in(0x22E), 0x7F);

    tell(0xE1);
    host_expect_u32("version", in(0x22A), 4);
    host_expect_u32("4.05", in(0x22A), 5);
    tell(0xE0);
    host_expect_u32("a command waits for its byte", in(0x22E), 0x7F);
    tell(0x5A);
    host_expect_u32("inverted", in(0x22A), 0xA5);
    tell(0xE4);
    tell(0xC3);
    tell(0xE8);
    host_expect_u32("the test register", in(0x22A), 0xC3);
    tell(0xD8);
    host_expect_u32("the speaker is off", in(0x22A), 0x00);
    tell(0xD1);
    tell(0xD8);
    host_expect_u32("on", in(0x22A), 0xFF);
    tell(0xD3);
    tell(0xD8);
    host_expect_u32("off", in(0x22A), 0x00);
    tell(0x20);
    host_expect_u32("a sample from an input with nothing on it", in(0x22A), 0x80);
    tell(0xE3);
    for (uint32_t i = 0; i < sizeof(copyright); i++) {
        host_expect_u32("the copyright", in(0x22A), (uint8_t) copyright[i]);
    }
    host_expect_u32("to its end", in(0x22E), 0x7F);

    /* Commands of parts this card has not: their bytes are not commands. */
    static const uint8_t others[][4] = {
        {0x04, 1, 0}, {0x05, 2, 0, 0}, {0x0E, 2, 0, 0}, {0x10, 1, 0}, {0x17, 2, 0, 0},
        {0x38, 1, 0}, {0x75, 2, 0, 0}, {0xE2, 1, 0},    {0x30, 0},    {0xF0, 0}};

    for (uint32_t i = 0; i < sizeof(others) / sizeof(others[0]); i++) {
        tell(others[i][0]);
        for (uint32_t given = 0; given < others[i][1]; given++) {
            tell(0xE1);
        }
        host_expect_u32("its arguments say nothing", in(0x22E), 0x7F);
        tell(0xE1);
        host_expect_u32("the next command does", in(0x22A), 4);
        (void) in(0x22A);
    }
    tell(0xF9);
    tell(0x0F);
    tell(0x08);
    tell(0x03);
    host_expect_u32("no second processor", in(0x22A), 0xFF);
    host_expect_u32("nothing was opened for all this", ears.opened, 0);
}

static void test_mixer(void)
{
    start();
    host_expect_u32("interrupt 5", mixer(0x80), 0x02);
    host_expect_u32("channels 1 and 5", mixer(0x81), 0x22);
    host_expect_u32("the index reads back", in(0x224), 0x81);
    set_mixer(0x80, 0xF4);
    host_expect_u32("a choice of its four", mixer(0x80), 0x04);
    set_mixer(0x81, 0xFF);
    host_expect_u32("of its channels, which 4 and 2 are not", mixer(0x81), 0xEB);
    set_mixer(0x22, 0x99);
    host_expect_u32("the others keep their byte", mixer(0x22), 0x99);
    set_mixer(0x00, 0x00);
    host_expect_u32("until the mixer is reset", mixer(0x22), 0x00);
    host_expect_u32("the choices with them", mixer(0x80), 0x02);
    host_expect_u32("no interrupt is up", mixer(0x82) & 0x07U, 0);
}

static void test_interrupt(void)
{
    start();
    tell(0xF2);
    host_expect("asked for, it comes", pending());
    host_expect_u32("the bytes' half", mixer(0x82) & 0x07U, 0x01);
    tell(0xF2);
    handle();
    host_expect("once", !pending());
    host_expect_u32("read away", mixer(0x82) & 0x07U, 0x00);
    tell(0xF3);
    host_expect("the words'", pending());
    host_expect_u32("their half", mixer(0x82) & 0x07U, 0x02);
    handler_begins();
    (void) in(0x22E);
    host_expect_u32("which the bytes' port does not read away", mixer(0x82) & 0x07U, 0x02);
    (void) in(0x22F);
    host_expect_u32("and its own does", mixer(0x82) & 0x07U, 0x00);
    handler_ends();
    /* Another line chosen, 7, then none. */
    set_mixer(0x80, 0x04);
    tell(0xF2);

    uint8_t vector = 0;

    host_expect("on the line the mixer has", pc_pending(&pc, &vector) && vector == 0x0F);
    pc_acknowledge(&pc);
    (void) in(0x22E);
    handler_ends();
    set_mixer(0x80, 0x00);
    tell(0xF2);
    host_expect("none, none", !pending());
}

static uint8_t pending_line(void)
{
    uint8_t vector = 0;

    return pc_pending(&pc, &vector) ? (uint8_t) (vector - 0x08U) : 0xFFU;
}

/* A program of the first cards' time opens 7 and hears it there; one that opens 5 hears 5. */
static void test_older_line(void)
{
    start();
    (void) pc_port_out(&pc, 0x21, (uint8_t) ~(1U << 7), 0);
    tell(0xF2);
    host_expect_u32("on 7, with 5 closed", pending_line(), 7);
    pc_acknowledge(&pc);
    (void) in(0x22E);
    handler_ends();
    (void) pc_port_out(&pc, 0x21, (uint8_t) ~((1U << 7) | (1U << 5)), 0);
    tell(0xF2);
    host_expect_u32("on 5, opened after 7", pending_line(), 5);
    pc_acknowledge(&pc);
    (void) in(0x22E);
    handler_ends();
    (void) pc_port_out(&pc, 0x21, (uint8_t) ~(1U << 5), 0);
    (void) pc_port_out(&pc, 0x21, (uint8_t) ~((1U << 7) | (1U << 5)), 0);
    tell(0xF2);
    host_expect_u32("on 7, opened after 5 was left open", pending_line(), 7);
    pc_acknowledge(&pc);
    (void) in(0x22E);
    handler_ends();
    (void) pc_port_out(&pc, 0x21, (uint8_t) ~(1U << 5), 0);
    tell(0xF2);
    host_expect_u32("on 5 again, once 7 is closed", pending_line(), 5);
    pc_acknowledge(&pc);
    (void) in(0x22E);
    handler_ends();
    (void) pc_port_out(&pc, 0x21, 0xFF, 0);
    (void) pc_port_out(&pc, 0x21, (uint8_t) ~((1U << 7) | (1U << 5)), 0);
    tell(0xF2);
    host_expect_u32("on 5, both opened at once", pending_line(), 5);
    pc_acknowledge(&pc);
    (void) in(0x22E);
    handler_ends();
    (void) pc_port_out(&pc, 0x21, 0xFF, 0);
    tell(0xF2);
    (void) pc_port_out(&pc, 0x21, 0x00, 0);
    host_expect_u32("on 5, with both closed", pending_line(), 5);

    /* It is waited for on 7 as on 5, though its handler closes the line while it works. */
    start();
    (void) pc_port_out(&pc, 0x21, (uint8_t) ~(1U << 7), 0);
    fill(200);
    set_bytes(AGAIN, 200);
    tell_word(0x48, 99);
    tell(0x1C);
    pass(150);
    host_expect_u32("a block's end", pending_line(), 7);
    pc_acknowledge(&pc);
    (void) pc_port_out(&pc, 0x21, 0xFF, 0);
    (void) in(0x22E);
    pass(200);
    host_expect_u32("no other while its handler works", ears.count, 200);
    (void) pc_port_out(&pc, 0x21, (uint8_t) ~(1U << 7), 0);
    handler_ends();
    pass(0);
    host_expect_u32("then the next", pending_line(), 7);
}

/* 14h: a block, its bytes as they are, and the interrupt when the last one is played. */
static void test_once(void)
{
    start();
    fill(1000);
    set_bytes(ONCE, 1000);
    tell_word(0x14, 299);
    host_expect_u32("the way out is opened", ears.opened, 1);
    host_expect_u32("nothing is due yet", ears.count, 0);
    pass(100);
    host_expect_u32("what is due is played", ears.count, 100);
    host_expect("no interrupt", !pending());
    pass(150);
    out(0x0C, 0);
    host_expect_u32("the channel is as far, the low byte", in(0x02), 0xFA);
    host_expect_u32("the high one", in(0x02), 0x10);
    pass(100);
    host_expect_u32("the block's end, and no silence before the program knows", ears.count, 300);
    expect_bytes("its bytes", 0, 300, 0);
    host_expect("the interrupt", pending());
    handle();
    pass(50);
    host_expect_u32("silence but for what it was told late", ears.count, 350);
    expect_silence("nothing plays", 300, 50);
    host_expect("nothing more to be told", !pending());
    host_expect("nor is it busy", !soundblaster_busy(&card));
}

/* A program that starts each block when it is told that the last has ended: no gap between them. */
static void test_one_by_one(void)
{
    start();
    fill(1000);
    set_bytes(ONCE, 1000);
    tell_word(0x14, 99);
    /* The step is 180 long, and the block's end 80 ago. */
    pass(180);
    handler_begins();
    (void) in(0x22E);
    host_expect_u32("80 frames are kept for it", ears.count, 100);
    tell_word(0x14, 99);
    host_expect_u32("the next block takes them", ears.count, 180);
    handler_ends();
    pass(220);
    handler_begins();
    (void) in(0x22E);
    handler_ends();
    /* The handler only says so; the program starts the next one a little later. */
    pass(30);
    host_expect_u32("what is its own time is silence", ears.count, 230);
    tell_word(0x14, 199);
    pass(0);
    host_expect_u32("what was missed before is not", ears.count, 430);
    expect_bytes("two blocks as one", 0, 200, 0);
    expect_silence("its own pause", 200, 30);
    expect_bytes("the third after it", 230, 200, 200);
    handler_begins();
    (void) in(0x22E);
    handler_ends();
    /* One that takes its time has it all as silence. */
    pass(2300);
    pass(10);
    host_expect("a tenth of a second is the most that is kept",
                ears.due == 0 && ears.count == 430 + 2300 + 10);
}

/* 1Ch: block after block, each end told, the next one not before the program has heard of it. */
static void test_again(void)
{
    start();
    fill(200);
    set_bytes(AGAIN, 200);
    tell_word(0x48, 99);
    tell(0x1C);
    host_expect("it is busy", soundblaster_busy(&card));
    pass(350);
    host_expect_u32("the second block is played and its end is held back", ears.count, 200);
    handler_begins();
    (void) in(0x22E);
    pass(0);
    host_expect_u32("until the handler has ended", ears.count, 200);
    handler_ends();
    pass(0);
    host_expect_u32("then the third", ears.count, 300);
    host_expect("told", pending());
    handle();
    pass(0);
    host_expect_u32("and the fourth's part", ears.count, 350);
    host_expect("told", pending());
    handle();
    expect_bytes("the buffer", 0, 200, 0);
    expect_bytes("again", 200, 150, 0);
    /* The block under way is the last. */
    tell(0xDA);
    pass(400);
    host_expect("its end", pending());
    handle();
    pass(0);
    host_expect_u32("then silence, all kept back for a block that never came", ears.count, 400);
    pass(2205);
    pass(300);
    host_expect("nothing more", !pending() && !soundblaster_busy(&card));
    expect_silence("nothing but silence", 400, ears.count - 400);
}

/* A program that never tells the card is waited for once, for ten steps. */
static void test_never_told(void)
{
    uint8_t vector;

    start();
    fill(200);
    set_bytes(AGAIN, 200);
    tell_word(0x48, 99);
    tell(0x1C);
    pass(250);
    handler_begins();
    handler_ends();
    for (uint32_t i = 1; i < STEPS_MOST; i++) {
        pass(0);
        host_expect_u32("the card waits", ears.count, 200);
    }
    pass(0);
    host_expect_u32("not for ever", ears.count, 250);
    pass(1000);
    host_expect_u32("and not again", ears.count, 1250);
    host_expect("its line has never gone down", !pc_pending(&pc, &vector));
    (void) in(0x22E);
    pass(100);
    host_expect("read away at last, it goes up again", pending());

    /* One with every line closed looks for itself, and is not waited for at all. */
    start();
    (void) pc_port_out(&pc, 0x21, 0xFF, 0);
    fill(200);
    set_bytes(AGAIN, 200);
    tell_word(0x48, 99);
    tell(0x1C);
    pass(350);
    host_expect_u32("on and on", ears.count, 350);
    host_expect_u32("the card says so", mixer(0x82) & 0x07U, 0x01);
}

/* A block of 100 again and again, of which so many frames have been played. */
static void play_again(uint32_t frames)
{
    start();
    fill(200);
    set_bytes(AGAIN, 200);
    tell_word(0x48, 99);
    tell(0x1C);
    pass(frames);
}

/*
 * A reset takes the card's line down, and with it an interrupt that the
 * program has not been given yet. A block may have ended since the host's last
 * step, which the card finds out in the very OUT that resets it: a handler
 * that came then would wait for good for a processor in reset to take a
 * command, as D4SB's did once in forty runs.
 */
static void test_reset(void)
{
    play_again(50);
    ears.due += 100;
    out(0x226, 1);
    host_expect("no interrupt inside the reset", !pending());
    host_expect_u32("where no command is taken", in(0x22C) & 0x80U, 0x80);
    out(0x226, 0);
    host_expect_u32("the card answers", in(0x22A), 0xAA);
    pass(300);
    host_expect("and nothing comes after it", !pending());

    /* The card's own alone, and nothing where it has none. */
    play_again(150);
    pc_raise(&pc, 1);
    pc_raise(&pc, 7);
    out(0x226, 1);
    out(0x226, 0);
    host_expect_u32("the other lines' still wait", pc.master.irr, (1U << 1) | (1U << 7));
    out(0x226, 1);
    out(0x226, 0);
    host_expect_u32("after a second reset too", pc.master.irr, (1U << 1) | (1U << 7));

    play_again(150);
    handler_begins();
    out(0x226, 1);
    out(0x226, 0);
    host_expect_u32("one that the program has is in service", pc_in_service(&pc), 1U << LINE);
    handler_ends();
    host_expect_u32("until it ends it", pc_in_service(&pc), 0);

    /* No command takes the line down: the halt, the speaker's switch, the last block's. */
    play_again(150);
    tell(0xD0);
    tell(0xD3);
    tell(0xDA);
    host_expect("the interrupt still waits", pending());
    soundblaster_release(&card);
    host_expect("but the program after this one does not get it", !pending());
}

static void test_pause(void)
{
    start();
    fill(1000);
    set_bytes(ONCE, 1000);
    tell_word(0x14, 499);
    pass(100);
    tell(0xD5);
    pass(10);
    host_expect_u32("words' pause is not bytes'", ears.count, 110);
    expect_bytes("which play on", 0, 110, 0);
    tell(0xD0);
    host_expect("not busy while it stands still", !soundblaster_busy(&card));
    pass(200);
    expect_silence("silence", 110, 200);
    tell(0xD6);
    pass(10);
    expect_silence("still", 310, 10);
    tell(0xD4);
    pass(100);
    expect_bytes("on from there", 320, 100, 110);
    /* Told that the last block has come, and then that it has not. */
    set_bytes(AGAIN, 1000);
    tell_word(0x48, 99);
    tell(0x1C);
    tell(0xDA);
    tell(0x45);
    pass(150);
    handle();
    pass(0);
    host_expect("on again", soundblaster_busy(&card));
    tell(0xD9);
    pass(100);
    handle();
    host_expect("the words' last one is not the bytes'", soundblaster_busy(&card));
}

/* The 16's own commands: bytes and words, one side or two, with a sign or without. */
static void test_new(void)
{
    static const int16_t words[] = {100, -100, 32767, -32768, 1234, -4321, 5, -6};

    start();
    fill(100);
    set_bytes(ONCE, 100);
    /* C0h, two sides: 20 samples are 10 frames. */
    tell(0xC0);
    tell(0x20);
    tell(19);
    tell(0);
    pass(64);
    host_expect_u32("ten frames", ears.count, 10);
    host_expect("left and right by turns",
                ears.left[0] == heard_as(0) && ears.right[0] == heard_as(1) &&
                    ears.left[9] == heard_as(18) && ears.right[9] == heard_as(19));
    handle();
    /* With a sign. */
    fake.memory[BUFFER + 20] = 0x80;
    fake.memory[BUFFER + 21] = 0x7F;
    ears.count = 0;
    ears.due = 0;
    tell(0xC0);
    tell(0x10);
    tell(1);
    tell(0);
    pass(64);
    host_expect("bytes with a sign",
                ears.left[0] == -32768 && ears.left[1] == 0x7F00 && ears.right[1] == 0x7F00);
    handle();

    for (uint32_t i = 0; i < sizeof(words) / sizeof(words[0]); i++) {
        fake.memory[WORDS_BUFFER + i * 2U] = (uint8_t) words[i];
        fake.memory[WORDS_BUFFER + i * 2U + 1U] = (uint8_t) ((uint16_t) words[i] >> 8);
    }
    set_words(AGAIN, 8);
    ears.count = 0;
    ears.due = 0;
    /* B6h, two sides with a sign: 4 samples a block. */
    tell(0xB6);
    tell(0x30);
    tell(3);
    tell(0);
    pass(4);
    host_expect("words", ears.count == 4 && ears.left[0] == 100 && ears.right[0] == -100 &&
                             ears.left[1] == 32767 && ears.right[1] == -32768 &&
                             ears.left[2] == 1234 && ears.right[3] == -6);
    host_expect_u32("the words' half of the interrupt", mixer(0x82) & 0x07U, 0x02);
    handler_begins();
    (void) in(0x22F);
    handler_ends();
    tell(0xD9);
    pass(4);
    handler_begins();
    (void) in(0x22F);
    handler_ends();
    pass(0);
    host_expect("the words' last block", !soundblaster_busy(&card));
    /* Without a sign. */
    ears.count = 0;
    ears.due = 0;
    set_words(ONCE, 8);
    tell(0xB0);
    tell(0x00);
    tell(1);
    tell(0);
    pass(4);
    host_expect("words without a sign",
                ears.left[0] == (int16_t) (100 ^ 0x8000) && ears.right[0] == ears.left[0]);
}

/* A few samples end as they start, so that a program that counts turns of a loop is told. */
static void test_short(void)
{
    start();
    fill(100);
    set_bytes(ONCE, 100);
    tell_word(0x14, 0);
    host_expect("one sample is over at once", pending() && ears.count == 1);
    host_expect("a moment ahead of time", ears.due == -1);
    handle();
    tell_word(0x14, 39);
    host_expect("not while there is much to spare", !pending() && ears.count == 1);
    pass(1);
    pass(40);
    host_expect("but in its time", pending());
    handle();
    tell_word(0x14, 59);
    pass(0);
    host_expect("nor is a longer one", !pending());
}

/* A rate of the program's own: a line from each sample to the next. */
static void test_rates(void)
{
    start();
    for (uint32_t i = 0; i < 1000; i++) {
        fake.memory[BUFFER + i] = (uint8_t) (128U + i % 100U);
    }
    set_bytes(ONCE, 1000);
    set_rate(11025);
    tell_word(0x14, 99);
    pass(500);
    host_expect("twice as many frames", ears.count >= 198 && ears.count <= 200);
    host_expect("from sample to sample", ears.left[0] == 0 && ears.left[1] == 128 &&
                                             ears.left[2] == 256 &&
                                             ears.left[101] == 50 * 256 + 128);
    handle();
    /* A time constant: 256 - 1000000 / 11025, of both sides together. */
    set_mixer(0x0E, 0x02);
    tell(0x40);
    tell(166);
    set_bytes(ONCE, 1000);
    ears.count = 0;
    ears.due = 0;
    tell_word(0x14, 199);
    pass(1000);
    host_expect("two sides at half the rate", ears.count > 390 && ears.count < 400);
    host_expect("each its own", ears.left[0] == 0 && ears.right[0] == 256);
    handle();
    set_mixer(0x0E, 0x00);
    /* The most and the least the processor plays at. */
    set_bytes(ONCE, 1000);
    set_rate(65000);
    ears.count = 0;
    ears.due = 0;
    tell_word(0x14, 999);
    pass(1000);
    host_expect("45454 at most", ears.count >= 483 && ears.count <= 486);
    handle();
    set_bytes(ONCE, 1000);
    set_rate(100);
    ears.count = 0;
    ears.due = 0;
    tell_word(0x14, 9);
    pass(1000);
    host_expect("3906 at least", ears.count > 45 && ears.count <= 57);
}

/* Blocks one by one at a rate of their own: the line goes on from the last to the first. */
static void test_rate_kept(void)
{
    start();
    for (uint32_t i = 0; i < 1000; i++) {
        fake.memory[BUFFER + i] = (uint8_t) (i / 4U);
    }
    set_bytes(ONCE, 1000);
    set_rate(8000);
    tell_word(0x14, 199);
    for (uint32_t i = 1; i < 5; i++) {
        pass(800);
        handler_begins();
        (void) in(0x22E);
        tell_word(0x14, 199);
        handler_ends();
    }
    pass(800);

    uint32_t steps = 0;

    for (uint32_t i = 1; i < ears.count; i++) {
        int32_t across = ears.left[i] - ears.left[i - 1U];

        steps += across < 0 || across > 100;
    }
    host_expect("the whole ramp", ears.count > 2750 && ears.count < 2760);
    host_expect_u32("with no step in it", steps, 0);
}

static void test_silence(void)
{
    start();
    tell_word(0x80, 149);
    pass(100);
    host_expect("not over yet", !pending());
    pass(100);
    expect_silence("silence", 0, 150);
    host_expect("then its interrupt", pending());
    handle();

    /* A channel the program has not let on: the processor waits for it. */
    start();
    fill(100);
    set_bytes(ONCE, 100);
    out(0x0A, 0x05);
    tell_word(0x14, 99);
    pass(300);
    host_expect("time goes by in silence", ears.count == 300 && !pending());
    expect_silence("nothing comes", 0, 300);
    out(0x0A, 0x01);
    pass(150);
    expect_bytes("then all of it", 300, 100, 0);
    host_expect("and its end", pending());
}

/* The input: silence into the program's memory at the program's pace. */
static void test_input(void)
{
    start();
    fill(100);
    set_bytes(INPUT, 100);
    tell_word(0x24, 79);
    pass(50);
    host_expect("written as far",
                fake.memory[BUFFER + 49] == 0x80 && fake.memory[BUFFER + 50] == byte_of(50));
    pass(50);
    host_expect("to its end",
                fake.memory[BUFFER + 79] == 0x80 && fake.memory[BUFFER + 80] == byte_of(80));
    host_expect("which is told", pending());
    expect_silence("nothing is heard of it", 0, ears.count);
}

/* Past the first megabyte there is no program's memory, whatever a page register says. */
static void test_far(void)
{
    start();
    fill(100);
    set_bytes(ONCE, 100);
    out(0x83, 0x13);
    tell_word(0x14, 99);
    pass(100);
    expect_silence("silence", 0, 100);
    host_expect("the block has its end", pending());
}

static void test_rest(void)
{
    start();
    fill(100);
    set_bytes(ONCE, 100);
    tell_word(0x14, 99);
    pass(100);
    handle();
    for (uint32_t i = 0; i < 4; i++) {
        pass(22050);
        ears.count = 0;
    }
    host_expect_u32("four seconds of silence are not the end", ears.closed, 0);
    pass(22050);
    host_expect_u32("five are", ears.closed, 1);
    pass(100);
    host_expect_u32("nothing is given to a way out that is closed", ears.count, 22050);
    ears.count = 0;
    ears.due = 0;
    set_bytes(ONCE, 100);
    tell_word(0x14, 99);
    host_expect_u32("opened again", ears.opened, 2);
    pass(100);
    expect_bytes("for the next sound", 0, 100, 0);

    /* No way out: the card is there, and what is played goes nowhere. */
    start();
    ears.refuses = true;
    fill(100);
    set_bytes(ONCE, 100);
    tell_word(0x14, 99);
    pass(100);
    host_expect("nothing is given", ears.count == 0 && ears.opened == 1);
}

static void test_release(void)
{
    start();
    fill(200);
    set_bytes(AGAIN, 200);
    tell_word(0x48, 99);
    tell(0x1C);
    pass(50);
    soundblaster_release(&card);
    host_expect("nothing plays on", !soundblaster_busy(&card));
    pass(100);
    expect_silence("silence", 50, 100);
    host_expect("and no interrupt", !pending());
    out(0x226, 1);
    out(0x226, 0);
    host_expect_u32("the card is there for the next program", in(0x22A), 0xAA);
}

void test_vmhost_soundblaster(void)
{
    test_none();
    test_processor();
    test_mixer();
    test_interrupt();
    test_older_line();
    test_once();
    test_one_by_one();
    test_again();
    test_never_told();
    test_reset();
    test_pause();
    test_new();
    test_short();
    test_rates();
    test_rate_kept();
    test_silence();
    test_input();
    test_far();
    test_rest();
    test_release();
}
