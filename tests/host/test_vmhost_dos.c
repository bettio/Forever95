/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "dos.h"
#include "segments.h"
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

static const DosOs recording = {.write = record_write, .stub = record_stub};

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
    GuestRegs regs = start(0x2600);

    host_expect("4Eh goes on", int21(&regs) == CpuGoOn);
    host_expect_u32("AX 1", regs.eax & 0xFFFF, 1);
    host_expect("CF", (regs.eflags & CPU_FLAG_CARRY) != 0);
    regs.eax = 0x2600;
    int21(&regs);
    host_expect_u32("said once", recorded.stub_count, 1);
    host_expect_string("by its number", recorded.stubs[0], "DOS!INT21.26");

    /* DOS has functions up to 73h; past them it says nothing but AL 0. */
    regs.eax = 0x73FF;
    int21(&regs);
    host_expect_string("73h one of its own", recorded.stubs[1], "DOS!INT21.73");
    regs.eax = 0x5900;
    regs.ebx = 0;
    int21(&regs);
    host_expect_u32("whose failure 59h knows", regs.eax & 0xFFFF, 1);
    for (uint32_t carry = 0; carry < 2; carry++) {
        regs.eax = 0x74FF;
        regs.eflags = (regs.eflags & ~CPU_FLAG_CARRY) | (carry != 0 ? CPU_FLAG_CARRY : 0U);
        int21(&regs);
        host_expect_u32("74h none", regs.eax, 0x7400);
        host_expect_u32("CF as it was", regs.eflags & CPU_FLAG_CARRY, carry * CPU_FLAG_CARRY);
    }
    regs.eax = 0x5900;
    int21(&regs);
    host_expect_u32("no failure for 59h", regs.eax & 0xFFFF, 1);
    host_expect_u32("nor said", recorded.stub_count, 2);

    regs.eax = 0x1234;
    host_expect("INT 10h goes on", vm.callouts->interrupt(&vm, 0x10, &regs) == CpuGoOn);
    host_expect_u32("nothing changed", regs.eax, 0x1234);
    host_expect_string("said too", recorded.stubs[2], "DOS!INT10");
    vm.callouts->interrupt(&vm, 0x03, &regs);
    host_expect_u32("INT 3 says nothing", recorded.stub_count, 3);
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
 * An interrupt nobody serves is said, and the program goes on where its vector
 * points, the shared IRET or nothing at all, as on a PC. A fault whose vector
 * is such a one ends the program: from that IRET it would come again for ever.
 */
static void test_unserved(void)
{
    static const CpuEvent invalid = {6, 0, 0};
    GuestRegs regs = start(0x1234);
    uint16_t word = 0;

    regs.cs = 0x1000;
    regs.eip = 0x0123;
    regs.ss = 0x3000;
    regs.esp = 0x0100;
    regs.eflags = 0x0203;
    host_expect("goes on", vm.callouts->interrupt(&vm, 0x7A, &regs) == CpuGoOn);
    host_expect_u32("at the shared IRET's segment", regs.cs, DOS_STUB_SEGMENT);
    host_expect_u32("and offset", regs.eip, DOS_UNUSED_HANDLER);
    host_expect_u32("on a frame", regs.esp, 0x00FA);
    cpu_read16(&vm, 0x3000, 0x00FA, &word);
    host_expect_u32("that goes back past the INT", word, 0x0123);
    host_expect_u32("AX as it was", regs.eax, 0xABCD1234U);
    host_expect_string("said", recorded.stubs[0], "DOS!INT7A");
    vm.callouts->interrupt(&vm, 0x7A, &regs);
    host_expect_u32("once", recorded.stub_count, 1);
    host_expect("an empty vector", vm.callouts->interrupt(&vm, 0x60, &regs) == CpuGoOn);
    host_expect("is followed too", regs.cs == 0 && regs.eip == 0);
    host_expect_string("and said", recorded.stubs[1], "DOS!INT60");

    regs = start(0x0000);
    host_expect("a fault with the IRET", vm.callouts->fault(&vm, &invalid, &regs) == CpuStop);
    host_expect("ends the program", dos.faulted && dos.fault_vector == 6);
    regs = start(0x0000);
    cpu_write16(&vm, 0, 6 * 4, 0);
    cpu_write16(&vm, 0, 6 * 4 + 2, 0);
    host_expect("a fault with nothing", vm.callouts->fault(&vm, &invalid, &regs) == CpuStop);
    host_expect("ends it too", dos.faulted && dos.fault_vector == 6);
}

/*
 * A handler that chains to INT 21h's stub reaches its HLT: the function is
 * served, and its CF goes in the FLAGS the stub's IRET restores.
 */
