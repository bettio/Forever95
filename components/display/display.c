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
#define SIZES_A_LINE 6U
/* BIOS mode 3, 80 columns by 25 lines of characters, each with its attribute byte. */
#define TEXT_MODE 0x0003U
#define TEXT_SCREEN_AT 0xB8000U
#define TEXT_COLUMNS 80U
#define TEXT_ATTRIBUTE 0x07U
/* "adopt" and its line's end, as the list's file holds it. */
#define CONFIG_SIZE 6U

uintptr_t control_at;
uintptr_t surface_at;

/* A list's configuration: "adopt" goes straight to the boot loader's framebuffer. */
char display_config[CONFIG_SIZE] __attribute__((section(".display_config")));

static PresentScreen screen;
static bool has_screen;
static VbeMode modes[VBE_MODES_MAX];
/* The card as 4F00h described it, its modes, and the framebuffer mapped once for them all. */
static VbeInfo card;
static uint32_t card_modes;
static uint32_t card_base;
static uint32_t card_mapped;
/* The desktop's pixels: the offered surface until the kernel asks for another size. */
static const uint8_t *desktop_pixels;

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

/*
 * A card whose BIOS has no mode for the desktop, one from before VBE 2.0 for
 * instance, still shows text: without a word on it the computer would seem to
 * have stopped. Mode 3, and the lines into its memory, light gray on black.
 */
