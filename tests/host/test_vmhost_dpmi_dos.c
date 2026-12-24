/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a DPMI client asks of DOS, the BIOS and the mouse's driver (ADR-340)
 * on the fake backend. What they answer is held by D3DOS's own run
 * (k32.dpmi_dos16 and k32.dpmi_dos32) and EXEC by a client that runs another
 * (k32.dpmi_inside16 and k32.dpmi_inside32); here is what those leave out:
 * which calls are served where they stand and which go to real mode, what
 * lies where when DOS is asked to start a program, the mouse's handler and
 * its way back, and whatever cannot be done.
 */
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "dos_calls.h"
#include "dpmi.h"
#include "dpmi_state.h"
#include "host_test.h"
#include "segments.h"
#include "vmhost_fake.h"

#define CLIENT_PSP 0x1000U
#define CLIENT_DATA 0x1200U
#define CLIENT_AREA 0x1400U
#define CLIENT_ENVIRONMENT 0x0F01U
#define CLIENT_SP 0x0800U
#define CLIENT_OLD_BREAK 0x20003456U
#define CLIENT_OLD_CRITICAL 0x20003478U
/* Real mode's handlers of the interrupts asked here, the vector its offset. */
#define REAL_HANDLERS 0x3000U
/* DOS's own data, and the ROM, as DOS names them. */
#define DOS_DATA 0x00C9U
#define ROM_SEGMENT 0xF000U

/* What EXEC takes, in the client's data. */
#define NAME_AT 0x0100U
#define TAIL_AT 0x0200U
#define FCB1_AT 0x0300U
#define FCB2_AT 0x0310U
#define BLOCK_AT 0x0400U
/* What the host lays of it in the area: block, tail, control blocks, and the name's room. */
#define GIVEN_TAIL 14U
#define GIVEN_FCB1 (GIVEN_TAIL + 128U)
#define GIVEN_FCB2 (GIVEN_FCB1 + 16U)
#define GIVEN_NAME (GIVEN_FCB2 + 16U)
#define GIVEN_SIZE (GIVEN_NAME + 128U)
#define GIVEN_SP (DPMI_REAL_SP - GIVEN_SIZE)

static Vm vm;
static VmhostFake fake;
static Dos dos;
static DosMemory chain;
static Dpmi dpmi;
static uint32_t client_takes;
/* Which of the host's requests for its own memory finds none, counted from 1. */
static uint32_t client_take_fails;
/* The client at its switch. */
static GuestRegs client;

/* DOSHOST's own services: what they were last asked, whether they know it, and what they do. */
static uint32_t service_calls;
static uint8_t service_vector;
static GuestRegs service_saw;
static bool service_knows;
static void (*service_act)(GuestRegs *regs);

static bool service(void *context, Vm *guest, uint8_t vector, GuestRegs *regs, cpu_next_t *next_out)
{
    (void) context;
    (void) guest;
    service_calls++;
    service_vector = vector;
    service_saw = *regs;
    if (!service_knows) {
        return false;
    }
    if (service_act != NULL) {
        service_act(regs);
    }
    *next_out = CpuGoOn;

    return true;
}

static void *client_take(void *context, uint32_t size)
{
    (void) context;

    return ++client_takes == client_take_fails ? NULL : calloc(1, size);
}

static void client_give(void *context, void *memory)
{
    (void) context;
    free(memory);
}

static const DpmiOs client_os = {client_take, client_give, NULL};
static const DosOs client_dos_os = {.interrupt = service};
static const DpmiAmounts client_amounts = {0, DPMI_NO_LIMIT};

static uint32_t real_vector(uint8_t vector)
{
    uint16_t offset = 0;
    uint16_t segment = 0;

    host_expect("a vector read", cpu_low_read16(&vm, 0, vector * 4U, &offset) &&
                                     cpu_low_read16(&vm, 0, vector * 4U + 2U, &segment));

    return ((uint32_t) segment << 16) | offset;
}

static void set_real_vector(uint8_t vector, uint32_t handler)
{
    host_expect("a vector laid",
                cpu_low_write16(&vm, 0, vector * 4U, (uint16_t) handler) &&
                    cpu_low_write16(&vm, 0, vector * 4U + 2U, (uint16_t) (handler >> 16)));
}

