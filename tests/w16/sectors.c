/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a Windows program is told of the drives by interrupts: a hard disk's
 * sectors asked for by INT 25h, which leaves the FLAGS on the stack; how many
 * CD-ROM drives INT 2Fh counts, beside GetDriveType's; and whether SHARE and a
 * network are there.
 */
#include "kit.h"

const char w16_name[] = "W16SECTR";

#define NO_SUCH_DRIVE 25
/* GetDriveType calls a CD-ROM drive a remote one. */
#define DRIVES 26

typedef struct
{
    WORD ax, flags, left;
} Read;

/* INT 25h, the stack put back as it was: by how many bytes it had not been. */
static void read_sectors(WORD drive, WORD count, WORD first, void *buffer, Read *out);
#pragma aux read_sectors =                                                                         \
    "push bp"                                                                                      \
    "push si"                                                                                      \
    "mov bp, sp"                                                                                   \
    "int 25h"                                                                                      \
    "pushf"                                                                                        \
    "pop dx"                                                                                       \
    "mov cx, bp"                                                                                   \
    "sub cx, sp"                                                                                   \
    "mov sp, bp"                                                                                   \
    "pop si"                                                                                       \
    "pop bp"                                                                                       \
    "mov word ptr [si], ax"                                                                        \
    "mov word ptr [si+2], dx"                                                                      \
    "mov word ptr [si+4], cx" parm[ax][cx][dx][bx][si] modify[ax bx cx dx di es];

static BYTE sector[512];

static void read(const char *tag, WORD drive, WORD count, void *buffer)
{
    Read out;

    read_sectors(drive, count, 0, buffer, &out);
    w16_line(tag);
    w16_hex("ax", out.ax, 4);
    w16_dec("carry", out.flags & 1);
    w16_dec("left", out.left);
    w16_flush();
}

static void multiplex(W16Regs *r, WORD ax, WORD bx, WORD cx)
{
    r->ax = ax;
    r->bx = bx;
    r->cx = cx;
    r->dx = r->si = r->di = 0;
    r->ds = r->es = w16_ds();
    w16_dos(r, W16_INT2F);
}

int w16_main(void)
{
    static struct
    {
        DWORD start;
        WORD count;
        BYTE FAR *to;
    } packet;
    int first = 0;
    int count = 0;
    W16Regs r;
    int drive;

    read("sector", 2, 1, sector);
    packet.count = 1;
    packet.to = sector;
    read("packet", 2, 0xFFFF, &packet);
    read("nodrive", NO_SUCH_DRIVE, 1, sector);

    for (drive = 0; drive < DRIVES; drive++) {
        if (GetDriveType(drive) == DRIVE_REMOTE) {
            first = count == 0 ? drive : first;
            count++;
        }
    }
    multiplex(&r, 0x1500, 0, 0);
    w16_line("cds");
    w16_dec("counted", (int) r.bx == count);
    w16_dec("first", (int) r.cx == first);
    multiplex(&r, 0x150B, 0, 2);
    w16_dec("is_c", r.ax & (r.bx == 0xADAD ? 0xFFFF : 0));
    w16_flush();

    multiplex(&r, 0x1000, 0, 0);
    w16_line("share");
    w16_hex("ax", r.ax, 4);
    multiplex(&r, 0x1100, 0, 0);
    w16_hex("net", r.ax, 4);
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 6;
}
