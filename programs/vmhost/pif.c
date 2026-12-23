/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "pif.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/* The first fields, which every version of the file has, and where they end. */
#define BASIC_TITLE 0x02U
#define BASIC_TITLE_BYTES 30U
#define BASIC_PROGRAM 0x24U
#define BASIC_PROGRAM_BYTES 63U
#define BASIC_FLAGS 0x63U
#define BASIC_CLOSE_ON_EXIT 0x10U
#define BASIC_DIRECTORY 0x65U
#define BASIC_DIRECTORY_BYTES 64U
#define BASIC_PARAMS 0xA5U
#define BASIC_PARAMS_BYTES 64U
#define BASIC_SIZE 0x171U

/* A section's header: its name, the next header's place, its data's place and size. */
#define HEADER_NAME_BYTES 16U
#define HEADER_NEXT 16U
#define HEADER_DATA 18U
#define HEADER_DATA_SIZE 20U
#define HEADER_SIZE 22U
#define HEADER_LAST 0xFFFFU
/* More headers than any file has: a chain that goes round is left there. */
#define HEADERS_MOST 16U

#define SECTION_386 "WINDOWS 386 3.0"
#define SECTION_WINDOW "WINDOWS VMM 4.0"

/* The 386 section's most extended memory, and its parameters. */
#define ENHANCED_XMS_MOST 0x0CU
#define ENHANCED_PARAMS 0x28U
#define ENHANCED_PARAMS_BYTES 64U

/* Windows 95's section (the DDK's WENHPIF40), by the fields D2 identified. */
#define WINDOW_OTHER_FILE 0x08U
#define WINDOW_ICON_FILE 0x58U
#define WINDOW_FILE_BYTES 80U
#define WINDOW_ICON_INDEX 0xA8U
#define WINDOW_TASK_FLAGS 0xAAU
#define WINDOW_TASK_NO_WARNING 0x0010U
#define WINDOW_FONT_FLAGS 0xDEU
#define WINDOW_FONT_WANTED 0xE2U
#define WINDOW_FONT_ACTUAL 0xE6U
#define WINDOW_RASTER_FACE 0xEAU
#define WINDOW_TRUETYPE_FACE 0x10AU
#define WINDOW_FACE_BYTES 32U
#define WINDOW_TOOLBAR_FLAGS 0x12CU
#define WINDOW_TOOLBAR_SHOWN 0x0002U
#define WINDOW_RECTANGLE 0x14AU
#define WINDOW_SIZE 0x152U
/* The most kilobytes a DPMI client may have, or 0 for no limit (D3MEM under such files). */
#define WINDOW_DPMI_MOST 0x1A8U

typedef struct
{
    const uint8_t *bytes;
    uint32_t size;
} File;

static uint16_t word_at(const File *file, uint32_t at)
{
    return (uint16_t) (file->bytes[at] | (file->bytes[at + 1U] << 8));
}

/* A field of @p count bytes as a string: to its first NUL, or whole when it has none. */
static void text_at(const File *file, uint32_t at, uint32_t count, char *text_out)
{
    uint32_t length = 0;

    while (length < count && file->bytes[at + length] != '\0') {
        text_out[length] = (char) file->bytes[at + length];
        length++;
    }
    text_out[length] = '\0';
}

static void drop_blanks(char *text)
{
    uint32_t length = 0;

    while (text[length] != '\0') {
        length++;
    }
    while (length != 0 && text[length - 1U] == ' ') {
        length--;
    }
    text[length] = '\0';
}

static bool named(const File *file, uint32_t header, const char *name)
{
    for (uint32_t i = 0; i < HEADER_NAME_BYTES; i++) {
        if ((char) file->bytes[header + i] != name[i]) {
            return false;
        }
        if (name[i] == '\0') {
            return true;
        }
    }

    return true;
}

/*
 * Where the data of the section named @p name is, when the file has it with
 * @p needed bytes at least: 0 otherwise, which is no section's place.
 */
static uint32_t section(const File *file, const char *name, uint32_t needed)
{
    uint32_t header = BASIC_SIZE;

    for (uint32_t seen = 0; seen < HEADERS_MOST; seen++) {
        if (header > file->size || file->size - header < HEADER_SIZE) {
            return 0;
        }

        uint32_t data = word_at(file, header + HEADER_DATA);
        uint32_t size = word_at(file, header + HEADER_DATA_SIZE);

        if (named(file, header, name)) {
            return size >= needed && data <= file->size && file->size - data >= size ? data : 0;
        }
        header = word_at(file, header + HEADER_NEXT);
        if (header == HEADER_LAST) {
            return 0;
        }
    }

    return 0;
}

