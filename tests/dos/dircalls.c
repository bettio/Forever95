/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DIRCALLS: what DIR and VOL ask of DOS (D2's SP5), on the box's own C::
 * 440Dh 0866h's media ID, which 6900h gives too, 7303h's free space with
 * the volume's own cluster and size (8 sectors, 4 GB on the tests' C:), the
 * label an extended FCB finds with 11h, the names a plain one finds with 11h
 * and 12h in C:\DOS, 4Eh's search on a drive there is none of, and 71A7h's
 * times there and back. Where a value depends on the disk's contents, the
 * line says how it relates to another.
 */
#include "kit.h"

const char dos_name[] = "DIRCALLS";

static BYTE id[25];
static BYTE older_id[25];
static BYTE space[0x2C];
static BYTE dta[48];
static BYTE file_time[8];
static BYTE label_fcb[] = {0xFF, 0, 0, 0, 0, 0, 0x08, 3, '?', '?', '?', '?', '?', '?', '?',
                           '?', '?', '?', '?', 0, 0, 0, 0, 0, 0};
static BYTE names_fcb[] = {3, '?', '?', '?', '?', '?', '?', '?', '?', 'E', 'X', 'E', 0, 0, 0, 0};
static const char root[] = "C:\\";
static const char dos_dir[] = "C:\\DOS";
static const char no_drive[] = "Q:\\*.*";

static DWORD dword_at(const BYTE *bytes)
{
    return (DWORD) bytes[0] | ((DWORD) bytes[1] << 8) | ((DWORD) bytes[2] << 16) |
           ((DWORD) bytes[3] << 24);
}

/* @p value times @p small, by sums: the kit has no 32-bit multiply, and a cluster's sectors are few. */
static DWORD times(DWORD value, WORD small)
{
    DWORD sum = 0;

    while (small-- != 0) {
        sum += value;
    }

    return sum;
}

static void fcb_line(const char *tag, WORD ax, BYTE *fcb, int extended)
{
    DosRegs regs;
    int at = extended ? 7 : 0;

    dos_regs(&regs, ax);
    regs.dx = (WORD) fcb;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("al", regs.ax & 0xFFU, 2);
    if ((regs.ax & 0xFFU) == 0) {
        dos_hex("drive", dta[at], 2);
        dos_ftext("name", dos_ds(), (WORD) (dta + at + 1), 11);
        dos_hex("attributes", dta[at + 12], 2);
    }
    dos_flush();
}

int dos_main(void)
{
    DosRegs regs;
    DWORD free;
    DWORD total;
    WORD date;
    WORD time;
    WORD hundredths;
    WORD byte;
    int same = 0;

    dos_regs(&regs, 0x440D);
    regs.bx = 3;
    regs.cx = 0x0866;
    regs.dx = (WORD) id;
    dos_int(0x21, &regs);
    dos_line("440D");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("level", id[0] | (id[1] << 8), 4);
    dos_hex("serial", dword_at(id + 2), 8);
    dos_ftext("label", dos_ds(), (WORD) (id + 6), 11);
    dos_ftext("file_system", dos_ds(), (WORD) (id + 17), 8);
    dos_flush();
    dos_regs(&regs, 0x6900);
    regs.bx = 3;
    regs.dx = (WORD) older_id;
    dos_int(0x21, &regs);
    for (byte = 0; byte < sizeof(id); byte++) {
        same += older_id[byte] == id[byte];
    }
    dos_line("6900");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_dec("as_440D", same);
    dos_flush();

    dos_regs(&regs, 0x7303);
    regs.cx = sizeof(space);
    regs.dx = (WORD) root;
    regs.di = (WORD) space;
    dos_int(0x21, &regs);
    free = dword_at(space + 12);
    total = dword_at(space + 16);
    dos_line("7303");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("size", space[0] | (space[1] << 8), 4);
    dos_dec("bytes_a_sector", (long) dword_at(space + 8));
    dos_dec("free_of_total", free <= total && total != 0);
    dos_dec("sectors", dword_at(space + 20) == times(free, (WORD) dword_at(space + 4)) &&
                           dword_at(space + 24) == times(total, (WORD) dword_at(space + 4)));
    dos_dec("units", dword_at(space + 28) == free && dword_at(space + 32) == total);
    dos_dec("sectors_a_cluster", (long) dword_at(space + 4));
    dos_dec("megabytes", (long) (times(total, (WORD) dword_at(space + 4)) >> 11));
    dos_flush();

    dos_regs(&regs, 0x1A00);
    regs.dx = (WORD) dta;
    dos_int(0x21, &regs);
    fcb_line("11_label", 0x1100, label_fcb, 1);
    dos_regs(&regs, 0x3B00);
    regs.dx = (WORD) dos_dir;
    dos_int(0x21, &regs);
    fcb_line("11_names", 0x1100, names_fcb, 0);
    fcb_line("12_names", 0x1200, names_fcb, 0);
    dos_regs(&regs, 0x4E00);
    regs.dx = (WORD) no_drive;
    dos_int(0x21, &regs);
    dos_line("4E_no_drive");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ax", regs.ax, 4);
    dos_flush();

    dos_regs(&regs, 0x71A7);
    regs.bx = 0x9601;
    regs.cx = 0x6458;
    regs.dx = 0x2118;
    regs.di = (WORD) file_time;
    dos_int(0x21, &regs);
    dos_line("71A7_to_file");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_bytes("file_time", dos_ds(), (WORD) file_time, 8);
    dos_flush();
    dos_regs(&regs, 0x71A7);
    regs.bx = 0x0000;
    regs.si = (WORD) file_time;
    dos_int(0x21, &regs);
    date = regs.dx;
    time = regs.cx;
    hundredths = (WORD) (regs.bx >> 8);
    dos_line("71A7_to_dos");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("date", date, 4);
    dos_hex("time", time, 4);
    dos_dec("hundredths", (long) hundredths);
    dos_flush();
    dos_end(0);

    return 0;
}
