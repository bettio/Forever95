/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D3LE: a 32-bit DOS program under a DOS extender, with no C runtime: what a
 * program of the mid-1990s does with one. The registers and selectors it
 * starts with, a file of 100,000 bytes written and read in one call each,
 * 2 MB taken by INT 31h 0501h, the BIOS called through 0300h with a buffer
 * below 1 MB, and the timer hooked through DOS. Its exit code is 55.
 *
 *   /O:path   where its lines go, handle 1 when it is not there
 *   /T        without the lines tagged raw_
 */
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;

#define CARRY 1UL
#define FILE_BYTES 100000UL
#define BLOCK_BYTES 0x200000UL

typedef struct
{
    DWORD eax, ebx, ecx, edx, esi, edi, ebp;
    WORD ds, es;
    DWORD flags;
} LeRegs;

typedef struct
{
    DWORD eax, ebx, ecx, edx, esi, edi, ebp, esp, eflags;
    WORD cs, ds, es, fs, gs, ss;
} LeEntry;

typedef struct
{
    DWORD edi, esi, ebp, reserved, ebx, edx, ecx, eax;
    WORD flags, es, ds, fs, gs, ip, cs, sp, ss;
} LeReal;

extern LeEntry le_entry;
extern volatile DWORD le_count;
extern struct
{
    DWORD offset;
    WORD selector;
    WORD unused;
} le_old;
#pragma aux le_entry "le_entry_"
#pragma aux le_count "le_count_"
#pragma aux le_old "le_old_"
void le_int(int vector, LeRegs *regs);
DWORD le_lar(DWORD selector);
DWORD le_lsl(DWORD selector);
BYTE le_peek(DWORD selector, DWORD offset);
extern void le_tick(void);

static char line[200];
static int used;
static DWORD output = 1;
static int with_raw = 1;
static char output_path[128];
static char file_name[] = "D3LE.TMP";
static BYTE data[FILE_BYTES];
static LeReal real;

static void regs_for(LeRegs *regs, DWORD eax)
{
    regs->eax = eax;
    regs->ebx = 0;
    regs->ecx = 0;
    regs->edx = 0;
    regs->esi = 0;
    regs->edi = 0;
    regs->ebp = 0;
    regs->ds = le_entry.ds;
    regs->es = le_entry.ds;
    regs->flags = 0;
}

static void put(char c)
{
    if (used < (int) sizeof(line)) {
        line[used++] = c;
    }
}

static void text(const char *s)
{
    while (*s != '\0') {
        put(*s++);
    }
}

static void hex(const char *key, DWORD value, int digits)
{
    put('|');
    text(key);
    put('=');
    while (digits-- > 0) {
        put("0123456789ABCDEF"[(value >> (digits * 4)) & 15]);
    }
}

static void begin(const char *tag)
{
    used = 0;
    text("D3LE:");
    text(tag);
}

static void end_line(void)
{
    LeRegs regs;

    put('\r');
    put('\n');
    regs_for(&regs, 0x4000);
    regs.ebx = output;
    regs.ecx = (DWORD) used;
    regs.edx = (DWORD) line;
    le_int(0x21, &regs);
}

/* The command tail, through the PSP's selector: ES at the start. */
static void read_tail(void)
{
    DWORD psp = le_entry.es;
    int length = le_peek(psp, 0x80);
    int i;
    int k = 0;

    for (i = 0; i + 1 < length; i++) {
        if (le_peek(psp, 0x81 + i) != '/') {
            continue;
        }
        if ((le_peek(psp, 0x82 + i) & 0x5F) == 'T') {
            with_raw = 0;
        }
        if ((le_peek(psp, 0x82 + i) & 0x5F) == 'O') {
            for (i += 3; i < length && k < 127 && le_peek(psp, 0x81 + i) > ' '; i++) {
                output_path[k++] = (char) le_peek(psp, 0x81 + i);
            }
        }
    }
}

