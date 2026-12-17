/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The BIOS from a component (ADR-401): given the BIOS's megabyte and the
 * unowned ports, it asks the video BIOS for its mode through the real
 * interrupt table, asks for VBE's information and each mode's, and says
 * which interrupts the calls went through; then a port the kernel keeps ends
 * a run, and a loop ends at its time.
 */

#include <stdbool.h>
#include <stdint.h>

#include "microkit.h"
#include "real_mode.h"
#include "test_print.h"

#include "forever95/component_abi.h"

#define CALL_MILLISECONDS 1000U
#define VBE_SUCCESS 0x004FU
#define VBE_INFO_AT REAL_MODE_SCRATCH
#define VBE_MODE_AT (REAL_MODE_SCRATCH + 0x200U)
#define VBE_LIST_MAX 128U

static RealModeTrace trace;

static void print_hex(uint32_t value, uint32_t digits)
{
    static const char hex[] = "0123456789ABCDEF";

    for (uint32_t i = digits; i > 0; i--) {
        microkit_dbg_putc(hex[(value >> ((i - 1U) * 4U)) & 0xFU]);
    }
}

static void say_result(const char *what, real_mode_result_t result, const BiosRun *run)
{
    microkit_dbg_puts(what);
    microkit_dbg_puts(" failed: ");
    test_print_number((unsigned int) result);
    microkit_dbg_puts(" vector ");
    print_hex(run->vector, 2U);
    microkit_dbg_puts(" port ");
    print_hex(run->address, 4U);
    microkit_dbg_puts("\n");
}

static uint16_t read_u16(uint32_t linear)
{
    uint16_t value;

    real_mode_read(linear, &value, sizeof(value));

    return value;
}

static uint32_t read_u32(uint32_t linear)
{
    uint32_t value;

    real_mode_read(linear, &value, sizeof(value));

    return value;
}

static void ask_mode(void)
{
    BiosRun run = {.eax = 0x0F00U};
    real_mode_result_t result = real_mode_interrupt(0x10U, &run, CALL_MILLISECONDS, &trace);

    if (result != RealModeDone) {
        say_result("INT 10h AH=0Fh", result, &run);
        return;
    }
    microkit_dbg_puts("video mode ");
    print_hex(run.eax & 0xFFU, 2U);
    microkit_dbg_puts(", ");
    test_print_number((unsigned int) ((run.eax >> 8) & 0xFFU));
    microkit_dbg_puts(" columns\n");
}

static void ask_vbe(void)
{
    static const char signature[4] = {'V', 'B', 'E', '2'};
    BiosRun run = {.eax = 0x4F00U, .es = VBE_INFO_AT >> 4, .edi = 0};

    real_mode_write(VBE_INFO_AT, signature, sizeof(signature));

    real_mode_result_t result = real_mode_interrupt(0x10U, &run, CALL_MILLISECONDS, &trace);

    if (result != RealModeDone || (run.eax & 0xFFFFU) != VBE_SUCCESS) {
        say_result("VBE 4F00h", result, &run);
        return;
    }

    uint32_t list = read_u32(VBE_INFO_AT + 14U);
    uint16_t modes[VBE_LIST_MAX];
    uint32_t count = 0;

    microkit_dbg_puts("VBE ");
    print_hex(read_u16(VBE_INFO_AT + 4U), 4U);
    microkit_dbg_puts(", ");
    test_print_number((unsigned int) read_u16(VBE_INFO_AT + 18U) * 64U);
    microkit_dbg_puts(" KiB\n");

    /* The list may lie in the block the next call overwrites: copied first. */
    while (count < VBE_LIST_MAX) {
        uint16_t mode = read_u16(((list >> 16) << 4) + (list & 0xFFFFU) + count * 2U);

        if (mode == 0xFFFFU) {
            break;
        }
        modes[count++] = mode;
    }
    for (uint32_t i = 0; i < count; i++) {
        BiosRun info = {.eax = 0x4F01U, .ecx = modes[i], .es = VBE_MODE_AT >> 4, .edi = 0};

        result = real_mode_interrupt(0x10U, &info, CALL_MILLISECONDS, &trace);
        if (result != RealModeDone || (info.eax & 0xFFFFU) != VBE_SUCCESS) {
            say_result("VBE 4F01h", result, &info);
            return;
        }
        if (read_u16(VBE_MODE_AT + 18U) != 640U || read_u16(VBE_MODE_AT + 20U) != 480U) {
            continue;
        }
        microkit_dbg_puts("mode ");
        print_hex(modes[i], 4U);
        microkit_dbg_puts(" 640x480x");
        test_print_number(((unsigned int) read_u16(VBE_MODE_AT + 24U) >> 8) & 0xFFU);
        microkit_dbg_puts(" attributes ");
        print_hex(read_u16(VBE_MODE_AT), 4U);
        microkit_dbg_puts(" model ");
        test_print_number(((unsigned int) read_u16(VBE_MODE_AT + 26U) >> 8) & 0xFFU);
        microkit_dbg_puts(" at ");
        print_hex(read_u32(VBE_MODE_AT + 40U), 8U);
        microkit_dbg_puts("\n");
    }
}

static void say_interrupts(void)
{
    microkit_dbg_puts("interrupts");
    for (uint32_t vector = 0; vector < 256U; vector++) {
        if (trace.interrupts[vector] != 0) {
            microkit_dbg_puts(" ");
            print_hex(vector, 2U);
            microkit_dbg_puts("h");
        }
    }
    microkit_dbg_puts("\n");
}

static void try_refusals(void)
{
    static const uint8_t read_pic[] = {0xE4U, 0x21U, 0xF4U};
    static const uint8_t loop[] = {0xEBU, 0xFEU};
    BiosRun run = {0};

    if (real_mode_run_code(read_pic, sizeof(read_pic), &run, CALL_MILLISECONDS) ==
            BIOS_EVENT_PORT &&
        run.address == 0x21U) {
        microkit_dbg_puts("the kernel's port 21h ends a run\n");
    }
    if (real_mode_run_code(loop, sizeof(loop), &run, 50U) == BIOS_EVENT_STOPPED &&
        run.vector == BIOS_STOPPED_DEADLINE) {
        microkit_dbg_puts("a loop ends at its time\n");
    }
}

void init(void)
{
    if (forever95_bios_megabyte() != COMPONENT_BIOS_GIVEN) {
        microkit_dbg_puts("no BIOS megabyte\n");
        return;
    }
    microkit_dbg_puts("given the BIOS megabyte\n");
    ask_mode();
    ask_vbe();
    say_interrupts();
    try_refusals();
}

void notified(microkit_channel ch)
{
    (void) ch;
}
