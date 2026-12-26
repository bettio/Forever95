/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D4SB: the samples' half of a Sound Blaster 16, as DOS programs find it and
 * play on it. First what a program looks at: BLASTER, the signal processor's
 * reset and answers, the mixer's settings, the DMA controller's registers,
 * the card's interrupt and channel. Then one triangle wave, on and on through
 * every way that programs play: blocks that the interrupt's handler starts
 * one after the other, a block that starts itself again and is refilled half
 * by half, and the 16's own commands; stopped for a while in the middle.
 * It starts itself twice more, for what a program leaves of a sound that is
 * still playing at its end. With /B its last part is played as a DPMI client,
 * by a handler of its own. Every line holds what was found, never what should
 * have been.
 *
 *   /B:16 or /B:32   the last part in protected mode, of that width
 *   /Q               only leaves the card playing silence, and ends
 *   /R               the same, and stays resident
 */
#include "pm.h"

const char dos_name[] = "D4SB";

#define CARD 0x220U
#define MIXER_INDEX (CARD + 0x4U)
#define MIXER_DATA (CARD + 0x5U)
#define RESET (CARD + 0x6U)
#define ANSWER (CARD + 0xAU)
#define COMMAND (CARD + 0xCU)
#define STATUS (CARD + 0xEU)

/* Interrupt 5's vector, its bit at the controller, and channel 1's ports. */
#define VECTOR 0x0D
#define LINE_BIT 0x20
/* Interrupt 7, the first cards'. */
#define OLDER_VECTOR 0x0F
#define OLDER_LINE_BIT 0x80
#define DMA_ADDRESS 0x02U
#define DMA_COUNT 0x03U
#define DMA_STATUS 0x08U
#define DMA_MASK 0x0AU
#define DMA_MODE 0x0BU
#define DMA_CLEAR 0x0CU
#define DMA_PAGE 0x83U
#define CHANNEL 1
#define MODE_ONCE 0x48
#define MODE_AGAIN 0x58

#define RATE 22050U
/* 440 and 660 Hz: a 32-bit phase's step at each frame. */
#define STEP_A 85704562UL
#define STEP_E 128556844UL

/* The buffer: two halves of 46 milliseconds, somewhere in twice as much, clear of a page's end. */
#define HALF 1024U
#define WHOLE (2 * HALF)
#define POLLS 20000U

/* What the handlers count, and what they are asked for (d4sb_a.asm). */
extern volatile WORD sb_count;
extern volatile WORD sb_halves;
extern volatile WORD sb_line;
extern volatile WORD sb_more;
extern WORD sb_block;
extern volatile WORD sb_refills;
extern BYTE *sb_buffer;
extern BYTE *sb_other;
extern WORD sb_half;
extern WORD sb_last;
extern DWORD sb_step;
#pragma aux sb_count "sb_count_"
#pragma aux sb_halves "sb_halves_"
#pragma aux sb_line "sb_line_"
#pragma aux sb_more "sb_more_"
#pragma aux sb_block "sb_block_"
#pragma aux sb_refills "sb_refills_"
#pragma aux sb_buffer "sb_buffer_"
#pragma aux sb_other "sb_other_"
#pragma aux sb_half "sb_half_"
#pragma aux sb_last "sb_last_"
#pragma aux sb_step "sb_step_"
extern void sb_real(void);
extern void sb_16(void);
extern void sb_32(void);
extern void sb_seg(void);
/* The next @p count samples of the wave, a step of its phase apart. */
extern void sb_fill(BYTE *at, WORD count);
#pragma aux sb_fill parm[di][cx] modify[di cx];

void halt(void);
#pragma aux halt = "hlt";

/* The buffer's memory: tools/sound_check.py's triangle goes through it, as unsigned bytes. */
static BYTE room[2 * WHOLE];
static BYTE *buffer;
static WORD buffer_page;
static WORD buffer_address;

static void place_buffer(void)
{
    WORD at = (WORD) room;
    WORD paragraph = dos_ds() + (at >> 4);
    WORD address = (paragraph << 4) | (at & 15);

    buffer = room;
    if ((WORD) (address + WHOLE - 1) < address) {
        /* It would cross a page: the second half of the room does not. */
        buffer += (WORD) -address;
        paragraph = (paragraph & 0xF000U) + 0x1000U;
        address = 0;
    }
    buffer_page = paragraph >> 12;
    buffer_address = address;
}

