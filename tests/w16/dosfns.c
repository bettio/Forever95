/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOS from a 16-bit Windows program (W1: Q101DOS), by DOS3Call and by a raw
 * INT 21h, which answer alike: the drive and directory, the transfer area,
 * a search of C:\W16\DATA, a temporary file written, locked, sought, closed
 * and deleted, the drive's space, the version, a vector, CON's device
 * information, a file read, and the long-named directory. Selectors, handles
 * and the temporary file's name are ours, so they are shown by what they are.
 */
#include "kit.h"

const char w16_name[] = "W16DOS";

static W16Regs r;

static void call(WORD ax, WORD bx, WORD cx, WORD dx, WORD si, WORD di, int how)
{
    unsigned at;

    for (at = 0; at < sizeof(r) / sizeof(WORD); at++) {
        ((WORD *) &r)[at] = 0;
    }
    r.ax = ax;
    r.bx = bx;
    r.cx = cx;
    r.dx = dx;
    r.si = si;
    r.di = di;
    r.ds = w16_ds();
    r.es = w16_ds();
    w16_dos(&r, how);
}

static void show(const char *tag, int how)
{
    w16_line(tag);
    w16_dec("how", how);
    w16_hex("ax", r.ax, 4);
    w16_hex("bx", r.bx, 4);
    w16_hex("cx", r.cx, 4);
    w16_hex("dx", r.dx, 4);
    w16_hex("si", r.si, 4);
    w16_hex("di", r.di, 4);
    w16_dec("cf", r.flags & 1);
    w16_flush();
}

/* The transfer area after a search: its own fields, then the name found. */
static void show_found(const BYTE *dta)
{
    char template[12];
    int at;

    for (at = 0; at < 11; at++) {
        template[at] = dta[1 + at];
    }
    template[11] = '\0';
    w16_line("found");
    w16_hex("drive", dta[0], 2);
    w16_text("template", template);
    w16_hex("attrs", dta[12], 2);
    w16_hex("entry", dta[13] | (dta[14] << 8), 4);
    w16_hex("attr", dta[0x15], 2);
    w16_hex("size", *(DWORD *) &dta[0x1A], 8);
    w16_text("name", (const char *) &dta[0x1E]);
    w16_flush();
}

static void run(int how)
{
    static BYTE dta[128];
    static char cwd[80];
    static char tmp[80];
    static char spec[] = "C:\\W16\\DATA\\*.*";
    static char exist[] = "C:\\W16\\DATA\\EXIST.TXT";
    static const char out_dir[] = "C:\\W16\\OUT\\";
    WORD old_dta_seg;
    WORD old_dta_off;
    WORD h;
    unsigned at;

    call(0x1900, 0, 0, 0, 0, 0, how);
    show("19_drive", how);
    for (at = 0; at < sizeof(cwd); at++) {
        cwd[at] = 0;
    }
    call(0x4700, 0, 0, 0, (WORD) cwd, 0, how);
    w16_line("47_cwd");
    w16_dec("how", how);
    w16_hex("ax", r.ax, 4);
    w16_dec("cf", r.flags & 1);
    w16_text("text", cwd);
    w16_flush();
    call(0x2F00, 0, 0, 0, 0, 0, how);
    w16_line("2f_getdta");
    w16_hex("bx", r.bx, 4);
    w16_dec("es_is_psp", r.es == w16_init[0]);
    w16_flush();
    old_dta_seg = r.es;
    old_dta_off = r.bx;
    call(0x1A00, 0, 0, (WORD) dta, 0, 0, how);
    call(0x4E00, 0, 0x16, (WORD) spec, 0, 0, how);
    show("4e_first", how);
    for (at = 0; at < 12 && !(r.flags & 1); at++) {
        show_found(dta);
        call(0x4F00, 0, 0, 0, 0, 0, how);
        show("4f_next", how);
    }
    for (at = 0; at < sizeof(r) / sizeof(WORD); at++) {
        ((WORD *) &r)[at] = 0;
    }
    r.ax = 0x1A00;
    r.dx = old_dta_off;
    r.ds = old_dta_seg;
    r.es = w16_ds();
    w16_dos(&r, how);
    for (at = 0; out_dir[at] != '\0'; at++) {
        tmp[at] = out_dir[at];
    }
    tmp[at] = '\0';
    call(0x5A00, 0, 0, (WORD) tmp, 0, 0, how);
    h = r.ax;
    w16_line("5a_temp");
    w16_dec("cf", r.flags & 1);
    w16_dec("length", lstrlen(tmp));
    w16_flush();
    call(0x4000, h, 4, (WORD) "TEMP", 0, 0, how);
    show("40_write", how);
    call(0x5C00, h, 0, 0, 0, 4, how);
    w16_line("5c_lock");
    w16_dec("cf", r.flags & 1);
    w16_flush();
    call(0x5C01, h, 0, 0, 0, 4, how);
    w16_line("5c_unlock");
    w16_dec("cf", r.flags & 1);
    w16_flush();
    call(0x4200, h, 0, 1, 0, 0, how);
    show("42_seek0", how);
    call(0x4201, h, 0, 1, 0, 0, how);
    show("42_seek1", how);
    call(0x4202, h, 0, 0, 0, 0, how);
    show("42_seek2", how);
    call(0x3E00, h, 0, 0, 0, 0, how);
    w16_line("3e_close");
    w16_dec("cf", r.flags & 1);
    w16_flush();
    call(0x4100, 0, 0, (WORD) tmp, 0, 0, how);
    w16_line("41_delete");
    w16_dec("cf", r.flags & 1);
    w16_flush();
    call(0x3600, 0, 0, 3, 0, 0, how);
    w16_line("36_free_c");
    w16_dec("cluster_bytes_ok", (WORD) (r.ax * r.cx) >= 512);
    w16_dec("free_le_total", r.bx <= r.dx);
    w16_flush();
    call(0x3000, 0, 0, 0, 0, 0, how);
    show("30_version", how);
    call(0x4400, 1, 0, 0, 0, 0, how);
    show("4400_stdout", how);
    call(0x3D00, 0, 0, (WORD) exist, 0, 0, how);
    h = r.ax;
    w16_line("3d_open");
    w16_dec("cf", r.flags & 1);
    w16_dec("ax_is_handle", h >= 5 && h < 20);
    w16_flush();
    call(0x3F00, h, 8, (WORD) tmp, 0, 0, how);
    w16_line("3f_read");
    w16_hex("ax", r.ax, 4);
    w16_dec("cf", r.flags & 1);
    w16_flush();
    call(0x3E00, h, 0, 0, 0, 0, how);
    for (at = 0; at < sizeof(cwd); at++) {
        cwd[at] = 0;
    }
    call(0x7147, 0, 0, 0, (WORD) cwd, 0, how);
    w16_line("7147_lfncwd");
    w16_hex("ax", r.ax, 4);
    w16_dec("cf", r.flags & 1);
    w16_text("text", cwd);
    w16_flush();
}

int w16_main(void)
{
    run(W16_DOS3CALL);
    run(W16_INT21);
    return 23;
}