static void client_begin(bool wide)
{
    static const uint8_t asked[] = {0x10, 0x15, 0x21, 0x2F, 0x33, 0x66};
    cpu_next_t next;

    free(vm.segments);
    vmhost_fake_start(&vm, &fake, NULL, 0);
    vm.low = true;
    client_takes = 0;
    client_take_fails = 0;
    service_calls = 0;
    service_knows = true;
    service_act = NULL;
    dos_start(&vm, &dos, &client_dos_os, NULL, CLIENT_PSP);
    dpmi_start(&dpmi, &client_os, NULL, &dos, &chain, &client_amounts);
    host_expect("the host's code laid", dpmi_lay(&vm));
    host_expect("its environment", cpu_low_write16(&vm, CLIENT_PSP, 0x2C, CLIENT_ENVIRONMENT));
    set_real_vector(DPMI_BREAK, CLIENT_OLD_BREAK);
    set_real_vector(DPMI_CRITICAL, CLIENT_OLD_CRITICAL);
    for (uint32_t at = 0; at < sizeof(asked); at++) {
        set_real_vector(asked[at], (REAL_HANDLERS << 16) | asked[at]);
    }
    memset(&client, 0, sizeof(client));
    client.eax = wide ? 1U : 0U;
    client.esp = CLIENT_SP;
    client.eip = DPMI_AT_ENTRY + 1U;
    client.cs = DOS_STUB_SEGMENT;
    client.ds = CLIENT_DATA;
    client.ss = CLIENT_DATA;
    client.es = CLIENT_AREA;
    client.eflags = 0x0202;
    host_expect("a client", dpmi_halt(&dpmi, &vm, &client, &next) && vm.mode == CpuModeProtected);
    client.eip = 0x0100;
    client.ebp = 0xB0B1B2B3U;
    client.esi = 0x51525354U;
    client.edi = 0xD1D2D3D4U;
    client.ecx = 0xC1C2C3C4U;
}

/* INT @p vector in the client with @p eax: the host's to serve, and something goes on. */
static GuestRegs client_int(uint8_t vector, uint32_t eax)
{
    GuestRegs regs = client;
    cpu_next_t next = CpuStop;

    regs.eax = eax;
    host_expect("an INT of the host's",
                dpmi_interrupt(&dpmi, &vm, vector, &regs, &next) && next == CpuGoOn);

    return regs;
}

/* The HLT before @p eip in the ROM, reached in either mode. */
static void client_rom(GuestRegs *regs, uint32_t eip)
{
    cpu_next_t next = CpuStop;

    regs->cs = vm.mode == CpuModeReal ? DOS_STUB_SEGMENT : dpmi_stub_selector(&dpmi);
    regs->eip = eip;
    host_expect("the host's code", dpmi_halt(&dpmi, &vm, regs, &next) && next == CpuGoOn);
}

static uint16_t paragraph_of(uint16_t selector)
{
    uint16_t paragraph = 0xFFFFU;

    (void) dpmi_selector_paragraph(&vm, selector, &paragraph);

    return paragraph;
}

static void act_in_dos(GuestRegs *regs)
{
    regs->ds = 0x2222;
    regs->es = DOS_DATA;
    dos_set_word(&regs->ebx, 0x0181);
}

static void act_table(GuestRegs *regs)
{
    regs->es = 0x2222;
    regs->ds = ROM_SEGMENT;
    dos_set_word(&regs->esi, 0x1234);
}

static void act_swap(GuestRegs *regs)
{
    regs->es = 0x2222;
    regs->ds = DOS_DATA;
    dos_set_word(&regs->esi, 0x0180);
}

static void act_area(GuestRegs *regs)
{
    regs->es = dos.dta_segment;
    cpu_answer(&vm, &regs->ebx, dos.dta_offset);
}

static void test_pointers_narrow(void)
{
    GuestRegs regs;
    uint16_t selector;

    client_begin(false);
    service_act = act_in_dos;
    client.ebx = 0x77770000U;
    regs = client_int(0x21, 0x3400);
    selector = regs.es;
    host_expect_u32("34h: a selector over DOS's segment", paragraph_of(selector), DOS_DATA);
    host_expect_u32("34h: its offset, the upper half kept", regs.ebx, 0x77770181U);
    host_expect_u32("34h: DS the client's", regs.ds, client.ds);
    regs = client_int(0x21, 0x5200);
    host_expect_u32("52h: the same selector", regs.es, selector);
    service_act = act_table;
    regs = client_int(0x21, 0x6300);
    host_expect_u32("6300h: a selector over the ROM", paragraph_of(regs.ds), ROM_SEGMENT);
    host_expect_u32("6300h: its offset", regs.esi, 0x51521234U);
    host_expect_u32("6300h: ES the client's", regs.es, client.es);
    regs = client_int(0x21, 0x6301);
    host_expect_u32("6301h: no pointer, DS the client's", regs.ds, client.ds);
    service_act = act_swap;
    regs = client_int(0x21, 0x5D06);
    host_expect("5D06h: both the client's", regs.ds == client.ds && regs.es == client.es);
    host_expect_u32("5D06h: the offset as it is", regs.esi, 0x51520180U);
    service_act = act_area;
    regs = client_int(0x21, 0x2F00);
    host_expect_u32("2Fh: the client's own selector", regs.es, client.es);
}

