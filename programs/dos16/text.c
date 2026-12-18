/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Texts and paths, and the lines our DOS programs say: on the screen through
 * DOS, and on COM1, where a test reads what happened before the kernel or
 * anything else that writes there has started.
 */

#include "dos16.h"

uint32_t dos16_length(const char *text)
{
    uint32_t length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

bool dos16_starts_with(const char *text, const char *prefix)
{
    while (*prefix != '\0') {
        if (*text++ != *prefix++) {
            return false;
        }
    }

    return true;
}

bool dos16_path_join(char *out, uint32_t size, const char *folder, const char *name)
{
    uint32_t folder_length = dos16_length(folder);
    uint32_t name_length = dos16_length(name);

    if (folder_length + name_length + 1 > size) {
        return false;
    }
    for (uint32_t i = 0; i < folder_length; i++) {
        out[i] = folder[i];
    }
    for (uint32_t i = 0; i <= name_length; i++) {
        out[folder_length + i] = name[i];
    }

    return true;
}

void dos16_text_start(Dos16Text *text)
{
    text->length = 0;
    text->text[0] = '\0';
}

void dos16_text_add(Dos16Text *text, const char *more)
{
    while (*more != '\0' && text->length + 1 < DOS16_TEXT_SIZE) {
        text->text[text->length++] = *more++;
    }
    text->text[text->length] = '\0';
}

void dos16_text_decimal(Dos16Text *text, uint32_t value)
{
    char digits[11];
    uint32_t count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10U);
        value /= 10U;
    } while (value != 0);
    while (count > 0 && text->length + 1 < DOS16_TEXT_SIZE) {
        text->text[text->length++] = digits[--count];
    }
    text->text[text->length] = '\0';
}

void dos16_text_hex(Dos16Text *text, uint32_t value)
{
    static const char hex[] = "0123456789ABCDEF";

    dos16_text_add(text, "0x");
    for (int shift = 28; shift >= 0 && text->length + 1 < DOS16_TEXT_SIZE; shift -= 4) {
        text->text[text->length++] = hex[(value >> shift) & 0x0FU];
    }
    text->text[text->length] = '\0';
}

void dos16_serial_line(const char *text)
{
    while (*text != '\0') {
        dos16_serial_put(*text++);
    }
    dos16_serial_put('\r');
    dos16_serial_put('\n');
}

void dos16_screen_line(const char *text)
{
    dos16_write(DOS16_STDOUT, text, dos16_length(text));
    dos16_write(DOS16_STDOUT, "\r\n", 2);
}

/*
 * What goes wrong is said on the screen and on the serial line, where a test
 * reads it. In virtual 8086 mode the ports belong to whatever runs DOS: a
 * program says what it must there through DOS alone, with dos16_screen_line.
 */
void dos16_say(const char *text)
{
    dos16_screen_line(text);
    dos16_serial_line(text);
}
