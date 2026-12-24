/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * PORTS: strings between memory and ports, as programs write a card's
 * registers and its palette: the CRTC's registers 0Eh, 0Fh and 0Ah by three
 * words at once, each an index and its value, read back a byte at a time;
 * and one of them four times, up and down through memory.
 */
#include "kit.h"

#define CRTC_INDEX 0x3D4
#define CRTC_DATA 0x3D5

const char dos_name[] = "PORTS";

/* Each answers SI or DI as the instruction leaves it and, above it, CX. */
DWORD out_words(WORD port, const void *from, WORD count);
#pragma aux out_words = ".286" "cld" "rep outsw" "mov ax, si" "mov dx, cx" \
    parm[dx][si][cx] value[dx ax] modify[si cx];
DWORD out_bytes_down(WORD port, const void *from, WORD count);
#pragma aux out_bytes_down = ".286" "std" "rep outsb" "cld" "mov ax, si" "mov dx, cx" \
    parm[dx][si][cx] value[dx ax] modify[si cx];
DWORD in_bytes(WORD port, void *to, WORD count);
#pragma aux in_bytes = ".286" "push es" "push ds" "pop es" "cld" "rep insb" "pop es" "mov ax, di" \
    "mov dx, cx" parm[dx][di][cx] value[dx ax] modify[di cx];
WORD out_byte(WORD port, const void *from);
#pragma aux out_byte = ".286" "cld" "outsb" parm[dx][si] value[si];

static WORD registers[] = {0x060E, 0x7C0F, 0x0B0A};
static BYTE values[] = {0x11, 0x22, 0x33, 0x44};
static BYTE read[4];

static BYTE crtc(BYTE index)
{
    dos_out(CRTC_INDEX, index);

    return dos_in(CRTC_DATA);
}

int dos_main(void)
{
    BYTE start = crtc(0x0A);
    BYTE high = crtc(0x0E);
    BYTE low = crtc(0x0F);
    DWORD left = out_words(CRTC_INDEX, registers, 3);

    dos_line("words");
    dos_hex("moved", (WORD) left - (WORD) registers, 4);
    dos_hex("left", left >> 16, 4);
    dos_hex("cursor_high", crtc(0x0E), 2);
    dos_hex("cursor_low", crtc(0x0F), 2);
    dos_hex("cursor_start", crtc(0x0A), 2);
    dos_flush();

    dos_out(CRTC_INDEX, 0x0F);
    left = out_bytes_down(CRTC_DATA, &values[3], 3);
    dos_line("down");
    dos_hex("moved", (WORD) left - (WORD) values, 4);
    dos_hex("left", left >> 16, 4);
    dos_hex("last", crtc(0x0F), 2);
    dos_flush();

    left = in_bytes(CRTC_DATA, read, 4);
    dos_line("read");
    dos_hex("moved", (WORD) left - (WORD) read, 4);
    dos_hex("left", left >> 16, 4);
    dos_bytes("bytes", dos_ds(), (WORD) read, 4);
    dos_flush();

    left = out_byte(CRTC_DATA, &values[2]);
    dos_line("one");
    dos_hex("moved", (WORD) left - (WORD) values, 4);
    dos_hex("value", crtc(0x0F), 2);
    dos_flush();

    dos_out(CRTC_INDEX, 0x0A);
    dos_out(CRTC_DATA, start);
    dos_out(CRTC_INDEX, 0x0E);
    dos_out(CRTC_DATA, high);
    dos_out(CRTC_INDEX, 0x0F);
    dos_out(CRTC_DATA, low);
    dos_end(0);

    return 0;
}