static void test_pointers_wide(void)
{
    CpuDescriptor descriptor = {0, 0};
    GuestRegs regs;
    uint16_t selector;

    client_begin(true);
    service_act = act_in_dos;
    client.ebx = 0x77770000U;
    regs = client_int(0x21, 0x3400);
    selector = regs.es;
    host_expect("34h: a selector", cpu_segment_get(&vm, selector, &descriptor));
    host_expect_u32("34h: from the first byte", paragraph_of(selector), 0);
    host_expect_u32("34h: over the first megabyte", descriptor.low, 0x0000FFFFU);
    host_expect_u32("34h: by bytes, for data", descriptor.high, 0x000FF200U);
    host_expect_u32("34h: the whole address", regs.ebx, (DOS_DATA * 16U) + 0x0181U);
    service_act = act_table;
    regs = client_int(0x21, 0x6300);
    host_expect_u32("6300h: the same selector", regs.ds, selector);
    host_expect_u32("6300h: the whole address", regs.esi, (ROM_SEGMENT * 16U) + 0x1234U);

    /* The client may free it, as it may 0002h's, and still has it. */
    client.ebx = selector;
    regs = client_int(0x31, 0x0001);
    host_expect_u32("0001h: as if freed", regs.eflags & CPU_FLAG_CARRY, 0);
    host_expect("0001h: there still", cpu_selector_taken(&vm, selector));

    dpmi_program_ends(&dpmi, &vm, CLIENT_PSP);
    host_expect("its end frees it", !cpu_selector_taken(&vm, selector));
}

/* The table full: a null selector, for either width. */
static void test_pointers_none(void)
{
    for (uint32_t wide = 0; wide < 2; wide++) {
        GuestRegs regs;

        client_begin(wide != 0);
        for (uint32_t index = 0; index < CPU_SELECTORS; index++) {
            (void) cpu_selectors_take(&vm, CPU_SELECTOR(index), 1);
        }
        service_act = act_in_dos;
        regs = client_int(0x21, 0x3400);
        host_expect_u32("no selector left: null", regs.es, 0);
    }
}

/* DOS ends the program: its parent's transfer area is DOS's again, and the client is gone. */
static void act_end(GuestRegs *regs)
{
    (void) regs;
    dos.dta_segment = 0x3456;
    dos.dta_offset = 0x0078;
    dpmi_program_ends(&dpmi, &vm, CLIENT_PSP);
}

static void test_end(void)
{
    client_begin(true);
    service_act = act_end;
    (void) client_int(0x21, 0x4C00);
    host_expect("no client, in real mode", dpmi.client == NULL && vm.mode == CpuModeReal);
    host_expect("the parent's area left to it",
                dos.dta_segment == 0x3456 && dos.dta_offset == 0x0078);
}

static void test_psp(void)
{
    GuestRegs regs;
    uint16_t other;

    client_begin(true);
    client.ebx = client.es;
    (void) client_int(0x21, 0x5000);
    host_expect_u32("50h: its own by its selector", dos.psp, CLIENT_PSP);
    client.ebx = 0x88880000U;
    regs = client_int(0x21, 0x6200);
    host_expect_u32("62h: the selector it has", regs.ebx, 0x88880000U | client.es);

    client.ebx = 0x0800;
    regs = client_int(0x31, 0x0002);
    other = (uint16_t) regs.eax;
    client.ebx = other;
    (void) client_int(0x21, 0x5000);
    host_expect_u32("50h: another program's", dos.psp, 0x0800);
    regs = client_int(0x21, 0x5100);
    host_expect_u32("51h: that one's selector", regs.ebx, other);

    client.ebx = dpmi.client->stack_selector;
    (void) client_int(0x21, 0x5000);
    host_expect_u32("50h: past the first megabyte is no PSP", dos.psp, 0x0800);
    host_expect("a segment between two paragraphs",
                dpmi_describe(&vm, other, 0x00010008U, 0xFFFF, DPMI_DATA, false));
    client.ebx = other;
    (void) client_int(0x21, 0x5000);
    host_expect_u32("50h: nor is that", dos.psp, 0x0800);
    client.ebx = CPU_SELECTOR(400);
    (void) client_int(0x21, 0x5000);
    host_expect_u32("50h: nor a selector nobody has", dos.psp, 0x0800);
    host_expect_u32("none of them DOS's to serve", service_calls, 0);
}

