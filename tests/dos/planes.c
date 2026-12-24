/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * PLANES.EXE: the four planes of a VGA's 16 colours, reached every way a
 * program does (ADR-364).
 *
 * With all four planes written alike and one of them read, the window at
 * A000h is memory like any other, but for a host that has to do each access
 * itself. So every kind of instruction runs twice, on the program's own
 * memory and on the window's, and both have to end alike. Then the card's
 * own ways of writing, and what each leaves in the planes; then 320x240 in
 * 256 colours, which no BIOS sets: 13h with some registers changed.
 *
 *   /B:nn   from protected mode, as a client of 16 or 32 bits (pm.h)
 *   /H      the last picture stays until a key
 */
#include "kit.h"
#include "pm.h"

const char dos_name[] = "PLANES";

#define SEQUENCER 0x3C4
#define GRAPHICS 0x3CE
#define CRTC 0x3D4
#define STATUS 0x3DA
#define COMPARED 48
#define VALUE 0x96C3
/* CF, PF, AF, ZF, SF, DF and OF. */
#define FLAGS 0x0CD5

static WORD window = 0xA000;
/* As much memory of the program's own, from offset 0 on as the window is. */
static WORD own;

/* Each on the memory at ES:DI, with BX: its answer in AX, the flags it leaves in DX. */
DWORD op_store_byte(WORD segment, WORD at, WORD value);
#pragma aux op_store_byte = \
    "mov es,dx" \
    "xor ax,ax" \
    "mov es:[di],bl" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_store_word(WORD segment, WORD at, WORD value);
#pragma aux op_store_word = \
    "mov es,dx" \
    "xor ax,ax" \
    "mov es:[di],bx" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_store_constant(WORD segment, WORD at, WORD value);
#pragma aux op_store_constant = \
    "mov es,dx" \
    "xor ax,ax" \
    "mov byte ptr es:[di+1],5Ah" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_store_accumulator(WORD segment, WORD at, WORD value);
#pragma aux op_store_accumulator = \
    "mov es,dx" \
    "xor ax,ax" \
    "mov ax,bx" \
    "mov es:[8],ax" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_load_byte(WORD segment, WORD at, WORD value);
#pragma aux op_load_byte = \
    "mov es,dx" \
    "xor ax,ax" \
    "mov ah,es:[di+2]" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_load_word(WORD segment, WORD at, WORD value);
#pragma aux op_load_word = \
    "mov es,dx" \
    "xor ax,ax" \
    "mov ax,es:[di]" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_load_accumulator(WORD segment, WORD at, WORD value);
#pragma aux op_load_accumulator = \
    "mov es,dx" \
    "xor ax,ax" \
    "mov al,es:[9]" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_and_byte(WORD segment, WORD at, WORD value);
#pragma aux op_and_byte = \
    "mov es,dx" \
    "xor ax,ax" \
    "and es:[di],bl" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_or_word(WORD segment, WORD at, WORD value);
#pragma aux op_or_word = \
    "mov es,dx" \
    "xor ax,ax" \
    "or es:[di],bx" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_xor_byte(WORD segment, WORD at, WORD value);
#pragma aux op_xor_byte = \
    "mov es,dx" \
    "xor ax,ax" \
    "xor es:[di],bh" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_add_word(WORD segment, WORD at, WORD value);
#pragma aux op_add_word = \
    "mov es,dx" \
    "xor ax,ax" \
    "add es:[di],bx" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_add_carry(WORD segment, WORD at, WORD value);
#pragma aux op_add_carry = \
    "mov es,dx" \
    "xor ax,ax" \
    "stc" \
    "adc es:[di],bl" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_subtract(WORD segment, WORD at, WORD value);
#pragma aux op_subtract = \
    "mov es,dx" \
    "xor ax,ax" \
    "sub es:[di],bx" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_compare(WORD segment, WORD at, WORD value);
#pragma aux op_compare = \
    "mov es,dx" \
    "xor ax,ax" \
    "cmp es:[di],bl" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_test_bits(WORD segment, WORD at, WORD value);
#pragma aux op_test_bits = \
    "mov es,dx" \
    "xor ax,ax" \
    "test es:[di],bx" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_add_from(WORD segment, WORD at, WORD value);
#pragma aux op_add_from = \
    "mov es,dx" \
    "xor ax,ax" \
    "mov ax,bx" \
    "add ax,es:[di]" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_increase(WORD segment, WORD at, WORD value);
#pragma aux op_increase = \
    "mov es,dx" \
    "xor ax,ax" \
    "inc word ptr es:[di]" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_decrease(WORD segment, WORD at, WORD value);
