/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_DIALOG_H_
#define _GUI_DIALOG_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * Dialog templates (ADR-104): the DIALOG resource a program makes a window
 * from, and the dialog units its sizes are given in. Only the plain
 * DLGTEMPLATE is read; the extended one Windows 95 also accepts is refused
 * until something needs it.
 *
 * A dialog unit is a quarter of the font's average character width across
 * and an eighth of its height down. For MS Sans Serif 8, which every
 * template measured asks for, Windows 95's base units are 6 and 13, and
 * every field is mapped on its own, rounded half up before a division that
 * truncates toward zero (Q18RES).
 */
#define GUI_DIALOG_TEXT_SIZE 128U
#define GUI_DIALOG_NAME_SIZE 64U

/* Styles a template's header can carry that matter here. */
#define GUI_DS_SETFONT 0x00000040U

/* MS Sans Serif 8's base units (Q18RES). */
#define GUI_DIALOG_BASE_X 6
#define GUI_DIALOG_BASE_Y 13

/*
 * A class, menu or title: a number, or a string turned into code page 1252.
 * A string longer than text holds is cut there, and read whole from the
 * template's bytes by where it is and how long (gui_dialog_name_copy).
 */
typedef struct GuiDialogName
{
    bool by_id;
    uint16_t id;
    char text[GUI_DIALOG_TEXT_SIZE];
    /* The string's offset in the template's bytes, and its length in characters. */
    uint32_t at;
    uint32_t length;
} GuiDialogName;

typedef struct GuiDialogTemplate
{
    /* A DLGTEMPLATEEX: help ids, a font's weight, italic and character set, and DWORD ids. */
    bool extended;
    uint32_t help_id;
    uint32_t style;
    uint32_t ex_style;
    uint16_t count;
    int16_t x;
    int16_t y;
    int16_t cx;
    int16_t cy;
    GuiDialogName menu;
    GuiDialogName window_class;
    GuiDialogName title;
    uint16_t point_size;
    uint16_t weight;
    uint8_t italic;
    uint8_t charset;
    char face[GUI_DIALOG_NAME_SIZE];
} GuiDialogTemplate;

typedef struct GuiDialogItem
{
    uint32_t help_id;
    uint32_t style;
    uint32_t ex_style;
    int16_t x;
    int16_t y;
    int16_t cx;
    int16_t cy;
    uint32_t id;
    GuiDialogName window_class;
    GuiDialogName title;
} GuiDialogItem;

/**
 * @brief Read a template's header, a DLGTEMPLATE or a DLGTEMPLATEEX
 *
 * @param start Where in @p bytes the template begins: a template copied from
 *        memory is put as far into a DWORD as its address was, so that its
 *        items fall on DWORDs as Windows lays them out
 * @param[out] offset_out Where the first item starts
 * @return false for a template that runs past its bytes, or an extended one
 *         of a version other than 1
 */
bool gui_dialog_header(const uint8_t *bytes, uint32_t size, uint32_t start, GuiDialogTemplate *out,
                       uint32_t *offset_out);

/**
 * @brief Read the item at @p offset and move @p offset past it
 *
 * Items start on a DWORD of the bytes given, so a template copied from
 * memory keeps its address's offset within a DWORD.
 *
 * @param header The template's header, which says how its items are laid out
 * @return false for an item that runs past the bytes
 */
/**
 * @brief A name's whole string from the template's bytes, cut to fit @p out_size with its
 *        terminator
 *
 * @return how many characters were written
 */
uint32_t gui_dialog_name_copy(const uint8_t *bytes, uint32_t size, const GuiDialogName *name,
                              char *out, uint32_t out_size);

bool gui_dialog_item(const GuiDialogTemplate *header, const uint8_t *bytes, uint32_t size,
                     uint32_t *offset, GuiDialogItem *out);

/**
 * @brief Dialog units across, as pixels, for base units @p base
 */
int32_t gui_dialog_x(int32_t units, int32_t base);

/**
 * @brief Dialog units down, as pixels, for base units @p base
 */
int32_t gui_dialog_y(int32_t units, int32_t base);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_DIALOG_H_ */
