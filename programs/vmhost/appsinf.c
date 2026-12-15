/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "appsinf.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/* A stretch of the file's text: a line, a name, a field. */
typedef struct
{
    const char *start;
    const char *end;
} Span;

static bool blank(char c)
{
    return c == ' ' || c == '\t';
}

static char small(char c)
{
    return c >= 'A' && c <= 'Z' ? (char) (c - 'A' + 'a') : c;
}

static bool empty(Span span)
{
    return span.start == span.end;
}

static Span trimmed(Span span)
{
    while (span.start < span.end && blank(*span.start)) {
        span.start++;
    }
    while (span.end > span.start && blank(span.end[-1])) {
        span.end--;
    }

    return span;
}

static Span span_of(const char *text)
{
    Span span = {text, text};

    while (*span.end != '\0') {
        span.end++;
    }

    return span;
}

/* Names, keys and words are the same whatever their case. */
static bool same(Span a, Span b)
{
    if (a.end - a.start != b.end - b.start) {
        return false;
    }
    while (a.start < a.end) {
        if (small(*a.start) != small(*b.start)) {
            return false;
        }
        a.start++;
        b.start++;
    }

    return true;
}

/* @p span into @p out, cut to the @p size it has with its terminator. */
static void keep(Span span, char *out, uint32_t size)
{
    uint32_t length = 0;

    while (span.start + length < span.end && length + 1 < size) {
        out[length] = span.start[length];
        length++;
    }
    out[length] = '\0';
}

/* The text's next line, less its end and the blanks around it; false once the text is through. */
static bool next_line(Span *text, Span *line_out)
{
    const char *at = text->start;

    if (at == text->end) {
        return false;
    }
    while (at < text->end && *at != '\r' && *at != '\n') {
        at++;
    }
    line_out->start = text->start;
    line_out->end = at;
    *line_out = trimmed(*line_out);
    if (at < text->end && *at == '\r') {
        at++;
    }
    if (at < text->end && *at == '\n') {
        at++;
    }
    text->start = at;

    return true;
}

/* Whether @p line heads a section, and the section's name. */
static bool heads_section(Span line, Span *name_out)
{
    const char *at = line.start;

    if (empty(line) || *at != '[') {
        return false;
    }
    while (at < line.end && *at != ']') {
        at++;
    }
    if (at == line.end) {
        return false;
    }
    name_out->start = line.start + 1;
    name_out->end = at;
    *name_out = trimmed(*name_out);

    return true;
}

/* What follows the header of the section named @p name, to the text's end. */
static bool section_named(Span text, Span name, Span *lines_out)
{
    Span line;
    Span found;

    while (next_line(&text, &line)) {
        if (heads_section(line, &found) && same(found, name)) {
            *lines_out = text;
            return true;
        }
    }

    return false;
}

/* A section's next line that gives a key a value; false at the next section or the text's end. */
static bool next_key(Span *lines, Span *key_out, Span *value_out)
{
    Span line;
    Span name;

    while (next_line(lines, &line)) {
        const char *at = line.start;

        if (heads_section(line, &name)) {
            return false;
        }
        if (empty(line) || *at == ';') {
            continue;
        }
        while (at < line.end && *at != '=') {
            at++;
        }
        if (at == line.end) {
            continue;
        }
        key_out->start = line.start;
        key_out->end = at;
        *key_out = trimmed(*key_out);
        value_out->start = at + 1;
        value_out->end = line.end;

        return true;
    }

    return false;
}

/*
 * The next of a value's fields: up to a comma that is not between quotes
 * (R7.EXE's Params has one that is), the blanks around it and its quotes
 * taken off. Past the last, every field is empty.
 */
static Span next_field(Span *value)
{
    const char *at = value->start;
    bool quoted = false;
    Span field;

    while (at < value->end && (quoted || *at != ',')) {
        if (*at == '"') {
            quoted = !quoted;
        }
        at++;
    }
    field.start = value->start;
    field.end = at;
    value->start = at < value->end ? at + 1 : at;
    field = trimmed(field);
    if (field.end - field.start >= 2 && *field.start == '"' && field.end[-1] == '"') {
        field.start++;
        field.end--;
    }

    return field;
}

/* A whole number in decimal, signed or not; false for anything else. */
static bool number(Span span, int32_t *value_out)
{
    bool negative = !empty(span) && *span.start == '-';
    int32_t value = 0;

    if (negative) {
        span.start++;
    }
    if (empty(span)) {
        return false;
    }
    while (span.start < span.end) {
        if (*span.start < '0' || *span.start > '9' || value > 99999999) {
            return false;
        }
        value = value * 10 + (*span.start - '0');
        span.start++;
    }
    *value_out = negative ? -value : value;

    return true;
}

