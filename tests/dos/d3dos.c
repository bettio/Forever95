/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D3DOS: DOS, the BIOS and the mouse driver called by a DPMI client. Calls
 * that take addresses, with buffers in conventional and in extended memory;
 * calls that answer one, beside what real mode was told; counts past 64 KB;
 * the disk transfer area; Ctrl+C and the critical error; and the ways to end.
 *
 *   /B:16 or /B:32   the client's width
 *   /P               also a mouse handler, waiting ten seconds for the mouse
 *   /M               the mouse alone
 *   /H               ends with all it holds: memory, vectors, a file, and the
 *                    virtual interrupt flag off
 *   /V               real mode alone: whether the vectors /H set are there
 *   /X:n             ends otherwise: 1 INT 20h, 2 INT 21h 00h, 3 INT 21h 4Ch
 *                    through 0300h
 */
#include "pm.h"

const char dos_name[] = "D3DOS";

#define BUFFER 512
#define LARGE 0x11000UL
#define NARROW 0xF000UL
#define ADDRESSES 9

typedef struct
{
    const char *what;
    WORD ax;
    BYTE dl;
    /* Where the address comes back: DS or ES, and BX or SI. */
    BYTE in_ds;
    BYTE in_si;
    WORD segment;
    WORD offset;
} Address;

static Address addresses[ADDRESSES] = {
    {"1b", 0x1B00, 0, 1, 0, 0, 0},   {"1c", 0x1C00, 3, 1, 0, 0, 0},
    {"1f", 0x1F00, 0, 1, 0, 0, 0},   {"32", 0x3200, 3, 1, 0, 0, 0},
    {"34", 0x3400, 0, 0, 0, 0, 0},   {"52", 0x5200, 0, 0, 0, 0, 0},
    {"5d06", 0x5D06, 0, 1, 1, 0, 0}, {"6300", 0x6300, 0, 1, 1, 0, 0},
    {"2f", 0x2F00, 0, 0, 0, 0, 0}};

extern void c24_16(void);
extern void c24_32(void);
extern void mouse_16(void);
extern void mouse_32(void);

static char file_name[] = "D3DOS.TMP";
static char own_name[] = "D3DOS.EXE";
static char no_disk[] = "A:\\NOFILE";
static char any_on_a[] = "A:\\*.*";
static BYTE buffer[BUFFER];
static BYTE before[BUFFER];
static WORD far_selector;
static DWORD far_handle;

static int failed(const PmRegs *regs)
{
    return (regs->flags & DOS_CARRY) != 0;
}

static void clear(BYTE *at, BYTE with)
{
    WORD i;

    for (i = 0; i < BUFFER; i++) {
        at[i] = with;
    }
}

static WORD same_bytes(WORD count)
{
    WORD same = 0;
    WORD i;

    for (i = 0; i < count; i++) {
        if (buffer[i] == before[i]) {
            same++;
        }
    }

    return same;
}

/* INT 21h and its line. */
static int dos21(const char *what, PmRegs *regs)
{
    pm_int(0x21, regs);
    dos_line("int21");
    dos_text("of", what);
    dos_dec("cf", failed(regs));
    dos_hex("ax", (WORD) regs->eax, 4);
    dos_flush();

    return !failed(regs);
}

static void real_addresses(void)
{
    int i;

    for (i = 0; i < ADDRESSES; i++) {
        DosRegs regs;

        dos_regs(&regs, addresses[i].ax);
        regs.dx = addresses[i].dl;
        dos_int(0x21, &regs);
        addresses[i].segment = addresses[i].in_ds ? regs.ds : regs.es;
        addresses[i].offset = addresses[i].in_si ? regs.si : regs.bx;
    }
}

