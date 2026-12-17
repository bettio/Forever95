/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The display driver (ADR-403). It offers the kernel the desktop first, so
 * that nothing draws into a framebuffer the boot loader set any more, then
 * sets the mode itself, as the PC's own video BIOS does it: VBE's modes
 * asked for through the real interrupt table, the deepest 640x480 one with a
 * linear framebuffer set, and that framebuffer mapped. With no VBE, or none
 * of its modes, it shows the desktop in the boot loader's framebuffer; with
 * neither, the desktop is drawn and not shown. Each post the kernel makes it
 * copies onto the screen in the screen's own format, then answers.
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "microkit.h"
#include "present.h"
#include "real_mode.h"
#include "vbe.h"

#include "forever95/component_abi.h"
#include "forever95/display_server.h"

/* The start list leaves it unused, for the kernel. */
#define KERNEL 1U
/* Where the framebuffer goes: past the surface's map. */
#define FRAMEBUFFER_AT 0x20000000U
#define CALL_MILLISECONDS 2000U
#define VBE_SUCCESS 0x004FU
#define VBE_LINEAR 0x4000U
#define VBE_INFO_AT REAL_MODE_SCRATCH
#define VBE_MODE_AT (REAL_MODE_SCRATCH + VBE_INFO_BLOCK_SIZE)
/* "adopt" and its line's end, as the list's file holds it. */
#define CONFIG_SIZE 6U

uintptr_t control_at;
uintptr_t surface_at;

/* A list's configuration: "adopt" goes straight to the boot loader's framebuffer. */
char display_config[CONFIG_SIZE] __attribute__((section(".display_config")));

static PresentScreen screen;
static bool has_screen;
static VbeMode modes[VBE_MODES_MAX];

static void say_hex(uint32_t value, uint32_t digits)
{
    static const char hex[] = "0123456789ABCDEF";

    for (uint32_t i = digits; i > 0; i--) {
        microkit_dbg_putc(hex[(value >> ((i - 1U) * 4U)) & 0xFU]);
    }
}

static void say_number(uint32_t value)
{
    char digits[10];
    uint32_t count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10U);
        value /= 10U;
    } while (value != 0);
    while (count > 0) {
        microkit_dbg_putc(digits[--count]);
    }
}

static void say_screen(void)
{
    say_number(screen.width);
    microkit_dbg_puts("x");
    say_number(screen.height);
    microkit_dbg_puts("x");
    say_number(screen.bits_per_pixel);
}

static bool configured(const char *word)
{
    for (uint32_t i = 0; word[i] != '\0'; i++) {
        if (i >= CONFIG_SIZE || display_config[i] != word[i]) {
            return false;
        }
    }

    return true;
}

/* A VBE call through the BIOS; why it failed, said. */
static bool vbe_call(BiosRun *run, const char *what)
{
    real_mode_result_t result = real_mode_interrupt(0x10U, run, CALL_MILLISECONDS, NULL);

    if (result == RealModeDone && (run->eax & 0xFFFFU) == VBE_SUCCESS) {
        return true;
    }
    microkit_dbg_puts("VBE ");
    microkit_dbg_puts(what);
    microkit_dbg_puts(" failed: ");
    say_number((uint32_t) result);
    microkit_dbg_puts(", AX ");
    say_hex(run->eax & 0xFFFFU, 4U);
    microkit_dbg_puts(", port ");
    say_hex(run->address, 4U);
    microkit_dbg_puts("\n");

    return false;
}

static uint32_t read_modes(const VbeInfo *info)
{
    uint32_t list = ((info->modes >> 16) << 4) + (info->modes & 0xFFFFU);
    uint16_t numbers[VBE_MODES_MAX];
    uint32_t count = 0;

    /* The list may lie in the block the next call fills: read whole first. */
    while (count < VBE_MODES_MAX) {
        uint16_t number;

        real_mode_read(list + count * 2U, &number, sizeof(number));
        if (number == 0xFFFFU) {
            break;
        }
        numbers[count++] = number;
    }

    uint32_t parsed = 0;

    for (uint32_t i = 0; i < count; i++) {
        uint8_t block[VBE_MODE_BLOCK_SIZE];
        BiosRun run = {.eax = 0x4F01U, .ecx = numbers[i], .es = VBE_MODE_AT >> 4};

        if (!vbe_call(&run, "4F01h")) {
            continue;
        }
        real_mode_read(VBE_MODE_AT, block, sizeof(block));
        vbe_mode_parse(block, info->version, numbers[i], &modes[parsed++]);
    }

    return parsed;
}

static void take_mode(const VbeMode *mode)
{
    screen.pixels = (uint8_t *) FRAMEBUFFER_AT;
    screen.width = mode->width;
    screen.height = mode->height;
    screen.pitch = mode->pitch;
    screen.bits_per_pixel = mode->bits_per_pixel;
    screen.red = (PresentField) {mode->red.size, mode->red.position};
    screen.green = (PresentField) {mode->green.size, mode->green.position};
    screen.blue = (PresentField) {mode->blue.size, mode->blue.position};
}

