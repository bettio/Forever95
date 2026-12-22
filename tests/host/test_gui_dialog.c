/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The dialog template reader against Q18RES's template and, when a local copy
 * is at hand, the Calculator's two; and the dialog unit conversion against
 * every rectangle Q18RES asked Windows 95's MapDialogRect for, and the
 * controls it placed.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "format.h"
#include "gui_dialog.h"
#include "resource.h"
#include "template_bytes.h"

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define Q18RES_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/../../BIN/Q18RES.EXE"
#define CALC_PATH STRINGIFY(FOREVER95_LOCAL_DIR) "/CALC.EXE"

typedef struct
{
    uint8_t *bytes;
    uint32_t size;
    PeResourceSource source;
} Image;

static bool image_read(void *context, uint32_t rva, void *out, uint32_t size)
{
    const Image *image = context;

    if (rva > image->size || size > image->size - rva) {
        return false;
    }

    memcpy(out, image->bytes + rva, size);

    return true;
}

static bool load_image(const char *path, Image *image)
{
    static uint8_t raw[1 << 20];
    FILE *file = fopen(path, "rb");

    if (file == NULL) {
        return false;
    }

    size_t size = fread(raw, 1, sizeof(raw), file);
    PeHeaders headers;

    fclose(file);

    if (pe_validate(raw, (uint32_t) size, PeImageWindowsExecutable, &headers) != PeOk) {
        return false;
    }

    image->size = headers.size_of_image;
    image->bytes = calloc(1, image->size);
    if (image->bytes == NULL ||
        pe_map_image(&headers, raw, (uint32_t) size, image->bytes, image->size) != PeOk) {
        return false;
    }

    image->source.read = image_read;
    image->source.context = image;
    image->source.directory_rva =
        headers.data_directory[IMAGE_DIRECTORY_ENTRY_RESOURCE].VirtualAddress;
    image->source.directory_size = headers.data_directory[IMAGE_DIRECTORY_ENTRY_RESOURCE].Size;

    return true;
}

static bool dialog(const Image *image, const char *name, GuiTemplate *source)
{
    PeResourceName type = pe_resource_id(PE_RESOURCE_DIALOG);
    PeResourceName resource = pe_resource_named(name);
    PeResourceData data;

    if (pe_resource_find(&image->source, &type, &resource, &data) != PeResourceFound) {
        return false;
    }

    *source = template_bytes(image->bytes, data.rva, data.rva + data.size);

    return true;
}

static void expect_item(const GuiDialogTemplate *header, const GuiTemplate *source,
                        uint32_t *address, uint16_t id, uint16_t class_id, const char *title,
                        uint32_t style)
{
    GuiDialogItem item;

    host_expect("item read", gui_dialog_item(header, source, address, &item));
    host_expect_u32("item id", item.id, id);
    host_expect("item class is a system one", item.window_class.by_id);
    host_expect_u32("item class", item.window_class.id, class_id);
    host_expect_string("item title", item.title.text, title);
    host_expect_u32("item style", item.style, style);
}

static void test_q18dlg(void)
{
    static Image image;
    GuiTemplate source;
    uint32_t items;
    GuiDialogTemplate header;

    host_expect("Q18RES.EXE loads", load_image(Q18RES_PATH, &image));
    if (image.bytes == NULL) {
        return;
    }

    bool there = dialog(&image, "Q18DLG", &source);

    host_expect("Q18DLG is there", there);
    if (!there) {
        return;
    }

    host_expect("header read", gui_dialog_header(&source, &header, &items));
    /* The template's style and DS_SETFONT, as NCCREATE showed them on Windows 95. */
    host_expect_u32("style", header.style, 0x00CA0044U);
    host_expect_u32("eight controls", header.count, 8);
    host_expect_u32("CW_USEDEFAULT", (uint32_t) (int32_t) header.x, (uint32_t) -32768);
    host_expect_u32("width", (uint32_t) header.cx, 200);
    host_expect_u32("height", (uint32_t) header.cy, 100);
    host_expect("no menu of its own", !header.menu.by_id && header.menu.text[0] == '\0');
    host_expect_string("its class", header.window_class.text, "W95T_Q18");
    host_expect_string("its title", header.title.text, "Q18");
    host_expect_u32("point size", header.point_size, 8);
    host_expect_string("face", header.face, "MS Sans Serif");

    expect_item(&header, &source, &items, 121, 0x80, "Hex", 0x50000004U);
    expect_item(&header, &source, &items, 122, 0x80, "Dec", 0x50000004U);
    expect_item(&header, &source, &items, 123, 0x80, "Oct", 0x50000004U);
    expect_item(&header, &source, &items, 125, 0x80, "Inv", 0x50010003U);
    expect_item(&header, &source, &items, 126, 0x80, "Hyp", 0x50010003U);
    expect_item(&header, &source, &items, 401, 0x82, "", 0x50020000U);
    expect_item(&header, &source, &items, 402, 0x82, "", 0x50020001U);
    expect_item(&header, &source, &items, 403, 0x82, "7", 0x50020002U);

    GuiDialogItem past;

    host_expect("nothing past the last control", !gui_dialog_item(&header, &source, &items, &past));
    source.end = source.start + 20;
    host_expect("a template cut short is refused", !gui_dialog_header(&source, &header, &items));
}

