/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * LFN.EXE: D1LFN's long-name calls (ADR-314), in D1LFN's order on a
 * directory of its own under C:\D1\DATA, each line keeping the registers
 * the call answers in. What changes from run to run is held as a relation:
 * a search's handle, the new directory's own times (dated today), the
 * space a file takes (one cluster, as 36h counts them).
 */
#include "kit.h"

const char dos_name[] = "LFN";

static const char top[] = "C:\\D1";
static const char base[] = "C:\\D1\\DATA";
static const char folder[] = "C:\\D1\\DATA\\Long Directory Name";
static const char file_name[] = "A Long File Name.txt";
static const char renamed[] = "Renamed Long Name.txt";
static char text[300];
static BYTE find_data[320];
static WORD today;

static int failed(const DosRegs *regs)
{
    return (regs->flags & DOS_CARRY) != 0;
}

/* A line of AX and the carry, the call's whole answer. */
static void answer(const char *tag, const DosRegs *regs)
{
    dos_line(tag);
    dos_hex("ax", regs->ax, 4);
    dos_dec("cf", failed(regs));
    dos_flush();
}

static void call_path(const char *tag, WORD ax, const char *path)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.dx = (WORD) path;
    dos_int(0x21, &regs);
    answer(tag, &regs);
}

static void clear_text(void)
{
    int i;

    for (i = 0; i < (int) sizeof(text); i++) {
        text[i] = 0;
    }
}

static void volume(void)
{
    static const char root[] = "C:\\";
    DosRegs regs;

    clear_text();
    dos_regs(&regs, 0x71A0);
    regs.dx = (WORD) root;
    regs.di = (WORD) text;
    regs.cx = 32;
    dos_int(0x21, &regs);
    dos_line("71a0");
    dos_hex("ax", regs.ax, 4);
    dos_hex("bx", regs.bx, 4);
    dos_hex("cx", regs.cx, 4);
    dos_hex("dx", regs.dx, 4);
    dos_dec("cf", failed(&regs));
    dos_flush();
    dos_line("71a0_fs");
    dos_text("name", text);
    dos_flush();
}

static void current(const char *tag, WORD ax)
{
    DosRegs regs;

    clear_text();
    dos_regs(&regs, ax);
    regs.dx = 0;
    regs.si = (WORD) text;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_dec("cf", failed(&regs));
    dos_text("text", text);
    dos_flush();
}

static WORD open_long(const char *tag, WORD action)
{
    DosRegs regs;

    dos_regs(&regs, 0x716C);
    regs.bx = 0x0002;
    regs.cx = 0x0020;
    regs.dx = action;
    regs.si = (WORD) file_name;
    regs.di = 0;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_hex("cx", regs.cx, 4);
    dos_dec("cf", failed(&regs));
    dos_flush();

    return failed(&regs) ? 0 : regs.ax;
}

static void close_handle(WORD handle)
{
    DosRegs regs;

    if (handle != 0) {
        dos_regs(&regs, 0x3E00);
        regs.bx = handle;
        dos_int(0x21, &regs);
    }
}

/* @p a times @p b in 32 bits, by shifts and adds: the kit links no runtime helper. */
static DWORD product(DWORD a, WORD b)
{
    DWORD sum = 0;

    while (b != 0) {
        if ((b & 1) != 0) {
            sum += a;
        }
        a <<= 1;
        b >>= 1;
    }

    return sum;
}

/* The bytes of C:'s clusters, as 36h counts them. */
static DWORD cluster_bytes(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x3600);
    regs.dx = 3;
    dos_int(0x21, &regs);

    return product(regs.ax, regs.cx);
}

static void attributes(void)
{
    static const WORD cx_of[9] = {0, 0x21, 0, 0x6000, 0, 0, 0, 0x6000, 0};
    static const WORD di_of[9] = {0, 0, 0, 0x5B8A, 0, 0x5B8A, 0, 0x5B8A, 0};
    static const char *tags[9] = {"7143_0", "7143_1", "7143_2", "7143_3", "7143_4",
                                  "7143_5", "7143_6", "7143_7", "7143_8"};
    DosRegs regs;
    WORD bl;

    for (bl = 0; bl <= 8; bl++) {
        dos_regs(&regs, 0x7143);
        regs.bx = bl;
        regs.cx = cx_of[bl];
        regs.di = di_of[bl];
        regs.si = bl == 7 ? 50 : 0;
        regs.dx = (WORD) file_name;
        dos_int(0x21, &regs);
        dos_line(tags[bl]);
        if (bl == 2) {
            dos_dec("clusters", (((DWORD) regs.dx << 16) | regs.ax) == cluster_bytes());
        } else {
            dos_hex("ax", regs.ax, 4);
        }
        if (bl == 0 || bl == 4 || bl == 6 || bl == 8) {
            dos_hex("cx", regs.cx, 4);
        }
        if (bl == 4 || bl == 6 || bl == 8) {
            dos_hex("di", regs.di, 4);
        }
        if (bl == 8) {
            dos_hex("si", regs.si, 4);
        }
        dos_dec("cf", failed(&regs));
        dos_flush();
    }
    dos_regs(&regs, 0x7143);
    regs.bx = 1;
    regs.cx = 0x20;
    regs.dx = (WORD) file_name;
    dos_int(0x21, &regs);
    answer("7143_1_back", &regs);
}