/* A selector over the same memory, the bare real-mode segment, or neither. */
static void protected_addresses(void)
{
    int i;

    for (i = 0; i < ADDRESSES; i++) {
        PmRegs regs;
        WORD selector;
        DWORD offset;

        pm_regs(&regs, addresses[i].ax);
        regs.edx = addresses[i].dl;
        pm_int(0x21, &regs);
        selector = addresses[i].in_ds ? regs.ds : regs.es;
        offset = addresses[i].in_si ? regs.esi : regs.ebx;
        dos_line("address");
        dos_text("of", addresses[i].what);
        dos_dec("is_segment", selector == addresses[i].segment);
        dos_dec("unchanged", selector == dos_ds());
        dos_dec("readable", pm_verr(selector));
        dos_dec("same_place", pm_verr(selector)
                                  && pm_base(selector) == (DWORD) addresses[i].segment << 4);
        dos_dec("same_offset", (WORD) offset == addresses[i].offset);
        dos_dec("same_linear", pm_verr(selector)
                                   && pm_base(selector) + (pm_bits == 32 ? offset : (WORD) offset)
                                          == ((DWORD) addresses[i].segment << 4) + addresses[i].offset);
        dos_hex("offset_high", offset >> 16, 4);
        dos_flush();
    }
}

/* The calls that fill a buffer, in real mode and then here: how much of it is the same. */
static void buffers(int protected)
{
    static const WORD calls[] = {0x4700, 0x3800, 0x6501, 0x6000, 0x7147, 0x7160, 0x71A0};
    static const char *names[] = {"47", "3800", "6501", "60", "7147", "7160", "71a0"};
    static BYTE kept[7][64];
    static char root[] = "C:\\";
    int i;
    WORD k;

    for (i = 0; i < 7; i++) {
        PmRegs regs;

        clear(buffer, 0xEE);
        pm_regs(&regs, calls[i]);
        switch (i) {
            case 0:
            case 4:
                regs.esi = (WORD) buffer;
                break;
            case 1:
                regs.edx = (WORD) buffer;
                break;
            case 2:
                regs.ebx = 0xFFFF;
                regs.ecx = 41;
                regs.edx = 0xFFFF;
                regs.edi = (WORD) buffer;
                break;
            case 3:
            case 5:
                regs.esi = (WORD) own_name;
                regs.edi = (WORD) buffer;
                break;
            default:
                regs.edx = (WORD) root;
                regs.edi = (WORD) buffer;
                regs.ecx = 64;
                break;
        }
        pm_int(0x21, &regs);
        if (!protected) {
            for (k = 0; k < 64; k++) {
                kept[i][k] = buffer[k];
            }
            continue;
        }
        for (k = 0; k < 64; k++) {
            before[k] = kept[i][k];
        }
        dos_line("buffer");
        dos_text("of", names[i]);
        dos_dec("cf", failed(&regs));
        dos_hex("ax", (WORD) regs.eax, 4);
        dos_dec("same_of_64", same_bytes(64));
        dos_flush();
    }
}

/* A selector over a block of extended memory, for buffers no real-mode segment reaches. */
static int far_memory(DWORD size)
{
    PmRegs regs;
    DWORD address;

    pm_regs(&regs, 0);
    regs.ebx = (WORD) (size >> 16);
    regs.ecx = (WORD) size;
    if (pm_dpmi(0x0501, &regs)) {
        return 0;
    }
    address = ((DWORD) (WORD) regs.ebx << 16) | (WORD) regs.ecx;
    far_handle = ((DWORD) (WORD) regs.esi << 16) | (WORD) regs.edi;
    pm_regs(&regs, 0);
    regs.ecx = 1;
    if (pm_dpmi(0x0000, &regs)) {
        return 0;
    }
    far_selector = (WORD) regs.eax;
    pm_regs(&regs, 0);
    regs.ebx = far_selector;
    regs.ecx = (WORD) (address >> 16);
    regs.edx = (WORD) address;
    pm_dpmi(0x0007, &regs);
    pm_regs(&regs, 0);
    regs.ebx = far_selector;
    regs.ecx = (WORD) ((size - 1) >> 16);
    regs.edx = (WORD) (size - 1);

    return !pm_dpmi(0x0008, &regs);
}