static void selector(const char *name, WORD value, DWORD base_less)
{
    LeRegs regs;
    DWORD lar = le_lar(value);

    regs_for(&regs, 0x0006);
    regs.ebx = value;
    le_int(0x31, &regs);
    begin("selector|of=");
    text(name);
    hex("null", (value & 0xFFFC) == 0, 1);
    if ((value & 0xFFFC) != 0) {
        hex("rights", (lar >> 8) & 0xC0FF, 4);
        hex("limit", le_lsl(value), 8);
        hex("cf", regs.flags & CARRY, 1);
        hex("base", ((regs.ecx << 16) | (regs.edx & 0xFFFF)) - base_less, 8);
    }
    end_line();
}

static void entry(void)
{
    begin("entry");
    hex("ds_is_ss", le_entry.ds == le_entry.ss, 1);
    hex("esp_aligned", (le_entry.esp & 3) == 0, 1);
    end_line();
    selector("cs", le_entry.cs, 0);
    selector("ds", le_entry.ds, 0);
    selector("fs", le_entry.fs, 0);
    selector("gs", le_entry.gs, 0);
    if (with_raw) {
        begin("raw_entry");
        hex("eax", le_entry.eax, 8);
        hex("ebx", le_entry.ebx, 8);
        hex("ecx", le_entry.ecx, 8);
        hex("edx", le_entry.edx, 8);
        hex("esi", le_entry.esi, 8);
        hex("edi", le_entry.edi, 8);
        end_line();
        begin("raw_entry_2");
        hex("ebp", le_entry.ebp, 8);
        hex("esp", le_entry.esp, 8);
        hex("cs", le_entry.cs, 4);
        hex("ds", le_entry.ds, 4);
        hex("es", le_entry.es, 4);
        hex("fs", le_entry.fs, 4);
        hex("gs", le_entry.gs, 4);
        end_line();
        selector("raw_es", le_entry.es, 0);
    }
}

static void host(void)
{
    LeRegs regs;

    regs_for(&regs, 0x0400);
    le_int(0x31, &regs);
    begin("dpmi_0400");
    hex("cf", regs.flags & CARRY, 1);
    hex("ax", regs.eax & 0xFFFF, 4);
    hex("bx", regs.ebx & 0xFFFF, 4);
    hex("cl", regs.ecx & 0xFF, 2);
    end_line();
    regs_for(&regs, 0x3000);
    le_int(0x21, &regs);
    begin("dos_30");
    hex("ax", regs.eax & 0xFFFF, 4);
    end_line();
}

static void file(void)
{
    LeRegs regs;
    DWORD handle;
    DWORD wrong = 0;
    DWORD i;

    for (i = 0; i < FILE_BYTES; i++) {
        data[i] = (BYTE) (i * 13 + (i >> 8));
    }
    regs_for(&regs, 0x3C00);
    regs.edx = (DWORD) file_name;
    le_int(0x21, &regs);
    begin("create");
    hex("cf", regs.flags & CARRY, 1);
    end_line();
    if (regs.flags & CARRY) {
        return;
    }
    handle = regs.eax & 0xFFFF;
    regs_for(&regs, 0x4000);
    regs.ebx = handle;
    regs.ecx = FILE_BYTES;
    regs.edx = (DWORD) data;
    le_int(0x21, &regs);
    begin("write");
    hex("cf", regs.flags & CARRY, 1);
    hex("eax", regs.eax, 8);
    end_line();
    for (i = 0; i < FILE_BYTES; i++) {
        data[i] = 0;
    }
    regs_for(&regs, 0x4200);
    regs.ebx = handle;
    le_int(0x21, &regs);
    regs_for(&regs, 0x3F00);
    regs.ebx = handle;
    regs.ecx = FILE_BYTES;
    regs.edx = (DWORD) data;
    le_int(0x21, &regs);
    for (i = 0; i < FILE_BYTES; i++) {
        if (data[i] != (BYTE) (i * 13 + (i >> 8))) {
            wrong++;
        }
    }
    begin("read");
    hex("cf", regs.flags & CARRY, 1);
    hex("eax", regs.eax, 8);
    hex("wrong", wrong, 8);
    end_line();
    regs_for(&regs, 0x3E00);
    regs.ebx = handle;
    le_int(0x21, &regs);
    regs_for(&regs, 0x4100);
    regs.edx = (DWORD) file_name;
    le_int(0x21, &regs);
    begin("delete");
    hex("cf", regs.flags & CARRY, 1);
    end_line();
}