static DWORD dword_at(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8) | ((DWORD) at[2] << 16) | ((DWORD) at[3] << 24);
}

/*
 * A name found: its times as found for the file, whose times were set; for
 * the new directory's own entries, whether all three are of today (DOS's
 * form) or set at all (FILETIMEs).
 */
static void show_found(const char *tag, WORD format)
{
    const char *name = (const char *) find_data + 0x2C;
    int dots = name[0] == '.';

    dos_line(tag);
    dos_hex("attr", dword_at(find_data), 8);
    if (!dots) {
        dos_hex("c0", dword_at(find_data + 4), 8);
        dos_hex("c1", dword_at(find_data + 8), 8);
        dos_hex("w0", dword_at(find_data + 0x14), 8);
        dos_hex("w1", dword_at(find_data + 0x18), 8);
    } else if (format == 1) {
        dos_dec("today", (WORD) (dword_at(find_data + 4) >> 16) == today &&
                             (WORD) (dword_at(find_data + 0x0C) >> 16) == today &&
                             (WORD) (dword_at(find_data + 0x14) >> 16) == today &&
                             dword_at(find_data + 8) == 0);
    } else {
        dos_dec("set", dword_at(find_data + 8) != 0 && dword_at(find_data + 0x10) != 0 &&
                           dword_at(find_data + 0x18) != 0);
    }
    dos_hex("size", dword_at(find_data + 0x20), 8);
    dos_flush();
    dos_line(tag);
    if (!dots) {
        dos_hex("a0", dword_at(find_data + 0x0C), 8);
        dos_hex("a1", dword_at(find_data + 0x10), 8);
    }
    dos_text("long", name);
    dos_text("short", (const char *) find_data + 0x130);
    dos_flush();
}

static void find_all(const char *tag, WORD format)
{
    static const char pattern[] = "*";
    DosRegs regs;
    WORD handle;
    int count = 0;

    dos_regs(&regs, 0x714E);
    regs.cx = 0x0016;
    regs.si = format;
    regs.dx = (WORD) pattern;
    regs.di = (WORD) find_data;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_dec("handle", !failed(&regs) && regs.ax != 0);
    dos_hex("cx", regs.cx, 4);
    dos_dec("cf", failed(&regs));
    dos_flush();
    if (failed(&regs)) {
        return;
    }
    handle = regs.ax;
    for (;;) {
        show_found(tag, format);
        if (++count > 8) {
            break;
        }
        dos_regs(&regs, 0x714F);
        regs.bx = handle;
        regs.si = format;
        regs.di = (WORD) find_data;
        dos_int(0x21, &regs);
        if (failed(&regs)) {
            answer("714f_end", &regs);
            break;
        }
    }
    dos_regs(&regs, 0x71A1);
    regs.bx = handle;
    dos_int(0x21, &regs);
    answer("71a1", &regs);
}

static void truename(const char *tag, const char *path, WORD cl)
{
    DosRegs regs;

    clear_text();
    dos_regs(&regs, 0x7160);
    regs.cx = cl;
    regs.si = (WORD) path;
    regs.di = (WORD) text;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_dec("cf", failed(&regs));
    dos_text("text", text);
    dos_flush();
}

static void renames(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x7156);
    regs.dx = (WORD) file_name;
    regs.di = (WORD) renamed;
    dos_int(0x21, &regs);
    answer("7156", &regs);
    find_all("find_renamed", 1);
}