/* Real mode was entered at the handler of @p vector with the area as its stack. */
static void expect_real(uint8_t vector, const GuestRegs *regs)
{
    host_expect("in real mode", vm.mode == CpuModeReal);
    host_expect_u32("its handler's segment", regs->cs, REAL_HANDLERS);
    host_expect_u32("its handler", regs->eip, vector);
    host_expect_u32("on the area", regs->ss, CLIENT_AREA);
}

static void test_video(void)
{
    GuestRegs regs;

    client_begin(true);
    regs = client_int(0x10, 0x1301);
    host_expect_u32("a string of the client's: DOSHOST's own", service_vector, 0x10);
    host_expect_u32("with its selector", service_saw.es, client.es);
    host_expect_u32("and its whole offset", service_saw.ebp, client.ebp);
    host_expect("in protected mode still", vm.mode == CpuModeProtected);
    service_knows = false;
    regs = client_int(0x10, 0x1301);
    expect_real(0x10, &regs);

    client_begin(true);
    regs = client_int(0x10, 0x0E41);
    expect_real(0x10, &regs);
    host_expect_u32("a call of registers alone", service_calls, 0);
}

static void act_configuration(GuestRegs *regs)
{
    regs->es = ROM_SEGMENT;
    dos_set_word(&regs->ebx, 0xE6F5);
    regs->eax &= ~0xFF00U;
}

/* INT 15h: C0h's table through a selector, any other call real mode's. */
static void test_system_calls(void)
{
    CpuDescriptor descriptor = {0, 0};
    GuestRegs regs;

    for (uint32_t wide = 0; wide < 2; wide++) {
        client_begin(wide != 0);
        service_act = act_configuration;
        client.ebx = 0x77770000U;
        regs = client_int(0x15, 0xC000);
        host_expect_u32("C0h: the BIOS's own", service_vector, 0x15);
        host_expect_u32("C0h: AH as it says", regs.eax, 0);
        host_expect("C0h: a selector", cpu_segment_get(&vm, regs.es, &descriptor));
        host_expect_u32("C0h: over the ROM, or from the first byte", paragraph_of(regs.es),
                        wide != 0 ? 0 : ROM_SEGMENT);
        host_expect_u32("C0h: the table in it", regs.ebx, wide != 0 ? 0x000FE6F5U : 0x7777E6F5U);
        regs = client_int(0x15, 0x8800);
        expect_real(0x15, &regs);
        host_expect_u32("88h: not asked here", service_calls, 1);
    }

    client_begin(true);
    service_knows = false;
    regs = client_int(0x15, 0xC000);
    expect_real(0x15, &regs);
}

/* INT 2Fh: Windows' own calls where they stand, the extended memory driver's none, others real
 * mode's. */
static void test_multiplex(void)
{
    static const uint32_t unanswered[] = {0x4300, 0x4310, 0x1687};
    GuestRegs expected;
    GuestRegs regs;

    client_begin(true);
    regs = client_int(0x2F, 0xEEEE1600U);
    host_expect_u32("1600h: DOSHOST's own", service_vector, 0x2F);
    expected = client;
    expected.eax = 0xEEEE1600U;
    host_expect("the client's registers", memcmp(&service_saw, &expected, sizeof(regs)) == 0);
    host_expect("in protected mode still", vm.mode == CpuModeProtected);
    for (uint32_t at = 0; at < sizeof(unanswered) / sizeof(unanswered[0]); at++) {
        expected.eax = unanswered[at];
        regs = client_int(0x2F, unanswered[at]);
        host_expect("not answered", memcmp(&regs, &expected, sizeof(regs)) == 0);
        host_expect("nor by real mode", vm.mode == CpuModeProtected);
    }
    host_expect_u32("nor asked", service_calls, 1);
    regs = client_int(0x2F, 0x4A33);
    expect_real(0x2F, &regs);
    host_expect_u32("4A33h: not asked here", service_calls, 1);

    client_begin(true);
    service_knows = false;
    regs = client_int(0x2F, 0x16FF);
    expect_real(0x2F, &regs);
}

