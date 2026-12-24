/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * COUNTRY: 38h's record, as COMMAND.COM asks it before every prompt and in
 * DIR, with the far routine it names called for every byte: below 80h the
 * byte comes back, from 80h what 65h's capitals table says. Then 6501h: the
 * same record after its country and code page, whole and cut to the 7 bytes
 * FDINST asks for, and what it refuses. Then 6300h's
 * double-byte table, which 6507h names too; the interim console flag
 * 6301h sets and 6302h reads; what 6523h makes of a yes or a no; and what
 * FreeDOS's COMMAND.COM asks as it starts: the switch character, the small
 * letters, which DOS has no table of, and what a file's name can hold.
 */
#include "kit.h"

const char dos_name[] = "COUNTRY";

/* A far call to @p segment:@p offset with AL @p value; the AL it gives back. */
BYTE call_far(WORD offset, WORD segment, BYTE value);
#pragma aux call_far = "push bx" "push dx" "mov bx, sp" "call dword ptr ss:[bx]" "add sp, 4" \
    parm[dx][bx][al] value[al] modify[bx];

static BYTE record[34];
static BYTE pointer[5];

/* 65h's table @p which: its far address, after the ID byte. */
static void table_of(BYTE which, WORD *segment_out, WORD *offset_out)
{
    DosRegs regs;

    dos_regs(&regs, (WORD) (0x6500 | which));
    regs.bx = 0xFFFF;
    regs.dx = 0xFFFF;
    regs.cx = sizeof(pointer);
    regs.di = (WORD) pointer;
    dos_int(0x21, &regs);
    *offset_out = (WORD) (pointer[1] | (pointer[2] << 8));
    *segment_out = (WORD) (pointer[3] | (pointer[4] << 8));
}

/* 6501h with room for @p room bytes: what comes back, its first seven, and the one after the room. */
static void extended(const char *tag, WORD country, WORD page, WORD room)
{
    static BYTE info[48];
    DosRegs regs;
    WORD i;

    for (i = 0; i < sizeof(info); i++) {
        info[i] = 0xEE;
    }
    dos_regs(&regs, 0x6501);
    regs.bx = page;
    regs.dx = country;
    regs.cx = room;
    regs.di = (WORD) info;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_hex("cx", regs.cx, 4);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_bytes("info", dos_ds(), (WORD) info, 7);
    if (room < sizeof(info)) {
        dos_hex("after", info[room], 2);
    }
    if (room >= 41) {
        int same = 0;

        for (i = 0; i < sizeof(record); i++) {
            same += info[7 + i] == record[i];
        }
        dos_dec("as_38", same);
    }
    dos_flush();
}

/* 6523h's answer for @p letter, as a field: 1 yes, 0 no, 2 neither. */
static void yes_no(const char *tag, char letter)
{
    DosRegs regs;

    dos_regs(&regs, 0x6523);
    regs.dx = (WORD) (BYTE) letter;
    dos_int(0x21, &regs);
    dos_hex(tag, (regs.flags & DOS_CARRY) != 0 ? 0xFFFF : regs.ax, 4);
}

int dos_main(void)
{
    DosRegs regs;
    WORD map_offset;
    WORD map_segment;
    WORD upper_segment;
    WORD upper_offset;
    WORD names_segment;
    WORD names_offset;
    WORD dbcs_segment;
    WORD dbcs_offset;
    int kept = 0;
    int same = 0;
    int c;

    dos_regs(&regs, 0x3800);
    regs.dx = (WORD) record;
    dos_int(0x21, &regs);
    dos_line("3800");
    dos_hex("ax", regs.ax, 4);
    dos_hex("bx", regs.bx, 4);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_bytes("record", dos_ds(), (WORD) record, 0x12);
    dos_bytes("after_map", dos_ds(), (WORD) (record + 0x16), 12);
    dos_flush();

    map_offset = (WORD) (record[0x12] | (record[0x13] << 8));
    map_segment = (WORD) (record[0x14] | (record[0x15] << 8));
    table_of(0x02, &upper_segment, &upper_offset);
    for (c = 0; c < 0x100; c++) {
        BYTE got = call_far(map_offset, map_segment, (BYTE) c);

        if (c < 0x80) {
            kept += got == c;
        } else {
            same += got == dos_peek(upper_segment, (WORD) (upper_offset + 2 + c - 0x80));
        }
    }
    dos_line("case_map");
    dos_dec("below_80_kept", kept);
    dos_dec("as_6502", same);
    dos_hex("of_81", call_far(map_offset, map_segment, 0x81), 2);
    dos_hex("of_A4", call_far(map_offset, map_segment, 0xA4), 2);
    dos_flush();

    extended("6501", 0xFFFF, 0xFFFF, 45);
    extended("6501_numbers", 0xFFFF, 0xFFFF, 7);
    extended("6501_named", 1, 437, 9);
    extended("6501_no_room", 0xFFFF, 0xFFFF, 4);
    extended("6501_country", 39, 0xFFFF, 41);
    extended("6501_page", 0xFFFF, 850, 41);

    dos_regs(&regs, 0x3802);
    regs.dx = (WORD) record;
    dos_int(0x21, &regs);
    dos_line("3802");
    dos_hex("ax", regs.ax, 4);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_flush();

    dos_regs(&regs, 0x6300);
    dos_int(0x21, &regs);
    table_of(0x07, &dbcs_segment, &dbcs_offset);
    dos_line("6300");
    dos_hex("ax", regs.ax, 4);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("first", dos_peekw(regs.ds, regs.si), 4);
    dos_dec("past_6507s_length", regs.ds == dbcs_segment && regs.si == dbcs_offset + 2);
    dos_flush();
    dos_regs(&regs, 0x6301);
    regs.dx = 0x0001;
    dos_int(0x21, &regs);
    dos_line("6301");
    dos_hex("al", regs.ax & 0xFF, 2);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_flush();
    dos_regs(&regs, 0x6302);
    regs.dx = 0x00FF;
    dos_int(0x21, &regs);
    dos_line("6302");
    dos_hex("al", regs.ax & 0xFF, 2);
    dos_hex("dl", regs.dx & 0xFF, 2);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_flush();
    dos_regs(&regs, 0x3700);
    regs.dx = 0x55AA;
    dos_int(0x21, &regs);
    dos_line("3700");
    dos_hex("al", regs.ax & 0xFF, 2);
    dos_hex("dx", regs.dx, 4);
    dos_flush();
    dos_regs(&regs, 0x6503);
    regs.bx = 0xFFFF;
    regs.dx = 0xFFFF;
    regs.cx = sizeof(pointer);
    regs.di = (WORD) pointer;
    dos_int(0x21, &regs);
    dos_line("6503");
    dos_hex("ax", regs.ax, 4);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_flush();
    table_of(0x05, &names_segment, &names_offset);
    dos_line("6505");
    dos_hex("id", pointer[0], 2);
    dos_hex("length", dos_peekw(names_segment, names_offset), 4);
    dos_bytes("table", names_segment, (WORD) (names_offset + 2), 22);
    dos_flush();
    dos_line("6523");
    yes_no("Y", 'Y');
    yes_no("y", 'y');
    yes_no("N", 'N');
    yes_no("n", 'n');
    yes_no("x", 'x');
    dos_flush();
    dos_end(0);

    return 0;
}
