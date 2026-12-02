/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_clipboard.h"

#include <stddef.h>

#include "codepage.h"
#include "libk.h"

/* What a byte that 437 has no place for becomes, as WideCharToMultiByte makes it. */
#define OEM_DEFAULT_CHAR '?'

/* Windows 95's enumeration order (Q22MEMO): the text, its locale, then its OEM copy. */
static const uint32_t offered[] = {GUI_CF_TEXT, GUI_CF_LOCALE, GUI_CF_OEMTEXT};

#define OFFERED_COUNT (sizeof(offered) / sizeof(offered[0]))

void gui_clipboard_init(GuiClipboard *clipboard)
{
    memset(clipboard, 0, sizeof(*clipboard));
}

void gui_clipboard_set_store(GuiClipboard *clipboard, uint8_t *store, uint32_t size)
{
    clipboard->store = store;
    clipboard->store_size = size;
    clipboard->store_used = 0;
}

static const GuiClipboardFormat *held(const GuiClipboard *clipboard, uint32_t format)
{
    for (uint32_t index = 0; index < clipboard->format_count; index++) {
        if (clipboard->formats[index].format == format) {
            return &clipboard->formats[index];
        }
    }

    return NULL;
}

/* The format a packed DIB is synthesized as: CF_BITMAP's for CF_DIB, and back. */
static uint32_t twin_of(uint32_t format)
{
    if (format == GUI_CF_DIB) {
        return GUI_CF_BITMAP;
    }

    return format == GUI_CF_BITMAP ? GUI_CF_DIB : 0;
}

/* Whether @p format is offered only because its twin was put there. */
static bool synthesized(const GuiClipboard *clipboard, uint32_t format)
{
    uint32_t twin = twin_of(format);

    return twin != 0 && held(clipboard, format) == NULL && held(clipboard, twin) != NULL;
}

uint8_t *gui_clipboard_begin_bytes(GuiClipboard *clipboard, uint32_t pid, uint32_t tid,
                                   uint32_t format, uint32_t length)
{
    if (!gui_clipboard_is_opener(clipboard, pid, tid) || format == 0 || clipboard->store == NULL ||
        length > clipboard->store_size - clipboard->store_used ||
        (held(clipboard, format) == NULL && clipboard->format_count == GUI_CLIPBOARD_FORMATS)) {
        return NULL;
    }

    return clipboard->store + clipboard->store_used;
}

void gui_clipboard_end_bytes(GuiClipboard *clipboard, uint32_t format, uint32_t length)
{
    GuiClipboardFormat *slot = (GuiClipboardFormat *) held(clipboard, format);

    if (slot == NULL) {
        slot = &clipboard->formats[clipboard->format_count++];
    }
    slot->format = format;
    slot->offset = clipboard->store_used;
    slot->length = length;
    clipboard->store_used += (length + 3U) & ~3U;
    clipboard->generation++;
}

const uint8_t *gui_clipboard_bytes(const GuiClipboard *clipboard, uint32_t format,
                                   uint32_t *length_out)
{
    const GuiClipboardFormat *slot = held(clipboard, format);

    if (slot == NULL && twin_of(format) != 0) {
        slot = held(clipboard, twin_of(format));
    }
    if (slot == NULL || clipboard->store == NULL) {
        return NULL;
    }
    *length_out = slot->length;

    return clipboard->store + slot->offset;
}

bool gui_clipboard_open(GuiClipboard *clipboard, uint32_t hwnd, uint32_t pid, uint32_t tid)
{
    if (clipboard->open && !gui_clipboard_is_opener(clipboard, pid, tid)) {
        return false;
    }

    clipboard->open = true;
    clipboard->open_hwnd = hwnd;
    clipboard->open_pid = pid;
    clipboard->open_tid = tid;

    return true;
}

bool gui_clipboard_is_opener(const GuiClipboard *clipboard, uint32_t pid, uint32_t tid)
{
    return clipboard->open && clipboard->open_pid == pid && clipboard->open_tid == tid;
}

bool gui_clipboard_close(GuiClipboard *clipboard, uint32_t pid, uint32_t tid)
{
    if (!gui_clipboard_is_opener(clipboard, pid, tid)) {
        return false;
    }

    clipboard->open = false;
    clipboard->open_hwnd = 0;

    return true;
}

bool gui_clipboard_empty(GuiClipboard *clipboard, uint32_t pid, uint32_t tid,
                         uint32_t *old_owner_out)
{
    if (!gui_clipboard_is_opener(clipboard, pid, tid)) {
        return false;
    }

    *old_owner_out = clipboard->owner;
    clipboard->owner = clipboard->open_hwnd;
    clipboard->has_text = false;
    clipboard->length = 0;
    clipboard->format_count = 0;
    clipboard->store_used = 0;
    clipboard->generation++;

    return true;
}

char *gui_clipboard_begin_text(GuiClipboard *clipboard, uint32_t pid, uint32_t tid)
{
    return gui_clipboard_is_opener(clipboard, pid, tid) ? clipboard->text : NULL;
}