static void set_vector(BYTE vector, WORD segment, WORD offset)
{
    dos_cli();
    dos_pokew(0, vector * 4, offset);
    dos_pokew(0, vector * 4 + 2, segment);
    dos_sti();
}

/* Nothing asked of the handlers, and the buffer full of the wave at this pitch. */
static void prepare(DWORD step)
{
    sb_count = 0;
    sb_halves = 0;
    sb_more = 0;
    sb_refills = 0;
    sb_last = 0;
    sb_step = step;
    sb_fill(buffer, WHOLE);
}

static int tell(BYTE value)
{
    WORD i;

    for (i = 0; i < POLLS; i++) {
        if ((dos_in(COMMAND) & 0x80) == 0) {
            dos_out(COMMAND, value);
            return 1;
        }
    }

    return 0;
}

/* A byte the signal processor has to say, or -1. */
static int hear(void)
{
    WORD i;

    for (i = 0; i < POLLS; i++) {
        if ((dos_in(STATUS) & 0x80) != 0) {
            return dos_in(ANSWER);
        }
    }

    return -1;
}

static int reset(void)
{
    int i;

    dos_out(RESET, 1);
    for (i = 0; i < 16; i++) {
        (void) dos_in(RESET);
    }
    dos_out(RESET, 0);

    return hear();
}

static BYTE mixer(BYTE number)
{
    dos_out(MIXER_INDEX, number);

    return dos_in(MIXER_DATA);
}

/* Where BLASTER= begins in the program's environment, 0 when it is not there. */
static WORD find_blaster(WORD environment)
{
    static const char wanted[] = "BLASTER=";
    WORD at = 0;

    while (dos_peek(environment, at) != 0) {
        WORD i = 0;

        while (wanted[i] != 0 && dos_peek(environment, at + i) == (BYTE) wanted[i]) {
            i++;
        }
        if (wanted[i] == 0) {
            return at + i;
        }
        while (dos_peek(environment, at) != 0) {
            at++;
        }
        at++;
    }

    return 0;
}

static void show_environment(void)
{
    WORD environment = dos_peekw(dos_entry[9], 0x2C);
    WORD at = find_blaster(environment);

    dos_line("environment");
    if (at == 0) {
        dos_text("blaster", "none");
    } else {
        dos_ftext("blaster", environment, at, 64);
    }
    dos_flush();
}

/* The reset, whatever answers it, and what the processor says of itself: 0 with no card. */
static int find_card(void)
{
    int answer;
    int i;

    dos_line("ports");
    for (i = 0; i < 16; i++) {
        static char key[] = "22?";

        /* Not the FM chip's, whose lines are D4FM's. */
        if (i >= 4 && i != 8 && i != 9) {
            key[2] = (char) (i < 10 ? '0' + i : 'A' + i - 10);
            dos_hex(key, dos_in(CARD + i), 2);
        }
    }
    dos_flush();
    answer = reset();
    dos_line("reset");
    dos_dec("answer", answer);
    dos_flush();
    if (answer != 0xAA) {
        return 0;
    }
    dos_line("processor");
    tell(0xE1);
    dos_hex("major", (WORD) hear(), 2);
    dos_hex("minor", (WORD) hear(), 2);
    tell(0xE0);
    tell(0xC5);
    dos_hex("inverted", (WORD) hear(), 2);
    tell(0xE4);
    tell(0x5A);
    tell(0xE8);
    dos_hex("test", (WORD) hear(), 2);
    tell(0xD8);
    dos_hex("speaker", (WORD) hear(), 2);
    tell(0xD1);
    tell(0xD8);
    dos_hex("on", (WORD) hear(), 2);
    tell(0xD3);
    tell(0xD8);
    dos_hex("off", (WORD) hear(), 2);
    /* Nothing more to say: the last byte again. */
    dos_hex("status", dos_in(STATUS), 2);
    dos_hex("again", dos_in(ANSWER), 2);
    dos_flush();

    return 1;
}

static void show_copyright(void)
{
    static char text[48];
    int i;
    int value = 1;

    tell(0xE3);
    for (i = 0; i < sizeof(text) - 1 && value > 0; i++) {
        value = hear();
        text[i] = (char) (value > 0 ? value : 0);
    }
    dos_line("copyright");
    dos_text("text", text);
    dos_hex("end", (WORD) value, 4);
    dos_flush();
}

static void show_mixer(void)
{
    dos_line("mixer");
    dos_hex("irq", mixer(0x80), 2);
    dos_hex("dma", mixer(0x81), 2);
    dos_hex("status", mixer(0x82) & 0x07, 2);
    dos_hex("index", dos_in(MIXER_INDEX), 2);
    dos_flush();
}