/* 168Ah: the extensions by their name alone, and the two calls of their entry point. */
static void test_vendor(void)
{
    static const struct
    {
        const char *name;
        bool found;
    } vendors[] = {{"MS-DO", false}, {"MS-DOSX", false}, {"ms-dos", false}, {"MS-DOS", true}};
    GuestRegs expected;
    GuestRegs regs;
    cpu_next_t next;

    for (uint32_t wide = 0; wide < 2; wide++) {
        client_begin(wide != 0);
        client.esi = wide != 0 ? 0x0100U : 0x77770100U;
        for (uint32_t at = 0; at < sizeof(vendors) / sizeof(vendors[0]); at++) {
            uint8_t name[8] = {0};

            memcpy(name, vendors[at].name, strlen(vendors[at].name));
            host_expect("a name", cpu_write(&vm, client.ds, 0x0100, name, sizeof(name)));
            expected = client;
            expected.eax = 0x5555168AU;
            regs = client_int(0x2F, 0x5555168AU);
            if (vendors[at].found) {
                expected.eax = 0x55551600U;
                expected.es = dpmi.client->rom_selector;
                expected.edi = wide != 0 ? DPMI_AT_VENDOR : 0xD1D20000U | DPMI_AT_VENDOR;
            }
            host_expect(vendors[at].name, memcmp(&regs, &expected, sizeof(regs)) == 0);
        }
        client.ds = 0;
        regs = client_int(0x2F, 0x168A);
        host_expect_u32("a name that is no memory", regs.eax, 0x168A);
    }
    host_expect_u32("none of it asked elsewhere", service_calls, 0);

    regs = client;
    regs.eax = 0x66660000U;
    regs.eflags |= CPU_FLAG_CARRY;
    client_rom(&regs, DPMI_AT_VENDOR + 1U);
    host_expect_u32("0000h: a version", regs.eax, 0x66660100U);
    host_expect_u32("0000h: done", regs.eflags & CPU_FLAG_CARRY, 0);
    regs.eax = 0x66660100U;
    client_rom(&regs, DPMI_AT_VENDOR + 1U);
    host_expect_u32("0100h: no selector", regs.eax, 0x66660100U);
    host_expect_u32("0100h: refused", regs.eflags & CPU_FLAG_CARRY, CPU_FLAG_CARRY);
    host_expect("in protected mode still", vm.mode == CpuModeProtected);

    regs = client_int(0x66, 0);
    regs.cs = DOS_STUB_SEGMENT;
    regs.eip = DPMI_AT_VENDOR + 1U;
    host_expect("there is none in real mode", !dpmi_halt(&dpmi, &vm, &regs, &next));
}

static void test_mouse_calls(void)
{
    GuestRegs regs;

    client_begin(true);
    client.edx = 0x00012345U;
    regs = client_int(0x33, 0x000C);
    host_expect_u32("000Ch: the driver's", service_vector, 0x33);
    host_expect_u32("its handler real mode's", service_saw.es, DOS_STUB_SEGMENT);
    host_expect_u32("in the ROM", service_saw.edx, DPMI_AT_REAL_MOUSE);
    host_expect_u32("for the client's events", service_saw.ecx, client.ecx);
    client.eax = 0x000C;
    host_expect("the client's registers as they were", memcmp(&regs, &client, sizeof(regs)) == 0);
    host_expect_u32("the client's handler", dpmi.client->mouse.offset, 0x00012345U);
    host_expect_u32("by its selector", dpmi.client->mouse.selector, client.es);
    (void) client_int(0x33, 0x0016);
    host_expect_u32("0016h: to the client's memory", service_saw.edx, 0x00012345U);
    host_expect_u32("by its selector too", service_saw.es, client.es);
    (void) client_int(0x33, 0x0017);
    host_expect_u32("0017h: the same", service_calls, 3);
    regs = client_int(0x33, 0x0003);
    expect_real(0x33, &regs);
    host_expect_u32("0003h is real mode's", service_calls, 3);

    /* With no driver there, the call is real mode's, and the handler nobody's. */
    client_begin(false);
    service_knows = false;
    client.edx = 0x0A37;
    regs = client_int(0x33, 0x000C);
    expect_real(0x33, &regs);
    host_expect_u32("the call as the client made it", regs.edx, 0x0A37);
    host_expect_u32("no handler kept", dpmi.client->mouse.selector, 0);
}