static void read_window(const File *file, uint32_t data, PifFile *pif_out)
{
    uint16_t task = word_at(file, data + WINDOW_TASK_FLAGS);

    pif_out->has_window = true;
    pif_out->warns = (task & WINDOW_TASK_NO_WARNING) == 0;
    text_at(file, data + WINDOW_OTHER_FILE, WINDOW_FILE_BYTES, pif_out->other_file);
    text_at(file, data + WINDOW_ICON_FILE, WINDOW_FILE_BYTES, pif_out->icon_file);
    pif_out->icon_index = word_at(file, data + WINDOW_ICON_INDEX);
    pif_out->font_flags = word_at(file, data + WINDOW_FONT_FLAGS);
    pif_out->font_wanted_width = word_at(file, data + WINDOW_FONT_WANTED);
    pif_out->font_wanted_height = word_at(file, data + WINDOW_FONT_WANTED + 2U);
    pif_out->font_width = word_at(file, data + WINDOW_FONT_ACTUAL);
    pif_out->font_height = word_at(file, data + WINDOW_FONT_ACTUAL + 2U);
    text_at(file, data + WINDOW_RASTER_FACE, WINDOW_FACE_BYTES, pif_out->raster_face);
    text_at(file, data + WINDOW_TRUETYPE_FACE, WINDOW_FACE_BYTES, pif_out->truetype_face);
    pif_out->toolbar = (word_at(file, data + WINDOW_TOOLBAR_FLAGS) & WINDOW_TOOLBAR_SHOWN) != 0;
    for (uint32_t i = 0; i < 4U; i++) {
        pif_out->window[i] = (int16_t) word_at(file, data + WINDOW_RECTANGLE + 2U * i);
    }
}

bool pif_read(const uint8_t *bytes, uint32_t size, PifFile *pif_out)
{
    File file = {bytes, size};
    uint32_t data;

    if (size < BASIC_SIZE) {
        return false;
    }
    text_at(&file, BASIC_TITLE, BASIC_TITLE_BYTES, pif_out->title);
    drop_blanks(pif_out->title);
    text_at(&file, BASIC_PROGRAM, BASIC_PROGRAM_BYTES, pif_out->program);
    text_at(&file, BASIC_DIRECTORY, BASIC_DIRECTORY_BYTES, pif_out->directory);
    text_at(&file, BASIC_PARAMS, BASIC_PARAMS_BYTES, pif_out->params);
    pif_out->close_on_exit = (bytes[BASIC_FLAGS] & BASIC_CLOSE_ON_EXIT) != 0;

    pif_out->xms_kilobytes = PIF_NO_LIMIT;
    data = section(&file, SECTION_386, ENHANCED_PARAMS + ENHANCED_PARAMS_BYTES);
    if (data != 0) {
        pif_out->xms_kilobytes = word_at(&file, data + ENHANCED_XMS_MOST);
        text_at(&file, data + ENHANCED_PARAMS, ENHANCED_PARAMS_BYTES, pif_out->params);
    }

    pif_out->has_window = false;
    pif_out->warns = true;
    pif_out->other_file[0] = '\0';
    pif_out->icon_file[0] = '\0';
    pif_out->icon_index = 0;
    pif_out->font_flags = 0;
    pif_out->font_wanted_width = 0;
    pif_out->font_wanted_height = 0;
    pif_out->font_width = 0;
    pif_out->font_height = 0;
    pif_out->raster_face[0] = '\0';
    pif_out->truetype_face[0] = '\0';
    pif_out->toolbar = true;
    for (uint32_t i = 0; i < 4U; i++) {
        pif_out->window[i] = 0;
    }
    data = section(&file, SECTION_WINDOW, WINDOW_SIZE);
    if (data != 0) {
        read_window(&file, data, pif_out);
    }
    pif_out->dpmi_kilobytes = PIF_NO_LIMIT;
    data = section(&file, SECTION_WINDOW, WINDOW_DPMI_MOST + 2U);
    if (data != 0 && word_at(&file, data + WINDOW_DPMI_MOST) != 0) {
        pif_out->dpmi_kilobytes = word_at(&file, data + WINDOW_DPMI_MOST);
    }

    return true;
}
