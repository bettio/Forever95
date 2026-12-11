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

void test_vmhost_load(void)
{
    test_com();
    test_com_too_big();
    test_mz();
    test_mz_wrap();
    test_mz_refused();
}