static void memory(void)
{
    LeRegs regs;
    DWORD *at;
    DWORD handle_high;
    DWORD handle_low;
    DWORD wrong = 0;
    DWORD i;

    regs_for(&regs, 0x0501);
    regs.ebx = BLOCK_BYTES >> 16;
    regs.ecx = BLOCK_BYTES & 0xFFFF;
    le_int(0x31, &regs);
    begin("block");
    hex("cf", regs.flags & CARRY, 1);
    end_line();
    if (regs.flags & CARRY) {
        return;
    }
    at = (DWORD *) (((regs.ebx & 0xFFFF) << 16) | (regs.ecx & 0xFFFF));
    handle_high = regs.esi & 0xFFFF;
    handle_low = regs.edi & 0xFFFF;
    for (i = 0; i < BLOCK_BYTES / 4; i += 64) {
        at[i] = i ^ 0x5A000000UL;
    }
    for (i = 0; i < BLOCK_BYTES / 4; i += 64) {
        if (at[i] != (i ^ 0x5A000000UL)) {
            wrong++;
        }
    }
    begin("block_used");
    hex("wrong", wrong, 8);
    end_line();
    regs_for(&regs, 0x0502);
    regs.esi = handle_high;
    regs.edi = handle_low;
    le_int(0x31, &regs);
    begin("block_free");
    hex("cf", regs.flags & CARRY, 1);
    end_line();
}

/* VESA's 4F00h through 0300h, its buffer below 1 MB by 0100h: the flat segment reaches it. */
static void bios(void)
{
    LeRegs regs;
    WORD segment;
    DWORD selector_of;
    const BYTE *low;

    regs_for(&regs, 0x0100);
    regs.ebx = 0x20;
    le_int(0x31, &regs);
    begin("dos_block");
    hex("cf", regs.flags & CARRY, 1);
    end_line();
    if (regs.flags & CARRY) {
        return;
    }
    segment = (WORD) regs.eax;
    selector_of = regs.edx & 0xFFFF;
    low = (const BYTE *) ((DWORD) segment << 4);
    real.eax = 0x4F00;
    real.es = segment;
    regs_for(&regs, 0x0300);
    regs.ebx = 0x10;
    regs.edi = (DWORD) &real;
    le_int(0x31, &regs);
    begin("vesa");
    hex("cf", regs.flags & CARRY, 1);
    hex("ax", real.eax & 0xFFFF, 4);
    hex("signature", low[0] == 'V' && low[1] == 'E' && low[2] == 'S' && low[3] == 'A', 1);
    end_line();
    regs_for(&regs, 0x0101);
    regs.edx = selector_of;
    le_int(0x31, &regs);
}

/* INT 8 taken through DOS's 35h and 25h, for five ticks of the BIOS's count at 46Ch. */
static void timer(void)
{
    volatile DWORD *ticks = (volatile DWORD *) 0x46C;
    LeRegs regs;
    DWORD from;
    DWORD bound = 200000000UL;

    regs_for(&regs, 0x3508);
    le_int(0x21, &regs);
    le_old.offset = regs.ebx;
    le_old.selector = regs.es;
    regs_for(&regs, 0x2508);
    regs.ds = le_entry.cs;
    regs.edx = (DWORD) le_tick;
    le_int(0x21, &regs);
    from = *ticks;
    while (*ticks - from < 5 && --bound != 0) {
    }
    regs_for(&regs, 0x2508);
    regs.ds = le_old.selector;
    regs.edx = le_old.offset;
    le_int(0x21, &regs);
    begin("timer");
    hex("clock", bound != 0, 1);
    hex("ran", le_count >= 4 && le_count <= 6, 1);
    end_line();
}

int le_main(void)
{
    LeRegs regs;

    read_tail();
    if (output_path[0] != '\0') {
        regs_for(&regs, 0x3C00);
        regs.edx = (DWORD) output_path;
        le_int(0x21, &regs);
        if (!(regs.flags & CARRY)) {
            output = regs.eax & 0xFFFF;
        }
    }
    entry();
    host();
    file();
    memory();
    bios();
    timer();
    begin("END|verdict=0");
    end_line();

    return 55;
}