/* The driver's far call to the ROM, from real mode's code: @p width a frame's part. */
static void mouse_handled(bool wide, uint32_t width)
{
    GuestRegs real;
    GuestRegs regs;

    client_begin(wide);
    client.edx = 0x99990A37U;
    client.es = client.ds;
    (void) client_int(0x33, 0x000C);
    client.edx = 0;
    regs = client_int(0x66, 0);
    regs.eax = 0xA1A20001U;
    regs.ebx = 0xB1B20002U;
    regs.ecx = 0xC1C20140U;
    regs.edx = 0xD1D20060U;
    regs.esi = 0x5152FFC0U;
    regs.edi = 0x6162FFF0U;
    regs.eflags = 0x0002;
    regs.esp = 0x0100;
    real = regs;
    real.cs = DOS_STUB_SEGMENT;
    real.eip = DPMI_AT_REAL_MOUSE + 1U;
    client_rom(&regs, DPMI_AT_REAL_MOUSE + 1U);
    host_expect("in protected mode", vm.mode == CpuModeProtected);
    host_expect_u32("at the client's handler", regs.eip, wide ? 0x99990A37U : 0x0A37U);
    host_expect_u32("by its selector", regs.cs, client.es);
    host_expect("the driver's words alone",
                regs.eax == 1U && regs.ebx == 2U && regs.ecx == 0x0140U && regs.edx == 0x0060U &&
                    regs.esi == 0xFFC0U && regs.edi == 0xFFF0U && regs.ebp == 0);
    host_expect_u32("interrupts on", regs.eflags & CPU_FLAG_INTERRUPT, CPU_FLAG_INTERRUPT);
    host_expect("the client's data", regs.ds == client.ds && regs.es == client.es);
    host_expect_u32("the host's stack", regs.ss, dpmi.client->stack_selector);
    host_expect_u32("the way back alone on it", regs.esp, DPMI_STACK_SIZE - 2U * width);

    uint8_t frame[8] = {0};

    host_expect("the frame", cpu_read(&vm, regs.ss, regs.esp, frame, 2U * width));
    host_expect_u32("to the host's return", (uint32_t) frame[0] | (frame[1] << 8), DPMI_AT_RETURN);
    host_expect_u32("in the ROM", (uint32_t) frame[width] | (frame[width + 1U] << 8),
                    dpmi_stub_selector(&dpmi));

    /* Its far return, and the driver's routine goes on at the ROM's own. */
    regs.esp += 2U * width;
    regs.eax = 0x12345678U;
    client_rom(&regs, DPMI_AT_RETURN + 1U);
    host_expect("in real mode", vm.mode == CpuModeReal);
    host_expect("as it was", memcmp(&regs, &real, sizeof(regs)) == 0);
    host_expect_u32("a far return there", fake.memory[0xF0000U + DPMI_AT_REAL_MOUSE + 1U], 0xCB);
}

static void test_mouse_handler(void)
{
    GuestRegs before;
    GuestRegs regs;

    mouse_handled(false, 2);
    mouse_handled(true, 4);

    /* A client that has set none, and no client: the ROM's far return is all there is. */
    client_begin(true);
    regs = client_int(0x66, 0);
    before = regs;
    before.cs = DOS_STUB_SEGMENT;
    before.eip = DPMI_AT_REAL_MOUSE + 1U;
    client_rom(&regs, DPMI_AT_REAL_MOUSE + 1U);
    host_expect("nothing entered", vm.mode == CpuModeReal);
    host_expect("nothing changed", memcmp(&regs, &before, sizeof(regs)) == 0);
    dpmi_program_ends(&dpmi, &vm, CLIENT_PSP);
    client_rom(&regs, DPMI_AT_REAL_MOUSE + 1U);
    host_expect("nor with no client", memcmp(&regs, &before, sizeof(regs)) == 0);
}

/* EXEC's parameters in the client's data, the block as its width has it. */
static void exec_lay(bool wide)
{
    static const uint8_t tail[] = {3, ' ', '/', 'x', '\r'};
    static const uint32_t places[] = {TAIL_AT, FCB1_AT, FCB2_AT};
    uint8_t block[18] = {0};
    uint32_t at = wide ? 0 : 2;

    /* A 16-bit block's environment, which nobody reads. */
    if (!wide) {
        block[0] = 0x34;
        block[1] = 0x12;
    }
    for (uint32_t i = 0; i < 3; i++) {
        block[at] = (uint8_t) places[i];
        block[at + 1U] = (uint8_t) (places[i] >> 8);
        at += wide ? 4U : 2U;
        block[at] = (uint8_t) client.ds;
        block[at + 1U] = (uint8_t) (client.ds >> 8);
        at += 2U;
    }
    host_expect("EXEC's parameters",
                cpu_write(&vm, client.ds, NAME_AT, "C:\\CHILD.EXE", 13) &&
                    cpu_write(&vm, client.ds, TAIL_AT, tail, sizeof(tail)) &&
                    cpu_write(&vm, client.ds, FCB1_AT, "1234567890ABCDEF", 16) &&
                    cpu_write(&vm, client.ds, FCB2_AT, "FEDCBA0987654321", 16) &&
                    cpu_write(&vm, client.ds, BLOCK_AT, block, sizeof(block)));
    client.edx = NAME_AT;
    client.ebx = BLOCK_AT;
    client.es = client.ds;
}

static uint32_t low_word(uint16_t segment, uint32_t offset)
{
    uint16_t word = 0;

    host_expect("a word read", cpu_low_read16(&vm, segment, offset, &word));

    return word;
}

static bool low_same(uint16_t segment, uint32_t offset, const char *bytes, uint32_t count)
{
    char there[16];

    return cpu_low_read(&vm, segment, offset, there, count) && memcmp(there, bytes, count) == 0;
}