static bool set_mode(const DisplayServerHeader *header)
{
    static const char signature[4] = {'V', 'B', 'E', '2'};
    uint8_t block[VBE_INFO_BLOCK_SIZE];
    VbeInfo info;

    if (forever95_bios_megabyte() != COMPONENT_BIOS_GIVEN) {
        microkit_dbg_puts("no BIOS megabyte\n");
        return false;
    }
    real_mode_write(VBE_INFO_AT, signature, sizeof(signature));

    BiosRun run = {.eax = 0x4F00U, .es = VBE_INFO_AT >> 4};

    if (!vbe_call(&run, "4F00h")) {
        return false;
    }
    real_mode_read(VBE_INFO_AT, block, sizeof(block));
    if (!vbe_info_parse(block, &info)) {
        microkit_dbg_puts("no VESA block\n");
        return false;
    }

    const VbeMode *mode = vbe_choose(modes, read_modes(&info), header->width, header->height);

    if (mode == NULL) {
        microkit_dbg_puts("no mode of the desktop's size with a linear framebuffer\n");
        return false;
    }

    BiosRun set = {.eax = 0x4F02U, .ebx = mode->number | VBE_LINEAR};

    if (!vbe_call(&set, "4F02h")) {
        return false;
    }
    if (forever95_map_framebuffer(mode->base, mode->pitch * mode->height, (void *) FRAMEBUFFER_AT,
                                  NULL) != 1) {
        microkit_dbg_puts("the framebuffer refused\n");
        return false;
    }
    take_mode(mode);
    microkit_dbg_puts("VBE ");
    say_hex(info.version, 4U);
    microkit_dbg_puts(": mode ");
    say_hex(mode->number, 4U);
    microkit_dbg_puts("h, ");
    say_screen();
    microkit_dbg_puts(" at ");
    say_hex(mode->base, 8U);
    microkit_dbg_puts(", pitch ");
    say_number(mode->pitch);
    microkit_dbg_puts("\n");

    return true;
}

static bool adopt_boot_framebuffer(void)
{
    DisplayFramebuffer boot;

    if (forever95_map_framebuffer(0, 0, (void *) FRAMEBUFFER_AT, &boot) != 1) {
        microkit_dbg_puts("no boot framebuffer\n");
        return false;
    }

    VbeMode mode = {.width = boot.width,
                    .height = boot.height,
                    .pitch = boot.pitch,
                    .bits_per_pixel = boot.bits_per_pixel,
                    .base = boot.address,
                    .red = {boot.red_bits, boot.red_shift},
                    .green = {boot.green_bits, boot.green_shift},
                    .blue = {boot.blue_bits, boot.blue_shift}};

    if ((mode.bits_per_pixel != 32U && mode.bits_per_pixel != 24U && mode.bits_per_pixel != 16U &&
         mode.bits_per_pixel != 15U) ||
        mode.red.size > 8U || mode.green.size > 8U || mode.blue.size > 8U) {
        microkit_dbg_puts("the boot framebuffer's pixels are not ones it shows\n");
        return false;
    }
    take_mode(&mode);
    microkit_dbg_puts("the boot loader's framebuffer: ");
    say_screen();
    microkit_dbg_puts(" at ");
    say_hex(boot.address, 8U);
    microkit_dbg_puts(", pitch ");
    say_number(boot.pitch);
    microkit_dbg_puts("\n");

    return true;
}

static PresentDesktop desktop_of(const DisplayServerHeader *header)
{
    return (PresentDesktop) {(const uint8_t *) surface_at, header->width, header->height,
                             header->pitch};
}

void init(void)
{
    DisplayServerHeader *header = (DisplayServerHeader *) control_at;

    header->magic = DISPLAY_SERVER_MAGIC;
    header->version = DISPLAY_SERVER_VERSION;
    if (forever95_offer_display(header, (void *) surface_at, KERNEL) != 1) {
        microkit_dbg_puts("the kernel has a display already\n");
        return;
    }
    if (!configured("adopt")) {
        has_screen = set_mode(header);
    }
    if (!has_screen) {
        has_screen = adopt_boot_framebuffer();
    }
    if (!has_screen) {
        microkit_dbg_puts("no screen: the desktop is drawn and not shown\n");
        return;
    }

    PresentDesktop desktop = desktop_of(header);

    present_clear_outside(&screen, &desktop);
}

void notified(microkit_channel ch)
{
    DisplayServerHeader *header = (DisplayServerHeader *) control_at;
    uint32_t posted = header->posted;

    if (ch != KERNEL || posted == header->presented) {
        return;
    }
    if (has_screen) {
        PresentDesktop desktop = desktop_of(header);

        present_rect(&screen, &desktop, header->left, header->top, header->right, header->bottom);
    }
    header->presented = posted;
    microkit_notify(KERNEL);
}