/* A file written and read back whole in one call each, from and to extended memory. */
static void large_file(void)
{
    DWORD size = pm_bits == 32 ? LARGE : NARROW;
    DWORD wrong = 0;
    DWORD i;
    PmRegs regs;
    WORD file;

    for (i = 0; i < size; i += 4) {
        pm_poked(far_selector, i, i ^ 0xA5000000UL);
    }
    pm_regs(&regs, 0x3C00);
    regs.edx = (WORD) file_name;
    if (!dos21("3c", &regs)) {
        return;
    }
    file = (WORD) regs.eax;
    pm_regs(&regs, 0x4000);
    regs.ebx = file;
    regs.ecx = size;
    regs.ds = far_selector;
    pm_int(0x21, &regs);
    dos_line("write");
    dos_hex("ecx", size, 8);
    dos_dec("cf", failed(&regs));
    dos_hex("eax", regs.eax, 8);
    dos_flush();
    for (i = 0; i < size; i += 4) {
        pm_poked(far_selector, i, 0);
    }
    pm_regs(&regs, 0x4200);
    regs.ebx = file;
    dos21("4200", &regs);
    pm_regs(&regs, 0x3F00);
    regs.ebx = file;
    regs.ecx = size;
    regs.ds = far_selector;
    pm_int(0x21, &regs);
    dos_line("read");
    dos_hex("ecx", size, 8);
    dos_dec("cf", failed(&regs));
    dos_hex("eax", regs.eax, 8);
    dos_flush();
    for (i = 0; i < size; i += 4) {
        if (pm_peekd(far_selector, i) != (i ^ 0xA5000000UL)) {
            wrong++;
        }
    }
    dos_line("read_back");
    dos_hex("wrong", wrong, 8);
    dos_flush();
    pm_regs(&regs, 0x4202);
    regs.ebx = file;
    pm_int(0x21, &regs);
    dos_line("length");
    dos_dec("cf", failed(&regs));
    dos_hex("dx", (WORD) regs.edx, 4);
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_hex("edx_high", regs.edx >> 16, 4);
    dos_flush();
    pm_regs(&regs, 0x3E00);
    regs.ebx = file;
    dos21("3e", &regs);
}

/* The disk transfer area moved to extended memory, and a name given from there. */
static void transfer_area(void)
{
    PmRegs regs;
    WORD i;

    pm_regs(&regs, 0x1A00);
    regs.ds = far_selector;
    regs.edx = 0x100;
    pm_int(0x21, &regs);
    pm_regs(&regs, 0x2F00);
    pm_int(0x21, &regs);
    dos_line("dta");
    dos_dec("selector_same", regs.es == far_selector);
    dos_hex("ebx", regs.ebx, 8);
    dos_flush();
    for (i = 0; i < sizeof(own_name); i++) {
        pm_poke(far_selector, i, own_name[i]);
        pm_poke(far_selector, 0x100UL + 0x1E + i, 0);
    }
    pm_regs(&regs, 0x4E00);
    regs.ds = far_selector;
    regs.edx = 0;
    pm_int(0x21, &regs);
    for (i = 0; i < 13; i++) {
        buffer[i] = pm_peek(far_selector, 0x100UL + 0x1E + i);
    }
    buffer[13] = 0;
    dos_line("find");
    dos_dec("cf", failed(&regs));
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_text("name", (const char *) buffer);
    dos_flush();
    pm_regs(&regs, 0x4F00);
    dos21("4f", &regs);
    pm_regs(&regs, 0x1A00);
    regs.ds = pm_psp;
    regs.edx = 0x80;
    pm_int(0x21, &regs);
}

/* Calls of other shapes: a second pointer, the PSP by selector, registers wider than DOS's. */
static void others(void)
{
    static char renamed[] = "D3DOS2.TMP";
    PmRegs regs;

    pm_regs(&regs, 0x5600);
    regs.edx = (WORD) file_name;
    regs.edi = (WORD) renamed;
    dos21("56", &regs);
    pm_regs(&regs, 0x4300);
    regs.edx = (WORD) renamed;
    dos21("4300", &regs);
    pm_regs(&regs, 0x6C00);
    regs.ebx = 0;
    regs.edx = 1;
    regs.esi = (WORD) renamed;
    if (dos21("6c", &regs)) {
        WORD file = (WORD) regs.eax;

        pm_regs(&regs, 0x5700);
        regs.ebx = file;
        dos21("5700", &regs);
        pm_regs(&regs, 0x4400);
        regs.ebx = file;
        dos21("4400", &regs);
        pm_regs(&regs, 0x3E00);
        regs.ebx = file;
        pm_int(0x21, &regs);
    }
    pm_regs(&regs, 0x4100);
    regs.edx = (WORD) renamed;
    dos21("41", &regs);
    pm_regs(&regs, 0x3D00);
    regs.edx = (WORD) renamed;
    dos21("3d_missing", &regs);
    pm_regs(&regs, 0x5000);
    regs.ebx = pm_psp;
    pm_int(0x21, &regs);
    pm_regs(&regs, 0x6200);
    pm_int(0x21, &regs);
    dos_line("psp_after_50");
    dos_dec("same", (WORD) regs.ebx == pm_psp);
    dos_flush();
    pm_regs(&regs, 0);
    regs.eax = 0xE1E23000UL;
    regs.ebx = 0xF1F2F3F4UL;
    regs.ecx = 0xC1C2C3C4UL;
    regs.edx = 0xD1D2D3D4UL;
    regs.esi = 0x51525354UL;
    regs.edi = 0x61626364UL;
    regs.ebp = 0x71727374UL;
    pm_int(0x21, &regs);
    pm_show("wide_30", &regs);
}