static void test_calc(void)
{
    static Image image;
    GuiTemplate source;
    uint32_t items;
    GuiDialogTemplate header;
    GuiDialogItem item;

    /* The Calculator is a local copy only; without it there is nothing to hold. */
    if (!load_image(CALC_PATH, &image)) {
        return;
    }

    host_expect("SC read",
                dialog(&image, "SC", &source) && gui_dialog_header(&source, &header, &items));
    host_expect_string("SC's class", header.window_class.text, "SciCalc");
    host_expect_string("SC's title", header.title.text, "Calculator");
    host_expect_u32("SC's controls", header.count, 14);
    for (uint32_t index = 0; index < header.count; index++) {
        host_expect("SC's control read", gui_dialog_item(&header, &source, &items, &item));
    }
    host_expect_u32("SC's last control", item.id, 414);

    host_expect("SB read",
                dialog(&image, "SB", &source) && gui_dialog_header(&source, &header, &items));
    host_expect("SB has no class of its own", header.window_class.text[0] == '\0');
    host_expect("SB's first control", gui_dialog_item(&header, &source, &items, &item));
    host_expect_u32("SB's list box", item.window_class.id, 0x83);
}

/* Templates written here word by word, as a program builds one for the indirect calls. */
typedef struct
{
    uint8_t bytes[512];
    uint32_t at;
} Built;

static void put16(Built *built, uint16_t value)
{
    built->bytes[built->at++] = (uint8_t) (value & 0xFFU);
    built->bytes[built->at++] = (uint8_t) (value >> 8);
}

static void put32(Built *built, uint32_t value)
{
    put16(built, (uint16_t) (value & 0xFFFFU));
    put16(built, (uint16_t) (value >> 16));
}

static void put_text(Built *built, const char *text)
{
    while (*text != '\0') {
        put16(built, (uint8_t) *text++);
    }
    put16(built, 0);
}

static void put_align(Built *built)
{
    while ((built->at & 3U) != 0) {
        built->bytes[built->at++] = 0;
    }
}

static void put_ex_item(Built *built, uint32_t help, uint32_t ex_style, uint32_t style, uint32_t id,
                        uint16_t atom, const char *title, uint16_t data_size, uint16_t data_bytes)
{
    put_align(built);
    put32(built, help);
    put32(built, ex_style);
    put32(built, style);
    put16(built, 5);
    put16(built, 7);
    put16(built, 30);
    put16(built, 10);
    put32(built, id);
    put16(built, 0xFFFFU);
    put16(built, atom);
    put_text(built, title);
    put16(built, data_size);
    for (uint16_t index = 0; index < data_bytes; index++) {
        built->bytes[built->at++] = 0x5A;
    }
}