static void write_word(WORD port, WORD value)
{
    dos_out(DMA_CLEAR, 0);
    dos_out(port, (BYTE) value);
    dos_out(port, (BYTE) (value >> 8));
}

static WORD read_word(WORD port)
{
    WORD low;

    dos_out(DMA_CLEAR, 0);
    low = dos_in(port);

    return low | ((WORD) dos_in(port) << 8);
}

/* Channel 1's registers, which keep what they are given while it is masked. */
static void show_dma(void)
{
    dos_out(DMA_MASK, 4 | CHANNEL);
    write_word(DMA_ADDRESS, 0x1234);
    write_word(DMA_COUNT, 0xABCD);
    dos_out(DMA_PAGE, 0x07);
    dos_line("dma");
    dos_hex("address", read_word(DMA_ADDRESS), 4);
    dos_hex("count", read_word(DMA_COUNT), 4);
    dos_hex("page", dos_in(DMA_PAGE), 2);
    /* The two bytes come by turns until the order is cleared. */
    dos_hex("low", dos_in(DMA_ADDRESS), 2);
    dos_hex("high", dos_in(DMA_ADDRESS), 2);
    dos_flush();
}

static void set_dma(BYTE mode, WORD address, WORD count)
{
    dos_out(DMA_MASK, 4 | CHANNEL);
    dos_out(DMA_MODE, (BYTE) (mode | CHANNEL));
    write_word(DMA_ADDRESS, address);
    write_word(DMA_COUNT, count - 1);
    dos_out(DMA_PAGE, (BYTE) buffer_page);
    dos_out(DMA_MASK, CHANNEL);
}

static void tell_word(BYTE command, WORD value, int high_first)
{
    tell(command);
    tell((BYTE) (high_first ? value >> 8 : value));
    tell((BYTE) (high_first ? value : value >> 8));
}

/* The handler's count at @p wanted, or two seconds gone. */
static int wait_for(WORD wanted)
{
    DWORD start = dos_ticks();

    while (sb_count < wanted) {
        if (dos_ticks() - start > 36) {
            return 0;
        }
        halt();
    }

    return 1;
}

/* What programs do to learn the card's interrupt and channel. */
static void try_interrupt(void)
{
    prepare(0);
    tell(0xF2);
    dos_line("interrupt");
    dos_dec("asked_came", wait_for(1));
    dos_hex("half", sb_halves, 2);
    (void) dos_in(DMA_STATUS);
    set_dma(MODE_ONCE, buffer_address, 1);
    buffer[0] = 0x80;
    sb_count = 0;
    tell_word(0x14, 0, 0);
    dos_dec("one_came", wait_for(1));
    dos_hex("ended", dos_in(DMA_STATUS) & 0x0F, 2);
    dos_hex("then", dos_in(DMA_STATUS) & 0x0F, 2);
    dos_hex("count", read_word(DMA_COUNT), 4);
    dos_dec("moved", (long) (read_word(DMA_ADDRESS) - buffer_address));
    dos_flush();
}

/*
 * A program set to the first cards' line, 7, which opens that one alone; then
 * 5 opened after it, and 7 after 5, which stays open as an ended program
 * leaves it. The line is the controller's bit of what it serves.
 */
static void try_older_line(void)
{
    WORD old_offset = dos_peekw(0, OLDER_VECTOR * 4);
    WORD old_segment = dos_peekw(0, OLDER_VECTOR * 4 + 2);
    BYTE mask = dos_in(0x21);

    set_vector(OLDER_VECTOR, dos_cs(), PM_CODE(sb_real));
    dos_out(0x21, (BYTE) ((mask | LINE_BIT) & ~OLDER_LINE_BIT));
    prepare(0);
    tell(0xF2);
    dos_line("older");
    dos_dec("came", wait_for(1));
    dos_hex("half", sb_halves, 2);
    dos_hex("line", sb_line & (LINE_BIT | OLDER_LINE_BIT), 2);
    dos_out(0x21, (BYTE) (mask & ~(LINE_BIT | OLDER_LINE_BIT)));
    tell(0xF2);
    (void) wait_for(2);
    dos_wait(1);
    dos_dec("both", sb_count);
    dos_hex("line", sb_line & (LINE_BIT | OLDER_LINE_BIT), 2);
    dos_out(0x21, (BYTE) ((mask & ~LINE_BIT) | OLDER_LINE_BIT));
    dos_out(0x21, (BYTE) (mask & ~(LINE_BIT | OLDER_LINE_BIT)));
    tell(0xF2);
    (void) wait_for(3);
    dos_wait(1);
    dos_dec("after", sb_count);
    dos_hex("line", sb_line & (LINE_BIT | OLDER_LINE_BIT), 2);
    dos_flush();
    dos_out(0x21, mask);
    set_vector(OLDER_VECTOR, old_segment, old_offset);
}

