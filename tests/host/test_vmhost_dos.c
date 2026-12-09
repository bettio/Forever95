/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "dos.h"
#include "vmhost_fake.h"

/* What DOS asked of its host: the text per handle, and what it said was not built. */
typedef struct
{
    char text[3][64];
    uint32_t length[3];
    char stubs[8][24];
    uint32_t stub_count;
} RecordingOs;

static VmhostFake fake;
static Dos dos;
static RecordingOs recorded;
static Vm vm;

static bool record_write(void *context, uint16_t handle, const uint8_t *bytes, uint32_t count,
                         uint32_t *written_out)
{
    RecordingOs *os = context;

    if (handle > 2 || os->length[handle] + count >= sizeof(os->text[0])) {
        return false;
    }
    memcpy(&os->text[handle][os->length[handle]], bytes, count);
    os->length[handle] += count;
    *written_out = count;

    return true;
}

static void record_stub(void *context, const char *name)
{
    RecordingOs *os = context;

    if (os->stub_count < 8) {
        strncpy(os->stubs[os->stub_count++], name, sizeof(os->stubs[0]) - 1);
    }
}

static const DosOs recording = {record_write, record_stub};

/* A loaded .COM's megabyte, and registers with AX and the segments set. */
static GuestRegs start(uint16_t ax)
{
    static const uint8_t program[] = {0xC3};
    DosProgram com = {program, sizeof(program), false, "", NULL, "C:\\T.COM"};
    DosLoaded loaded;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    memset(&recorded, 0, sizeof(recorded));
    dos_load(&vm, &com, &loaded);
    dos_start(&vm, &dos, &recording, &recorded, loaded.psp);
    loaded.regs.eax = 0xABCD0000U | ax;

    return loaded.regs;
}

static cpu_next_t int21(GuestRegs *regs)
{
    return vm.callouts->interrupt(&vm, 0x21, regs);
}

/* 02h, 09h and 40h write through the host, to handles 1 and 2 only. */
static void test_writes(void)
{
    GuestRegs regs = start(0x0900);

    cpu_write(&vm, regs.ds, 0x200, "Hello, world!\r\n$x", 17);
    regs.edx = 0x200;
    host_expect("09h goes on", int21(&regs) == CpuGoOn);
    host_expect_string("09h's text, without the '$'", recorded.text[1], "Hello, world!\r\n");
    host_expect_u32("AL is '$' after", regs.eax & 0xFF, '$');
    regs.eax = 0x0200;
    regs.edx = 'A';
    int21(&regs);
    host_expect_u32("02h's character", (uint32_t) recorded.text[1][15], 'A');
    host_expect_u32("AL is it after", regs.eax & 0xFF, 'A');

    regs.eax = 0x4000;
    regs.ebx = 2;
    regs.ecx = 5;
    regs.edx = 0x200;
    regs.eflags |= CPU_FLAG_CARRY;
    int21(&regs);
    host_expect_string("40h on handle 2", recorded.text[2], "Hello");
    host_expect_u32("AX the count written", regs.eax & 0xFFFF, 5);
    host_expect("CF cleared", (regs.eflags & CPU_FLAG_CARRY) == 0);
    regs.eax = 0x4000;
    regs.ebx = 5;
    int21(&regs);
    host_expect_u32("another handle: error 6", regs.eax & 0xFFFF, 6);
    host_expect("with CF", (regs.eflags & CPU_FLAG_CARRY) != 0);
}

/* 30h is DOS 7.10's answer, the high words kept (Q101DOSV 30_version). */
static void test_version(void)
{
    GuestRegs regs = start(0x3000);

    regs.ebx = 0x12345678U;
    regs.ecx = 0x9ABCDEF0U;
    int21(&regs);
    host_expect_u32("AX 0A07h, AX's high word kept", regs.eax, 0xABCD0A07U);
    host_expect_u32("BX FF00h", regs.ebx, 0x1234FF00U);
    host_expect_u32("CX 0", regs.ecx, 0x9ABC0000U);
}