static void bios(void)
{
    static const char text[] = "D3";
    PmRegs regs;
    WORD row_column = 0x1800;
    WORD i;
    WORD changed;

    /* 13h with a string in extended memory, read back by 08h. */
    pm_poke(far_selector, 0, text[0]);
    pm_poke(far_selector, 1, text[1]);
    pm_regs(&regs, 0x1300);
    regs.ebx = 0x0007;
    regs.ecx = 2;
    regs.edx = row_column;
    regs.es = far_selector;
    regs.ebp = 0;
    pm_int(0x10, &regs);
    pm_regs(&regs, 0x0300);
    pm_int(0x10, &regs);
    i = (WORD) regs.edx;
    pm_regs(&regs, 0x0200);
    regs.edx = row_column;
    pm_int(0x10, &regs);
    pm_regs(&regs, 0x0800);
    pm_int(0x10, &regs);
    dos_line("int10_13");
    dos_hex("read_back", (WORD) regs.eax, 4);
    dos_flush();
    pm_regs(&regs, 0x0200);
    regs.edx = i;
    pm_int(0x10, &regs);
    for (i = 0; i < 2; i++) {
        WORD k;

        clear(buffer, 0xEE);
        pm_regs(&regs, i == 0 ? 0x1B00 : 0x4F00);
        regs.edi = (WORD) buffer;
        pm_int(0x10, &regs);
        changed = 0;
        for (k = 0; k < BUFFER; k++) {
            if (buffer[k] != 0xEE) {
                changed++;
            }
        }
        dos_line("int10_buffer");
        dos_text("of", i == 0 ? "1b" : "4f00");
        dos_hex("ax", (WORD) regs.eax, 4);
        dos_dec("written", changed != 0);
        dos_bytes("first", dos_ds(), (WORD) buffer, 8);
        dos_flush();
    }
    pm_regs(&regs, 0x1130);
    regs.ebx = 0x0600;
    pm_int(0x10, &regs);
    dos_line("int10_1130");
    dos_dec("unchanged", regs.es == dos_ds());
    dos_dec("readable", pm_verr(regs.es));
    dos_hex("cx", (WORD) regs.ecx, 4);
    dos_flush();
    pm_regs(&regs, 0x0000);
    pm_int(0x1A, &regs);
    dos_line("int1a_00");
    dos_dec("near_count", (WORD) ((WORD) dos_ticks() - (WORD) regs.edx) < 4);
    dos_flush();
}

/* A handler's frame: its registers, and whose stack it ran on. */
static void show_handler(const char *what, const PmFrame *frame)
{
    dos_line("handler");
    dos_text("of", what);
    dos_hex("ax", (WORD) frame->eax, 4);
    dos_hex("di", (WORD) frame->edi, 4);
    dos_dec("own_ss", frame->ss == pm_ss());
    dos_hex("vif", frame->interrupts, 4);
    dos_dec("ds_ours", frame->ds == dos_ds());
    dos_dec("es_ours", frame->es == dos_ds());
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_handler");
        dos_text("of", what);
        dos_hex("ebp", frame->ebp, 8);
        dos_hex("esi", frame->esi, 8);
        dos_hex("ds", frame->ds, 4);
        dos_hex("es", frame->es, 4);
        dos_hex("ss", frame->ss, 4);
        dos_hex("esp", frame->esp, 8);
        dos_flush();
        dos_line("raw_handler_stack");
        dos_text("of", what);
        dos_bytes("stack", dos_ds(), (WORD) frame->stack, 32);
        dos_flush();
    }
}