void gui_clipboard_end_text(GuiClipboard *clipboard, uint32_t length)
{
    uint32_t end = 0;

    /* One byte is kept for the NUL every reader is given. */
    if (length > GUI_CLIPBOARD_TEXT_SIZE - 1) {
        length = GUI_CLIPBOARD_TEXT_SIZE - 1;
    }
    while (end < length && clipboard->text[end] != '\0') {
        end++;
    }

    clipboard->text[end] = '\0';
    clipboard->length = end;
    clipboard->has_text = true;
    clipboard->generation++;
}

/*
 * Every format offered, in order: the text's three, the formats put there,
 * then the twin a packed DIB is synthesized as, when only one was put there.
 */
static uint32_t offered_list(const GuiClipboard *clipboard, uint32_t list[])
{
    uint32_t count = 0;

    if (clipboard->has_text) {
        for (uint32_t index = 0; index < OFFERED_COUNT; index++) {
            list[count++] = offered[index];
        }
    }
    for (uint32_t index = 0; index < clipboard->format_count; index++) {
        list[count++] = clipboard->formats[index].format;
    }
    if (synthesized(clipboard, GUI_CF_DIB)) {
        list[count++] = GUI_CF_DIB;
    } else if (synthesized(clipboard, GUI_CF_BITMAP)) {
        list[count++] = GUI_CF_BITMAP;
    }

    return count;
}

#define OFFERED_MAX (OFFERED_COUNT + GUI_CLIPBOARD_FORMATS + 1U)

bool gui_clipboard_available(const GuiClipboard *clipboard, uint32_t format)
{
    uint32_t list[OFFERED_MAX];
    uint32_t count = offered_list(clipboard, list);

    for (uint32_t index = 0; index < count; index++) {
        if (list[index] == format) {
            return true;
        }
    }

    return false;
}

uint32_t gui_clipboard_count(const GuiClipboard *clipboard)
{
    uint32_t list[OFFERED_MAX];

    return offered_list(clipboard, list);
}

uint32_t gui_clipboard_next_format(const GuiClipboard *clipboard, uint32_t format)
{
    uint32_t list[OFFERED_MAX];
    uint32_t count = offered_list(clipboard, list);

    if (count == 0) {
        return 0;
    }
    if (format == 0) {
        return list[0];
    }
    for (uint32_t index = 0; index + 1 < count; index++) {
        if (list[index] == format) {
            return list[index + 1];
        }
    }

    return 0;
}

static bool is_text(uint32_t format)
{
    return format == GUI_CF_TEXT || format == GUI_CF_OEMTEXT || format == GUI_CF_LOCALE;
}

uint32_t gui_clipboard_size(const GuiClipboard *clipboard, uint32_t format)
{
    uint32_t length = 0;

    if (!gui_clipboard_available(clipboard, format)) {
        return 0;
    }
    if (!is_text(format) || !clipboard->has_text) {
        return gui_clipboard_bytes(clipboard, format, &length) != NULL ? length : 0;
    }

    return format == GUI_CF_LOCALE ? (uint32_t) sizeof(uint32_t) : clipboard->length + 1;
}

static char oem_of(char byte)
{
    uint16_t character;
    uint8_t oem;

    if (!codepage_to_unicode(1252, (uint8_t) byte, &character) ||
        !codepage_from_unicode(437, character, &oem)) {
        return OEM_DEFAULT_CHAR;
    }

    return (char) oem;
}

uint32_t gui_clipboard_render(const GuiClipboard *clipboard, uint32_t format, uint32_t offset,
                              char *out, uint32_t capacity)
{
    uint32_t size = gui_clipboard_size(clipboard, format);

    if (offset >= size) {
        return 0;
    }
    if (size - offset > capacity) {
        size = offset + capacity;
    }

    if (!is_text(format) || !clipboard->has_text) {
        uint32_t length = 0;
        const uint8_t *bytes = gui_clipboard_bytes(clipboard, format, &length);

        memcpy(out, bytes + offset, size - offset);
        return size - offset;
    }

    if (format == GUI_CF_LOCALE) {
        uint32_t locale = GUI_CLIPBOARD_LOCALE;
        uint8_t bytes[4] = {(uint8_t) locale, (uint8_t) (locale >> 8), (uint8_t) (locale >> 16),
                            (uint8_t) (locale >> 24)};

        memcpy(out, bytes + offset, size - offset);
        return size - offset;
    }

    for (uint32_t index = offset; index < size; index++) {
        char byte = clipboard->text[index];

        out[index - offset] = format == GUI_CF_OEMTEXT && byte != '\0' ? oem_of(byte) : byte;
    }

    return size - offset;
}

void gui_clipboard_forget_window(GuiClipboard *clipboard, uint32_t hwnd)
{
    if (hwnd == 0) {
        return;
    }
    if (clipboard->owner == hwnd) {
        clipboard->owner = 0;
    }
    if (clipboard->open && clipboard->open_hwnd == hwnd) {
        clipboard->open_hwnd = 0;
    }
}

void gui_clipboard_forget_process(GuiClipboard *clipboard, uint32_t pid)
{
    if (clipboard->open && clipboard->open_pid == pid) {
        clipboard->open = false;
        clipboard->open_hwnd = 0;
    }
}