/* What DOS finds of it in real mode, all of it below @p sp in the segment @p ss. */
static void exec_expect(const GuestRegs *regs, uint16_t ss, uint32_t sp)
{
    host_expect("in real mode", vm.mode == CpuModeReal);
    host_expect_u32("INT 21h's own handler", regs->eip, 0x21);
    host_expect_u32("by its vector", regs->cs, REAL_HANDLERS);
    host_expect_u32("the function", regs->eax & DPMI_WORD, 0x4B00);
    host_expect("one segment for all of it", regs->ss == ss && regs->ds == ss && regs->es == ss);
    host_expect_u32("the stack below it", regs->esp, sp - 6U);
    host_expect_u32("the block", regs->ebx & DPMI_WORD, sp);
    host_expect_u32("the name", regs->edx & DPMI_WORD, sp + GIVEN_NAME);
    host_expect("the name's text", low_same(ss, sp + GIVEN_NAME, "C:\\CHILD.EXE", 13));
    host_expect_u32("the environment its own", low_word(ss, sp), CLIENT_ENVIRONMENT);
    host_expect_u32("the tail's place", low_word(ss, sp + 2U), sp + GIVEN_TAIL);
    host_expect_u32("its segment", low_word(ss, sp + 4U), ss);
    host_expect("the tail", low_same(ss, sp + GIVEN_TAIL, "\003 /x\r", 5));
    host_expect_u32("the first block's place", low_word(ss, sp + 6U), sp + GIVEN_FCB1);
    host_expect_u32("its segment", low_word(ss, sp + 8U), ss);
    host_expect("the first block", low_same(ss, sp + GIVEN_FCB1, "1234567890ABCDEF", 16));
    host_expect_u32("the second's place", low_word(ss, sp + 10U), sp + GIVEN_FCB2);
    host_expect_u32("its segment", low_word(ss, sp + 12U), ss);
    host_expect("the second block", low_same(ss, sp + GIVEN_FCB2, "FEDCBA0987654321", 16));
}

static void exec_and_back(bool wide)
{
    GuestRegs expected;
    GuestRegs regs;

    client_begin(wide);
    exec_lay(wide);
    regs = client_int(0x21, 0x99994B00U);
    exec_expect(&regs, CLIENT_AREA, GIVEN_SP);
    host_expect_u32("DOS asked through its vector alone", service_calls, 0);
    host_expect_u32("the child's INT 23h is not the host's", real_vector(DPMI_BREAK),
                    CLIENT_OLD_BREAK);
    host_expect_u32("nor its INT 24h", real_vector(DPMI_CRITICAL), CLIENT_OLD_CRITICAL);

    /* DOS's IRET after the child, or in its place: an error and the carry. */
    regs.esp = GIVEN_SP;
    regs.eax = 0x11110002U;
    regs.ebx = 0x22222222U;
    regs.eflags = 0x0247;
    client_rom(&regs, DPMI_AT_RETURN + 1U);
    expected = client;
    expected.eax = 0x99990002U;
    expected.eflags |= CPU_FLAG_CARRY;
    host_expect("in protected mode", vm.mode == CpuModeProtected);
    host_expect("AX and the carry, nothing else", memcmp(&regs, &expected, sizeof(regs)) == 0);
    host_expect_u32("INT 23h the host's again", real_vector(DPMI_BREAK), 0xF0000308U);
    host_expect_u32("and INT 24h", real_vector(DPMI_CRITICAL), 0xF000030AU);

    /* And with no error the carry goes, though the client had it set. */
    client.eflags |= CPU_FLAG_CARRY;
    regs = client_int(0x21, 0x4B00);
    regs.esp = GIVEN_SP;
    regs.eflags = 0x0202;
    client_rom(&regs, DPMI_AT_RETURN + 1U);
    host_expect_u32("no carry", regs.eflags & CPU_FLAG_CARRY, 0);
}

/* By a handler of the client's that goes on to the ROM's stub, whose IRET takes the answer. */
static void test_exec_by_stub(void)
{
    GuestRegs regs;
    cpu_next_t next = CpuStop;
    uint16_t flags = 0;

    client_begin(true);
    exec_lay(true);
    client.esp = CLIENT_SP - 12U;
    host_expect("the INT's frame", cpu_write16(&vm, client.ss, CLIENT_SP - 4U, 0x0202));
    client.cs = dpmi_stub_selector(&dpmi);
    client.eip = 0x21U * 2U + 1U;
    client.eax = 0x4B00;
    regs = client;
    host_expect("the stub", dpmi_halt(&dpmi, &vm, &regs, &next) && next == CpuGoOn);
    exec_expect(&regs, CLIENT_AREA, GIVEN_SP);
    regs.esp = GIVEN_SP;
    regs.eax = 8;
    regs.eflags = 0x0203;
    client_rom(&regs, DPMI_AT_RETURN + 1U);
    host_expect_u32("at the stub's IRET", regs.eip, client.eip);
    host_expect("its flags", cpu_read16(&vm, client.ss, CLIENT_SP - 4U, &flags));
    host_expect_u32("with the carry", flags, 0x0203);
}