/* Q31DLGX's e: bold italic MS Sans Serif 8, a text box whose id is past 16 bits, creation data. */
static uint32_t build_extended(Built *built, uint32_t start, uint16_t version)
{
    memset(built, 0, sizeof(*built));
    built->at = start;
    put16(built, version);
    put16(built, 0xFFFFU);
    put32(built, 0x55);
    put32(built, 0);
    put32(built, 0x80C80040U);
    put16(built, 3);
    put16(built, 10);
    put16(built, 10);
    put16(built, 150);
    put16(built, 50);
    put16(built, 0);
    put16(built, 0);
    put_text(built, "Q31E");
    put16(built, 8);
    put16(built, 700);
    built->bytes[built->at++] = 1;
    built->bytes[built->at++] = 0;
    put_text(built, "MS Sans Serif");

    uint32_t header_end = built->at;

    put_ex_item(built, 0x66, 0x200, 0x50810080U, 0x12345U, 0x81, "", 0, 0);
    put_ex_item(built, 0, 0, 0x50000000U, 20, 0x82, "xy", 2, 2);
    put_ex_item(built, 0, 0, 0x50000000U, 21, 0x82, "next", 0, 0);

    return header_end;
}

static void test_extended(void)
{
    static Built built;
    GuiDialogTemplate header;
    GuiDialogItem item;
    uint32_t items;

    for (uint32_t start = 0; start < 4; start += 2) {
        uint32_t header_end = build_extended(&built, start, 1);
        GuiTemplate source = template_bytes(built.bytes, start, built.at);

        host_expect("an extended header", gui_dialog_header(&source, &header, &items) &&
                                              header.extended && items == header_end);
        host_expect_u32("its help id", header.help_id, 0x55);
        host_expect_u32("its style", header.style, 0x80C80040U);
        host_expect_u32("its controls", header.count, 3);
        host_expect_u32("bold", header.weight, 700);
        host_expect_u32("italic", header.italic, 1);
        host_expect_string("its face", header.face, "MS Sans Serif");
        host_expect("the text box", gui_dialog_item(&header, &source, &items, &item));
        host_expect_u32("an id past 16 bits", item.id, 0x12345U);
        host_expect_u32("its help id", item.help_id, 0x66);
        host_expect_u32("a client edge", item.ex_style, 0x200);
        host_expect("the label with data",
                    gui_dialog_item(&header, &source, &items, &item) && item.id == 20);
        host_expect("the data skipped, counted without its size",
                    gui_dialog_item(&header, &source, &items, &item) && item.id == 21 &&
                        strcmp(item.title.text, "next") == 0);
        for (uint32_t cut = start; cut < header_end; cut++) {
            source.end = cut;
            if (gui_dialog_header(&source, &header, &items)) {
                host_expect("an extended header cut short is refused", false);
            }
        }
    }

    build_extended(&built, 0, 2);

    GuiTemplate newer = template_bytes(built.bytes, 0, built.at);

    host_expect("only version 1", !gui_dialog_header(&newer, &header, &items));
}

/* A plain template's creation data counts only what follows its size word (Q31DLGX, ind_cdata). */
static void test_plain_data(void)
{
    static Built built;
    GuiDialogTemplate header;
    GuiDialogItem item;
    uint32_t items;

    memset(&built, 0, sizeof(built));
    put32(&built, 0x80C80000U);
    put32(&built, 0);
    put16(&built, 2);
    for (uint32_t index = 0; index < 4; index++) {
        put16(&built, 10);
    }
    put16(&built, 0);
    put16(&built, 0);
    put_text(&built, "Q31C");
    put_align(&built);
    put32(&built, 0x50000000U);
    put32(&built, 0);
    for (uint32_t index = 0; index < 4; index++) {
        put16(&built, 10);
    }
    put16(&built, 20);
    put16(&built, 0xFFFFU);
    put16(&built, 0x82);
    put_text(&built, "x");
    put16(&built, 4);
    put32(&built, 0x5A5A5A5AU);
    put_align(&built);
    put32(&built, 0x50000000U);
    put32(&built, 0);
    for (uint32_t index = 0; index < 4; index++) {
        put16(&built, 10);
    }
    put16(&built, 21);
    put16(&built, 0xFFFFU);
    put16(&built, 0x82);
    put_text(&built, "next");
    put16(&built, 0);

    GuiTemplate source = template_bytes(built.bytes, 0, built.at);

    host_expect("a plain header", gui_dialog_header(&source, &header, &items) && !header.extended);
    host_expect("the label with data",
                gui_dialog_item(&header, &source, &items, &item) && item.id == 20);
    host_expect("the next item found", gui_dialog_item(&header, &source, &items, &item) &&
                                           item.id == 21 && strcmp(item.title.text, "next") == 0);
}

