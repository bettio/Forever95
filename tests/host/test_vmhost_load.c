/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "dos.h"
#include "vmhost_fake.h"

static VmhostFake fake;

/* Q101DOSV's environment and path, as Windows 95 gave them to it. */
static const char environment[] = "TMP=C:\\WINDOWS\\TEMP\0"
                                  "TEMP=C:\\WINDOWS\\TEMP\0"
                                  "PROMPT=$p$g\0"
                                  "winbootdir=C:\\WINDOWS\0"
                                  "PATH=C:\\WINDOWS;C:\\WINDOWS\\COMMAND\0"
                                  "COMSPEC=C:\\WINDOWS\\COMMAND.COM\0"
                                  "windir=C:\\WINDOWS\0";
static const char path[] = "C:\\W1\\BIN\\Q101DOSV.EXE";

static const uint8_t hello_com[] = {0xB4, 0x09, 0xBA, 0x0C, 0x01, 0xCD, 0x21, 0xB8,
                                    0x07, 0x4C, 0xCD, 0x21, 'H',  'i',  '$'};

static uint8_t at_linear(uint32_t linear)
{
    return fake.memory[linear];
}

static uint16_t word_at(uint16_t segment, uint32_t offset)
{
    uint32_t linear = ((uint32_t) segment << 4) + offset;

    return (uint16_t) (fake.memory[linear] | (fake.memory[linear + 1] << 8));
}

static DosProgram program_of(const uint8_t *image, uint32_t size, bool mz, const char *tail)
{
    DosProgram program = {image, size, mz, tail, environment, path};

    return program;
}

/* The megabyte laid out as Windows 95's DOS box was (Q101DOSV), and a .COM in it. */
static void test_com(void)
{
    DosProgram program = program_of(hello_com, sizeof(hello_com), false, " w1arg");
    DosLoaded loaded;
    Vm vm;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("loaded", dos_load(&vm, &program, &loaded) == DosLoadOk);
    host_expect_u32("Q101DOSV's PSP", loaded.psp, 0x100E);
    host_expect_u32("INT 21h's vector: its stub's offset", word_at(0, 0x84), 0x42);
    host_expect_u32("and segment", word_at(0, 0x86), DOS_STUB_SEGMENT);
    host_expect_u32("the stub's HLT", at_linear(0xF0042), 0xF4);
    host_expect_u32("then IRET", at_linear(0xF0043), 0xCF);

    /* The strings end with an empty one: the literal's own terminator, at its end. */
    host_expect("the environment first",
                memcmp(&fake.memory[0x10010], environment, sizeof(environment)) == 0);
    host_expect_u32("ended by an empty string", at_linear(0x10010 + sizeof(environment) - 1), 0);
    host_expect_u32("then the count 1", word_at(0x1001, sizeof(environment)), 1);
    host_expect("then the program's path",
                strcmp((const char *) &fake.memory[0x10010 + sizeof(environment) + 2], path) == 0);
    host_expect_u32("its arena header", at_linear(0x10000), 'M');
    host_expect_u32("owned by the program", word_at(0x1000, 1), 0x100E);
    host_expect_u32("12 paragraphs", word_at(0x1000, 3), 12);

    host_expect_u32("INT 20h at PSP:0", word_at(0x100E, 0), 0x20CD);
    host_expect_u32("all memory a .COM's", word_at(0x100E, 2), DOS_MEMORY_TOP);
    host_expect_u32("Q101DOSV's parent", word_at(0x100E, 0x16), DOS_PARENT_PSP);
    host_expect_u32("handles 0 to 2 CON", word_at(0x100E, 0x18), 0x0101);
    host_expect_u32("the environment's segment", word_at(0x100E, 0x2C), DOS_ENVIRONMENT_SEGMENT);
    host_expect_u32("INT 21h; RETF at 50h", word_at(0x100E, 0x50), 0x21CD);
    host_expect_u32("the tail's count", at_linear(0x100E0 + 0x80), 6);
    host_expect("its text", memcmp(&fake.memory[0x100E0 + 0x81], " w1arg", 6) == 0);
    host_expect_u32("then CR", at_linear(0x100E0 + 0x87), 0x0D);
    host_expect_u32("the program's arena, the last", at_linear(0x100D0), 'Z');
    host_expect_u32("to the memory's top", word_at(0x100D, 3), DOS_MEMORY_TOP - 0x100E);
    host_expect_u32("the parent's INT 20h", word_at(DOS_PARENT_PSP, 0), 0x20CD);
    host_expect_u32("its own parent", word_at(DOS_PARENT_PSP, 0x16), DOS_PARENT_PSP);

    host_expect("the program at PSP:0100",
                memcmp(&fake.memory[0x100E0 + 0x100], hello_com, sizeof(hello_com)) == 0);
    host_expect_u32("a zero word at SP", word_at(0x100E, 0xFFFE), 0);
    host_expect_u32("CS", loaded.regs.cs, 0x100E);
    host_expect_u32("DS", loaded.regs.ds, 0x100E);
    host_expect_u32("SS", loaded.regs.ss, 0x100E);
    host_expect_u32("IP", loaded.regs.eip, 0x0100);
    host_expect_u32("SP", loaded.regs.esp, 0xFFFE);
    host_expect_u32("interrupts on", loaded.regs.eflags, 0x0202);
    host_expect_u32("CX 00FFh, as MS-DOS 7.10 left it", loaded.regs.ecx, 0x00FF);
    host_expect_u32("DX the PSP", loaded.regs.edx, 0x100E);
    host_expect_u32("SI the IP", loaded.regs.esi, 0x0100);
    host_expect_u32("DI the SP", loaded.regs.edi, 0xFFFE);
    host_expect_u32("BP 0912h", loaded.regs.ebp, 0x0912);
    host_expect_u32("DOS's version at PSP:40h", word_at(0x100E, 0x40), 0x0A07);
    host_expect("the program's name in its arena header",
                memcmp(&fake.memory[0x100D0 + 8], "Q101DOSV", 8) == 0);
}