static void put_vector(BYTE vector, WORD selector, DWORD offset, PmRegs *old)
{
    PmRegs regs;

    if (old != 0) {
        pm_regs(old, 0);
        old->ebx = vector;
        pm_dpmi(0x0204, old);
    }
    pm_regs(&regs, 0);
    regs.ebx = vector;
    regs.ecx = selector;
    regs.edx = offset;
    pm_dpmi(0x0205, &regs);
}

/* A call on drive A:, which holds no disk: whether DOS asks the program's INT 24h, which says fail. */
static void critical(const char *what, WORD function, const char *path)
{
    WORD from = pm_frame_next;
    PmRegs regs;

    dos_line("critical_starts");
    dos_text("of", what);
    dos_flush();
    dos_commit();
    pm_regs(&regs, function);
    regs.edx = path != 0 ? (WORD) path : 1;
    pm_int(0x21, &regs);
    dos_line("critical");
    dos_text("of", what);
    dos_dec("handled", (WORD) (pm_frame_next - from));
    dos_dec("cf", failed(&regs));
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_flush();
    if (pm_frame_next != from) {
        show_handler(what, &pm_frames[from & (PM_FRAMES - 1)]);
    }
}

/* Ctrl+C found by 0Bh, and a drive with no disk: DOS's own two calls to the program. */
static void dos_calls_back(void)
{
    PmRegs old;
    PmRegs regs;
    WORD from = pm_frame_next;

    pm_code_word(PM_CODE(pm_h_id), 0x23);
    put_vector(0x23, dos_cs(), PM_CODE(pm_h_iret), &old);
    pm_regs(&regs, 0x0500);
    regs.ecx = 0x2E03;
    pm_int(0x16, &regs);
    dos_line("ctrl_c_starts");
    dos_flush();
    dos_commit();
    pm_regs(&regs, 0x0B00);
    pm_int(0x21, &regs);
    put_vector(0x23, (WORD) old.ecx, old.edx, 0);
    dos_line("ctrl_c");
    dos_dec("handled", (WORD) (pm_frame_next - from));
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_flush();
    if (pm_frame_next != from) {
        show_handler("ctrl_c", &pm_frames[from & (PM_FRAMES - 1)]);
    }
    /* Whatever is left of it is read away. */
    pm_regs(&regs, 0x0C00);
    pm_int(0x21, &regs);
    put_vector(0x24, dos_cs(), pm_bits == 32 ? PM_CODE(c24_32) : PM_CODE(c24_16), &old);
    critical("4300", 0x4300, no_disk);
    critical("3d00", 0x3D00, no_disk);
    critical("4e00", 0x4E00, any_on_a);
    critical("3600", 0x3600, 0);
    put_vector(0x24, (WORD) old.ecx, old.edx, 0);
}

/* Said at once, where the kit keeps its lines for the end: what a test that moves the mouse waits for. */
static void say_ready(void)
{
    static const char ready[] = "D3DOS:ready\r\n";
    PmRegs regs;

    pm_regs(&regs, 0x4000);
    regs.ebx = 1;
    regs.ecx = sizeof(ready) - 1;
    regs.edx = (WORD) ready;
    pm_int(0x21, &regs);
}