#pragma aux op_decrease = \
    "mov es,dx" \
    "xor ax,ax" \
    "dec byte ptr es:[di]" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_turn_bits(WORD segment, WORD at, WORD value);
#pragma aux op_turn_bits = \
    "mov es,dx" \
    "xor ax,ax" \
    "not word ptr es:[di]" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_negate(WORD segment, WORD at, WORD value);
#pragma aux op_negate = \
    "mov es,dx" \
    "xor ax,ax" \
    "neg byte ptr es:[di]" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_shift(WORD segment, WORD at, WORD value);
#pragma aux op_shift = \
    "mov es,dx" \
    "xor ax,ax" \
    "shl word ptr es:[di],1" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_rotate(WORD segment, WORD at, WORD value);
#pragma aux op_rotate = \
    "mov es,dx" \
    "xor ax,ax" \
    "stc" \
    "rcr byte ptr es:[di],1" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_exchange(WORD segment, WORD at, WORD value);
#pragma aux op_exchange = \
    "mov es,dx" \
    "xor ax,ax" \
    "mov ax,bx" \
    "xchg es:[di],ax" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_push_it(WORD segment, WORD at, WORD value);
#pragma aux op_push_it = \
    "mov es,dx" \
    "xor ax,ax" \
    "push word ptr es:[di]" \
    "pop ax" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_pop_it(WORD segment, WORD at, WORD value);
#pragma aux op_pop_it = \
    "mov es,dx" \
    "xor ax,ax" \
    "push bx" \
    "pop word ptr es:[di]" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_multiply(WORD segment, WORD at, WORD value);
#pragma aux op_multiply = \
    "mov es,dx" \
    "xor ax,ax" \
    "mov al,bl" \
    "mul byte ptr es:[di]" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_store_string(WORD segment, WORD at, WORD value);
#pragma aux op_store_string = \
    "mov es,dx" \
    "xor ax,ax" \
    "mov cx,di" \
    "mov ax,bx" \
    "cld" \
    "stosw" \
    "mov ax,di" \
    "sub ax,cx" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_fill(WORD segment, WORD at, WORD value);
#pragma aux op_fill = \
    "mov es,dx" \
    "xor ax,ax" \
    "mov ax,bx" \
    "mov cx,9" \
    "cld" \
    "rep stosb" \
    "mov ax,cx" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_fill_down(WORD segment, WORD at, WORD value);
#pragma aux op_fill_down = \
    "mov es,dx" \
    "xor ax,ax" \
    "mov ax,bx" \
    "mov cx,3" \
    "std" \
    "rep stosw" \
    "cld" \
    "mov ax,cx" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_load_string(WORD segment, WORD at, WORD value);
#pragma aux op_load_string = \
    "mov es,dx" \
    "xor ax,ax" \
    "push ds" \
    "mov ds,dx" \
    "mov si,di" \
    "cld" \
    "lodsw" \
    "pop ds" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_copy(WORD segment, WORD at, WORD value);
#pragma aux op_copy = \
    "mov es,dx" \
    "xor ax,ax" \
    "push ds" \
    "mov ds,dx" \
    "lea si,[di+4]" \
    "mov cx,7" \
    "cld" \
    "rep movsb" \
    "pop ds" \
    "mov ax,cx" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_compare_strings(WORD segment, WORD at, WORD value);
#pragma aux op_compare_strings = \
    "mov es,dx" \
    "xor ax,ax" \
    "push ds" \
    "mov ds,dx" \
    "mov si,di" \
    "mov cx,8" \
    "cld" \
    "repe cmpsb" \
    "pop ds" \
    "mov ax,cx" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

DWORD op_scan(WORD segment, WORD at, WORD value);
#pragma aux op_scan = \
    "mov es,dx" \
    "xor ax,ax" \
    "mov al,0Ch" \
    "mov cx,12" \
    "cld" \
    "repne scasb" \
    "mov ax,cx" \
    "pushf" \
    "pop dx" \
    parm[dx][di][bx] value[dx ax] modify[cx si di es];

/* Three places copied 100h further, eight pixels at once. */
void op_latched(WORD segment, WORD at);
#pragma aux op_latched = \
    "push ds" \
    "mov ds,dx" \
    "mov es,dx" \
    "mov si,di" \
    "add di,100h" \
    "mov cx,3" \
    "cld" \
    "rep movsb" \
    "pop ds" \
    parm[dx][di] modify[ax cx si di es];

static void set(WORD port, BYTE index, BYTE value)
{
    dos_out(port, index);
    dos_out((WORD) (port + 1), value);
}