/*
 * The card's interrupt while nobody has a handler for it, as after a program
 * that ended by a fault with its sound still playing: the BIOS ends it and
 * masks its line. Then the one on line 7, which waits for as long as a more
 * urgent one is in service.
 */
static void try_nobody(void)
{
    WORD old_offset = dos_peekw(0, OLDER_VECTOR * 4);
    WORD old_segment = dos_peekw(0, OLDER_VECTOR * 4 + 2);
    BYTE mask = dos_in(0x21);

    dos_out(0x21, (BYTE) ((mask | OLDER_LINE_BIT) & ~LINE_BIT));
    tell(0xF2);
    dos_wait(1);
    dos_line("nobody");
    dos_out(0x20, 0x0B);
    dos_hex("serving", dos_in(0x20), 2);
    dos_out(0x20, 0x0A);
    dos_hex("masked", dos_in(0x21) & (LINE_BIT | OLDER_LINE_BIT), 2);
    (void) dos_in(STATUS);
    set_vector(OLDER_VECTOR, dos_cs(), PM_CODE(sb_real));
    dos_out(0x21, (BYTE) ((mask | LINE_BIT) & ~OLDER_LINE_BIT));
    prepare(0);
    tell(0xF2);
    dos_dec("next_came", wait_for(1));
    dos_hex("line", sb_line & (LINE_BIT | OLDER_LINE_BIT), 2);
    dos_flush();
    dos_out(0x21, mask);
    set_vector(OLDER_VECTOR, old_segment, old_offset);
}

/* The buffer in four blocks: the program starts one, its handler the others. */
static void play_blocks(const char *mode, DWORD step)
{
    prepare(step);
    set_dma(MODE_ONCE, buffer_address, WHOLE);
    sb_block = WHOLE / 4 - 1;
    sb_more = 3;
    tell_word(0x14, sb_block, 0);
    dos_line("blocks");
    dos_text("mode", mode);
    dos_dec("came", wait_for(4));
    /* Time for one more, which there is not. */
    dos_wait(2);
    dos_dec("count", sb_count);
    dos_hex("half", sb_halves, 2);
    dos_hex("ended", dos_in(DMA_STATUS) & 0x0F, 2);
    dos_hex("left", read_word(DMA_COUNT), 4);
    dos_flush();
}

/* Within two ticks early, and a second late, as on a busy host. */
static int took(DWORD start, WORD frames)
{
    long ticks = (long) (dos_ticks() - start);
    long wanted = frames / (RATE / 18);

    return ticks >= wanted - 2 && ticks <= wanted + 18;
}

/*
 * @p halves halves of the buffer, played by a block that starts itself again:
 * the handler fills each half once it is played, and tells the card as the
 * last one begins.
 */
static void play_again(const char *mode, int own_command, WORD halves, DWORD step)
{
    DWORD start;

    prepare(step);
    set_dma(MODE_AGAIN, buffer_address, WHOLE);
    sb_buffer = buffer;
    sb_other = buffer + HALF;
    sb_half = HALF;
    sb_refills = halves - 2;
    sb_last = halves - 1;
    start = dos_ticks();
    if (own_command) {
        tell(0xC6);
        tell(0x00);
        tell((BYTE) (HALF - 1));
        tell((BYTE) ((HALF - 1) >> 8));
    } else {
        tell_word(0x48, HALF - 1, 0);
        tell(0x1C);
    }
    dos_line("again");
    dos_text("mode", mode);
    dos_dec("own", own_command);
    dos_dec("came", wait_for(halves));
    dos_dec("on_time", took(start, halves * HALF));
    dos_wait(2);
    dos_dec("count", sb_count);
    dos_hex("half", sb_halves, 2);
    dos_flush();
}

