/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_TEMPLATE_H_
#define _GUI_TEMPLATE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * A menu's or a dialog's template where the program has it: a resource, or
 * memory of its own. It is read a piece at a time as it is parsed, so it may
 * be of any size, and a dialog whose controls the program's code helps to
 * make holds nothing of the kernel's meanwhile.
 *
 * Places in it are the program's addresses, so what Windows lays out on
 * DWORDs of memory is found on them.
 */

/**
 * @brief Copy @p size bytes from @p address, for whoever knows the memory
 *
 * @return false when any of them cannot be read
 */
typedef bool (*gui_template_read_t)(void *context, uint32_t address, void *out, uint32_t size);

typedef struct GuiTemplate
{
    gui_template_read_t read;
    void *context;
    uint32_t start;
    /* The first byte past it: a resource's, or the end of memory when nobody said its size. */
    uint32_t end;
} GuiTemplate;

/* How much is read at a time: most items are a few fields and a short text. */
#define GUI_TEMPLATE_PIECE 64U

typedef struct GuiTemplateReader
{
    const GuiTemplate *source;
    uint32_t address;
    uint32_t piece_address;
    uint32_t piece_size;
    uint8_t piece[GUI_TEMPLATE_PIECE];
} GuiTemplateReader;

/**
 * @brief Read on from @p address, which the source outlives
 */
void gui_template_reader_init(GuiTemplateReader *reader, const GuiTemplate *source,
                              uint32_t address);

/*
 * The next field, and the reader moved past it; false, and the reader left
 * where it was, when the template ends first or its memory cannot be read.
 */
bool gui_template_u8(GuiTemplateReader *reader, uint8_t *out);
bool gui_template_u16(GuiTemplateReader *reader, uint16_t *out);
bool gui_template_u32(GuiTemplateReader *reader, uint32_t *out);

/**
 * @brief Move past @p size bytes nothing reads
 *
 * @return false when the template ends before them
 */
bool gui_template_skip(GuiTemplateReader *reader, uint32_t size);

/**
 * @brief Move on to the next DWORD of the program's memory, if not on one
 */
void gui_template_align(GuiTemplateReader *reader);

/**
 * @brief A NUL-terminated UTF-16 string, in code page 1252 and cut to fit
 *
 * @param[out] length_out How many characters the whole string has, or NULL
 * @return false when the template ends before its terminator
 */
bool gui_template_text(GuiTemplateReader *reader, char *out, uint32_t out_size,
                       uint32_t *length_out);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_TEMPLATE_H_ */