/*
 * What the vectors hold, eight a string, as Windows 95's do in D1BIOS's dump:
 * '.' a handler, which is the host's stub here, 'u' the IRET that those nobody
 * serves share, '0' nothing.
 */
static const char *const vector_rows[32] = {
    /* clang-format off */
    "......uu", "........", "........", ".....u..",
    "........", "...uuuu.", "..u.uuuu", "uuuuuuuu",
    "..u.uuuu", "uuu.uuu.", "uuuuuuuu", "uuuu.uuu",
    "0000000.", "uuuuuuuu", "........", "u0uuuuuu",
    "uuuuuuuu", "uuuuuuuu", "uuuuuuuu", "uuuuuuuu",
    "uuuuuuuu", "uuuuuuuu", "uuuuuuuu", "uuuuuuuu",
    "uuuuuuuu", "uuuuuuuu", "uuuuuuuu", "uuuuuuuu",
    "uuuuuuuu", "uuuuuuuu", "uuuuuuuu", "uuuuuuuu",
    /* clang-format on */
};

static void test_vectors_laid(void)
{
    DosProgram program = program_of(hello_com, sizeof(hello_com), false, "");
    DosLoaded loaded;
    Vm vm;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("loaded", dos_load(&vm, &program, &loaded) == DosLoadOk);
    for (uint32_t vector = 0; vector < 256; vector++) {
        char kind = vector_rows[vector / 8][vector % 8];
        uint16_t segment = kind == '0' ? 0 : DOS_STUB_SEGMENT;
        uint32_t offset = kind == '0' ? 0 : kind == 'u' ? 0xFF53 : vector * 2;

        host_expect_u32("a vector's offset", word_at(0, vector * 4), offset);
        host_expect_u32("its segment", word_at(0, vector * 4 + 2), segment);
    }
    host_expect_u32("an IRET at the shared one", at_linear(0xFFF53), 0xCF);
}

static void test_com_too_big(void)
{
    static uint8_t big[0xFF01];
    DosProgram program = program_of(big, sizeof(big), false, "");
    DosLoaded loaded;
    Vm vm;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("FF01h bytes refused", dos_load(&vm, &program, &loaded) == DosLoadTooBig);
}

static uint8_t mz[0x200];

static void put(uint32_t at, uint16_t value)
{
    mz[at] = (uint8_t) (value & 0xFFU);
    mz[at + 1] = (uint8_t) (value >> 8);
}

/*
 * HELLO.EXE's shape: two paragraphs of header with one relocation, a code
 * paragraph whose second word names the data's paragraph, the data, a stack
 * paragraph; @p maximum paragraphs wanted past it.
 */