/* D0h and D4h: the channel stands still in between, and the block goes on from there. */
static void play_paused(DWORD step)
{
    WORD first;
    WORD second;
    WORD i;

    prepare(step);
    set_dma(MODE_ONCE, buffer_address, WHOLE);
    tell_word(0x14, WHOLE - 1, 0);
    for (i = 0; i < POLLS && WHOLE - 1 - read_word(DMA_COUNT) < WHOLE / 8; i++) {
    }
    tell(0xD0);
    first = read_word(DMA_COUNT);
    dos_wait(4);
    second = read_word(DMA_COUNT);
    dos_line("paused");
    dos_dec("begun", WHOLE - 1 - first >= WHOLE / 8 && WHOLE - 1 - first < WHOLE);
    dos_dec("still", first == second);
    dos_dec("came", sb_count);
    tell(0xD4);
    dos_dec("went_on", wait_for(1));
    dos_hex("left", read_word(DMA_COUNT), 4);
    dos_flush();
}

/* Silence that starts itself again, with nobody to tell the card to end it. */
static void leave_playing(void)
{
    WORD i;

    for (i = 0; i < WHOLE; i++) {
        buffer[i] = 0x80;
    }
    set_dma(MODE_AGAIN, buffer_address, WHOLE);
    tell_word(0x48, WHOLE - 1, 0);
    tell(0x1C);
    dos_wait(1);
}

/*
 * A program that ends as /@p letter has it: whether its sound goes on, and
 * its interrupts. The sound begins again every 93 ms, so one look may find
 * it at the place where it was: it is looked at after each of five ticks.
 */
static void show_left(const char *how, char letter)
{
    WORD count;
    WORD code = dos_run_self(letter);
    int moves = 0;
    int tick;

    sb_count = 0;
    count = read_word(DMA_COUNT);
    for (tick = 0; tick < 5; tick++) {
        dos_wait(0);
        moves = moves || read_word(DMA_COUNT) != count;
    }
    dos_line("left");
    dos_text("how", how);
    dos_hex("code", code, 2);
    dos_dec("moves", moves);
    dos_dec("came", sb_count != 0);
    dos_flush();
    (void) reset();
    tell_word(0x41, RATE, 1);
}

static void stay_resident(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x3100);
    regs.dx = dos_shrink[1];
    dos_int(0x21, &regs);
}

static void play_protected(WORD real_segment, WORD real_offset)
{
    PmRegs old;
    PmRegs regs;

    pm_regs(&old, 0);
    old.ebx = VECTOR;
    pm_dpmi(0x0204, &old);
    pm_regs(&regs, 0);
    regs.ebx = VECTOR;
    regs.ecx = dos_cs();
    regs.edx = pm_bits == 32 ? PM_CODE(sb_32) : PM_CODE(sb_16);
    pm_dpmi(0x0205, &regs);
    play_blocks("protected", STEP_E);
    play_again("protected", 1, 6, STEP_A);
    pm_regs(&regs, 0);
    regs.ebx = VECTOR;
    regs.ecx = (WORD) old.ecx;
    regs.edx = old.edx;
    pm_dpmi(0x0205, &regs);
    /* Real mode's vector too, which a client's end does not come back for. */
    regs.ecx = real_segment;
    regs.edx = real_offset;
    pm_dpmi(0x0201, &regs);
}

int dos_main(void)
{
    WORD old_offset = dos_peekw(0, VECTOR * 4);
    WORD old_segment = dos_peekw(0, VECTOR * 4 + 2);
    BYTE old_mask;

    place_buffer();
    if (dos_flag('Q') || dos_flag('R')) {
        leave_playing();
        if (dos_flag('R')) {
            stay_resident();
        }
        return 0;
    }
    show_environment();
    if (!find_card()) {
        dos_end(0);
        return 0;
    }
    show_copyright();
    show_mixer();
    show_dma();

    dos_pokew(dos_cs(), PM_CODE(sb_seg), dos_ds());
    try_nobody();
    set_vector(VECTOR, dos_cs(), PM_CODE(sb_real));
    old_mask = dos_in(0x21);
    dos_out(0x21, (BYTE) (old_mask & ~LINE_BIT));
    try_interrupt();
    try_older_line();
    tell_word(0x41, RATE, 1);
    play_blocks("real", STEP_A);
    play_again("real", 0, 8, STEP_E);
    play_paused(STEP_A);
    play_again("real", 1, 4, STEP_E);
    show_left("ended", 'Q');
    show_left("resident", 'R');
    if (dos_option('B') != 0 && pm_enter()) {
        play_protected(old_segment, old_offset);
        dos_out(0x21, old_mask);
        dos_end(0);
        pm_exit(0);
    }
    dos_out(0x21, old_mask);
    set_vector(VECTOR, old_segment, old_offset);
    dos_end(0);

    return 0;
}