static void say_on_text_screen(void)
{
    static const char *const lines[] = {
        "Forever95 has started, but it cannot show its desktop on this computer.",
        "",
        "Its video card needs a BIOS with VESA BIOS Extensions 2.0 or later, and a mode",
        "of 640 by 480 with a linear framebuffer.",
    };
    BiosRun run = {.eax = TEXT_MODE};

    if (forever95_bios_megabyte() != COMPONENT_BIOS_GIVEN ||
        real_mode_interrupt(0x10U, &run, CALL_MILLISECONDS, NULL) != RealModeDone) {
        return;
    }
    for (uint32_t line = 0; line < sizeof(lines) / sizeof(lines[0]); line++) {
        for (uint32_t at = 0; lines[line][at] != '\0'; at++) {
            uint8_t cell[2] = {(uint8_t) lines[line][at], TEXT_ATTRIBUTE};

            real_mode_write(TEXT_SCREEN_AT + (line * TEXT_COLUMNS + at) * sizeof(cell), cell,
                            sizeof(cell));
        }
    }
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

/* The card's information block and every mode it lists, read once. */
static bool read_card(void)
{
    static const char signature[4] = {'V', 'B', 'E', '2'};
    uint8_t block[VBE_INFO_BLOCK_SIZE];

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
    if (!vbe_info_parse(block, &card)) {
        microkit_dbg_puts("no VESA block\n");
        return false;
    }
    card_modes = read_modes(&card);

    return true;
}

/*
 * The card's memory mapped once, from the first mode's framebuffer, as much
 * of it as the kernel maps (16 MiB): every later mode is set inside it, so
 * nothing has to be mapped again (ADR-404).
 */
static bool map_card(const VbeMode *mode)
{
    uint32_t size = card.memory_kib * 1024U;

    if (size > COMPONENT_FRAMEBUFFER_MAX) {
        size = COMPONENT_FRAMEBUFFER_MAX;
    }
    if (size < mode->pitch * mode->height) {
        size = mode->pitch * mode->height;
    }
    if (forever95_map_framebuffer(mode->base, size, (void *) FRAMEBUFFER_AT, NULL) != 1) {
        microkit_dbg_puts("the framebuffer refused\n");
        return false;
    }
    card_base = mode->base;
    card_mapped = size;

    return true;
}

static bool set_size(uint32_t width, uint32_t height)
{
    const VbeMode *mode = vbe_choose(modes, card_modes, width, height);

    if (mode == NULL) {
        microkit_dbg_puts("no mode of the desktop's size with a linear framebuffer\n");
        return false;
    }
    if (card_mapped != 0 && (mode->base != card_base || mode->pitch * mode->height > card_mapped)) {
        microkit_dbg_puts("a mode whose framebuffer is outside the mapped one\n");
        return false;
    }

    BiosRun set = {.eax = 0x4F02U, .ebx = mode->number | VBE_LINEAR};

    if (!vbe_call(&set, "4F02h")) {
        return false;
    }
    /* Mapped after the first mode is set, so a card that refuses it leaves the boot loader's. */
    if (card_mapped == 0 && !map_card(mode)) {
        return false;
    }
    take_mode(mode);
    microkit_dbg_puts("VBE ");
    say_hex(card.version, 4U);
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

/* An exclusive program's words as the screen stores them (M4), made again when either changes. */
static PresentTable words_table;
static bool words_table_made;
static PresentScreen words_table_screen;

static bool same_field(PresentField a, PresentField b)
{
    return a.size == b.size && a.position == b.position;
}

static const PresentTable *words_table_for(present_words_t words)
{
    if (!words_table_made || words_table.words != words ||
        !same_field(words_table_screen.red, screen.red) ||
        !same_field(words_table_screen.green, screen.green) ||
        !same_field(words_table_screen.blue, screen.blue)) {
        present_table_make(&words_table, &screen, words);
        words_table_screen = screen;
        words_table_made = true;
    }

    return &words_table;
}

/*
 * The kernel's copy of the words the screen shows (version 4), good while the
 * screen holds what presents of buffers of its shape left there: from a whole
 * present on, until the desktop or a mode change writes the screen. The box
 * the pointer was last drawn in holds the pointer instead: it is written again
 * where the pointer moves, changes its picture or goes, or where the words
 * under it change, and not otherwise.
 */
static bool copy_good;
static uint32_t copy_at;
static PresentBuffer copy_shape;
static bool pointer_drawn;
static int32_t pointer_drawn_left;
static int32_t pointer_drawn_top;
static uint32_t pointer_drawn_picture;
static PresentBox pointer_box;
/* The overlay's number when its windows were last drawn over the buffer (version 5). */
static uint32_t overlay_drawn;

static void copy_dropped(void)
{
    copy_good = false;
    pointer_drawn = false;
}

/* A 256-colour buffer's colours as the screen stores them, and the kernel's count they are of. */
static PresentColours colours;
static bool colours_made;
static uint32_t colours_taken;
static PresentScreen colours_screen;

/* Whether the colours are new to the screen: every pixel shown changes with them. */
static bool take_colours(const DisplayServerHeader *header)
{
    if (colours_made && colours_taken == header->colours_changed &&
        same_field(colours_screen.red, screen.red) &&
        same_field(colours_screen.green, screen.green) &&
        same_field(colours_screen.blue, screen.blue)) {
        return false;
    }

    const DisplayBufferColours *page =
        (const DisplayBufferColours *) (control_at + DISPLAY_BUFFER_COLOURS_AT);

    present_colours_make(&colours, &screen, page->colour);
    colours_taken = header->colours_changed;
    colours_screen = screen;
    colours_made = true;

    return true;
}

/* The three ways onto the screen: words through @p table, or, with none, bytes through the colours.
 */
static void put_rect(const PresentTable *table, const PresentBuffer *buffer, int32_t left,
                     int32_t top, int32_t right, int32_t bottom)
{
    if (table != NULL) {
        present_words_rect(&screen, table, buffer, left, top, right, bottom);
    } else {
        present_indexes_rect(&screen, &colours, buffer, left, top, right, bottom);
    }
}

static uint32_t put_changed(const PresentTable *table, const PresentBuffer *buffer, uint8_t *shown,
                            int32_t left, int32_t top, int32_t right, int32_t bottom,
                            int32_t forced_top, int32_t forced_bottom)
{
    if (table != NULL) {
        return present_words_changed(&screen, table, buffer, shown, left, top, right, bottom,
                                     forced_top, forced_bottom);
    }

    return present_indexes_changed(&screen, &colours, buffer, shown, left, top, right, bottom,
                                   forced_top, forced_bottom);
}

static void put_in_box(const PresentTable *table, const PresentBuffer *buffer, int32_t left,
                       int32_t top)
{
    if (table != NULL) {
        present_box_words(&pointer_box, table, buffer, left, top);
    } else {
        present_box_indexes(&pointer_box, &colours, buffer, left, top);
    }
}

static int32_t within(int32_t value, int32_t low, int32_t high)
{
    return value < low ? low : (value > high ? high : value);
}

static PresentDesktop desktop_of(const DisplayServerHeader *header)
{
    return (PresentDesktop) {desktop_pixels, header->width, header->height, header->pitch};
}

/*
 * The rectangle's rows the screen does not show yet, in three bands about the
 * rows from @p box_top to @p box_bottom; whether a row of the middle one was
 * written, and in @p written whether any was.
 */
static bool present_rows(const PresentTable *table, const PresentBuffer *buffer, uint8_t *shown,
                         int32_t left, int32_t top, int32_t right, int32_t bottom,
                         int32_t forced_top, int32_t forced_bottom, int32_t box_top,
                         int32_t box_bottom, bool *written)
{
    int32_t edges[4] = {top, within(box_top, top, bottom), 0, bottom};
    bool under = false;

    edges[2] = within(box_bottom, edges[1], bottom);
    for (int band = 0; band < 3; band++) {
        if (edges[band] < edges[band + 1] &&
            put_changed(table, buffer, shown, left, edges[band], right, edges[band + 1], forced_top,
                        forced_bottom) != 0) {
            *written = true;
            under = under || band == 1;
        }
    }

    return under;
}

/* Whether a window above an exclusive program's own meets the rectangle (version 5). */
static bool overlay_meets(const DisplayServerHeader *header, uint32_t count, int32_t left,
                          int32_t top, int32_t right, int32_t bottom)
{
    for (uint32_t i = 0; i < count; i++) {
        if (header->overlay[i].left < right && left < header->overlay[i].right &&
            header->overlay[i].top < bottom && top < header->overlay[i].bottom) {
            return true;
        }
    }

    return false;
}

/*
 * The windows above an exclusive program's own, from the desktop over the
 * buffer (version 5, ADR-417): onto the screen, or into the pointer's box.
 */
static void present_overlay(const DisplayServerHeader *header, uint32_t count, PresentBox *box)
{
    PresentDesktop desktop = desktop_of(header);

    for (uint32_t i = 0; i < count; i++) {
        int32_t left = header->overlay[i].left;
        int32_t top = header->overlay[i].top;
        int32_t right = header->overlay[i].right;
        int32_t bottom = header->overlay[i].bottom;

        if (box != NULL) {
            present_box_desktop(box, &screen, &desktop, left, top, right, bottom);
        } else {
            present_rect(&screen, &desktop, left, top, right, bottom);
        }
    }
}

/*
 * A post of an exclusive program's buffer (M4): the rows of its rectangle
 * whose pixels the screen does not show yet, through the table, then, where
 * the pointer's box meets it and the pointer or what is under it changed, the
 * box from the buffer again and the pointer over it, so that no part of an
 * old pointer stays.
 */
static void present_buffer(const DisplayServerHeader *header, uint32_t index, int32_t left,
                           int32_t top, int32_t right, int32_t bottom)
{
    PresentBuffer buffer = {(const uint8_t *) header->buffer_at[index], header->buffer_width,
                            header->buffer_height, header->buffer_pitch};
    bool indexed = header->buffer_format == DISPLAY_FORMAT_INDEX8;
    const PresentTable *table =
        indexed ? NULL
                : words_table_for(header->buffer_format == DISPLAY_FORMAT_RGB555 ? PresentWords555
                                                                                 : PresentWords565);
    uint8_t *shown = (uint8_t *) (uintptr_t) header->shown_copy_at;
    int32_t size = (int32_t) DISPLAY_POINTER_SIZE;
    bool showing = header->pointer_shown != 0;
    int32_t pointer_left = header->pointer_left;
    int32_t pointer_top = header->pointer_top;
    bool meets = showing && pointer_left < right && pointer_top < bottom &&
                 pointer_left + size > left && pointer_top + size > top;
    bool same_pointer = pointer_drawn && showing && pointer_drawn_left == pointer_left &&
                        pointer_drawn_top == pointer_top &&
                        pointer_drawn_picture == header->pointer_picture;
    bool redraw = meets;
    uint32_t overlays = header->overlay_count <= DISPLAY_OVERLAY_MAX ? header->overlay_count : 0U;
    uint32_t overlay_now = header->overlay_changed;
    bool overlay_moved = overlay_now != overlay_drawn;
    bool written = false;

    if (indexed && take_colours(header)) {
        /* The copy says which bytes are on the screen, and they mean other colours now. */
        copy_dropped();
        same_pointer = false;
    }
    if (shown == NULL) {
        put_rect(table, &buffer, left, top, right, bottom);
        written = true;
    } else {
        if (header->shown_copy_at != copy_at || buffer.width != copy_shape.width ||
            buffer.height != copy_shape.height || buffer.pitch != copy_shape.pitch) {
            copy_dropped();
            same_pointer = false;
            copy_at = header->shown_copy_at;
            copy_shape = buffer;
        }
        if (copy_good) {
            bool forced = pointer_drawn && !same_pointer;
            int32_t forced_top = forced ? pointer_drawn_top : 0;
            int32_t forced_bottom = forced ? pointer_drawn_top + size : 0;

            if (overlay_moved) {
                /* What windows above left or took, posted whole: the buffer there again first. */
                forced_top = forced && forced_top < top ? forced_top : top;
                forced_bottom = forced && forced_bottom > bottom ? forced_bottom : bottom;
            }

            bool under = present_rows(table, &buffer, shown, left, top, right, bottom, forced_top,
                                      forced_bottom, pointer_top, pointer_top + size, &written);

            redraw = meets && (!same_pointer || under);
        } else {
            (void) put_changed(table, &buffer, shown, left, top, right, bottom, top, bottom);
            written = true;
            copy_good = left <= 0 && top <= 0 && right >= (int32_t) buffer.width &&
                        bottom >= (int32_t) buffer.height;
        }
    }
    if (overlays != 0 && (written || overlay_moved)) {
        present_overlay(header, overlays, NULL);
        /* Over the pointer's box too: the pointer goes over the windows again. */
        redraw = redraw || overlay_meets(header, overlays, pointer_left, pointer_top,
                                         pointer_left + size, pointer_top + size);
    }
    overlay_drawn = overlay_now;
    if (!showing) {
        pointer_drawn = false;
        return;
    }
    if (!redraw) {
        return;
    }
    put_in_box(table, &buffer, pointer_left, pointer_top);
    present_overlay(header, overlays, &pointer_box);
    present_box_pointer(&pointer_box, &screen, (const uint8_t *) (uintptr_t) header->pointer_and,
                        (const uint32_t *) (control_at + DISPLAY_POINTER_COLOURS_AT));
    present_box(&screen, &buffer, &pointer_box);
    pointer_drawn = true;
    pointer_drawn_left = pointer_left;
    pointer_drawn_top = pointer_top;
    pointer_drawn_picture = header->pointer_picture;
}

/* The sizes the kernel may ask for: the card's True Color ones, or the desktop's alone. */
static void publish_sizes(DisplayServerHeader *header)
{
    VbeSize sizes[DISPLAY_SERVER_MODES];
    uint32_t count = 0;

    if (card_mapped != 0) {
        count = vbe_true_color_sizes(modes, card_modes, card_mapped, sizes, DISPLAY_SERVER_MODES);
    }
    if (count == 0) {
        sizes[0] = (VbeSize) {header->width, header->height};
        count = 1;
    }
    for (uint32_t i = 0; i < count; i++) {
        header->modes[i].width = sizes[i].width;
        header->modes[i].height = sizes[i].height;
        /* Six to a line: the kernel's relay keeps lines short. */
        microkit_dbg_puts(i % SIZES_A_LINE == 0 ? "sizes: " : " ");
        say_number(sizes[i].width);
        microkit_dbg_puts("x");
        say_number(sizes[i].height);
        if (i % SIZES_A_LINE == SIZES_A_LINE - 1U || i + 1U == count) {
            microkit_dbg_puts("\n");
        }
    }
    header->mode_count = count;
}

/*
 * A mode request (ADR-404): the card set to the size asked for, the screen
 * cleared past the new desktop and its pixels taken from the surface the
 * kernel mapped; or refused, the old mode and surface kept. With no card of
 * ours, only the size it shows already.
 */
static void answer_request(DisplayServerHeader *header)
{
    uint32_t number = header->requested;
    uint32_t width = header->request_width;
    uint32_t height = header->request_height;
    bool done;

    if (card_mapped != 0) {
        done = set_size(width, height);
    } else {
        done = !has_screen || (width == screen.width && height == screen.height);
    }
    if (done) {
        desktop_pixels = (const uint8_t *) header->request_surface;
        if (has_screen) {
            PresentDesktop desktop = {desktop_pixels, width, height, header->request_pitch};

            present_clear_outside(&screen, &desktop);
        }
    }
    header->answer = done ? 0 : -1;
    header->answered = number;
    microkit_notify(KERNEL);
}

void init(void)
{
    DisplayServerHeader *header = (DisplayServerHeader *) control_at;

    header->magic = DISPLAY_SERVER_MAGIC;
    header->version = DISPLAY_SERVER_VERSION;
    desktop_pixels = (const uint8_t *) surface_at;
    if (forever95_offer_display(header, (void *) surface_at, KERNEL) != 1) {
        microkit_dbg_puts("the kernel has a display already\n");
        return;
    }
    if (!configured("adopt") && read_card()) {
        header->card_memory = card.memory_kib * 1024U;
        has_screen = set_size(header->width, header->height);
    }
    publish_sizes(header);
    if (!has_screen) {
        has_screen = adopt_boot_framebuffer();
    }
    if (!has_screen) {
        microkit_dbg_puts("no screen: the desktop is drawn and not shown\n");
        say_on_text_screen();
        return;
    }

    PresentDesktop desktop = desktop_of(header);

    present_clear_outside(&screen, &desktop);
}

void notified(microkit_channel ch)
{
    DisplayServerHeader *header = (DisplayServerHeader *) control_at;

    if (ch != KERNEL) {
        return;
    }
    if (header->requested != header->answered) {
        answer_request(header);
        return;
    }

    uint32_t posted = header->posted;

    if (posted == header->presented) {
        return;
    }
    if (has_screen) {
        uint32_t source = header->source;

        if (source == 0) {
            PresentDesktop desktop = desktop_of(header);

            copy_dropped();

            present_rect(&screen, &desktop, header->left, header->top, header->right,
                         header->bottom);
        } else if (source <= DISPLAY_SERVER_BUFFERS) {
            present_buffer(header, source - 1U, header->left, header->top, header->right,
                           header->bottom);
        }
    }
    header->presented = posted;
    microkit_notify(KERNEL);
}