static void mouse(int wait)
{
    static const WORD calls[] = {0x0000, 0x0003, 0x000B, 0x0015, 0x0024};
    PmRegs regs;
    WORD from;
    WORD size;
    WORD count;
    int i;

    for (i = 0; i < 5; i++) {
        pm_regs(&regs, calls[i]);
        pm_int(0x33, &regs);
        dos_line("mouse");
        dos_hex("fn", calls[i], 4);
        dos_hex("ax", (WORD) regs.eax, 4);
        dos_hex("bx", (WORD) regs.ebx, 4);
        dos_flush();
        if (calls[i] == 0x0000 && (WORD) regs.eax == 0) {
            return;
        }
        if (calls[i] == 0x0015) {
            size = (WORD) regs.ebx;
        }
    }
    clear(buffer, 0xEE);
    if (size <= BUFFER) {
        pm_regs(&regs, 0x0016);
        regs.edx = (WORD) buffer;
        pm_int(0x33, &regs);
        count = 0;
        for (i = 0; i < BUFFER; i++) {
            if (buffer[i] != 0xEE) {
                count++;
            }
        }
        dos_line("mouse_state");
        dos_dec("written", count != 0);
        dos_flush();
        if (count != 0) {
            pm_regs(&regs, 0x0017);
            regs.edx = (WORD) buffer;
            pm_int(0x33, &regs);
        }
    }
    if (!wait) {
        return;
    }
    from = pm_frame_next;
    pm_regs(&regs, 0x000C);
    regs.ecx = 0x007F;
    regs.es = dos_cs();
    regs.edx = pm_bits == 32 ? PM_CODE(mouse_32) : PM_CODE(mouse_16);
    pm_int(0x33, &regs);
    dos_line("mouse_waits");
    dos_flush();
    dos_commit();
    say_ready();
    for (i = 0; i < 182 && pm_frame_next == from; i++) {
        dos_wait(1);
    }
    pm_regs(&regs, 0x0000);
    pm_int(0x33, &regs);
    dos_line("mouse_handler");
    dos_dec("ran", pm_frame_next != from);
    dos_flush();
    if (pm_frame_next != from) {
        show_handler("mouse", &pm_frames[from & (PM_FRAMES - 1)]);
    }
}

/* Everything a careless program leaves: real mode's vector 62h, ours in 63h, memory, a file. */
static void hold(void)
{
    PmRegs regs;

    pm_regs(&regs, 0);
    regs.ebx = 0x62;
    regs.ecx = 0x1234;
    regs.edx = 0x5678;
    pm_dpmi(0x0201, &regs);
    put_vector(0x63, dos_cs(), PM_CODE(pm_h_iret), 0);
    pm_regs(&regs, 0x2562);
    regs.edx = PM_CODE(pm_h_iret);
    regs.ds = dos_cs();
    pm_int(0x21, &regs);
    pm_regs(&regs, 0);
    regs.ebx = 0x100;
    pm_dpmi(0x0100, &regs);
    pm_regs(&regs, 0x3C00);
    regs.edx = (WORD) file_name;
    pm_int(0x21, &regs);
    dos_line("holding");
    dos_flush();
    dos_end(0);
    dos_cli();
    pm_exit(5);
}

static void leave(char how)
{
    PmRegs regs;

    dos_line("leaving");
    dos_dec("by", how - '0');
    dos_flush();
    dos_end(0);
    if (how == '1') {
        pm_regs(&regs, 0);
        pm_int(0x20, &regs);
    } else if (how == '2') {
        pm_regs(&regs, 0);
        pm_int(0x21, &regs);
    } else if (how == '3') {
        PmReal call;
        WORD error;

        pm_real_regs(&call);
        call.eax = 0x4C06;
        pm_call_real(0x0300, 0x21, &call, &error);
    }
    pm_exit(7);
}

int dos_main(void)
{
    const char *how = dos_option('X');
    char way = how != 0 ? how[0] : '0';
    int holds = dos_flag('H');
    int waits = dos_flag('P');
    int alone = dos_flag('M');

    if (dos_flag('V')) {
        dos_line("vector_62");
        dos_dec("left", dos_peekw(0, 0x62 * 4) == 0x5678 && dos_peekw(0, 0x62 * 4 + 2) == 0x1234);
        dos_flush();
        dos_end(0);
        return 0;
    }
    if (!holds && !alone && way == '0') {
        real_addresses();
        buffers(0);
    }
    if (!pm_enter()) {
        dos_end(0);
        return 1;
    }
    if (holds) {
        hold();
    }
    if (way != '0') {
        leave(way);
    }
    if (alone) {
        mouse(waits);
        dos_end(0);
        pm_exit(0);
    }
    protected_addresses();
    buffers(1);
    dos_commit();
    if (far_memory(0x20000UL)) {
        large_file();
        others();
        transfer_area();
        bios();
    } else {
        dos_line("no_far_memory");
        dos_flush();
    }
    dos_commit();
    dos_calls_back();
    mouse(waits);
    dos_end(0);
    pm_exit(0);

    return 0;
}