/* Real mode's code interrupted on a stack of its own: nothing it has there is written over. */
static void test_exec_nested(void)
{
    GuestRegs regs;
    GuestRegs handler;

    client_begin(true);
    exec_lay(true);
    regs = client_int(0x66, 0);
    regs.ss = 0x1800;
    regs.esp = 0x0400;
    host_expect("a handler over it", dpmi_enter_handler(&dpmi, &vm, &regs, 0x1C, 0));
    handler = client;
    client.ss = regs.ss;
    client.esp = regs.esp;
    regs = client_int(0x21, 0x4B00);
    exec_expect(&regs, 0x1800, 0x0400U - GIVEN_SIZE);
    client = handler;

    /* And with no room there DOS is not asked at all. */
    client_begin(true);
    exec_lay(true);
    regs = client_int(0x66, 0);
    regs.ss = 0x1800;
    regs.esp = GIVEN_SIZE + 23U;
    host_expect("a handler over it", dpmi_enter_handler(&dpmi, &vm, &regs, 0x1C, 0));
    regs = client_int(0x21, 0x4B00);
    host_expect("in protected mode", vm.mode == CpuModeProtected);
    host_expect_u32("not enough memory", regs.eax & DPMI_WORD, 8);
    host_expect_u32("the carry", regs.eflags & CPU_FLAG_CARRY, CPU_FLAG_CARRY);
}

static void exec_refused(const char *what, uint32_t eax, uint32_t error)
{
    GuestRegs regs = client_int(0x21, eax);

    host_expect(what, vm.mode == CpuModeProtected);
    host_expect_u32("its error", regs.eax & DPMI_WORD, error);
    host_expect_u32("the carry", regs.eflags & CPU_FLAG_CARRY, CPU_FLAG_CARRY);
    host_expect_u32("INT 23h the host's still", real_vector(DPMI_BREAK), 0xF0000308U);
    host_expect_u32("and INT 24h", real_vector(DPMI_CRITICAL), 0xF000030AU);
}

static void test_exec_refused(void)
{
    GuestRegs regs;
    char name[DOS_PATH_SIZE];

    client_begin(true);
    exec_lay(true);
    exec_refused("4B01h loads nothing", 0x4B01, 1);
    exec_refused("4B03h neither", 0x4B03, 1);
    memset(name, 'A', sizeof(name));
    host_expect("a name with no end", cpu_write(&vm, client.ds, NAME_AT, name, sizeof(name)));
    exec_refused("no name so long", 0x4B00, 3);

    exec_lay(true);
    host_expect("an environment past the megabyte",
                cpu_low_write16(&vm, CLIENT_PSP, 0x2C, dpmi.client->stack_selector));
    exec_refused("none DOS could read", 0x4B00, 10);
    host_expect("no environment", cpu_low_write16(&vm, CLIENT_PSP, 0x2C, 0));
    regs = client_int(0x21, 0x4B00);
    host_expect_u32("none for the child to copy", low_word(CLIENT_AREA, GIVEN_SP), 0);
    host_expect("DOS's to judge", vm.mode == CpuModeReal);

    /* No memory for what is to go on. */
    client_begin(true);
    exec_lay(true);
    client_take_fails = client_takes + 1U;
    exec_refused("no level", 0x4B00, 8);

    /* A vector the program has made its own is the child's too, and stays its own. */
    client_begin(true);
    exec_lay(true);
    set_real_vector(DPMI_BREAK, 0x12345678U);
    regs = client_int(0x21, 0x4B00);
    host_expect_u32("the child's", real_vector(DPMI_BREAK), 0x12345678U);
    regs.esp = GIVEN_SP;
    client_rom(&regs, DPMI_AT_RETURN + 1U);
    host_expect_u32("and after it", real_vector(DPMI_BREAK), 0x12345678U);
}

void test_vmhost_dpmi_dos(void)
{
    test_pointers_narrow();
    test_pointers_wide();
    test_pointers_none();
    test_psp();
    test_end();
    test_video();
    test_system_calls();
    test_multiplex();
    test_vendor();
    test_mouse_calls();
    test_mouse_handler();
    exec_and_back(false);
    exec_and_back(true);
    test_exec_by_stub();
    test_exec_nested();
    test_exec_refused();
    free(vm.segments);
    vm.segments = NULL;
}