static void test_chained(void)
{
    GuestRegs regs = start(0x2600);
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

/* C: a hard disk, D: a CD's. */
static dos_drive_t two_drives(void *context, uint8_t drive)
{
    (void) context;

    return drive == 2 ? DosDriveFixed : drive == 3 ? DosDriveForeign : DosDriveNone;
}

/*
 * INT 25h and 26h refuse a drive's sectors, each kind of drive in its words,
 * and leave the INT's FLAGS on the caller's stack: asked for outright, and
 * through a handler of the program's that chains to the stub.
 */
static void test_sectors(void)
{
    static const DosOs drives = {
        .write = record_write, .stub = record_stub, .drive_kind = two_drives};
    static const uint16_t answers[] = {0x0207, 0x0207, 0x0001, 0x0005};
    GuestRegs regs = start(0);
    uint16_t flags = 0;
    uint16_t ip = 0;

    dos.os = &drives;
    regs.ss = 0x3000;
    for (uint32_t drive = 0; drive < 4; drive++) {
        regs.eax = drive;
        regs.esp = 0x0100;
        regs.eflags = 0x0202;
        host_expect("goes on",
                    vm.callouts->interrupt(&vm, drive % 2U == 0 ? 0x25 : 0x26, &regs) == CpuGoOn);
        host_expect_u32("the drive's answer", regs.eax & 0xFFFF, answers[drive]);
        host_expect("with CF", (regs.eflags & CPU_FLAG_CARRY) != 0);
        host_expect_u32("a word more on the stack", regs.esp & 0xFFFF, 0x00FE);
        cpu_read16(&vm, 0x3000, 0x00FE, &flags);
        host_expect_u32("the FLAGS it was called with", flags, 0x0202);
    }
    host_expect_u32("nothing said to be missing", recorded.stub_count, 0);

    /* The stub's HLT: IP, CS and FLAGS are where the handler was entered. */
    regs.cs = DOS_STUB_SEGMENT;
    regs.eip = 0x4B;
    regs.eax = 2;
    regs.esp = 0x00FA;
    cpu_write16(&vm, 0x3000, 0x00FA, 0x1234);
    cpu_write16(&vm, 0x3000, 0x00FC, 0x5678);
    cpu_write16(&vm, 0x3000, 0x00FE, 0x0202);
    host_expect("the stub goes on", vm.callouts->halt(&vm, &regs) == CpuGoOn);
    host_expect_u32("a word further down", regs.esp & 0xFFFF, 0x00F8);
    cpu_read16(&vm, 0x3000, 0x00F8, &ip);
    host_expect_u32("the IRET's IP", ip, 0x1234);
    cpu_read16(&vm, 0x3000, 0x00FA, &ip);
    host_expect_u32("its CS", ip, 0x5678);
    cpu_read16(&vm, 0x3000, 0x00FC, &flags);
    host_expect_u32("its FLAGS, CF set", flags, 0x0203);
    cpu_read16(&vm, 0x3000, 0x00FE, &flags);
    host_expect_u32("and the INT's below", flags, 0x0202);
}

/* IN reads all ones and OUT is dropped, each port said once; what is no port's ends the program. */
static void test_ports(void)
{
    static const uint8_t code[] = {0xE4, 0x61, 0x66, 0xED, 0xEE, 0x90};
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
    host_expect("a NOP ends the program", vm.callouts->port(&vm, 0x3F8, &regs) == CpuStop);
    host_expect("as a fault", dos.faulted && dos.fault_vector == 13);
}

/* Ports 3D4h and 3D5h keep a byte each, which reads as it was written. */
static uint8_t kept_ports[2];

static bool kept_port_in(void *context, uint16_t port, uint8_t *value_out)
{
    (void) context;
    if (port != 0x3D4 && port != 0x3D5) {
        return false;
    }
    *value_out = kept_ports[port - 0x3D4];

    return true;
}

static bool kept_port_out(void *context, uint16_t port, uint8_t value)
{
    (void) context;
    if (port != 0x3D4 && port != 0x3D5) {
        return false;
    }
    kept_ports[port - 0x3D4] = value;

    return true;
}

/* A word goes to two ports, a byte each, the low one first; a doubleword to four. */
static void test_wide_ports(void)
{
    static const DosOs with_ports = {.write = record_write,
                                     .stub = record_stub,
                                     .port_in = kept_port_in,
                                     .port_out = kept_port_out};
    static const uint8_t code[] = {0xEF, 0xED, 0x66, 0xED, 0xEE, 0xEC};
    GuestRegs regs = start(0x0000);

    dos.os = &with_ports;
    cpu_write(&vm, 0x2000, 0x0010, code, sizeof(code));
    regs.cs = 0x2000;
    regs.eip = 0x0010;
    regs.eax = 0xAAAA4709;
    host_expect("OUT DX, AX", vm.callouts->port(&vm, 0x3D4, &regs) == CpuGoOn);
    host_expect_u32("AL to the port", kept_ports[0], 0x09);
    host_expect_u32("AH to the next", kept_ports[1], 0x47);
    host_expect_u32("IP one on", regs.eip, 0x0011);
    regs.eax = 0xAAAA0000;
    host_expect("IN AX, DX", vm.callouts->port(&vm, 0x3D4, &regs) == CpuGoOn);
    host_expect_u32("both read, the upper half kept", regs.eax, 0xAAAA4709);
    host_expect_u32("nothing said", recorded.stub_count, 0);
    host_expect("IN EAX, DX", vm.callouts->port(&vm, 0x3D4, &regs) == CpuGoOn);
    host_expect_u32("the two that are none read all ones", regs.eax, 0xFFFF4709);
    host_expect_string("the first of them said", recorded.stubs[0], "DOS!PORT.03D6");
    host_expect_u32("and it alone", recorded.stub_count, 1);
    regs.eax = 0xAAAA5511;
    host_expect("OUT DX, AL", vm.callouts->port(&vm, 0x3D4, &regs) == CpuGoOn);
    host_expect_u32("one byte written", kept_ports[0], 0x11);
    host_expect_u32("and no other", kept_ports[1], 0x47);
    regs.eax = 0xAAAA5500;
    host_expect("IN AL, DX", vm.callouts->port(&vm, 0x3D4, &regs) == CpuGoOn);
    host_expect_u32("one byte read", regs.eax, 0xAAAA5511);
}

/* Port 60h takes and gives a stream of bytes, as a palette's port does. */
static uint8_t streamed[4096];
static uint32_t streamed_out;
static uint32_t streamed_in;

static bool stream_in(void *context, uint16_t port, uint8_t *value_out)
{
    (void) context;
    if (port != 0x60 || streamed_in == sizeof(streamed)) {
        return false;
    }
    *value_out = streamed[streamed_in++];

    return true;
}

static bool stream_out(void *context, uint16_t port, uint8_t value)
{
    (void) context;
    if (port != 0x60 || streamed_out == sizeof(streamed)) {
        return false;
    }
    streamed[streamed_out++] = value;

    return true;
}

static const DosOs with_stream = {
    .write = record_write, .stub = record_stub, .port_in = stream_in, .port_out = stream_out};

static GuestRegs start_stream(const uint8_t *code, uint32_t size)
{
    GuestRegs regs = start(0x0000);

    dos.os = &with_stream;
    streamed_out = 0;
    streamed_in = 0;
    memset(streamed, 0, sizeof(streamed));
    cpu_write(&vm, 0x2000, 0x0010, code, size);
    regs.cs = 0x2000;
    regs.eip = 0x0010;
    regs.ds = 0x3000;
    regs.es = 0x4000;
    regs.edx = 0x60;

    return regs;
}

/*
 * OUTS from DS:SI, or an override's segment, and INS to ES:DI, whatever
 * overrides: one element, or CX of them under REP, up or down.
 */
static void test_port_strings(void)
{
    /* outsb; rep outsb; cs rep outsb; rep insb; outsw; */
    static const uint8_t code[] = {0x6E, 0xF3, 0x6E, 0x2E, 0xF3, 0x6E,
                                   0xF3, 0x6C, 0x6F, 0xF3, 0x6E};
    GuestRegs regs = start_stream(code, sizeof(code));
    char at_es[6] = {0};

    cpu_write(&vm, 0x3000, 0x0100, "abcdefgh", 8);
    regs.esi = 0xAAAA0100U;
    regs.ecx = 0xBBBB0003U;
    host_expect("OUTSB", vm.callouts->port(&vm, 0x60, &regs) == CpuGoOn);
    host_expect("one byte", streamed_out == 1 && streamed[0] == 'a');
    host_expect_u32("SI past it, its upper half kept", regs.esi, 0xAAAA0101U);
    host_expect_u32("CX kept", regs.ecx, 0xBBBB0003U);
    host_expect_u32("IP past it", regs.eip, 0x11);
    host_expect("REP OUTSB", vm.callouts->port(&vm, 0x60, &regs) == CpuGoOn);
    host_expect("CX of them", streamed_out == 4 && memcmp(streamed, "abcd", 4) == 0);
    host_expect_u32("SI past them", regs.esi, 0xAAAA0104U);
    host_expect_u32("CX used up", regs.ecx, 0xBBBB0000U);
    host_expect_u32("IP past the prefix too", regs.eip, 0x13);

    regs.esi = 0x0010;
    regs.ecx = 2;
    host_expect("CS: REP OUTSB", vm.callouts->port(&vm, 0x60, &regs) == CpuGoOn);
    host_expect("from the code's segment",
                streamed_out == 6 && streamed[4] == code[0] && streamed[5] == code[1]);
    host_expect_u32("IP past both", regs.eip, 0x16);

    /* Down: DF set. */
    regs.edi = 0xCCCC0203U;
    regs.ecx = 4;
    regs.eflags |= CPU_FLAG_DIRECTION;
    host_expect("REP INSB", vm.callouts->port(&vm, 0x60, &regs) == CpuGoOn);
    cpu_read(&vm, 0x4000, 0x01FF, at_es, 6);
    host_expect("to ES:DI, downwards", memcmp(at_es, "\0dcba\0", 6) == 0);
    host_expect_u32("DI before them", regs.edi, 0xCCCC01FFU);
    regs.esi = 0x0102;
    host_expect("OUTSW", vm.callouts->port(&vm, 0x60, &regs) == CpuGoOn);
    host_expect("the word's low byte to the port", streamed_out == 7 && streamed[6] == 'c');
    host_expect_string("its high byte to the next", recorded.stubs[0], "DOS!PORT.0061");
    host_expect_u32("SI down by a word", regs.esi, 0x0100);

    regs.ecx = 0;
    regs.eip = 0x19;
    host_expect("REP with CX 0", vm.callouts->port(&vm, 0x60, &regs) == CpuGoOn);
    host_expect("does nothing", streamed_out == 7 && regs.esi == 0x0100);
    host_expect_u32("and is passed", regs.eip, 0x1B);
}

/* A long run stops for the interrupts, its registers saying where; one past its segment ends. */
static void test_port_runs(void)
{
    static const uint8_t code[] = {0xF3, 0x6E, 0xF3, 0x6F};
    GuestRegs regs = start_stream(code, sizeof(code));

    regs.esi = 0x1000;
    regs.ecx = 1500;
    host_expect("1500 of them", vm.callouts->port(&vm, 0x60, &regs) == CpuGoOn);
    host_expect_u32("1024 done", streamed_out, 1024);
    host_expect_u32("SI after those", regs.esi, 0x1400);
    host_expect_u32("the others left", regs.ecx, 476);
    host_expect_u32("IP still at it", regs.eip, 0x10);
    host_expect("the rest", vm.callouts->port(&vm, 0x60, &regs) == CpuGoOn);
    host_expect("all of them done", streamed_out == 1500 && regs.ecx == 0);
    host_expect_u32("and passed", regs.eip, 0x12);

    regs.esi = 0xFFFD;
    regs.ecx = 2;
    host_expect("a word past the segment's end", vm.callouts->port(&vm, 0x60, &regs) == CpuStop);
    host_expect("is a fault", dos.faulted && dos.fault_vector == 13);
    host_expect("at that word", regs.esi == 0xFFFF && regs.ecx == 1 && regs.eip == 0x12);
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

/* An in-memory drive behind DOS's files: a few named files and the opens on them. */
typedef struct
{
    char name[16];
    uint8_t bytes[64];
    uint32_t size;
    uint16_t attributes;
    bool used;
} MemoryFile;

typedef struct
{
    /* First, so DOS's writes and stubs find their record in the same context. */
    RecordingOs recorded;
    MemoryFile files[4];
    int32_t open_file[24];
    uint32_t position[24];
    uint32_t closes;
} FilesOs;

static FilesOs drive;

static MemoryFile *named(const char *path)
{
    for (uint32_t at = 0; at < 4; at++) {
        if (drive.files[at].used && strcmp(drive.files[at].name, path) == 0) {
            return &drive.files[at];
        }
    }

    return NULL;
}

static uint32_t mem_open(void *context, const char *path, uint8_t how, uint8_t mode,
                         uint16_t attributes, uint16_t *error_out)
{
    MemoryFile *file = named(path);

    (void) context;
    (void) mode;
    if (file == NULL && how == DosOpenExisting) {
        *error_out = 2;
        return 0;
    }
    if (file != NULL && how == DosCreateNew) {
        *error_out = 80;
        return 0;
    }
    for (uint32_t at = 0; file == NULL && at < 4; at++) {
        if (!drive.files[at].used) {
            file = &drive.files[at];
            memset(file, 0, sizeof(*file));
            strncpy(file->name, path, sizeof(file->name) - 1);
            file->used = true;
            file->attributes = (uint16_t) (attributes | 0x20U);
        }
    }
    if (how != DosOpenExisting) {
        file->size = 0;
    }
    for (uint32_t open = 0; open < 24; open++) {
        if (drive.open_file[open] < 0) {
            drive.open_file[open] = (int32_t) (file - drive.files);
            drive.position[open] = 0;
            return open + 1U;
        }
    }
    *error_out = 4;

    return 0;
}

static bool mem_read(void *context, uint32_t open, uint8_t *bytes, uint32_t count,
                     uint32_t *done_out, uint16_t *error_out)
{
    MemoryFile *file = &drive.files[drive.open_file[open - 1U]];
    uint32_t *position = &drive.position[open - 1U];
    uint32_t left = file->size > *position ? file->size - *position : 0;

    (void) context;
    (void) error_out;
    *done_out = count < left ? count : left;
    memcpy(bytes, &file->bytes[*position], *done_out);
    *position += *done_out;

    return true;
}

static bool mem_write(void *context, uint32_t open, const uint8_t *bytes, uint32_t count,
                      uint32_t *done_out, uint16_t *error_out)
{
    MemoryFile *file = &drive.files[drive.open_file[open - 1U]];
    uint32_t *position = &drive.position[open - 1U];

    (void) context;
    if (*position + count > sizeof(file->bytes)) {
        *error_out = 5;
        return false;
    }
    memcpy(&file->bytes[*position], bytes, count);
    *position += count;
    if (count == 0 || *position > file->size) {
        file->size = *position;
    }
    *done_out = count;

    return true;
}

static bool mem_seek(void *context, uint32_t open, int32_t distance, uint8_t origin,
                     uint32_t *position_out, uint16_t *error_out)
{
    MemoryFile *file = &drive.files[drive.open_file[open - 1U]];
    int32_t base = origin == 0   ? 0
                   : origin == 1 ? (int32_t) drive.position[open - 1U]
                                 : (int32_t) file->size;

    (void) context;
    if (base + distance < 0) {
        *error_out = 25;
        return false;
    }
    drive.position[open - 1U] = (uint32_t) (base + distance);
    *position_out = drive.position[open - 1U];

    return true;
}

static void mem_close(void *context, uint32_t open)
{
    (void) context;
    drive.open_file[open - 1U] = -1;
    drive.closes++;
}

static bool mem_time(void *context, uint32_t open, bool set, uint16_t *date, uint16_t *time,
                     uint16_t *error_out)
{
    (void) context;
    (void) open;
    (void) set;
    (void) error_out;
    *date = 0x5989;
    *time = 0x6000;

    return true;
}

static uint32_t committed;
static uint32_t commits;

static void mem_commit(void *context, uint32_t open)
{
    (void) context;
    committed = open;
    commits++;
}

static bool mem_delete(void *context, const char *path, uint16_t *error_out)
{
    MemoryFile *file = named(path);

    (void) context;
    if (file == NULL) {
        *error_out = 2;
        return false;
    }
    file->used = false;

    return true;
}

static bool mem_rename(void *context, const char *from, const char *to, uint16_t *error_out)
{
    MemoryFile *file = named(from);

    (void) context;
    if (file == NULL) {
        *error_out = 2;
        return false;
    }
    strncpy(file->name, to, sizeof(file->name) - 1);

    return true;
}

static bool mem_attributes(void *context, const char *path, bool set, uint16_t *attributes,
                           uint16_t *error_out)
{
    MemoryFile *file = named(path);

    (void) context;
    if (file == NULL) {
        *error_out = 2;
        return false;
    }
    if (set) {
        file->attributes = *attributes;
    } else {
        *attributes = file->attributes;
    }

    return true;
}

static const DosOs with_files = {
    .write = record_write,
    .stub = record_stub,
    .file_open = mem_open,
    .file_read = mem_read,
    .file_write = mem_write,
    .file_seek = mem_seek,
    .file_close = mem_close,
    .file_time = mem_time,
    .file_commit = mem_commit,
    .path_delete = mem_delete,
    .path_rename = mem_rename,
    .path_attributes = mem_attributes,
};

/* A loaded .COM on the in-memory drive, its path at DS:200h and its buffer at DS:300h. */
static GuestRegs start_files(uint16_t ax, const char *path)
{
    GuestRegs regs = start(ax);

    memset(&drive, 0, sizeof(drive));
    for (uint32_t open = 0; open < 24; open++) {
        drive.open_file[open] = -1;
    }
    dos_start(&vm, &dos, &with_files, &drive, dos.psp);
    cpu_write(&vm, regs.ds, 0x200, path, (uint32_t) strlen(path) + 1U);
    regs.edx = 0x200;

    return regs;
}

static uint16_t call(GuestRegs *regs, uint16_t ax, uint16_t bx, uint16_t cx, uint16_t dx)
{
    regs->eax = ax;
    regs->ebx = bx;
    regs->ecx = cx;
    regs->edx = dx;
    regs->eflags &= ~CPU_FLAG_CARRY;
    int21(regs);

    return (uint16_t) regs->eax;
}

static bool carried(const GuestRegs *regs)
{
    return (regs->eflags & CPU_FLAG_CARRY) != 0;
}

/* 3Ch-3Fh, 40h-43h, 45h, 56h, 57h and 5Bh on the program's handles and the file table. */
static void test_files(void)
{
    GuestRegs regs = start_files(0x3C00, "A.TXT");
    uint8_t read[8] = {0};

    cpu_write(&vm, regs.ds, 0x300, "Hello", 5);
    host_expect_u32("3Ch: the first free handle, 5", call(&regs, 0x3C00, 0, 0, 0x200), 5);
    host_expect("no carry", !carried(&regs));
    commits = 0;
    call(&regs, 0x6801, 5, 0, 0);
    host_expect("68h: nothing written yet", !carried(&regs) && commits == 0);
    host_expect_u32("40h writes", call(&regs, 0x4000, 5, 5, 0x300), 5);
    call(&regs, 0x6801, 5, 0, 0);
    host_expect("68h: the file's writes to its disk", !carried(&regs) && commits == 1);
    host_expect_u32("that file's", committed, 1);
    call(&regs, 0x6800, 1, 0, 0);
    host_expect("68h of the console: nothing to do", !carried(&regs) && commits == 1);
    host_expect_u32("68h of no handle: error 6", call(&regs, 0x6800, 9, 0, 0), 6);
    host_expect("with the carry", carried(&regs) && commits == 1);
    host_expect_u32("42h back to 0", call(&regs, 0x4200, 5, 0, 0), 0);
    cpu_write(&vm, regs.ds, 0x300, "xxxxx", 5);
    host_expect_u32("3Fh reads what is there", call(&regs, 0x3F00, 5, 10, 0x300), 5);
    cpu_read(&vm, regs.ds, 0x300, read, 5);
    host_expect("the bytes", memcmp(read, "Hello", 5) == 0);
    host_expect_u32("45h: the next handle", call(&regs, 0x4500, 5, 0, 0), 6);
    call(&regs, 0x3E00, 5, 0, 0);
    host_expect("3Eh of one: the file stays open", !carried(&regs) && drive.closes == 0);
    call(&regs, 0x3E00, 6, 0, 0);
    host_expect("3Eh of the other closes it", !carried(&regs) && drive.closes == 1);
    host_expect_u32("3Eh again: error 6", call(&regs, 0x3E00, 6, 0, 0), 6);
    host_expect("with the carry", carried(&regs));

    host_expect_u32("3Dh for reading: handle 5 again", call(&regs, 0x3D00, 0, 0, 0x200), 5);
    host_expect_u32("40h on it: denied", call(&regs, 0x4000, 5, 1, 0x300), 5);
    host_expect("with the carry", carried(&regs));
    host_expect_u32("42h from the end", call(&regs, 0x4202, 5, 0xFFFF, 0xFFFF), 4);
    host_expect_u32("DX the high word", regs.edx & 0xFFFF, 0);
    call(&regs, 0x5700, 5, 0, 0);
    host_expect("57h: the date and time",
                (regs.edx & 0xFFFF) == 0x5989 && (regs.ecx & 0xFFFF) == 0x6000);
    call(&regs, 0x3E00, 5, 0, 0);

    host_expect_u32("5Bh on a file that is there: 80", call(&regs, 0x5B00, 0, 0, 0x200), 80);
    host_expect("with the carry", carried(&regs));
    call(&regs, 0x4300, 0, 0, 0x200);
    host_expect_u32("43h: its attributes", regs.ecx & 0xFFFF, 0x20);
    host_expect_u32("43h: and in AX", regs.eax & 0xFFFF, 0x20);
    cpu_write(&vm, regs.ds, 0x280, "B.TXT", 6);
    regs.es = regs.ds;
    regs.edi = 0x280;
    call(&regs, 0x5600, 0, 0, 0x200);
    host_expect("56h renames it", !carried(&regs) && named("B.TXT") != NULL);
    host_expect_u32("3Dh of the old name: 2", call(&regs, 0x3D00, 0, 0, 0x200), 2);
    call(&regs, 0x5900, 0, 0, 0);
    host_expect_u32("59h: that 2", regs.eax & 0xFFFF, 2);
    host_expect_u32("not found, for the user (D2 e6)", regs.ebx & 0xFFFF, 0x0803);
    host_expect_u32("on a disk", regs.ecx & 0xFFFF, 0x0200);
    call(&regs, 0x4100, 0, 0, 0x280);
    host_expect("41h deletes it", !carried(&regs) && named("B.TXT") == NULL);
    call(&regs, 0x5900, 0, 0, 0);
    host_expect_u32("59h after it: still the failure's", regs.eax & 0xFFFF, 2);

    host_expect_u32("3Ch anew", call(&regs, 0x3C00, 0, 0, 0x200), 5);
    call(&regs, 0x4000, 5, 5, 0x300);
    call(&regs, 0x4200, 5, 0, 2);
    call(&regs, 0x4000, 5, 0, 0x300);
    host_expect_u32("40h of 0 bytes ends the file there", named("A.TXT")->size, 2);
    host_expect_u32("3Fh on CON reads nothing", call(&regs, 0x3F00, 0, 4, 0x300), 0);

    uint32_t opened = 0;

    while (call(&regs, 0x3D02, 0, 0, 0x200) != 4 && !carried(&regs) && opened < 30) {
        opened++;
    }
    host_expect_u32("14 more handles, then error 4", opened, 14);
}

/* What a binary CON was given, and to which of DOS's handles. */
static char binary_text[16];
static uint32_t binary_length;
static uint16_t binary_handle;

static bool binary_write(void *context, uint16_t handle, const uint8_t *bytes, uint32_t count,
                         uint32_t *written_out)
{
    (void) context;
    if (binary_length + count > sizeof(binary_text)) {
        return false;
    }
    memcpy(&binary_text[binary_length], bytes, count);
    binary_length += count;
    binary_handle = handle;
    *written_out = count;

    return true;
}

/* ADR-349: 4401h's state, the device's own, and what 40h and 3Fh make of it. */
static void test_device_state(void)
{
    static const uint8_t ends[] = {'a', 'b', 0x1A, 'c', 'd'};
    GuestRegs regs = start_files(0x4401, "NUL");
    DosOs with_binary = with_files;

    cpu_write(&vm, regs.ds, 0x300, ends, 5);
    host_expect_u32("text: 40h stops at the ^Z", call(&regs, 0x4000, 1, 5, 0x300), 2);
    host_expect("its bytes before it",
                drive.recorded.length[1] == 2 && memcmp(drive.recorded.text[1], "ab", 2) == 0);
    host_expect_u32("4401h: AL the state before", call(&regs, 0x4401, 1, 0, 0x01F3), 0x44D3);
    call(&regs, 0x4400, 0, 0, 0);
    host_expect_u32("handle 0's too, one device", regs.edx & 0xFFFF, 0x80F3);
    host_expect_u32("binary: the ^Z goes with the rest", call(&regs, 0x4000, 1, 5, 0x300), 5);
    host_expect_u32("by the only write there is", drive.recorded.length[1], 7);

    with_binary.write_binary = binary_write;
    dos.os = &with_binary;
    binary_length = 0;
    host_expect_u32("by the binary one", call(&regs, 0x4000, 2, 5, 0x300), 5);
    host_expect("where there is one",
                binary_length == 5 && binary_handle == 2 && memcmp(binary_text, ends, 5) == 0);
    call(&regs, 0x0200, 0, 0, '\t');
    host_expect_u32("02h is text whatever the state", binary_length, 5);
    host_expect_u32("DH refused", call(&regs, 0x4401, 1, 0, 0x02D3), 13);
    host_expect("with the carry", carried(&regs));
    host_expect_u32("no handle", call(&regs, 0x4401, 9, 0, 0x00D3), 6);
    call(&regs, 0x4401, 1, 0, 0x0053);
    call(&regs, 0x4400, 1, 0, 0);
    host_expect_u32("a device whatever DL says", regs.edx & 0xFFFF, 0x80D3);

    host_expect_u32("4402h is not built, nor taken for 4401h", call(&regs, 0x4402, 1, 0, 0x00F3),
                    1);
    host_expect("with the carry", carried(&regs));
    call(&regs, 0x4400, 1, 0, 0);
    host_expect_u32("the state as it was", regs.edx & 0xFFFF, 0x80D3);

    host_expect_u32("AUX: up to the ^Z", call(&regs, 0x4000, 3, 5, 0x300), 2);
    call(&regs, 0x3F00, 3, 4, 0x300);
    call(&regs, 0x4400, 3, 0, 0);
    host_expect_u32("its input never at an end", regs.edx & 0x40, 0x40);
    call(&regs, 0x4401, 3, 0, (regs.edx & 0xFFU) | 0x20U);
    host_expect_u32("binary: all of it", call(&regs, 0x4000, 3, 5, 0x300), 5);
    host_expect_u32("not by CON's write", binary_length, 5);
    host_expect_u32("NUL opened", call(&regs, 0x3D02, 0, 0, 0x200), 5);
    host_expect_u32("takes it all", call(&regs, 0x4000, 5, 5, 0x300), 5);
    call(&regs, 0x4400, 5, 0, 0);
    host_expect_u32("its word", regs.edx & 0xFFFF, 0x80C4);
    call(&regs, 0x3F00, 5, 4, 0x300);
    call(&regs, 0x4400, 5, 0, 0);
    host_expect_u32("its end once read", regs.edx & 0xFFFF, 0x8084);
    call(&regs, 0x4000, 5, 0, 0x300);
    call(&regs, 0x4400, 5, 0, 0);
    host_expect_u32("none once written to", regs.edx & 0xFFFF, 0x80C4);

    cpu_write(&vm, regs.ds, 0x200, "A.TXT", 6);
    host_expect_u32("a file made", call(&regs, 0x3C00, 0, 0, 0x200), 6);
    host_expect_u32("takes 4401h", call(&regs, 0x4401, 6, 0, 0x00E0), 0x4401);
    host_expect("without the carry", !carried(&regs));
    call(&regs, 0x4400, 6, 0, 0);
    host_expect_u32("and stays a file", regs.edx & 0xFFFF, 0x0042);
    host_expect_u32("a ^Z a byte in it", call(&regs, 0x4000, 6, 5, 0x300), 5);
}

/* Past the megabyte, and past 64 KB of any 16-bit segment there. */
#define FAR_AT (VMHOST_FAKE_ARENA_BASE + 0x12345U)

static CpuSegments client_segments;

/* A flat selector of @p kind; 0 when there is none. */
static uint16_t flat(cpu_segment_t kind)
{
    CpuDescriptor descriptor = cpu_descriptor(0, 0xFFFFFFFFU, kind);
    uint16_t selector = 0;

    if (!cpu_selectors_alloc(&vm, 1, &selector) ||
        !cpu_segments_set(&vm, selector, 1, &descriptor)) {
        return 0;
    }

    return selector;
}

/* The program gone into protected mode as a DPMI client, its DS and ES flat. */
static void be_client(GuestRegs *regs, bool wide)
{
    memset(&client_segments, 0, sizeof(client_segments));
    cpu_segments_start(&vm, &client_segments);
    vm.low = true;
    vm.wide = wide;
    regs->ds = flat(CpuSegmentData32);
    regs->es = regs->ds;
}

/*
 * INT 21h from a 32-bit client (D3DOS): its pointers and counts are whole
 * registers, 3Fh and 40h answer EAX, and its PSP, which it knows by a
 * selector, is read where it is.
 */
static void test_wide(void)
{
    GuestRegs regs = start_files(0, "A.TXT");
    uint8_t *far = &fake.arena[FAR_AT - VMHOST_FAKE_ARENA_BASE];

    call(&regs, 0x3C00, 0, 0, 0x200);
    memcpy(named("A.TXT")->bytes, "0123456789", 10);
    named("A.TXT")->size = 10;
    be_client(&regs, true);

    memcpy(far, "Far away$", 9);
    regs.eax = 0x12340900U;
    regs.edx = FAR_AT;
    int21(&regs);
    host_expect_string("09h's text past 64 KB", drive.recorded.text[1], "Far away");

    regs.eax = 0x12343F00U;
    regs.ebx = 5;
    regs.ecx = 0x10005U;
    regs.edx = FAR_AT;
    int21(&regs);
    host_expect_u32("3Fh: ECX bytes asked, EAX those there", regs.eax, 10);
    host_expect("no carry", !carried(&regs));
    host_expect("at EDX", memcmp(far, "0123456789", 10) == 0);

    regs.eax = 0x4000U;
    regs.ecx = 0x10000U;
    int21(&regs);
    host_expect("40h of 64 KB is not 40h of nothing", carried(&regs));
    host_expect_u32("which would have cut the file", named("A.TXT")->size, 10);
    regs.eax = 0x4000U;
    regs.ecx = 3;
    int21(&regs);
    host_expect_u32("40h answers EAX", regs.eax, 3);

    memcpy(far, "A.TXT", 6);
    regs.eax = 0x3D00U;
    int21(&regs);
    host_expect_u32("a path past 64 KB opened", regs.eax & 0xFFFFU, 6);

    regs.eax = 0x1A00U;
    int21(&regs);
    regs.eax = 0x2F00U;
    regs.ebx = 0;
    regs.es = 0;
    int21(&regs);
    host_expect("2Fh: 1Ah's DTA back", regs.es == regs.ds && regs.ebx == FAR_AT);

    memcpy(far, "B:NAME.EXT rest", 16);
    regs.es = regs.ds;
    regs.eax = 0x2900U;
    regs.esi = FAR_AT;
    regs.edi = FAR_AT + 0x100U;
    int21(&regs);
    host_expect_u32("29h: ESI past the name", regs.esi, FAR_AT + 10U);
    host_expect("the FCB at EDI", memcmp(&far[0x100], "\2NAME    EXT", 12) == 0);
}

/* A 16-bit client's registers are 16 bits, whatever it left above them. */
static void test_narrow(void)
{
    GuestRegs regs = start_files(0, "A.TXT");
    CpuDescriptor data = cpu_descriptor(FAR_AT, 0xFFFFU, CpuSegmentData16);

    call(&regs, 0x3C00, 0, 0, 0x200);
    be_client(&regs, false);
    host_expect("its data's selector", cpu_segments_set(&vm, regs.ds, 1, &data));
    memcpy(&fake.arena[FAR_AT - VMHOST_FAKE_ARENA_BASE + 0x40U], "Hello", 5);
    regs.eax = 0x12344000U;
    regs.ebx = 5;
    regs.ecx = 0x00070005U;
    regs.edx = 0x00090040U;
    int21(&regs);
    host_expect_u32("CX bytes, AX alone answered", regs.eax, 0x12340005U);
    host_expect("from DS:DX", memcmp(named("A.TXT")->bytes, "Hello", 5) == 0);
}

/* Port instructions in Big code: 32 bits without a prefix, 16 with it. */
static void test_ports_big(void)
{
    static const uint8_t code[] = {0xED, 0x66, 0xED, 0xE4, 0x61};
    GuestRegs regs = start(0);

    be_client(&regs, true);
    memcpy(&fake.arena[FAR_AT - VMHOST_FAKE_ARENA_BASE], code, sizeof(code));
    regs.cs = flat(CpuSegmentCode32);
    regs.eip = FAR_AT;
    regs.eax = 0;
    host_expect("IN EAX, DX", vm.callouts->port(&vm, 0x3F8, &regs) == CpuGoOn);
    host_expect_u32("all of EAX", regs.eax, 0xFFFFFFFFU);
    host_expect_u32("one byte on", regs.eip, FAR_AT + 1U);
    regs.eax = 0;
    host_expect("66h: IN AX, DX", vm.callouts->port(&vm, 0x3F8, &regs) == CpuGoOn);
    host_expect_u32("AX alone", regs.eax, 0xFFFFU);
    host_expect_u32("two bytes on", regs.eip, FAR_AT + 3U);
    regs.eax = 0;
    host_expect("IN AL, 61h", vm.callouts->port(&vm, 0x61, &regs) == CpuGoOn);
    host_expect_u32("AL alone", regs.eax, 0xFFU);
    host_expect_u32("two more", regs.eip, FAR_AT + 5U);
}

/* A 32-bit client's strings: ESI and ECX whole, and with 67h SI and CX alone. */
static void test_port_strings_big(void)
{
    static const uint8_t code[] = {0xF3, 0x6E, 0x67, 0xF3, 0x6E};
    GuestRegs regs = start(0);

    be_client(&regs, true);
    dos.os = &with_stream;
    streamed_out = 0;
    memcpy(&fake.arena[FAR_AT - VMHOST_FAKE_ARENA_BASE], code, sizeof(code));
    memcpy(&fake.arena[FAR_AT + 0x100 - VMHOST_FAKE_ARENA_BASE], "wxyz", 4);
    cpu_low_write(&vm, 0x0000, 0x7000, "low", 3);
    regs.cs = flat(CpuSegmentCode32);
    regs.ds = flat(CpuSegmentData32);
    regs.eip = FAR_AT;
    regs.esi = FAR_AT + 0x100U;
    regs.ecx = 4;
    host_expect("REP OUTSB", vm.callouts->port(&vm, 0x60, &regs) == CpuGoOn);
    host_expect("by ESI", streamed_out == 4 && memcmp(streamed, "wxyz", 4) == 0);
    host_expect_u32("ESI past them", regs.esi, FAR_AT + 0x104U);
    host_expect_u32("EIP past it", regs.eip, FAR_AT + 2U);
    regs.esi = 0x00077000U;
    regs.ecx = 0x00090003U;
    host_expect("67h: REP OUTSB", vm.callouts->port(&vm, 0x60, &regs) == CpuGoOn);
    host_expect("by SI, CX of them", streamed_out == 7 && memcmp(&streamed[4], "low", 3) == 0);
    host_expect("their upper halves kept", regs.esi == 0x00077003U && regs.ecx == 0x00090000U);
    host_expect_u32("EIP past all three", regs.eip, FAR_AT + 5U);
}

/*
 * Handle 1 a file, as COMMAND.COM makes it for a command's output (D2's
 * C1.9): 02h's and 09h's text goes there with 40h's, and 46h puts the file
 * there and the console back.
 */
static void test_redirected(void)
{
    GuestRegs regs = start_files(0x3C00, "OUT.TXT");
    MemoryFile *file;

    host_expect_u32("3Ch: handle 5", call(&regs, 0x3C00, 0, 0, 0x200), 5);
    host_expect_u32("45h keeps the console as 6", call(&regs, 0x4500, 1, 0, 0), 6);
    call(&regs, 0x4600, 5, 1, 0);
    host_expect("46h: the file at handle 1", !carried(&regs));
    call(&regs, 0x0200, 0, 0, 'A');
    host_expect_u32("02h: AL the character", regs.eax & 0xFF, 'A');
    cpu_write(&vm, regs.ds, 0x300, "BC$", 4);
    call(&regs, 0x0900, 0, 0, 0x300);
    cpu_write(&vm, regs.ds, 0x300, "D", 1);
    host_expect_u32("40h on handle 1", call(&regs, 0x4000, 1, 1, 0x300), 1);
    host_expect_u32("nothing on the console", drive.recorded.length[1], 0);
    file = named("OUT.TXT");
    host_expect("the file holds the four",
                file != NULL && file->size == 4 && memcmp(file->bytes, "ABCD", 4) == 0);
    call(&regs, 0x4600, 6, 1, 0);
    host_expect_u32("the file still open: handle 5 names it", drive.closes, 0);
    call(&regs, 0x0200, 0, 0, 'E');
    host_expect_string("the console's again after 46h", drive.recorded.text[1], "E");
    call(&regs, 0x3E00, 5, 0, 0);
    host_expect_u32("46h let go of handle 1's file: 3Eh of 5 closes it", drive.closes, 1);
    host_expect_u32("46h from a handle that names nothing: 6", call(&regs, 0x4600, 5, 1, 0), 6);
    host_expect("with the carry", carried(&regs));
    host_expect_u32("46h to past the table: 6", call(&regs, 0x4600, 1, 20, 0), 6);
    host_expect_u32("3Ch anew: handle 5", call(&regs, 0x3C00, 0, 0, 0x200), 5);
    call(&regs, 0x4600, 5, 5, 0);
    host_expect_u32("46h of a file's handle onto itself keeps the file",
                    call(&regs, 0x4000, 5, 1, 0x300), 1);
    call(&regs, 0x3E00, 1, 0, 0);
    call(&regs, 0x0200, 0, 0, 'G');
    host_expect_u32("02h with handle 1 closed writes nothing", drive.recorded.length[1], 1);
}

/* 2Eh and 54h: VERIFY's flag, off at the start, kept as 2Eh's AL says. */
static void test_verify(void)
{
    GuestRegs regs = start(0x5400);

    host_expect_u32("54h at the start: off", call(&regs, 0x5400, 0, 0, 0) & 0xFF, 0);
    call(&regs, 0x2E01, 0, 0, 0);
    host_expect_u32("on after 2E01h", call(&regs, 0x5400, 0, 0, 0) & 0xFF, 1);
    call(&regs, 0x2E00, 0, 0, 0);
    host_expect_u32("off after 2E00h", call(&regs, 0x5400, 0, 0, 0) & 0xFF, 0);
}

/* A host with no files answers DOS's file functions as a drive with none. */
static void test_no_files(void)
{
    GuestRegs regs = start(0x3D00);

    cpu_write(&vm, regs.ds, 0x200, "A.TXT", 6);
    host_expect_u32("3Dh: error 2", call(&regs, 0x3D00, 0, 0, 0x200), 2);
    host_expect("with the carry", carried(&regs));
}

/* The in-memory drive's directories, searches and clock, for 20h's neighbours. */
static char current_dir[16] = "D16";
static uint32_t finds_closed;

static uint8_t mem_drive_get(void *context)
{
    (void) context;

    return 2;
}

static bool mem_dir_get(void *context, uint8_t drive, bool long_names, char *path_out,
                        uint32_t size, uint16_t *error_out)
{
    (void) context;
    (void) long_names;
    if (drive != 0 && drive != 3) {
        *error_out = 15;
        return false;
    }
    strncpy(path_out, current_dir, size - 1);
    path_out[size - 1] = '\0';

    return true;
}

/* A diskette's, no B:, a disk, a CD-ROM drive. */
static dos_drive_t mem_drive_kind(void *context, uint8_t drive)
{
    static const dos_drive_t kinds[] = {DosDriveRemovable, DosDriveNone, DosDriveFixed,
                                        DosDriveForeign};

    (void) context;

    return drive < 4 ? kinds[drive] : DosDriveNone;
}

static bool mem_drive_space(void *context, uint8_t drive, DosSpace *space_out)
{
    (void) context;
    if (drive != 2) {
        return false;
    }
    space_out->sectors_per_cluster = 8;
    space_out->bytes_per_sector = 512;
    space_out->free_clusters = 400000;
    space_out->total_clusters = 1000000;

    return true;
}

/* Searches over the drive's files: the next file's index kept as the search. */
static bool mem_found(uint32_t from, DosFound *found_out, uint32_t *at_out)
{
    for (uint32_t at = from; at < 4; at++) {
        if (drive.files[at].used) {
            memset(found_out, 0, sizeof(*found_out));
            strncpy(found_out->name, drive.files[at].name, sizeof(found_out->name) - 1);
            found_out->attributes = (uint8_t) drive.files[at].attributes;
            found_out->size = drive.files[at].size;
            found_out->date = 0x5989;
            found_out->time = 0x6000;
            *at_out = at;
            return true;
        }
    }

    return false;
}

static uint32_t search_at;
/* The pattern and attributes the last search was given, and the volume's label ("" for none). */
static char searched[32];
static uint8_t searched_attributes;
static char volume_label[12];

static bool mem_find_first(void *context, const char *pattern, uint8_t attributes,
                           DosFound *found_out, uint32_t *search_out, uint16_t *error_out)
{
    (void) context;
    strncpy(searched, pattern, sizeof(searched) - 1);
    searched_attributes = attributes;
    if (!mem_found(0, found_out, &search_at)) {
        *error_out = 18;
        return false;
    }
    *search_out = 7;

    return true;
}

static bool mem_find_next(void *context, uint32_t search, DosFound *found_out, uint16_t *error_out)
{
    (void) context;
    if (search != 7 || !mem_found(search_at + 1, found_out, &search_at)) {
        *error_out = 18;
        return false;
    }

    return true;
}

static bool mem_volume_info(void *context, uint8_t drive, DosVolume *volume_out,
                            uint16_t *error_out)
{
    (void) context;
    if (drive != 2) {
        *error_out = 15;
        return false;
    }
    memset(volume_out, 0, sizeof(*volume_out));
    volume_out->serial = 0x3D551322U;
    strncpy(volume_out->label, volume_label, sizeof(volume_out->label) - 1);
    strncpy(volume_out->file_system, "FAT", sizeof(volume_out->file_system) - 1);

    return true;
}

static void mem_find_close(void *context, uint32_t search)
{
    (void) context;
    (void) search;
    finds_closed++;
}

/* What the clock says: 1996-08-24, a Saturday, 12:34:56.78, or a test's own time of day. */
static DosTime clock_says = {.year = 1996,
                             .month = 8,
                             .day = 24,
                             .weekday = 6,
                             .hour = 12,
                             .minute = 34,
                             .second = 56,
                             .hundredths = 78};

static void mem_local_time(void *context, DosTime *time_out)
{
    (void) context;
    *time_out = clock_says;
}

static const DosOs with_dirs = {
    .write = record_write,
    .stub = record_stub,
    .file_open = mem_open,
    .file_read = mem_read,
    .file_write = mem_write,
    .file_seek = mem_seek,
    .file_close = mem_close,
    .file_time = mem_time,
    .path_delete = mem_delete,
    .path_rename = mem_rename,
    .path_attributes = mem_attributes,
    .dir_get = mem_dir_get,
    .drive_get = mem_drive_get,
    .drive_kind = mem_drive_kind,
    .drive_space = mem_drive_space,
    .volume_info = mem_volume_info,
    .find_first = mem_find_first,
    .find_next = mem_find_next,
    .find_close = mem_find_close,
    .local_time = mem_local_time,
};

/* 19h, 47h, 1Ah, 2Fh, 4Eh, 4Fh, 36h, 5Ah, 2Ah, 2Ch, 4400h, 51h and 62h. */
static void test_dirs(void)
{
    GuestRegs regs = start_files(0x1900, "B.TXT");
    uint8_t dta[0x2B] = {0};
    char path[16] = {0};

    dos_start(&vm, &dos, &with_dirs, &drive, dos.psp);
    finds_closed = 0;
    host_expect_u32("19h: C:", call(&regs, 0x1900, 0, 0, 0) & 0xFF, 2);
    regs.esi = 0x380;
    host_expect_u32("47h answers", call(&regs, 0x4700, 0, 0, 0), 0);
    cpu_read(&vm, regs.ds, 0x380, path, sizeof(path) - 1);
    host_expect_string("the directory, no drive or backslash", path, "D16");
    host_expect_u32("47h of no drive: 15", call(&regs, 0x4700, 0, 0, 9), 15);
    call(&regs, 0x2F00, 0, 0, 0);
    host_expect("2Fh: the DTA at PSP:80h", regs.es == dos.psp && (regs.ebx & 0xFFFF) == 0x80);

    call(&regs, 0x3C00, 0, 0, 0x200);
    call(&regs, 0x3E00, 5, 0, 0);
    cpu_write(&vm, regs.ds, 0x280, "*.TXT", 6);
    host_expect_u32("4Eh finds B.TXT", call(&regs, 0x4E00, 0, 0, 0x280), 0);
    host_expect("no carry", !carried(&regs));
    cpu_read(&vm, dos.psp, 0x80, dta, sizeof(dta));
    host_expect("the drive, C: marked", dta[0] == 0x83);
    host_expect("the template", memcmp(&dta[1], "????????TXT", 11) == 0);
    host_expect("its name", strcmp((const char *) &dta[0x1E], "B.TXT") == 0);
    host_expect("its date and attributes",
                dta[0x18] == 0x89 && dta[0x19] == 0x59 && dta[0x15] == 0x20);
    host_expect_u32("4Fh: no more, 18", call(&regs, 0x4F00, 0, 0, 0), 18);
    host_expect("the search ended", finds_closed == 1 && carried(&regs));

    regs.ds = dos.psp;
    call(&regs, 0x1A00, 0, 0, 0x90);
    call(&regs, 0x2F00, 0, 0, 0);
    host_expect("1Ah moves the DTA", regs.es == dos.psp && (regs.ebx & 0xFFFF) == 0x90);

    call(&regs, 0x3600, 0, 0, 0);
    host_expect_u32("36h: sectors doubled up to 64", regs.eax & 0xFFFF, 64);
    host_expect_u32("free clusters a quarter of a million", regs.ebx & 0xFFFF, 400000 / 8);
    host_expect_u32("total clamped at FFF6h", regs.edx & 0xFFFF, 0xFFF6);
    host_expect_u32("36h of no drive: FFFFh", call(&regs, 0x3600, 0, 0, 9), 0xFFFF);

    regs = start_files(0x5A00, "C:\\D16\\");
    dos_start(&vm, &dos, &with_dirs, &drive, dos.psp);
    host_expect_u32("5Ah: a handle", call(&regs, 0x5A00, 0, 0, 0x200), 5);
    cpu_read(&vm, regs.ds, 0x200, path, sizeof(path) - 1);
    host_expect("its name appended, eight letters A-P",
                strlen(path) == 15 && path[7] >= 'A' && path[14] <= 'P');
    cpu_write(&vm, regs.ds, 0x200, "C:\\D16", 7);
    call(&regs, 0x5A00, 0, 0, 0x200);
    cpu_read(&vm, regs.ds, 0x200, path, sizeof(path) - 1);
    host_expect("a backslash first where the folder has none (D2's SP2)",
                !carried(&regs) && strncmp(path, "C:\\D16\\", 7) == 0 && strlen(path) == 15);

    call(&regs, 0x2A00, 0, 0, 0);
    host_expect("2Ah's date", (regs.ecx & 0xFFFF) == 1996 && (regs.edx & 0xFFFF) == 0x0818 &&
                                  (regs.eax & 0xFF) == 6);
    call(&regs, 0x2C00, 0, 0, 0);
    host_expect("2Ch's time", (regs.ecx & 0xFFFF) == 0x0C22 && (regs.edx & 0xFFFF) == 0x384E);
    call(&regs, 0x4400, 1, 0, 0);
    host_expect("4400h on CON: 80D3h",
                (regs.edx & 0xFFFF) == 0x80D3 && (regs.eax & 0xFFFF) == 0x80D3);
    call(&regs, 0x4400, 5, 0, 0);
    host_expect_u32("4400h on a file: its drive, not written", regs.edx & 0xFFFF, 0x0042);
    call(&regs, 0x6200, 0, 0, 0);
    host_expect_u32("62h: the PSP", regs.ebx & 0xFFFF, dos.psp);
    call(&regs, 0x5100, 0, 0, 0);
    host_expect_u32("51h too", regs.ebx & 0xFFFF, dos.psp);
}

static void expect_name(GuestRegs *regs, const char *what, const char *name)
{
    char path[12] = "";

    cpu_write(&vm, regs->ds, 0x200, "C:\\", 4);
    call(regs, 0x5A00, 0, 0, 0x200);
    cpu_read(&vm, regs->ds, 0x200, path, sizeof(path) - 1);
    host_expect(what, !carried(regs) && strcmp(&path[3], name) == 0);
}

/* 5Ah where the clock has not moved on: the next name is the next hundredth's, a time still. */
static void test_name_clash(void)
{
    GuestRegs regs = start_files(0x5A00, "C:\\");
    DosTime kept = clock_says;

    dos_start(&vm, &dos, &with_dirs, &drive, dos.psp);
    clock_says.hundredths = 99;
    expect_name(&regs, "12:34:56.99", "AMCCDIGD");
    expect_name(&regs, "a clash: 12:34:57.00", "AMCCDJAA");
    clock_says = (DosTime) {.hour = 23, .minute = 59, .second = 59, .hundredths = 99};
    expect_name(&regs, "23:59:59.99", "BHDLDLGD");
    expect_name(&regs, "a clash: midnight", "AAAAAAAA");
    clock_says = kept;
}

/* What DIR and VOL ask of DOS (D2's SP5): 440Dh 0866h's media ID and 7303h's free space. */
static void test_drive_kinds(void)
{
    GuestRegs regs = start_files(0x4408, "A.TXT");

    dos_start(&vm, &dos, &with_dirs, &drive, dos.psp);
    host_expect_u32("4408h: C: keeps its disk", call(&regs, 0x4408, 3, 0, 0), 1);
    host_expect("without the carry", !carried(&regs));
    host_expect_u32("BL 0, the current drive, does too", call(&regs, 0x4408, 0, 0, 0), 1);
    host_expect_u32("a diskette is taken out", call(&regs, 0x4408, 1, 0, 0), 0);
    host_expect("no error either", !carried(&regs));
    host_expect_u32("no drive there: 15", call(&regs, 0x4408, 2, 0, 0), 15);
    host_expect("with the carry", carried(&regs));
    host_expect_u32("a CD-ROM drive is no device of DOS's: 1", call(&regs, 0x4408, 4, 0, 0), 1);
    host_expect("with the carry too", carried(&regs));

    host_expect_u32("4409h answers for a disk", call(&regs, 0x4409, 3, 0, 0x1234), 0);
    host_expect_u32("its device's attributes", regs.edx, 0x0840);
    host_expect_u32("for a CD-ROM drive", call(&regs, 0x4409, 4, 0, 0x1234), 0);
    host_expect("that it is served elsewhere", !carried(&regs) && regs.edx == 0x1000U);
    host_expect_u32("past Z: 15", call(&regs, 0x4409, 27, 0, 0x1234), 15);
    host_expect("DX as it came", carried(&regs) && regs.edx == 0x1234U);
}

static void test_volume(void)
{
    GuestRegs regs = start_files(0x440D, "A.TXT");
    uint8_t id[25];
    uint8_t space[0x2C];

    dos_start(&vm, &dos, &with_dirs, &drive, dos.psp);
    volume_label[0] = '\0';
    memset(id, 0xEE, sizeof(id));
    cpu_write(&vm, regs.ds, 0x300, id, sizeof(id));
    call(&regs, 0x440D, 3, 0x0866, 0x300);
    host_expect("440Dh 0866h on C:", !carried(&regs));
    cpu_read(&vm, regs.ds, 0x300, id, sizeof(id));
    host_expect_u32("a word 0 first", (uint32_t) (id[0] | id[1]), 0);
    host_expect("the serial, low word first",
                id[2] == 0x22 && id[3] == 0x13 && id[4] == 0x55 && id[5] == 0x3D);
    host_expect("no label: NO NAME, blanks after", memcmp(&id[6], "NO NAME    ", 11) == 0);
    host_expect("the file system's name, blanks after", memcmp(&id[17], "FAT     ", 8) == 0);
    strcpy(volume_label, "MYDISK");
    call(&regs, 0x440D, 0, 0x0866, 0x300);
    cpu_read(&vm, regs.ds, 0x300, id, sizeof(id));
    host_expect("BL 0, the current drive's; its label", memcmp(&id[6], "MYDISK     ", 11) == 0);
    host_expect_u32("a drive with no volume: 15", call(&regs, 0x440D, 1, 0x0866, 0x300), 15);
    host_expect("with the carry", carried(&regs));
    memset(id, 0xEE, sizeof(id));
    cpu_write(&vm, regs.ds, 0x300, id, sizeof(id));
    call(&regs, 0x6900, 3, 0, 0x300);
    cpu_read(&vm, regs.ds, 0x300, id, sizeof(id));
    host_expect("6900h gives the same", !carried(&regs) && id[0] == 0 && id[5] == 0x3D &&
                                            memcmp(&id[6], "MYDISK     FAT     ", 19) == 0);
    call(&regs, 0x6901, 3, 0, 0x300);
    host_expect("6901h, which would write it, is refused", carried(&regs));

    cpu_write(&vm, regs.ds, 0x200, "C:\\", 4);
    regs.es = regs.ds;
    regs.edi = 0x380;
    call(&regs, 0x7303, 0, 0x2C, 0x200);
    host_expect("7303h on C:\\", !carried(&regs));
    cpu_read(&vm, regs.ds, 0x380, space, sizeof(space));
    host_expect_u32("its size first", (uint32_t) (space[0] | (space[1] << 8)), 0x2C);
    host_expect_u32("sectors a cluster", space[4], 8);
    host_expect_u32("bytes a sector", (uint32_t) (space[8] | (space[9] << 8)), 512);
    host_expect_u32("free clusters, not fitted to 36h's words",
                    (uint32_t) (space[12] | (space[13] << 8) | (space[14] << 16)), 400000);
    host_expect_u32("all clusters", (uint32_t) (space[16] | (space[17] << 8) | (space[18] << 16)),
                    1000000);
    host_expect_u32("free sectors", (uint32_t) (space[20] | (space[21] << 8) | (space[22] << 16)),
                    3200000);
    regs.edi = 0x380;
    host_expect_u32("a buffer under 2Ch: 18h", call(&regs, 0x7303, 0, 0x20, 0x200), 0x18);
    host_expect("with the carry", carried(&regs));
}

/* 60h on the text at DS:200h: what ES:300h holds after it, or "" when it failed. */
static void true_name_of(GuestRegs *regs, const char *path, char *name_out)
{
    cpu_write(&vm, regs->ds, 0x200, path, (uint32_t) strlen(path) + 1U);
    cpu_write(&vm, regs->ds, 0x300, "", 1);
    regs->es = regs->ds;
    regs->esi = 0x200;
    regs->edi = 0x300;
    call(regs, 0x6000, 0, 0, 0);
    cpu_read(&vm, regs->ds, 0x300, name_out, 63);
    name_out[63] = '\0';
}

/* 60h, TRUENAME's call: names as Windows 95's TRUENAME showed them (D2's C3.1). */
static void test_true_name(void)
{
    GuestRegs regs = start_files(0x6000, "A.TXT");
    char name[64];

    dos_start(&vm, &dos, &with_dirs, &drive, dos.psp);
    strcpy(current_dir, "D2\\WORK");
    true_name_of(&regs, "A.TXT", name);
    host_expect_string("a name in the current directory", name, "C:\\D2\\WORK\\A.TXT");
    host_expect("no carry", !carried(&regs));
    true_name_of(&regs, "C:\\D2\\DATA\\..\\DATA\\FILE1.TXT", name);
    host_expect_string(".. taken away", name, "C:\\D2\\DATA\\FILE1.TXT");
    true_name_of(&regs, "C:\\D2\\DATA\\Long Folder Name", name);
    host_expect_string("a long name cut to eight, in capitals", name, "C:\\D2\\DATA\\LONG FOL");
    true_name_of(&regs, ".", name);
    host_expect_string("TRUENAME alone: the current directory", name, "C:\\D2\\WORK");
    true_name_of(&regs, "..\\..\\..", name);
    host_expect_string("no .. past the root", name, "C:\\");
    true_name_of(&regs, "c:/x/verylongname.textfile", name);
    host_expect_string("eight, then three after the dot", name, "C:\\X\\VERYLONG.TEX");
    true_name_of(&regs, "B:X", name);
    host_expect_string("a drive with no current directory", name, "");
    host_expect("with the carry", carried(&regs));
    strcpy(current_dir, "D16");
}

/* What the host is asked for when a call from before long names is given one, 4Eh for them all. */
static void test_old_names(void)
{
    static const struct
    {
        const char *given;
        const char *asked;
    } names[] = {
        {"misc/gnuchess.lang", "MISC/GNUCHESS.LAN"},
        {"c:\\A longfolder.name\\..\\eightlet.ext", "c:\\A LONGFO.NAM\\..\\EIGHTLET.EXT"},
        {"..\\.\\ninechars", "..\\NINECHAR"},
        {"C:nine_char.t", "C:NINE_CHA.T"},
        {"*wild.te*t", "*.TE*"},
        {"nothing_after.", "NOTHING_."},
        {"c:\\root .txt ", "c:\\ROOT.TXT"},
        {"c:\\a b. txt", "c:\\A B. TX"},
        {"c:\\fo\\one.txt\\.", "c:\\FO\\ONE.TXT"},
        {"c:\\.\\root.txts", "c:\\ROOT.TXT"},
    };
    GuestRegs regs = start_files(0x4E00, "");

    dos_start(&vm, &dos, &with_dirs, &drive, dos.psp);
    for (uint32_t at = 0; at < sizeof(names) / sizeof(names[0]); at++) {
        memset(searched, 0, sizeof(searched));
        cpu_write(&vm, regs.ds, 0x280, names[at].given, (uint32_t) strlen(names[at].given) + 1U);
        call(&regs, 0x4E00, 0, 0, 0x280);
        host_expect_string("a name cut", searched, names[at].asked);
    }
}

static uint32_t folders_asked;

static bool ask_folder(void *context, const char *path, uint16_t *error_out)
{
    (void) context;
    (void) path;
    (void) error_out;
    folders_asked++;

    return true;
}

/*
 * A name that is none is refused by each call with Windows 95's error (Q138ODD),
 * before the system is asked for anything, and never cut to another file's: 0
 * where the call goes on with it.
 */
static void test_refused_names(void)
{
    static const uint16_t calls[] = {0x3D00, 0x4100, 0x4300, 0x5600,
                                     0x3900, 0x3B00, 0x4E00, 0x6000};
    static const struct
    {
        const char *name;
        uint16_t errors[8];
    } names[] = {
        {"C:\\A.TXT\r", {2, 2, 2, 2, 3, 3, 3, 2}},
        {"C:\\A.TXT\x01", {2, 2, 2, 2, 3, 3, 3, 2}},
        {"C:\\A.TXT|", {2, 2, 2, 2, 3, 3, 3, 2}},
        {"C:\\A.TXTXX<", {2, 2, 2, 2, 3, 3, 3, 2}},
        {"C:\\A+B.TXT", {2, 2, 2, 2, 3, 3, 3, 2}},
        {"C:\\A.TXT.X", {2, 2, 2, 2, 3, 3, 3, 2}},
        {"C:\\ A.TXT", {2, 2, 2, 2, 3, 3, 3, 2}},
        {"C:\\D\r\\A.TXT", {3, 3, 3, 3, 3, 3, 3, 3}},
        {"C:\\D..\\A.TXT", {3, 3, 3, 3, 3, 3, 3, 3}},
        {"C:\\..\\A.TXT", {3, 3, 3, 3, 3, 3, 3, 3}},
        {"C:\\\\A.TXT", {5, 5, 5, 5, 5, 3, 0x12, 0x35}},
        {"\\\\X\\A.TXT", {5, 5, 5, 5, 5, 3, 0x12, 0x35}},
        {"C:\\A.TXT\\", {3, 3, 3, 3, 3, 0, 3, 0}},
        {"C:\\D*\\A.TXT", {2, 2, 2, 2, 3, 3, 3, 2}},
        {"C:\\*.TXT", {2, 2, 2, 2, 3, 3, 0, 0}},
        {"", {2, 3, 3, 3, 3, 3, 3, 3}},
        {"C:", {5, 2, 3, 0, 5, 0, 3, 0}},
        {"C:\\", {5, 2, 0, 0, 5, 0, 0x12, 0}},
    };
    GuestRegs regs = start_files(0x4E00, "");
    DosOs os = with_dirs;
    char said[64];

    os.dir_make = ask_folder;
    os.dir_set = ask_folder;
    dos_start(&vm, &dos, &os, &drive, dos.psp);
    for (uint32_t at = 0; at < sizeof(names) / sizeof(names[0]); at++) {
        for (uint32_t which = 0; which < sizeof(calls) / sizeof(calls[0]); which++) {
            uint16_t wanted = names[at].errors[which];

            if (wanted == 0) {
                continue;
            }
            memset(searched, 0, sizeof(searched));
            folders_asked = 0;
            cpu_write(&vm, regs.ds, 0x280, names[at].name, (uint32_t) strlen(names[at].name) + 1U);
            cpu_write(&vm, regs.ds, 0x300, "B.TXT", 6);
            regs.esi = 0x280;
            regs.es = regs.ds;
            regs.edi = 0x300;
            call(&regs, calls[which], 0, 0, 0x280);
            snprintf(said, sizeof(said), "%04X by \"%.40s\"", calls[which], names[at].name);
            host_expect(said, carried(&regs) && (regs.eax & 0xFFFFU) == wanted);
            host_expect("nothing is asked of the system",
                        searched[0] == '\0' && folders_asked == 0);
        }
    }
}

/*
 * 11h and 12h: names an FCB's name matches, into the DTA as an FCB and its
 * directory entry; with an extended FCB's label attribute alone, the label
 * (DIR's, D2's SP5 c119: none there, AL FFh).
 */
static void test_fcb_find(void)
{
    static const uint8_t label_fcb[] = {0xFF, 0,   0,   0,   0,   0,   0x08, 3, '?', '?', '?', '?',
                                        '?',  '?', '?', '?', '?', '?', '?',  0, 0,   0,   0};
    /* As long as an FCB is: the search's record takes more of it than the name. */
    static const uint8_t names_fcb[37] = {0, '?', '?', '?', '?', '?', '?', '?', '?', 'T', 'X', 'T'};
    GuestRegs regs = start_files(0x1100, "A.TXT");
    /* As long as a DTA with 4Eh's find in it, the longest of the three. */
    uint8_t found[0x2B];

    dos_start(&vm, &dos, &with_dirs, &drive, dos.psp);
    host_expect_u32("3Ch: a file to find", call(&regs, 0x3C00, 0, 0, 0x200), 5);
    call(&regs, 0x3E00, 5, 0, 0);
    call(&regs, 0x1A00, 0, 0, 0x400);
    volume_label[0] = '\0';
    cpu_write(&vm, regs.ds, 0x300, label_fcb, sizeof(label_fcb));
    host_expect_u32("11h for the label, none there: AL FFh",
                    call(&regs, 0x1100, 0, 0, 0x300) & 0xFF, 0xFF);
    strcpy(volume_label, "MYDISK");
    host_expect_u32("a label there: AL 00h", call(&regs, 0x1100, 0, 0, 0x300) & 0xFF, 0x00);
    cpu_read(&vm, regs.ds, 0x400, found, sizeof(found));
    host_expect("as an extended FCB: FFh, the label's attribute",
                found[0] == 0xFF && found[6] == 0x08);
    host_expect_u32("its drive, C:", found[7], 3);
    host_expect("the label's 11 bytes", memcmp(&found[8], "MYDISK     ", 11) == 0);
    host_expect_u32("the entry's attribute", found[19], 0x08);
    host_expect_u32("12h after a label: nothing more", call(&regs, 0x1200, 0, 0, 0x300) & 0xFF,
                    0xFF);

    /* The same by 4Eh, whose pattern matches a file as well. */
    cpu_write(&vm, regs.ds, 0x200, "C:\\*.*", 7);
    strcpy(volume_label, "MYDISKNAMED");
    host_expect("4Eh for the label finds it",
                call(&regs, 0x4E00, 0, 0x08, 0x200) == 0 && !carried(&regs));
    cpu_read(&vm, regs.ds, 0x400, found, sizeof(found));
    host_expect_u32("with its attribute", found[0x15], 0x08);
    host_expect_string("its name in two parts", (const char *) &found[0x1E], "MYDISKNA.MED");
    host_expect_u32("4Fh after it: nothing more", call(&regs, 0x4F00, 0, 0, 0), 0x12);
    volume_label[0] = '\0';
    host_expect_u32("4Eh with no label there: no file instead", call(&regs, 0x4E00, 0, 0x08, 0x200),
                    0x12);
    host_expect("which is said", carried(&regs));
    strcpy(volume_label, "MYDISK");

    cpu_write(&vm, regs.ds, 0x300, names_fcb, sizeof(names_fcb));
    host_expect_u32("11h for names: AL 00h", call(&regs, 0x1100, 0, 0, 0x300) & 0xFF, 0x00);
    host_expect_string("the search's pattern, on the current drive", searched, "C:*.TXT");
    host_expect_u32("a plain FCB's attributes: none", searched_attributes, 0);
    cpu_read(&vm, regs.ds, 0x400, found, sizeof(found));
    host_expect_u32("the drive first", found[0], 3);
    host_expect("then the name's 11 bytes", memcmp(&found[1], "A       TXT", 11) == 0);
    host_expect_u32("the size", (uint32_t) (found[29] | (found[30] << 8)), named("A.TXT")->size);
    host_expect_u32("12h: no more", call(&regs, 0x1200, 0, 0, 0x300) & 0xFF, 0xFF);
}

/*
 * 29h on the text at DS:200h into the FCB at DS:300h, which starts as @p fcb
 * with four bytes of EEh after it; SI's place after the call.
 */
static uint16_t parse(GuestRegs *regs, uint8_t options, const char *text, const char *fcb,
                      uint8_t *drive_out, char *name_out)
{
    static const uint8_t filler[4] = {0xEE, 0xEE, 0xEE, 0xEE};

    cpu_write(&vm, regs->ds, 0x200, text, (uint32_t) strlen(text) + 1U);
    cpu_write(&vm, regs->ds, 0x300, fcb, 12);
    cpu_write(&vm, regs->ds, 0x30C, filler, sizeof(filler));
    regs->es = regs->ds;
    regs->esi = 0x200;
    regs->edi = 0x300;
    call(regs, (uint16_t) (0x2900 | options), 0, 0, 0);
    cpu_read(&vm, regs->ds, 0x300, drive_out, 1);
    cpu_read(&vm, regs->ds, 0x301, name_out, 11);
    name_out[11] = '\0';

    return (uint16_t) (regs->esi & 0xFFFF);
}

/* 29h: a file name into an FCB, as COMMAND.COM fills a child's two from its words (D2's C6.2). */
static void test_parse(void)
{
    GuestRegs regs = start_files(0x2900, "B.TXT");
    uint8_t fcb_drive = 0;
    uint8_t after[4];
    char name[12];

    dos_start(&vm, &dos, &with_dirs, &drive, dos.psp);
    host_expect_u32("blanks skipped, a name and extension: SI past them",
                    parse(&regs, 0x01, "  b.txt rest", "XXXXXXXXXXXX", &fcb_drive, name), 0x207);
    host_expect_u32("AL 00h", regs.eax & 0xFF, 0x00);
    host_expect_u32("the default drive", fcb_drive, 0);
    host_expect_string("in capitals, the name padded", name, "B       TXT");
    cpu_read(&vm, regs.ds, 0x30C, after, sizeof(after));
    host_expect_u32("the current block and record size set to 0",
                    (uint32_t) (after[0] | after[1] | after[2] | after[3]), 0);
    host_expect_u32("a separator skipped, a drive, a wildcard",
                    parse(&regs, 0x01, ";c:*.dat", "XXXXXXXXXXXX", &fcb_drive, name), 0x208);
    host_expect_u32("AL 01h for the wildcard", regs.eax & 0xFF, 0x01);
    host_expect_u32("drive 3, C:", fcb_drive, 3);
    host_expect_string("* is ?s to the field's end", name, "????????DAT");
    host_expect_u32("blanks skipped without bit 0 too",
                    parse(&regs, 0x00, "  x", "XXXXXXXXXXXX", &fcb_drive, name), 0x203);
    host_expect_string("then the name", name, "X          ");
    host_expect_u32("no separator skipped without bit 0",
                    parse(&regs, 0x00, ";c:x", "XXXXXXXXXXXX", &fcb_drive, name), 0x200);
    parse(&regs, 0x00, "z:x", "XXXXXXXXXXXX", &fcb_drive, name);
    host_expect_u32("a drive that is not there: AL FFh", regs.eax & 0xFF, 0xFF);
    host_expect_u32("its number all the same", fcb_drive, 26);
    host_expect_string("and the name after it", name, "X          ");
    host_expect_u32("a switch parses as no name, SI where it was",
                    parse(&regs, 0x01, "/O:C:\\D2\\X.TXT", "XXXXXXXXXXXX", &fcb_drive, name),
                    0x200);
    host_expect_string("the FCB blank", name, "           ");
    host_expect_u32("AL 00h", regs.eax & 0xFF, 0x00);
    parse(&regs, 0x0C, "", "\x05OLDNAME OLD", &fcb_drive, name);
    host_expect_string("AL's bits 2 and 3 keep the name and extension", name, "OLDNAME OLD");
    host_expect_u32("bit 1 clear: no drive given is 0", fcb_drive, 0);
    parse(&regs, 0x02, "", "\x05OLDNAME OLD", &fcb_drive, name);
    host_expect_u32("bit 1 keeps the drive", fcb_drive, 5);
    host_expect_string("bits 2 and 3 clear: blanks", name, "           ");
    parse(&regs, 0x0C, "new.", "\x05OLDNAME OLD", &fcb_drive, name);
    host_expect_string("a dot gives an extension, an empty one", name, "NEW        ");
    host_expect_u32("past eight and three, the rest read and dropped",
                    parse(&regs, 0x00, "verylongname.text", "XXXXXXXXXXXX", &fcb_drive, name),
                    0x211);
    host_expect_string("eight, then three", name, "VERYLONGTEX");
    host_expect_u32("a second dot ends it",
                    parse(&regs, 0x00, "a.b.c", "XXXXXXXXXXXX", &fcb_drive, name), 0x203);
    host_expect_u32("a backslash ends it, SI there",
                    parse(&regs, 0x01, "echo\\backslash", "XXXXXXXXXXXX", &fcb_drive, name), 0x204);
    host_expect_string("the name before it", name, "ECHO       ");
}

/* The PSP's tail @p tail into its two FCBs; their names, and the entry's AX. */
static uint16_t tail_fcbs(const char *tail, char *first_out, char *second_out)
{
    uint8_t count = (uint8_t) strlen(tail);
    uint8_t end = 0x0D;
    uint16_t ax;

    cpu_write(&vm, dos.psp, 0x80, &count, 1);
    cpu_write(&vm, dos.psp, 0x81, tail, count);
    cpu_write(&vm, dos.psp, (uint16_t) (0x81U + count), &end, 1);
    ax = dos_tail_fcbs(&vm, &dos, dos.psp);
    cpu_read(&vm, dos.psp, 0x5D, first_out, 11);
    first_out[11] = '\0';
    cpu_read(&vm, dos.psp, 0x6D, second_out, 11);
    second_out[11] = '\0';

    return ax;
}

/* A first program's FCBs from its tail, as Windows 95 fills them (D2's AP1 and AP2, D1ENV). */
static void test_tail_fcbs(void)
{
    char first[12];
    char second[12];

    start_files(0x2900, "B.TXT");
    dos_start(&vm, &dos, &with_dirs, &drive, dos.psp);
    host_expect_u32("a word: AX 0", tail_fcbs(" AP1", first, second), 0);
    host_expect_string("the first FCB, its name", first, "AP1        ");
    host_expect_string("the second blank", second, "           ");
    tail_fcbs(" /X:7 AP2", first, second);
    host_expect_string("a switch first: the first blank", first, "           ");
    host_expect_string("and the second, from where the first stopped", second, "           ");
    tail_fcbs(" /O:C:\\D1\\OUT\\D1ENV.TXT a b c", first, second);
    host_expect_string("D1ENV's tail: blank", first, "           ");
    tail_fcbs(" a b.txt", first, second);
    host_expect_string("two words: the first", first, "A          ");
    host_expect_string("the second, its extension", second, "B       TXT");
    tail_fcbs(",x", first, second);
    host_expect_string("one separator skipped", first, "X          ");
    host_expect_u32("the first's drive not there: AL FFh", tail_fcbs(" z:x c:y", first, second),
                    0x00FF);
    host_expect_u32("the second's: AH FFh", tail_fcbs(" c:x z:y", first, second), 0xFF00);
}

void test_vmhost_dos(void)
{
    test_files();
    test_no_files();
    test_device_state();
    test_dirs();
    test_name_clash();
    test_parse();
    test_tail_fcbs();
    test_redirected();
    test_verify();
    test_drive_kinds();
    test_volume();
    test_fcb_find();
    test_true_name();
    test_old_names();
    test_refused_names();
    test_writes();
    test_version();
    test_vectors();
    test_ends();
    test_not_built();
    test_reflected();
    test_unserved();
    test_chained();
    test_sectors();
    test_ports();
    test_wide_ports();
    test_port_strings();
    test_port_runs();
    test_faults();
    test_wide();
    test_narrow();
    test_ports_big();
    test_port_strings_big();
}
