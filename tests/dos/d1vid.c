/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D1VID: INT 10h's text services and the VGA's ports as a DOS box gives
 * them. Mode 3, teletype rules, 09h, 0Ah and 13h, scrolls, pages, the
 * cursor's shape and place against the CRTC's registers, 3DAh, the
 * information calls, mode 1 and 83h, and video memory past the page, each
 * read back from video memory and the data area. Registers are shown as AX
 * to DX; what depends on the console a program starts in (the cursor's row)
 * is shown as how the BIOS and the CRTC agree. With /P:1 it stops at five
 * places, a marker in the corner, for the screen to be photographed.
 */
#include "kit.h"

const char dos_name[] = "D1VID";

#define VIDEO 0xB800U
#define BDA 0x40U
#define SHOT_WAIT 2184U

/* Whether two names are the same: no C runtime here. */
static int same(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

static void show(const char *tag, const DosRegs *regs)
{
    dos_line(tag);
    dos_hex("ax", regs->ax, 4);
    dos_hex("bx", regs->bx, 4);
    dos_hex("cx", regs->cx, 4);
    dos_hex("dx", regs->dx, 4);
    dos_flush();
}

static void bios(BYTE function, WORD ax_low, WORD bx, WORD cx, WORD dx, DosRegs *regs)
{
    dos_regs(regs, (WORD) ((function << 8) | ax_low));
    regs->bx = bx;
    regs->cx = cx;
    regs->dx = dx;
    dos_int(0x10, regs);
}

static void call(const char *tag, BYTE function, WORD ax_low, WORD bx, WORD cx, WORD dx)
{
    DosRegs regs;

    bios(function, ax_low, bx, cx, dx, &regs);
    show(tag, &regs);
}

/* Sixteen cells of row @p row from column @p column: character and attribute bytes. */
static void cells(const char *tag, WORD page_offset, WORD row, WORD column)
{
    dos_line(tag);
    dos_dec("r", row);
    dos_dec("c", column);
    dos_bytes("b", VIDEO, (WORD) (page_offset + (row * 80 + column) * 2), 32);
    dos_flush();
}

static void video_fields(const char *tag)
{
    dos_line(tag);
    dos_bytes("49", BDA, 0x49, 7);
    if (!same(tag, "bda_before")) {
        dos_bytes("50", BDA, 0x50, 16);
    }
    dos_flush();
    dos_line(tag);
    dos_bytes("60", BDA, 0x60, 8);
    dos_bytes("84", BDA, 0x84, 7);
    dos_flush();
}

static BYTE crtc(BYTE index)
{
    WORD port = dos_peekw(BDA, 0x63);

    dos_out(port, index);
    return dos_in((WORD) (port + 1));
}

static void cursor_registers(const char *tag)
{
    DosRegs regs;

    bios(0x03, 0, 0, 0, 0, &regs);
    dos_line(tag);
    dos_hex("bios_cx", regs.cx, 4);
    if (same(tag, "cursor_before")) {
        WORD at = (WORD) ((crtc(0x0E) << 8) | crtc(0x0F));

        dos_dec("crtc_is_bios", at == (WORD) ((regs.dx >> 8) * 80 + (regs.dx & 0xFF)));
        dos_hex("crtc0a", crtc(0x0A), 2);
        dos_hex("crtc0b", crtc(0x0B), 2);
        dos_flush();
        return;
    }
    dos_hex("bios_dx", regs.dx, 4);
    dos_hex("crtc0a", crtc(0x0A), 2);
    dos_hex("crtc0b", crtc(0x0B), 2);
    dos_hex("crtc0c", crtc(0x0C), 2);
    dos_hex("crtc0d", crtc(0x0D), 2);
    dos_hex("crtc0e", crtc(0x0E), 2);
    dos_hex("crtc0f", crtc(0x0F), 2);
    dos_flush();
}

static void put_at(WORD row, WORD column)
{
    DosRegs regs;

    bios(0x02, 0, 0, 0, (WORD) ((row << 8) | column), &regs);
}

static void teletype(const char *text)
{
    DosRegs regs;

    while (*text != '\0') {
        bios(0x0E, (BYTE) *text++, 0x0007, 0, 0, &regs);
    }
}

/* A marker in the corner, then a key or the wait's end, so the screen can be photographed. */
static void pause(const char *name)
{
    WORD i;
    WORD key;

    if (dos_option('P') == 0) {
        return;
    }
    for (i = 0; name[i] != '\0'; i++) {
        dos_pokew(VIDEO, (WORD) ((24 * 80 + 72 + i) * 2), (WORD) (0x7000U | (BYTE) name[i]));
    }
    key = dos_key(SHOT_WAIT);
    dos_line("pause");
    dos_text("name", name);
    dos_hex("key", key, 4);
    dos_flush();
}

static void mode3(void)
{
    call("0f_before", 0x0F, 0, 0, 0, 0);
    video_fields("bda_before");
    cursor_registers("cursor_before");
    call("00_mode3", 0x00, 0x03, 0, 0, 0);
    call("0f_mode3", 0x0F, 0, 0, 0, 0);
    video_fields("bda_mode3");
    cursor_registers("cursor_mode3");
    cells("cells_mode3", 0, 0, 0);
}

static void teletypes(void)
{
    put_at(0, 0);
    teletype("AB\r\nC\bD\aE\tF");
    cells("tt_row0", 0, 0, 0);
    cells("tt_row1", 0, 1, 0);
    cursor_registers("tt_cursor");
    put_at(2, 77);
    teletype("XYZW");
    cells("tt_wrap2", 0, 2, 72);
    cells("tt_wrap3", 0, 3, 0);
    cursor_registers("tt_wrap_cursor");
    /* A coloured cell under the cursor at the bottom, then a line feed to scroll. */
    put_at(24, 0);
    dos_pokew(VIDEO, (WORD) (24 * 80 * 2), 0x1E73U);
    teletype("s\n");
    cells("tt_scroll23", 0, 23, 0);
    cells("tt_scroll24", 0, 24, 0);
    cursor_registers("tt_scroll_cursor");
    pause("SHOT1");
}

static void writes(void)
{
    DosRegs regs;
    static const BYTE pairs[6] = {'p', 0x4F, 'q', 0x2E, 'r', 0x1A};
    static const char plain_text[] = "str";

    put_at(5, 10);
    call("09", 0x09, 'Q', 0x001F, 5, 0);
    cells("09_cells", 0, 5, 8);
    put_at(5, 78);
    call("09_wrap", 0x09, 'W', 0x002F, 5, 0);
    cells("09_wrap5", 0, 5, 72);
    cells("09_wrap6", 0, 6, 0);
    put_at(7, 10);
    call("0a", 0x0A, 'K', 0x0000, 3, 0);
    cells("0a_cells", 0, 7, 8);
    cursor_registers("0a_cursor");
    {
        WORD mode;

        for (mode = 0; mode < 4; mode++) {
            put_at(8, 0);
            dos_regs(&regs, (WORD) (0x1300 | mode));
            regs.bx = 0x003C;
            regs.cx = 3;
            regs.dx = (WORD) (((9 + mode) << 8) | 20);
            regs.es = dos_ds();
            regs.bp = mode >= 2 ? (WORD) pairs : (WORD) plain_text;
            dos_int(0x10, &regs);
            show("13", &regs);
            cells("13_cells", 0, (WORD) (9 + mode), 18);
            cursor_registers("13_cursor");
        }
    }
}

static void scrolls(void)
{
    WORD row;
    WORD column;

    for (row = 14; row < 19; row++) {
        for (column = 0; column < 30; column++) {
            dos_pokew(VIDEO, (WORD) ((row * 80 + column) * 2), (WORD) (0x0700U | ('a' + row - 14)));
        }
    }
    call("06_one", 0x06, 1, 0x1700, (WORD) ((14 << 8) | 10), (WORD) ((18 << 8) | 20));
    for (row = 14; row < 19; row++) {
        cells("06_cells", 0, row, 8);
    }
    call("07_two", 0x07, 2, 0x2700, (WORD) ((14 << 8) | 10), (WORD) ((18 << 8) | 20));
    for (row = 14; row < 19; row++) {
        cells("07_cells", 0, row, 8);
    }
    call("06_clear", 0x06, 0, 0x0700, (WORD) ((14 << 8) | 0), (WORD) ((18 << 8) | 29));
    cells("06_clear_cells", 0, 16, 0);
}

static void pages(void)
{
    DosRegs regs;

    call("05_page1", 0x05, 1, 0, 0, 0);
    video_fields("bda_page1");
    cursor_registers("cursor_page1");
    bios(0x02, 0, 0x0100, 0, 0x0305, &regs);
    bios(0x0E, 'P', 0x0107, 0, 0, &regs);
    cells("page1_cells", 0x1000, 3, 0);
    cells("page0_cells", 0, 3, 0);
    bios(0x03, 0, 0x0100, 0, 0, &regs);
    show("03_page1", &regs);
    call("05_page0", 0x05, 0, 0, 0, 0);
    video_fields("bda_page0");
}

static void shapes(void)
{
    call("01_67", 0x01, 0, 0, 0x0607, 0);
    cursor_registers("cursor_67");
    call("01_hidden", 0x01, 0, 0, 0x2000, 0);
    cursor_registers("cursor_hidden");
    call("01_block", 0x01, 0, 0, 0x000F, 0);
    cursor_registers("cursor_block");
    call("01_back", 0x01, 0, 0, 0x0D0E, 0);
    put_at(12, 40);
    cursor_registers("cursor_12_40");
    {
        WORD port = dos_peekw(BDA, 0x63);
        WORD place = 20 * 80 + 60;

        dos_out(port, 0x0E);
        dos_out((WORD) (port + 1), (BYTE) (place >> 8));
        dos_out(port, 0x0F);
        dos_out((WORD) (port + 1), (BYTE) place);
        cursor_registers("cursor_crtc_moved");
    }
}

/* 3DAh read 256 times: how often each bit is set, and how often bit 3 changes. */
static void status_port(void)
{
    WORD port = (WORD) (dos_peekw(BDA, 0x63) + 6);
    WORD i;
    WORD apart = 0;
    WORD changes = 0;
    BYTE last = dos_in(port);
    BYTE first = last;

    for (i = 0; i < 256; i++) {
        BYTE value = dos_in(port);

        apart += ((value & 1) != 0) != ((value & 8) != 0);
        changes += ((value ^ last) & 8) != 0;
        last = value;
    }
    dos_line("3da");
    dos_hex("port", port, 4);
    dos_hex("first", first, 2);
    dos_dec("together", apart == 0);
    dos_dec("toggling", changes >= 200);
    dos_flush();
}

static BYTE state[64];

static void information(void)
{
    DosRegs regs;
    WORD bh;

    call("0f", 0x0F, 0, 0, 0, 0);
    call("12_10", 0x12, 0, 0x0010, 0, 0);
    call("1a00", 0x1A, 0x00, 0, 0, 0);
    /* Its first four bytes are the address of a table in the card's ROM. */
    dos_regs(&regs, 0x1B00);
    regs.di = (WORD) state;
    dos_int(0x10, &regs);
    show("1b", &regs);
    dos_line("1b_state");
    dos_bytes("b", dos_ds(), (WORD) (state + 4), 28);
    dos_flush();
    dos_line("1b_state");
    dos_bytes("b", dos_ds(), (WORD) (state + 32), 32);
    dos_flush();
    for (bh = 0; bh < 8; bh++) {
        dos_regs(&regs, 0x1130);
        regs.bx = (WORD) (bh << 8);
        regs.es = 0;
        dos_int(0x10, &regs);
        dos_line("1130");
        dos_hex("bh", bh, 2);
        dos_hex("cx", regs.cx, 4);
        dos_hex("dx", regs.dx, 4);
        dos_hex("es", regs.es, 4);
        dos_flush();
    }
}

static void attribute_grid(void)
{
    WORD a;

    call("00_grid", 0x00, 0x03, 0, 0, 0);
    for (a = 0; a < 256; a++) {
        WORD row = (WORD) (4 + a / 16);
        WORD column = (WORD) ((a % 16) * 4);

        dos_pokew(VIDEO, (WORD) ((row * 80 + column) * 2), (WORD) ((a << 8) | 'A'));
        dos_pokew(VIDEO, (WORD) ((row * 80 + column + 1) * 2), (WORD) ((a << 8) | 'b'));
    }
    call("1003_blink", 0x10, 0x03, 0x0001, 0, 0);
    video_fields("bda_blink");
    pause("SHOT2");
    call("1003_bright", 0x10, 0x03, 0x0000, 0, 0);
    video_fields("bda_bright");
    pause("SHOT3");
}

static void code_page_sheet(void)
{
    WORD c;

    call("00_sheet", 0x00, 0x03, 0, 0, 0);
    for (c = 0; c < 256; c++) {
        WORD row = (WORD) (4 + c / 32);
        WORD column = (WORD) ((c % 32) * 2);

        dos_pokew(VIDEO, (WORD) ((row * 80 + column) * 2), (WORD) (0x0700U | c));
    }
    pause("SHOT4");
}

static void other_modes(void)
{
    DosRegs regs;

    call("00_mode1", 0x00, 0x01, 0, 0, 0);
    video_fields("bda_mode1");
    put_at(0, 0);
    teletype("FORTY COLUMNS");
    cells("mode1_cells", 0, 0, 0);
    pause("SHOT5");
    call("00_mode3_again", 0x00, 0x03, 0, 0, 0);
    teletype("kept?");
    bios(0x00, 0x83, 0, 0, 0, &regs);
    show("00_mode83", &regs);
    cells("mode83_cells", 0, 0, 0);
    video_fields("bda_mode83");
}

static void past_the_page(void)
{
    dos_line("past");
    dos_bytes("b800_0fa0", VIDEO, 0x0FA0, 8);
    dos_bytes("b800_7ff8", VIDEO, 0x7FF8, 8);
    dos_flush();
    dos_poke(VIDEO, 0x7FF0, 0x5A);
    dos_line("past_write");
    dos_hex("b800_7ff0", dos_peek(VIDEO, 0x7FF0), 2);
    dos_flush();
}

int dos_main(void)
{
    mode3();
    teletypes();
    writes();
    scrolls();
    pages();
    shapes();
    status_port();
    information();
    attribute_grid();
    code_page_sheet();
    other_modes();
    past_the_page();
    call("00_end", 0x00, 0x03, 0, 0, 0);
    dos_end(0);

    return 0;
}