static uint32_t make_mz(uint16_t maximum)
{
    memset(mz, 0, sizeof(mz));
    mz[0] = 'M';
    mz[1] = 'Z';
    put(0x02, 0x60);
    put(0x04, 1);
    put(0x06, 1);
    put(0x08, 2);
    put(0x0A, 0);
    put(0x0C, maximum);
    put(0x0E, 3);
    put(0x10, 0x10);
    put(0x14, 0);
    put(0x16, 0);
    put(0x18, 0x1C);
    put(0x1C, 1);
    put(0x1E, 0);
    mz[0x20] = 0xB8;
    put(0x21, 2);
    memcpy(&mz[0x40], "Hi$", 3);

    return 0x60;
}

/* Loaded past the PSP, relocated, its registers from its header. */
static void test_mz(void)
{
    DosProgram program = program_of(mz, make_mz(0xFFFF), true, "");
    DosLoaded loaded;
    Vm vm;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("loaded", dos_load(&vm, &program, &loaded) == DosLoadOk);

    uint16_t load = (uint16_t) (loaded.psp + 0x10);

    host_expect_u32("the code at PSP+10h", at_linear((uint32_t) load * 16), 0xB8);
    host_expect_u32("the data's paragraph relocated", word_at(load, 1), load + 2);
    host_expect_u32("its message there", at_linear((uint32_t) (load + 2) * 16), 'H');
    host_expect_u32("CS", loaded.regs.cs, load);
    host_expect_u32("IP", loaded.regs.eip, 0);
    host_expect_u32("SS", loaded.regs.ss, load + 3);
    host_expect_u32("SP", loaded.regs.esp, 0x10);
    host_expect_u32("DS the PSP", loaded.regs.ds, loaded.psp);
    host_expect_u32("ES the PSP", loaded.regs.es, loaded.psp);
    host_expect_u32("all memory, as it asked", word_at(loaded.psp, 2), DOS_MEMORY_TOP);

    program = program_of(mz, make_mz(0x10), true, "");
    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("loaded smaller", dos_load(&vm, &program, &loaded) == DosLoadOk);
    load = (uint16_t) (loaded.psp + 0x10);
    host_expect_u32("its module and 10h more", word_at(loaded.psp, 2), load + 4 + 0x10);
    host_expect_u32("its arena not the last", at_linear((uint32_t) (loaded.psp - 1) * 16), 'M');
    host_expect_u32("the free one after it", at_linear((uint32_t) word_at(loaded.psp, 2) * 16),
                    'Z');
    host_expect_u32("free", word_at(word_at(loaded.psp, 2), 1), 0);
}

/* HELLO2X.EXE's header: CS and SS of FFF0h from the load segment wrap to the PSP (Q102RED). */
static void test_mz_wrap(void)
{
    DosProgram program = program_of(mz, make_mz(0xFFFF), true, "");
    DosLoaded loaded;
    Vm vm;

    put(0x0E, 0xFFF0);
    put(0x10, 0xFFFE);
    put(0x14, 0x0100);
    put(0x16, 0xFFF0);
    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("loaded", dos_load(&vm, &program, &loaded) == DosLoadOk);
    host_expect_u32("CS the PSP", loaded.regs.cs, loaded.psp);
    host_expect_u32("SS the PSP", loaded.regs.ss, loaded.psp);
    host_expect_u32("IP 100h", loaded.regs.eip, 0x0100);
}

static dos_load_error_t load_bad(void)
{
    DosProgram program = program_of(mz, 0x60, true, "");
    DosLoaded loaded;
    Vm vm;

    vmhost_fake_start(&vm, &fake, NULL, 0);

    return dos_load(&vm, &program, &loaded);
}

/* Headers that do not describe their file, and wants past the memory there is. */
static void test_mz_refused(void)
{
    make_mz(0xFFFF);
    put(0x04, 0);
    host_expect("no pages", load_bad() == DosLoadBadHeader);
    make_mz(0xFFFF);
    put(0x08, 7);
    host_expect("a header past its image", load_bad() == DosLoadBadHeader);
    make_mz(0xFFFF);
    put(0x18, 0x5E);
    host_expect("relocations past the file", load_bad() == DosLoadBadHeader);
    make_mz(0xFFFF);
    put(0x1C, 0x40);
    host_expect("a relocation past the module", load_bad() == DosLoadBadHeader);
    make_mz(0xFFFF);
    put(0x0A, 0xA000);
    host_expect("more than there is", load_bad() == DosLoadTooBig);
    make_mz(0xFFFF);
    mz[0] = 'Z';
    mz[1] = 'M';
    host_expect("ZM is DOS's too", load_bad() == DosLoadOk);
}

