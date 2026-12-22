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
 * A dialog's template made in memory (DLGTEMPLATE and its items), as INIT's
 * are: Setup's dialogs are made of what it finds, so none is a resource.
 */

#ifndef _TEMPLATE_H_
#define _TEMPLATE_H_

#include "win32.h"

/* The atoms of the system classes a template names. */
#define SETUP_CLASS_BUTTON 0x0080
#define SETUP_CLASS_EDIT 0x0081
#define SETUP_CLASS_STATIC 0x0082
#define SETUP_CLASS_LISTBOX 0x0083

typedef struct SetupTemplate
{
    WORD *first;
    WORD *at;
    /* Where the template says how many items it has. */
    WORD *items;
} SetupTemplate;

/**
 * @brief Start a dialog's template at @p words, in MS Sans Serif 8, its size
 *        in dialog units
 */
void setup_template_start(SetupTemplate *template, WORD *words, DWORD style, WORD width,
                          WORD height, const char *title);

/**
 * @brief Add a child, visible, its place in dialog units
 */
void setup_template_item(SetupTemplate *template, DWORD style, WORD x, WORD y, WORD cx, WORD cy,
                         WORD id, WORD class_atom, const char *text);

#endif
