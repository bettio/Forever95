/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "template.h"

#define DS_SETFONT 0x00000040UL

static void put_word(SetupTemplate *template, WORD value)
{
    *template->at++ = value;
}

static void put_dword(SetupTemplate *template, DWORD value)
{
    put_word(template, (WORD) (value & 0xFFFF));
    put_word(template, (WORD) (value >> 16));
}

/* A template's text is Unicode; nothing here is past ASCII. */
static void put_text(SetupTemplate *template, const char *text)
{
    while (*text != '\0') {
        put_word(template, (WORD) (unsigned char) *text++);
    }
    put_word(template, 0);
}

void setup_template_start(SetupTemplate *template, WORD *words, DWORD style, WORD width,
                          WORD height, const char *title)
{
    template->first = words;
    template->at = words;
    put_dword(template, style | DS_SETFONT);
    put_dword(template, 0);
    template->items = template->at;
    put_word(template, 0);
    put_word(template, 0);
    put_word(template, 0);
    put_word(template, width);
    put_word(template, height);
    put_word(template, 0);
    put_word(template, 0);
    put_text(template, title);
    put_word(template, 8);
    put_text(template, "MS Sans Serif");
}

void setup_template_item(SetupTemplate *template, DWORD style, WORD x, WORD y, WORD cx, WORD cy,
                         WORD id, WORD class_atom, const char *text)
{
    /* Each item starts at a multiple of 4 bytes. */
    if (((template->at - template->first) & 1) != 0) {
        put_word(template, 0);
    }
    put_dword(template, WS_CHILD | WS_VISIBLE | style);
    put_dword(template, 0);
    put_word(template, x);
    put_word(template, y);
    put_word(template, cx);
    put_word(template, cy);
    put_word(template, id);
    put_word(template, 0xFFFF);
    put_word(template, class_atom);
    put_text(template, text);
    put_word(template, 0);
    (*template->items)++;
}