/* A file read a piece at a time, as a DOS file is: its largest read kept, one read able to fail. */
typedef struct
{
    const uint8_t *bytes;
    uint32_t size;
    uint32_t reads;
    uint32_t largest;
    uint32_t failing;
} PieceFile;

static bool read_pieces(void *context, uint32_t offset, uint8_t *bytes_out, uint32_t size)
{
    PieceFile *file = context;

    file->reads++;
    if (size > file->largest) {
        file->largest = size;
    }
    if (file->reads == file->failing || offset > file->size || size > file->size - offset) {
        return false;
    }
    memcpy(bytes_out, file->bytes + offset, size);

    return true;
}

static uint8_t big_mz[0x2600];

/*
 * An MZ larger than a piece: a header of two paragraphs with 70 relocations,
 * past a batch, each naming a word of the module that holds its own index.
 */
static uint32_t make_big_mz(void)
{
    memset(big_mz, 0, sizeof(big_mz));
    big_mz[0] = 'M';
    big_mz[1] = 'Z';
    big_mz[2] = 0x00;
    big_mz[3] = 0x00;
    big_mz[4] = sizeof(big_mz) / 512;
    big_mz[6] = 70;
    big_mz[8] = 0x14;
    big_mz[0x0C] = 0x10;
    big_mz[0x0E] = 0x02;
    big_mz[0x10] = 0x00;
    big_mz[0x11] = 0x02;
    big_mz[0x18] = 0x1C;
    for (uint32_t index = 0; index < 70; index++) {
        uint32_t at = 0x1C + index * 4U;
        uint32_t word = 0x140U + index * 0x80U;

        big_mz[at] = (uint8_t) (word & 0xFFU);
        big_mz[at + 1] = (uint8_t) (word >> 8);
        big_mz[0x140 + word] = (uint8_t) index;
    }
    big_mz[sizeof(big_mz) - 1] = 0xEE;

    return sizeof(big_mz);
}

/* A program loaded from a file in pieces, into a block of its own: as EXEC loads one. */
static void test_image_in_pieces(void)
{
    PieceFile file = {big_mz, make_big_mz(), 0, 0, 0};
    DosImage image = {read_pieces, &file, file.size};
    DosNeeds needs;
    GuestRegs regs;
    Vm vm;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("its needs read", dos_image_needs(&image, true, &needs) == DosLoadOk);
    host_expect_u32("its module's paragraphs", needs.image, (sizeof(big_mz) - 0x140U + 15U) / 16U);
    host_expect_u32("past it at most", needs.maximum, 0x10);

    uint16_t top = dos_image_top(&needs, true, 0x2000, 0x8000);

    host_expect_u32("its PSP, module and wish", top, 0x2010 + needs.image + 0x10);
    host_expect("loaded", dos_image_load(&vm, &image, true, 0x2000, top, &regs) == DosLoadOk);
    host_expect("no read past a piece", file.largest <= 0x1000);
    host_expect_u32("the module's last byte at its place",
                    at_linear(0x20100U + sizeof(big_mz) - 0x140U - 1U), 0xEE);
    host_expect_u32("the first relocation, the load segment added", word_at(0x2010, 0x140), 0x2010);
    host_expect_u32("the seventieth, past the first batch", word_at(0x2010, 0x140U + 69U * 0x80U),
                    (uint32_t) 0x2010 + 69U);
    host_expect_u32("SS from its header", regs.ss, 0x2012);
    host_expect_u32("SP from its header", regs.esp, 0x200);
    host_expect_u32("DS the PSP", regs.ds, 0x2000);
    host_expect_u32("CX 00FFh", regs.ecx, 0x00FF);
    host_expect_u32("DX the PSP", regs.edx, 0x2000);
    host_expect_u32("AX left to the FCBs", regs.eax, 0);

    file.reads = 0;
    file.failing = 2;
    host_expect("a read that fails",
                dos_image_load(&vm, &image, true, 0x2000, top, &regs) == DosLoadUnreadable);
}