/* A title longer than a name holds is cut there, and read whole from where it is. */
static void test_long_title(void)
{
    static Built built;
    static char title[150];
    GuiDialogTemplate header;
    char whole[200];
    char part[10];
    uint32_t items;

    memset(title, 'a', sizeof(title) - 1);
    title[0] = 'T';
    title[sizeof(title) - 2] = 'z';
    memset(&built, 0, sizeof(built));
    put32(&built, 0x80C80000U);
    put32(&built, 0);
    for (uint32_t index = 0; index < 5; index++) {
        put16(&built, 0);
    }
    put16(&built, 0);
    put16(&built, 0);
    put_text(&built, title);

    GuiTemplate source = template_bytes(built.bytes, 0, built.at);

    host_expect("a header with a long title", gui_dialog_header(&source, &header, &items));
    host_expect_u32("the title cut", (uint32_t) strlen(header.title.text),
                    GUI_DIALOG_TEXT_SIZE - 1U);
    host_expect_u32("its whole length known", header.title.length, 149);
    host_expect_u32("the whole of it",
                    gui_dialog_name_copy(&source, &header.title, whole, sizeof(whole)), 149);
    host_expect_string("as it was written", whole, title);
    host_expect_u32("no more than fits",
                    gui_dialog_name_copy(&source, &header.title, part, sizeof(part)), 9);
    host_expect_string("from its start", part, "Taaaaaaaa");
    host_expect_u32("nothing into nothing", gui_dialog_name_copy(&source, &header.title, part, 0),
                    0);
    host_expect(
        "a number has no text",
        gui_dialog_name_copy(&source, &(GuiDialogName) {.by_id = true}, part, sizeof(part)) == 0 &&
            part[0] == '\0');
}

typedef struct
{
    int32_t in[4];
    int32_t out[4];
} MappedRect;

/* Q18RES's map lines on Windows 95, and its controls' rectangles there. */
static const MappedRect mapped[] = {
    {{0, 0, 4, 8}, {0, 0, 6, 13}},      {{10, 20, 30, 40}, {15, 33, 45, 65}},
    {{1, 1, 1, 1}, {2, 2, 2, 2}},       {{3, 5, 7, 9}, {5, 8, 11, 15}},
    {{-3, -5, 7, 9}, {-4, -7, 11, 15}}, {{0, 0, 200, 100}, {0, 0, 300, 163}},
};

static void test_units(void)
{
    for (uint32_t index = 0; index < sizeof(mapped) / sizeof(mapped[0]); index++) {
        const MappedRect *rect = &mapped[index];

        host_expect_u32("left", (uint32_t) gui_dialog_x(rect->in[0], GUI_DIALOG_BASE_X),
                        (uint32_t) rect->out[0]);
        host_expect_u32("top", (uint32_t) gui_dialog_y(rect->in[1], GUI_DIALOG_BASE_Y),
                        (uint32_t) rect->out[1]);
        host_expect_u32("right", (uint32_t) gui_dialog_x(rect->in[2], GUI_DIALOG_BASE_X),
                        (uint32_t) rect->out[2]);
        host_expect_u32("bottom", (uint32_t) gui_dialog_y(rect->in[3], GUI_DIALOG_BASE_Y),
                        (uint32_t) rect->out[3]);
    }

    /* A control's size is mapped on its own, not its far corner (Q18RES hex: 15,16,68,32). */
    host_expect_u32("hex's width", (uint32_t) gui_dialog_x(35, GUI_DIALOG_BASE_X), 53);
    host_expect_u32("hex's height", (uint32_t) gui_dialog_y(10, GUI_DIALOG_BASE_Y), 16);
    host_expect_u32("s3's height", (uint32_t) gui_dialog_y(8, GUI_DIALOG_BASE_Y), 13);
}

void test_gui_dialog(void)
{
    test_q18dlg();
    test_calc();
    test_extended();
    test_plain_data();
    test_long_title();
    test_units();
}
