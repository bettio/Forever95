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

static const uint8_t *dialog(const Image *image, const char *name, uint32_t *size)
{
    PeResourceName type = pe_resource_id(PE_RESOURCE_DIALOG);
    PeResourceName resource = pe_resource_named(name);
    PeResourceData data;

    if (pe_resource_find(&image->source, &type, &resource, &data) != PeResourceFound) {
        return NULL;
    }

    *size = data.size;

    return image->bytes + data.rva;
}

static void expect_item(const uint8_t *bytes, uint32_t size, uint32_t *offset, uint16_t id,
                        uint16_t class_id, const char *title, uint32_t style)
{
    GuiDialogItem item;

    host_expect("item read", gui_dialog_item(bytes, size, offset, &item));
    host_expect_u32("item id", item.id, id);
    host_expect("item class is a system one", item.window_class.by_id);
    host_expect_u32("item class", item.window_class.id, class_id);
    host_expect_string("item title", item.title.text, title);
    host_expect_u32("item style", item.style, style);
}

static void test_q18dlg(void)
{
    static Image image;
    uint32_t size;
    uint32_t offset;
    GuiDialogTemplate header;

    host_expect("Q18RES.EXE loads", load_image(Q18RES_PATH, &image));
    if (image.bytes == NULL) {
        return;
    }

    const uint8_t *bytes = dialog(&image, "Q18DLG", &size);

    host_expect("Q18DLG is there", bytes != NULL);
    if (bytes == NULL) {
        return;
    }

    host_expect("header read", gui_dialog_header(bytes, size, &header, &offset));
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

    expect_item(bytes, size, &offset, 121, 0x80, "Hex", 0x50000004U);
    expect_item(bytes, size, &offset, 122, 0x80, "Dec", 0x50000004U);
    expect_item(bytes, size, &offset, 123, 0x80, "Oct", 0x50000004U);
    expect_item(bytes, size, &offset, 125, 0x80, "Inv", 0x50010003U);
    expect_item(bytes, size, &offset, 126, 0x80, "Hyp", 0x50010003U);
    expect_item(bytes, size, &offset, 401, 0x82, "", 0x50020000U);
    expect_item(bytes, size, &offset, 402, 0x82, "", 0x50020001U);
    expect_item(bytes, size, &offset, 403, 0x82, "7", 0x50020002U);

    GuiDialogItem past;

    host_expect("nothing past the last control", !gui_dialog_item(bytes, size, &offset, &past));
    host_expect("a template cut short is refused", !gui_dialog_header(bytes, 20, &header, &offset));
}

static void test_calc(void)
{
    static Image image;
    uint32_t size;
    uint32_t offset;
    GuiDialogTemplate header;
    GuiDialogItem item;

    /* The Calculator is a local copy only; without it there is nothing to hold. */
    if (!load_image(CALC_PATH, &image)) {
        return;
    }

    const uint8_t *bytes = dialog(&image, "SC", &size);

    host_expect("SC read", bytes != NULL && gui_dialog_header(bytes, size, &header, &offset));
    host_expect_string("SC's class", header.window_class.text, "SciCalc");
    host_expect_string("SC's title", header.title.text, "Calculator");
    host_expect_u32("SC's controls", header.count, 14);
    for (uint32_t index = 0; index < header.count; index++) {
        host_expect("SC's control read", gui_dialog_item(bytes, size, &offset, &item));
    }
    host_expect_u32("SC's last control", item.id, 414);

    bytes = dialog(&image, "SB", &size);
    host_expect("SB read", bytes != NULL && gui_dialog_header(bytes, size, &header, &offset));
    host_expect("SB has no class of its own", header.window_class.text[0] == '\0');
    host_expect("SB's first control", gui_dialog_item(bytes, size, &offset, &item));
    host_expect_u32("SB's list box", item.window_class.id, 0x83);
}

static void test_extended_refused(void)
{
    static const uint8_t extended[64] = {0x01, 0x00, 0xFF, 0xFF};
    GuiDialogTemplate header;
    uint32_t offset;

    host_expect("an extended template is refused",
                !gui_dialog_header(extended, sizeof(extended), &header, &offset));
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
    test_extended_refused();
    test_units();
}