/* What a program is given of a block: a .COM all of it, an MZ what it asks. */
static void test_image_top(void)
{
    DosNeeds com = {0x100, 0, 0};
    DosNeeds mz = {0x10, 0x20, 0x40};
    DosNeeds greedy = {0x10, 0x20, 0xFFFF};

    host_expect_u32("a .COM: all there is", dos_image_top(&com, false, 0x1000, 0x2000), 0x2000);
    host_expect_u32("one that fills it: no room for its stack's word",
                    dos_image_top(&com, false, 0x1000, 0x1110), 0);
    host_expect_u32("an MZ: what it asks past its module", dos_image_top(&mz, true, 0x1000, 0x2000),
                    0x1010 + 0x10 + 0x40);
    host_expect_u32("all there is, when it asks more", dos_image_top(&greedy, true, 0x1000, 0x2000),
                    0x2000);
    host_expect_u32("its minimum, when only that fits",
                    dos_image_top(&mz, true, 0x1000, 0x1010 + 0x30), 0x1010 + 0x30);
    host_expect_u32("nothing below its minimum", dos_image_top(&mz, true, 0x1000, 0x1010 + 0x2F),
                    0);
    host_expect_u32("nothing below its PSP's end", dos_image_top(&mz, true, 0x1000, 0x1008), 0);
}

/* A .COM in a block smaller than a segment: its stack starts at the block's top. */
static void test_com_small_block(void)
{
    PieceFile file = {hello_com, sizeof(hello_com), 0, 0, 0};
    DosImage image = {read_pieces, &file, file.size};
    GuestRegs regs;
    Vm vm;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("loaded", dos_image_load(&vm, &image, false, 0x3000, 0x3200, &regs) == DosLoadOk);
    host_expect_u32("SP at the block's last word", regs.esp, 0x1FFE);
    host_expect_u32("a zero word there", word_at(0x3000, 0x1FFE), 0);
    host_expect_u32("the image at 100h", at_linear(0x30100), 0xB4);
}

/* A PSP laid with a child's own fields, as EXEC lays one. */
static void test_psp_fields(void)
{
    static const uint8_t fcb[16] = {1, 'F', 'C', 'B', 'O', 'N', 'E', ' ', ' ', 'T', 'X', 'T'};
    DosPsp fields;
    Vm vm;

    memset(&fields, 0, sizeof(fields));
    fields.top = 0x8000;
    fields.parent = 0x1234;
    fields.environment = 0x2345;
    fields.terminate = 0x101E05ABU;
    fields.control_c = 0x101E0A15U;
    fields.critical = 0x101E0A25U;
    memset(fields.handles, 0xFF, sizeof(fields.handles));
    fields.handles[0] = 1;
    fields.handles[6] = 8;
    memcpy(fields.fcbs[0], fcb, sizeof(fcb));
    dos_psp_blank_fcb(fields.fcbs[1]);
    fields.tail[0] = 2;
    fields.tail[1] = ' ';
    fields.tail[2] = 'A';
    fields.tail[3] = 0x0D;
    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("laid", dos_psp_lay(&vm, 0x3000, &fields));
    host_expect_u32("its top", word_at(0x3000, 0x02), 0x8000);
    host_expect_u32("INT 22h's offset", word_at(0x3000, 0x0A), 0x05AB);
    host_expect_u32("and segment", word_at(0x3000, 0x0C), 0x101E);
    host_expect_u32("INT 23h's offset", word_at(0x3000, 0x0E), 0x0A15);
    host_expect_u32("INT 24h's offset", word_at(0x3000, 0x12), 0x0A25);
    host_expect_u32("its parent", word_at(0x3000, 0x16), 0x1234);
    host_expect_u32("a handle", at_linear(0x30000 + 0x18 + 6), 8);
    host_expect_u32("its environment", word_at(0x3000, 0x2C), 0x2345);
    host_expect_u32("its table where it is", word_at(0x3000, 0x36), 0x3000);
    host_expect("FCB 1 as given", memcmp(&fake.memory[0x30000 + 0x5C], fcb, sizeof(fcb)) == 0);
    host_expect_u32("FCB 2 blank", at_linear(0x30000 + 0x6D), ' ');
    host_expect_u32("the tail's count", at_linear(0x30000 + 0x80), 2);
    host_expect_u32("its CR", at_linear(0x30000 + 0x83), 0x0D);
}

void test_vmhost_load(void)
{
    test_com();
    test_vectors_laid();
    test_com_too_big();
    test_mz();
    test_mz_wrap();
    test_mz_refused();
    test_image_in_pieces();
    test_image_top();
    test_com_small_block();
    test_psp_fields();
}