/* 25h sets a vector and 35h reads it back, in the table at 0000:0000. */
static void test_vectors(void)
{
    GuestRegs regs = start(0x2560);
    uint16_t offset = 0;

    regs.ds = 0x1234;
    regs.edx = 0x5678;
    int21(&regs);
    cpu_read16(&vm, 0, 0x180, &offset);
    host_expect_u32("the vector's offset", offset, 0x5678);
    regs.eax = 0x3560;
    regs.ds = 0;
    regs.ebx = 0;
    int21(&regs);
    host_expect_u32("ES back", regs.es, 0x1234);
    host_expect_u32("BX back", regs.ebx & 0xFFFF, 0x5678);
    regs.eax = 0x3521;
    int21(&regs);
    host_expect_u32("INT 21h's own: the stub's segment", regs.es, DOS_STUB_SEGMENT);
    host_expect_u32("and offset", regs.ebx & 0xFFFF, 0x42);
}

/* 4Ch, 00h and INT 20h end the program; 4Ch with AL as the code. */
static void test_ends(void)
{
    GuestRegs regs = start(0x4C07);

    host_expect("4Ch stops", int21(&regs) == CpuStop);
    host_expect("ended", dos.ended);
    host_expect_u32("with AL", dos.exit_code, 7);
    regs = start(0x0000);
    host_expect("00h stops", int21(&regs) == CpuStop);
    host_expect_u32("with 0", dos.exit_code, 0);
    regs = start(0x4C08);
    host_expect("INT 20h stops", vm.callouts->interrupt(&vm, 0x20, &regs) == CpuStop);
    host_expect("ended too", dos.ended);
    host_expect_u32("with 0", dos.exit_code, 0);
}

/* What is not built fails as DOS fails, and says so once (ADR-251's way). */
static void test_not_built(void)
{
    GuestRegs regs = start(0x4E00);

    host_expect("4Eh goes on", int21(&regs) == CpuGoOn);
    host_expect_u32("AX 1", regs.eax & 0xFFFF, 1);
    host_expect("CF", (regs.eflags & CPU_FLAG_CARRY) != 0);
    regs.eax = 0x4E00;
    int21(&regs);
    host_expect_u32("said once", recorded.stub_count, 1);
    host_expect_string("by its number", recorded.stubs[0], "DOS!INT21.4E");

    regs.eax = 0x1234;
    host_expect("INT 10h goes on", vm.callouts->interrupt(&vm, 0x10, &regs) == CpuGoOn);
    host_expect_u32("nothing changed", regs.eax, 0x1234);
    host_expect_string("said too", recorded.stubs[1], "DOS!INT10");
    vm.callouts->interrupt(&vm, 0x03, &regs);
    host_expect_u32("INT 3 says nothing", recorded.stub_count, 2);
    host_expect("INT 0 ends the program", vm.callouts->interrupt(&vm, 0x00, &regs) == CpuStop);
    host_expect("as a fault", dos.faulted && dos.fault_vector == 0);
}

/* A vector the program set is entered as the processor enters one. */
static void test_reflected(void)
{
    GuestRegs regs = start(0x0000);
    uint16_t word = 0;

    cpu_write16(&vm, 0, 0x60 * 4, 0x0010);
    cpu_write16(&vm, 0, 0x60 * 4 + 2, 0x2000);
    regs.cs = 0x1000;
    regs.eip = 0x0123;
    regs.ss = 0x3000;
    regs.esp = 0x0100;
    regs.eflags = 0x0203;
    host_expect("goes on", vm.callouts->interrupt(&vm, 0x60, &regs) == CpuGoOn);
    host_expect_u32("at the handler's CS", regs.cs, 0x2000);
    host_expect_u32("and IP", regs.eip, 0x0010);
    host_expect_u32("three words pushed", regs.esp, 0x00FA);
    cpu_read16(&vm, 0x3000, 0x00FA, &word);
    host_expect_u32("IP past the INT", word, 0x0123);
    cpu_read16(&vm, 0x3000, 0x00FC, &word);
    host_expect_u32("CS", word, 0x1000);
    cpu_read16(&vm, 0x3000, 0x00FE, &word);
    host_expect_u32("FLAGS as they were", word, 0x0203);
    host_expect("IF cleared", (regs.eflags & CPU_FLAG_INTERRUPT) == 0);
    host_expect_string("nothing said", recorded.stubs[0], "");
}

/*
 * A handler that chains to INT 21h's stub reaches its HLT: the function is
 * served, and its CF goes in the FLAGS the stub's IRET restores.
 */