static void deletes(void)
{
    static const char wild[] = "*.TMP";
    static const char one[] = "ONE.TMP";
    static const char two[] = "Two Long.tmp";
    DosRegs regs;

    dos_regs(&regs, 0x7141);
    regs.dx = (WORD) renamed;
    regs.si = 0;
    dos_int(0x21, &regs);
    answer("7141_one", &regs);
    dos_regs(&regs, 0x3C00);
    regs.dx = (WORD) one;
    dos_int(0x21, &regs);
    close_handle(failed(&regs) ? 0 : regs.ax);
    dos_regs(&regs, 0x716C);
    regs.bx = 2;
    regs.dx = 0x0012;
    regs.si = (WORD) two;
    dos_int(0x21, &regs);
    close_handle(failed(&regs) ? 0 : regs.ax);
    dos_regs(&regs, 0x7141);
    regs.dx = (WORD) wild;
    regs.si = 1;
    regs.cx = 0x0000;
    dos_int(0x21, &regs);
    answer("7141_wild", &regs);
    find_all("find_after_delete", 1);
}

/*
 * 71A6h for @p handle: what does not change from run to run, whether the
 * times are those @p like has, in 714Eh's find data; the file's index.
 */
static DWORD information(const char *tag, WORD handle, const BYTE *like)
{
    static BYTE known[52];
    DosRegs regs;
    int same = 1;
    int i;

    dos_regs(&regs, 0x71A6);
    regs.bx = handle;
    regs.dx = (WORD) known;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_dec("cf", failed(&regs));
    if (failed(&regs)) {
        dos_flush();
        return 0;
    }
    dos_hex("attr", dword_at(known), 8);
    dos_hex("high", dword_at(known + 32), 8);
    dos_hex("size", dword_at(known + 36), 8);
    dos_dec("links", dword_at(known + 40));
    dos_dec("serial", dword_at(known + 28) != 0);
    if (like != 0) {
        for (i = 4; i < 28; i++) {
            same = same && known[i] == like[i];
        }
        dos_dec("times", same);
    }
    dos_flush();

    return dword_at(known + 48);
}

/* The file's own, twice open, another's, and what has none. */
static void by_handle(void)
{
    static const char another[] = "C:\\D1\\KEYS.IN";
    WORD first = open_long("716c_first", 0x0001);
    WORD second = open_long("716c_second", 0x0001);
    DWORD index = information("71a6", first, find_data);
    DosRegs regs;
    DWORD of;

    of = information("71a6_second", second, find_data);
    dos_line("71a6_same");
    dos_dec("index", of == index);
    dos_flush();
    close_handle(second);
    dos_regs(&regs, 0x3D00);
    regs.dx = (WORD) another;
    dos_int(0x21, &regs);
    second = regs.ax;
    of = information("71a6_another", second, 0);
    dos_line("71a6_same");
    dos_dec("index", of == index);
    dos_flush();
    close_handle(second);
    close_handle(first);
    (void) information("71a6_closed", first, 0);
    (void) information("71a6_device", 1, 0);
    /* The closes dated its last access today. */
    dos_regs(&regs, 0x7143);
    regs.bx = 0x0005;
    regs.dx = (WORD) file_name;
    regs.di = 0x5B8A;
    dos_int(0x21, &regs);
}

int dos_main(void)
{
    static const char digits[] = "0123456789";
    WORD handle;
    DosRegs regs;

    dos_regs(&regs, 0x2A00);
    dos_int(0x21, &regs);
    today = (WORD) (((regs.cx - 1980) << 9) | ((regs.dx >> 8) << 5) | (regs.dx & 0xFF));
    call_path("3b_top", 0x3B00, top);
    volume();
    current("7147_start", 0x7147);
    call_path("7139", 0x7139, folder);
    call_path("713b", 0x713B, folder);
    current("7147_in", 0x7147);
    current("47_in", 0x4700);
    handle = open_long("716c_create", 0x0012);
    if (handle != 0) {
        dos_regs(&regs, 0x4000);
        regs.bx = handle;
        regs.cx = 10;
        regs.dx = (WORD) digits;
        dos_int(0x21, &regs);
        dos_regs(&regs, 0x4400);
        regs.bx = handle;
        dos_int(0x21, &regs);
        dos_line("4400_long");
        dos_hex("ax", regs.ax, 4);
        dos_hex("dx", regs.dx, 4);
        dos_dec("cf", failed(&regs));
        dos_flush();
    }
    close_handle(handle);
    close_handle(open_long("716c_open", 0x0001));
    close_handle(open_long("716c_new_exists", 0x0010));
    attributes();
    find_all("find_dos", 1);
    find_all("find_win", 0);
    by_handle();
    truename("7160_0", file_name, 0);
    truename("7160_1", file_name, 1);
    truename("7160_2", file_name, 2);
    renames();
    deletes();
    call_path("713b_back", 0x713B, base);
    call_path("713a", 0x713A, folder);
    dos_end(0);

    return 0;
}
