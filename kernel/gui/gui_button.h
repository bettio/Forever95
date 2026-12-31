/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_BUTTON_H_
#define _GUI_BUTTON_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_region.h"

/*
 * Where a button's mark, its text and its focus lie in its client. The style
 * says how the text lies, across and down, and on which side of a mark it
 * stands; the rest follows from the client and the font. Texts at the left of
 * a mark and in the middle of a push button were measured (Q10CHILD, Q12BUTN,
 * Q16EDIT, Q32SBAR); the other places are PROVISIONAL. Pure, so the host tests
 * it.
 */
#define GUI_BS_LEFTTEXT 0x0020U
#define GUI_BS_LEFT 0x0100U
#define GUI_BS_RIGHT 0x0200U
#define GUI_BS_CENTER 0x0300U
#define GUI_BS_TOP 0x0400U
#define GUI_BS_BOTTOM 0x0800U
#define GUI_BS_VCENTER 0x0C00U
#define GUI_BS_PUSHLIKE 0x1000U
#define GUI_BS_MULTILINE 0x2000U

/* A check box's and a radio button's mark is this wide and high. */
#define GUI_BUTTON_MARK_SIZE 13

typedef enum
{
    GuiButtonPush,
    GuiButtonMarked,
    GuiButtonGroup
} gui_button_kind_t;

typedef struct GuiButton
{
    gui_button_kind_t kind;
    uint32_t style;
    /* The black frame of a default push button takes a pixel all round. */
    bool is_default;
    /* From 0, 0: its procedure reckons there, and halves toward 0. */
    RECT client;
    /* It is a program's for Windows 3.x (GuiWindow.before_95). */
    bool before_95;
    /*
     * A "0" in its font: half its width stands between a mark and the text's
     * box, but in a program for Windows 3.x (Q132LAB).
     */
    int32_t zero_width;
    int32_t zero_height;
} GuiButton;

/** @brief A check box's or a radio button's mark, on the side its text is not */
RECT gui_button_mark(const GuiButton *button);

/**
 * @brief The box a push button's text is placed in and cut to, or that of the
 *        text beside a mark
 */
RECT gui_button_box(const GuiButton *button);

/** @brief The room a text of several lines has to break in */
RECT gui_button_lines_box(const GuiButton *button);

/**
 * @brief Where a text or a picture goes
 *
 * @param width Its width: a group box's label is placed by it alone.
 * @param height Its height; a text's is a pixel more than its lines'.
 */
RECT gui_button_place(const GuiButton *button, int32_t width, int32_t height);

/** @brief Where the focus shows: inside a push button's box, or round what lies at @p place */
RECT gui_button_focus(const GuiButton *button, RECT place);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_BUTTON_H_ */