static BYTE pattern(WORD at)
{
    return (BYTE) (at * 0x35 + 0x5B);
}

static void lay(void)
{
    WORD at;

    for (at = 0; at < COMPARED; at++) {
        dos_poke(own, at, pattern(at));
        dos_poke(window, at, pattern(at));
    }
}

static void told(const char *name, DWORD in_own, DWORD in_window)
{
    WORD at;
    int alike = (WORD) in_own == (WORD) in_window &&
                ((WORD) (in_own >> 16) & FLAGS) == ((WORD) (in_window >> 16) & FLAGS);

    for (at = 0; at < COMPARED; at++) {
        if (dos_peek(own, at) != dos_peek(window, at)) {
            alike = 0;
        }
    }
    dos_line("instruction");
    dos_text("name", name);
    dos_hex("answer", (WORD) in_window, 4);
    dos_hex("flags", (WORD) (in_window >> 16) & FLAGS, 4);
    dos_bytes("memory", window, 6, 12);
    dos_dec("alike", alike);
    dos_flush();
}

#define TRY(name)                                                                                  \
    do {                                                                                           \
        DWORD in_own;                                                                              \
        DWORD in_window;                                                                           \
                                                                                                   \
        lay();                                                                                     \
        in_own = op_##name(own, 8, VALUE);                                                         \
        in_window = op_##name(window, 8, VALUE);                                                   \
        told(#name, in_own, in_window);                                                            \
    } while (0)

static void instructions(void)
{
    TRY(store_byte);
    TRY(store_word);
    TRY(store_constant);
    TRY(store_accumulator);
    TRY(load_byte);
    TRY(load_word);
    TRY(load_accumulator);
    TRY(and_byte);
    TRY(or_word);
    TRY(xor_byte);
    TRY(add_word);
    TRY(add_carry);
    TRY(subtract);
    TRY(compare);
    TRY(test_bits);
    TRY(add_from);
    TRY(increase);
    TRY(decrease);
    TRY(turn_bits);
    TRY(negate);
    TRY(shift);
    TRY(rotate);
    TRY(exchange);
    TRY(push_it);
    TRY(pop_it);
    TRY(multiply);
    TRY(store_string);
    TRY(fill);
    TRY(fill_down);
    TRY(load_string);
    TRY(copy);
    TRY(compare_strings);
    TRY(scan);
}

/* A byte of each plane, read one after another. */
static void planes(const char *way, WORD at)
{
    BYTE plane;

    set(GRAPHICS, 5, 0);
    dos_line("planes");
    dos_text("way", way);
    for (plane = 0; plane < 4; plane++) {
        static const char *const names[] = {"p0", "p1", "p2", "p3"};

        set(GRAPHICS, 4, plane);
        dos_hex(names[plane], dos_peek(window, at), 2);
    }
    dos_flush();
    set(GRAPHICS, 4, 0);
}

/* Four planes that differ, at the first four places. */
static void lay_planes(void)
{
    BYTE plane;
    WORD at;

    for (plane = 0; plane < 4; plane++) {
        set(SEQUENCER, 2, (BYTE) (1 << plane));
        for (at = 0; at < 4; at++) {
            dos_poke(window, at, (BYTE) (0x11 << plane ^ at));
        }
    }
    set(SEQUENCER, 2, 0x0F);
}

static void ways(void)
{
    lay_planes();
    planes("one_at_a_time", 2);

    set(GRAPHICS, 5, 1);
    op_latched(window, 1);
    planes("latches", 0x101);

    set(GRAPHICS, 5, 2);
    set(GRAPHICS, 8, 0x3C);
    (void) dos_peek(window, 3);
    dos_poke(window, 3, 0x0A);
    planes("colour", 3);

    set(GRAPHICS, 5, 3);
    set(GRAPHICS, 0, 0x05);
    set(GRAPHICS, 8, 0xFF);
    (void) dos_peek(window, 2);
    dos_poke(window, 2, 0xF0);
    planes("through", 2);

    set(GRAPHICS, 1, 0x0F);
    set(GRAPHICS, 8, 0x81);
    (void) dos_peek(window, 0);
    dos_poke(window, 0, 0x00);
    planes("set_reset", 0);
    set(GRAPHICS, 1, 0);

    set(GRAPHICS, 8, 0xFF);
    set(GRAPHICS, 3, 0x1A);
    (void) dos_peek(window, 1);
    dos_poke(window, 1, 0xC1);
    planes("turned_and_unlike", 1);
    set(GRAPHICS, 3, 0);

    set(GRAPHICS, 5, 8);
    set(GRAPHICS, 2, 0x05);
    dos_line("compared");
    dos_hex("all", dos_peek(window, 2), 2);
    set(GRAPHICS, 7, 0x05);
    dos_hex("two", dos_peek(window, 2), 2);
    dos_flush();
    set(GRAPHICS, 7, 0x0F);
    set(GRAPHICS, 5, 0);
}

/* An interrupt of the BIOS's by AX alone, in the mode the program is in. */
static WORD bios(BYTE vector, WORD ax)
{
    PmRegs in_protected;
    DosRegs in_real;

    if (window != 0xA000) {
        pm_regs(&in_protected, ax);
        pm_int(vector, &in_protected);
        return (WORD) in_protected.eax;
    }
    dos_regs(&in_real, ax);
    dos_int(vector, &in_real);

    return in_real.ax;
}

/*
 * 0600h over the window's 64 KB, as a program locks its memory before a timer
 * draws there. Its ends are looked at and nothing is read: the card keeps the
 * four bytes that it had read last, which a write of mode 1 then copies.
 */
static void locked(void)
{
    PmRegs regs;
    int failed;

    lay_planes();
    set(SEQUENCER, 2, 0x0F);
    set(GRAPHICS, 5, 1);
    (void) dos_peek(window, 1);
    pm_regs(&regs, 0);
    regs.ebx = 0x000A;
    regs.esi = 0x0001;
    failed = pm_dpmi(0x0600, &regs);
    dos_line("locked");
    dos_dec("cf", failed);
    dos_flush();
    dos_poke(window, 0x201, 0);
    planes("after_a_lock", 0x201);
}

/* 320 pixels by 240, each plane every fourth of them: a square of colours in a frame. */
static void own_mode(void)
{
    static const BYTE crtc[][2] = {{0x11, 0x2C}, {0x06, 0x0D}, {0x07, 0x3E}, {0x09, 0x41},
                                   {0x10, 0xEA}, {0x11, 0xAC}, {0x12, 0xDF}, {0x14, 0x00},
                                   {0x15, 0xE7}, {0x16, 0x06}, {0x17, 0xE3}};
    WORD i;
    WORD x;
    WORD y;
    WORD unlike = 0;

    (void) bios(0x10, 0x0013);
    set(SEQUENCER, 4, 0x06);
    dos_out(0x3C2, 0xE3);
    for (i = 0; i < sizeof(crtc) / sizeof(crtc[0]); i++) {
        set(CRTC, crtc[i][0], crtc[i][1]);
    }
    for (i = 0; i < 4; i++) {
        set(SEQUENCER, 2, (BYTE) (1 << i));
        set(GRAPHICS, 4, (BYTE) i);
        for (y = 0; y < 240; y++) {
            for (x = i; x < 320; x += 4) {
                BYTE colour = (BYTE) ((y >> 4) * 16 + (x >> 4));

                if (x == 0 || x == 319 || y == 0 || y == 239) {
                    colour = 15;
                }
                dos_poke(window, (WORD) (y * 80 + (x >> 2)), colour);
            }
        }
        for (y = 1; y < 239; y += 17) {
            if (dos_peek(window, (WORD) (y * 80 + 20)) != (BYTE) ((y >> 4) * 16 + 5)) {
                unlike++;
            }
        }
    }
    dos_line("own_mode");
    dos_hex("told", bios(0x10, 0x0F00), 4);
    dos_dec("unlike", unlike);
    dos_flush();
}

/* A selector over a real-mode segment's 64 KB. */
static WORD selector_of(WORD segment)
{
    PmRegs regs;

    pm_regs(&regs, 0);
    regs.ebx = segment;
    (void) pm_dpmi(0x0002, &regs);

    return (WORD) regs.eax;
}

int dos_main(void)
{
    int client = dos_option('B') != 0;
    DosRegs regs;

    dos_regs(&regs, 0x4800);
    regs.bx = COMPARED / 16;
    dos_int(0x21, &regs);
    own = regs.ax;
    if ((regs.flags & DOS_CARRY) != 0 || (client && !pm_enter())) {
        dos_end(1);
        return 1;
    }
    if (client) {
        window = selector_of(window);
        own = selector_of(own);
    }
    (void) bios(0x10, 0x0012);
    instructions();
    ways();
    if (client) {
        locked();
    }
    own_mode();
    if (dos_flag('H')) {
        (void) bios(0x16, 0x0000);
    }
    (void) bios(0x10, 0x0003);
    dos_end(0);
    if (client) {
        pm_exit(0);
    }

    return 0;
}