static void test_chained(void)
{
    GuestRegs regs = start(0x4E00);
    uint16_t flags = 0;

    regs.cs = DOS_STUB_SEGMENT;
    regs.eip = 0x43;
    regs.ss = 0x3000;
    regs.esp = 0x00FA;
    cpu_write16(&vm, 0x3000, 0x00FE, 0x0202);
    host_expect("goes on", vm.callouts->halt(&vm, &regs) == CpuGoOn);
    host_expect("served: 4Eh's failure", (regs.eax & 0xFFFF) == 1);
    cpu_read16(&vm, 0x3000, 0x00FE, &flags);
    host_expect_u32("CF in the stacked FLAGS", flags, 0x0203);

    regs.cs = 0x1000;
    regs.eip = 0x43;
    regs.eax = 0x4C05;
    host_expect("HLT elsewhere goes on", vm.callouts->halt(&vm, &regs) == CpuGoOn);
    host_expect("and serves nothing", !dos.ended);
}

/* IN reads all ones and OUT is dropped, each port said once; string forms end the program. */
static void test_ports(void)
{
    static const uint8_t code[] = {0xE4, 0x61, 0x66, 0xED, 0xEE, 0x6C};
    GuestRegs regs = start(0x0000);

    cpu_write(&vm, 0x2000, 0x0010, code, sizeof(code));
    regs.cs = 0x2000;
    regs.eip = 0x0010;
    host_expect("IN AL, 61h goes on", vm.callouts->port(&vm, 0x61, &regs) == CpuGoOn);
    host_expect_u32("AL all ones", regs.eax & 0xFFFF, 0x00FF);
    host_expect_u32("IP past it", regs.eip, 0x0012);
    host_expect_string("said", recorded.stubs[0], "DOS!PORT.0061");
    host_expect("IN EAX, DX", vm.callouts->port(&vm, 0x3F8, &regs) == CpuGoOn);
    host_expect_u32("EAX all ones", regs.eax, 0xFFFFFFFFU);
    host_expect_u32("IP past its prefix too", regs.eip, 0x0014);
    regs.eax = 0x1234;
    host_expect("OUT DX, AL", vm.callouts->port(&vm, 0x3F8, &regs) == CpuGoOn);
    host_expect_u32("AX kept", regs.eax, 0x1234);
    host_expect_u32("IP one on", regs.eip, 0x0015);
    host_expect_u32("each port said once", recorded.stub_count, 2);
    host_expect("INSB ends the program", vm.callouts->port(&vm, 0x3F8, &regs) == CpuStop);
    host_expect("as a fault", dos.faulted && dos.fault_vector == 13);
}

/* A fault goes to a handler the program set for it, at the instruction, else ends it. */
static void test_faults(void)
{
    CpuEvent divide = {0, 0, 0};
    CpuEvent page = {14, 4, 0x100000};
    GuestRegs regs = start(0x0000);
    uint16_t word = 0;

    regs.cs = 0x1000;
    regs.eip = 0x0200;
    host_expect("a divide error, DOS's vector", vm.callouts->fault(&vm, &divide, &regs) == CpuStop);
    host_expect("ends it", dos.faulted && dos.fault_vector == 0);

    regs = start(0x0000);
    cpu_write16(&vm, 0, 0, 0x0040);
    cpu_write16(&vm, 0, 2, 0x2000);
    regs.cs = 0x1000;
    regs.eip = 0x0200;
    regs.ss = 0x3000;
    regs.esp = 0x0100;
    host_expect("its own handler", vm.callouts->fault(&vm, &divide, &regs) == CpuGoOn);
    host_expect_u32("entered", regs.cs, 0x2000);
    cpu_read16(&vm, 0x3000, 0x00FA, &word);
    host_expect_u32("IP at the DIV", word, 0x0200);
    host_expect("a page fault ends it", vm.callouts->fault(&vm, &page, &regs) == CpuStop);
    host_expect_u32("with its vector", dos.fault_vector, 14);
}

void test_vmhost_dos(void)
{
    test_writes();
    test_version();
    test_vectors();
    test_ends();
    test_not_built();
    test_reflected();
    test_chained();
    test_ports();
    test_faults();
}
