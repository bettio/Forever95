/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * A list that scrolls, a check box, a picture, a name and a size on each of
 * its rows, as Windows 95's Setup listed its components. It is a list box its
 * dialog owns: the dialog answers WM_MEASUREITEM and WM_DRAWITEM with what is
 * here, and knows what each row stands for. A press on a row's check box, or
 * the space bar, is the dialog's to answer too: the list tells it by
 * SETUP_LBN_CHECK.
 */

#ifndef _CHECKLIST_H_
#define _CHECKLIST_H_

#include "win32.h"

#include "packages.h"

/* A list box with its bar always there, gray while every row shows. */
#define SETUP_CHECKLIST_STYLE                                                                      \
    (LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_DISABLENOSCROLL | WS_VSCROLL |         \
     WS_BORDER | WS_TABSTOP | WS_GROUP)
#define SETUP_ROW_HEIGHT 19
/* The list's own notice, past Windows': its selected row's check box was pressed. */
#define SETUP_LBN_CHECK 0x0100

/* What a row shows beside its name, which the list keeps. */
typedef struct SetupRow
{
    setup_choice_t choice;
    /* A resource's name, 0 for no picture. */
    const char *picture;
    const char *size;
} SetupRow;

/**
 * @brief Make a list box of the dialog's answer to its check boxes
 */
void setup_checklist_start(HWND list);

/**
 * @brief Draw a row, as WM_DRAWITEM asks for it
 */
void setup_checklist_draw(HINSTANCE instance, const DRAWITEMSTRUCT *item, const SetupRow *row);

/**
 * @brief Give back what drawing took, once no list is left
 */
void setup_checklist_end(void);

#endif