/* A memory key's value: kilobytes, -1, or None. */
static void memory(Span value, AppsInfMemory *memory_out)
{
    Span field = next_field(&value);
    int32_t kilobytes = 0;

    if (same(field, span_of("None")) || number(field, &kilobytes)) {
        memory_out->given = true;
        memory_out->kilobytes = kilobytes;
    }
}

/* Enable's or Disable's words, each cut to its three letters; a second line adds to the first. */
static void words(Span value, char kept[APPS_INF_WORDS][APPS_INF_WORD_SIZE], uint32_t *count)
{
    while (!empty(value) && *count < APPS_INF_WORDS) {
        Span word = next_field(&value);
        uint32_t length = 0;

        if (empty(word)) {
            continue;
        }
        while (word.start + length < word.end && length + 1 < APPS_INF_WORD_SIZE) {
            kept[*count][length] = word.start[length];
            length++;
        }
        kept[*count][length] = '\0';
        (*count)++;
    }
}

static bool has_word(const char kept[APPS_INF_WORDS][APPS_INF_WORD_SIZE], uint32_t count,
                     const char *word)
{
    for (uint32_t at = 0; at < count; at++) {
        if (same(span_of(kept[at]), span_of(word))) {
            return true;
        }
    }

    return false;
}

/* The title a line gives: a %key% is that key's string in [Strings], anything else itself. */
static void title(Span text, Span field, AppsInfEntry *entry)
{
    Span strings;
    Span key;
    Span value;

    if (field.end - field.start < 2 || *field.start != '%' || field.end[-1] != '%') {
        keep(field, entry->title, sizeof(entry->title));
        return;
    }
    field.start++;
    field.end--;
    if (!section_named(text, span_of("Strings"), &strings)) {
        return;
    }
    while (next_key(&strings, &key, &value)) {
        if (same(key, field)) {
            keep(next_field(&value), entry->title, sizeof(entry->title));
            return;
        }
    }
}

/* The keys of the section a line names. */
static void settings(Span text, Span section, AppsInfEntry *entry)
{
    Span lines;
    Span key;
    Span value;

    if (!section_named(text, section, &lines)) {
        return;
    }
    while (next_key(&lines, &key, &value)) {
        if (same(key, span_of("Params"))) {
            keep(next_field(&value), entry->params, sizeof(entry->params));
            entry->has_params = true;
        } else if (same(key, span_of("BatchFile"))) {
            keep(next_field(&value), entry->batch_file, sizeof(entry->batch_file));
        } else if (same(key, span_of("LowMem"))) {
            memory(value, &entry->low_memory);
        } else if (same(key, span_of("EMSMem"))) {
            memory(value, &entry->ems_memory);
        } else if (same(key, span_of("XMSMem"))) {
            memory(value, &entry->xms_memory);
        } else if (same(key, span_of("DPMIMem"))) {
            memory(value, &entry->dpmi_memory);
        } else if (same(key, span_of("Enable"))) {
            words(value, entry->enabled, &entry->enabled_count);
        } else if (same(key, span_of("Disable"))) {
            words(value, entry->disabled, &entry->disabled_count);
        }
    }
}

bool apps_inf_find(const char *text, uint32_t size, const char *name, apps_inf_beside_t beside,
                   void *context, AppsInfEntry *entry_out)
{
    Span whole = {text, text + size};
    Span lines;
    Span key;
    Span value;

    if (!section_named(whole, span_of("PIF95"), &lines)) {
        return false;
    }
    while (next_key(&lines, &key, &value)) {
        char other_file[APPS_INF_FILE_SIZE];
        int32_t index = 0;

        if (!same(key, span_of(name))) {
            continue;
        }

        Span title_field = next_field(&value);
        Span icon_file = next_field(&value);
        Span icon_index = next_field(&value);
        Span directory = next_field(&value);
        Span section = next_field(&value);
        Span other = next_field(&value);
        Span pif = next_field(&value);

        if (!empty(other)) {
            keep(other, other_file, sizeof(other_file));
            if (!beside(context, other_file)) {
                continue;
            }
        }
        /* By the byte: a structure's assignment would call a C runtime the programs do not link. */
        for (size_t at = 0; at < sizeof(*entry_out); at++) {
            ((char *) entry_out)[at] = 0;
        }
        title(whole, title_field, entry_out);
        keep(icon_file, entry_out->icon_file, sizeof(entry_out->icon_file));
        if (number(icon_index, &index) && index >= 0) {
            entry_out->icon_index = (uint32_t) index;
        }
        entry_out->starts_in_place = same(directory, span_of("1"));
        entry_out->no_pif = same(pif, span_of("1"));
        settings(whole, section, entry_out);

        return true;
    }

    return false;
}

bool apps_inf_enables(const AppsInfEntry *entry, const char *word)
{
    return has_word(entry->enabled, entry->enabled_count, word);
}

bool apps_inf_disables(const AppsInfEntry *entry, const char *word)
{
    return has_word(entry->disabled, entry->disabled_count, word);
}
