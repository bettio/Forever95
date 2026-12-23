/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "profile.h"

#include "libk.h"

/* A line of the text: where it starts, where its words end, where the next one starts. */
typedef struct ProfileLine
{
    uint32_t start;
    uint32_t content_end;
    uint32_t end;
} ProfileLine;

typedef enum
{
    ProfileLineBlank,
    ProfileLineHeader,
    ProfileLineKey,
    ProfileLineOther
} profile_line_kind_t;

/* What a line holds, past its leading blanks. */
typedef struct ProfileLineParts
{
    profile_line_kind_t kind;
    uint32_t first;
    /* A header's name, when it has its ']'; a key's name and its '='. */
    bool named;
    ProfileSpan name;
    uint32_t equals;
    bool comment;
} ProfileLineParts;

static bool is_blank(uint8_t byte)
{
    return byte == ' ' || byte == '\t';
}

static uint8_t fold(uint8_t byte)
{
    return byte >= 'a' && byte <= 'z' ? (uint8_t) (byte - 'a' + 'A') : byte;
}

static bool line_at(const ProfileText *text, uint32_t at, ProfileLine *line)
{
    uint32_t index = at;

    if (at >= text->length) {
        return false;
    }
    while (index < text->length && text->bytes[index] != '\n') {
        index++;
    }
    line->start = at;
    line->end = index < text->length ? index + 1 : index;
    line->content_end = index > at && text->bytes[index - 1] == '\r' ? index - 1 : index;

    return true;
}

static ProfileLineParts parts_of(const ProfileText *text, const ProfileLine *line)
{
    ProfileLineParts parts = {.kind = ProfileLineOther};
    uint32_t index = line->start;

    while (index < line->content_end && is_blank(text->bytes[index])) {
        index++;
    }
    parts.first = index;
    if (index == line->content_end) {
        parts.kind = ProfileLineBlank;
        return parts;
    }
    if (text->bytes[index] == '[') {
        parts.kind = ProfileLineHeader;
        for (uint32_t close = index + 1; close < line->content_end; close++) {
            if (text->bytes[close] == ']') {
                parts.named = true;
                parts.name.start = index + 1;
                parts.name.length = close - (index + 1);
                break;
            }
        }
        return parts;
    }
    for (uint32_t equals = index; equals < line->content_end; equals++) {
        if (text->bytes[equals] == '=') {
            uint32_t end = equals;

            while (end > index && is_blank(text->bytes[end - 1])) {
                end--;
            }
            parts.kind = ProfileLineKey;
            parts.named = true;
            parts.name.start = index;
            parts.name.length = end - index;
            parts.equals = equals;
            parts.comment = text->bytes[index] == ';';
            break;
        }
    }

    return parts;
}

static uint32_t leading_blanks(const char *name)
{
    uint32_t count = 0;

    while (is_blank((uint8_t) name[count])) {
        count++;
    }

    return count;
}

/* The caller's name without its outer blanks. */
static ProfileSpan trimmed_name(const char *name, uint32_t *start_out)
{
    uint32_t start = 0;
    uint32_t end = (uint32_t) strlen(name);

    while (start < end && is_blank((uint8_t) name[start])) {
        start++;
    }
    while (end > start && is_blank((uint8_t) name[end - 1])) {
        end--;
    }
    *start_out = start;

    return (ProfileSpan) {.start = start, .length = end - start};
}

static bool same_name(const ProfileText *text, ProfileSpan span, const char *name)
{
    uint32_t start;
    ProfileSpan wanted = trimmed_name(name, &start);

    if (wanted.length != span.length) {
        return false;
    }
    for (uint32_t index = 0; index < span.length; index++) {
        if (fold(text->bytes[span.start + index]) != fold((uint8_t) name[start + index])) {
            return false;
        }
    }

    return true;
}

/* The first section of that name: its header line. */
static bool find_section(const ProfileText *text, const char *section, ProfileLine *header_out)
{
    ProfileLine line;

    for (uint32_t at = 0; line_at(text, at, &line); at = line.end) {
        ProfileLineParts parts = parts_of(text, &line);

        if (parts.kind == ProfileLineHeader && parts.named &&
            same_name(text, parts.name, section)) {
            *header_out = line;
            return true;
        }
    }

    return false;
}

/*
 * Whether a line ends the section above it: a header does, and so does a
 * line whose '[' comes after CRs, though it names no section (Q71INI R9:
 * "\r[t]" ends s, and no t is listed; PROVISIONAL).
 */
static bool ends_section(const ProfileText *text, const ProfileLine *line)
{
    uint32_t index = line->start;

    while (index < line->content_end &&
           (is_blank(text->bytes[index]) || text->bytes[index] == '\r')) {
        index++;
    }

    return index < line->content_end && text->bytes[index] == '[';
}

/* The line after @p line in its section, if there is one before the next header. */
static bool next_in_section(const ProfileText *text, const ProfileLine *line, ProfileLine *out)
{
    return line_at(text, line->end, out) && !ends_section(text, out);
}

/* A key's first line in the section, comments included. */
static bool find_key(const ProfileText *text, const ProfileLine *header, const char *key,
                     ProfileLine *line_out, ProfileLineParts *parts_out)
{
    ProfileLine line = *header;

    while (next_in_section(text, &line, &line)) {
        ProfileLineParts parts = parts_of(text, &line);

        if (parts.kind == ProfileLineKey && same_name(text, parts.name, key)) {
            *line_out = line;
            *parts_out = parts;
            return true;
        }
    }

    return false;
}

/*
 * Replace @p remove bytes at @p at by @p count others, @p insert's or left
 * for the caller to fill when it is NULL.
 */
/* A text that is nothing but line ends: blank lines, and at least one. */
static bool only_blank_lines(const ProfileText *text)
{
    for (uint32_t at = 0; at < text->length; at++) {
        if (text->bytes[at] != '\r' && text->bytes[at] != '\n') {
            return false;
        }
    }

    return text->length != 0;
}

static bool splice(ProfileText *text, uint32_t at, uint32_t remove, const uint8_t *insert,
                   uint32_t count)
{
    if (text->length - remove + count > text->capacity) {
        return false;
    }
    memmove(text->bytes + at + count, text->bytes + at + remove, text->length - at - remove);
    if (insert != NULL) {
        memcpy(text->bytes + at, insert, count);
    }
    text->length = text->length - remove + count;

    return true;
}

static void remove_line(ProfileText *text, const ProfileLine *line)
{
    (void) splice(text, line->start, line->end - line->start, NULL, 0);
}

/* A name or value as the writer keeps it: up to its first control character, without trailing
 * spaces. */
static uint32_t written_length(const char *text)
{
    uint32_t length = 0;

    while ((uint8_t) text[length] >= 0x20) {
        length++;
    }
    while (length > 0 && text[length - 1] == ' ') {
        length--;
    }

    return length;
}

/* Where a value read from @p parts' line starts and ends. */
static ProfileSpan value_of(const ProfileText *text, const ProfileLine *line,
                            const ProfileLineParts *parts)
{
    uint32_t start = parts->equals + 1;
    uint32_t end = start;

    while (end < line->content_end && text->bytes[end] != '\0') {
        end++;
    }
    while (end > start && is_blank(text->bytes[end - 1])) {
        end--;
    }

    return (ProfileSpan) {.start = start, .length = end - start};
}

/* @p count bytes from @p from moved down to @p to, which is never after it; where they end. */
static uint32_t move_down(ProfileText *text, uint32_t to, uint32_t from, uint32_t count)
{
    memmove(text->bytes + to, text->bytes + from, count);

    return to + count;
}

/*
 * Q78PROF: a line loaded loses its leading blanks ("  ;d=4" is ";d=4"), and
 * one that is no header the blanks around its first '=' ("  y = 2 " is
 * "y=2 "); its trailing blanks and its end stay, byte for byte.
 */
static void normalize(ProfileText *text)
{
    ProfileLine line;
    uint32_t kept = 0;

    for (uint32_t at = 0; line_at(text, at, &line); at = line.end) {
        uint32_t first = line.start;
        uint32_t equals;

        while (first < line.content_end && is_blank(text->bytes[first])) {
            first++;
        }
        for (equals = first; equals < line.content_end && text->bytes[equals] != '='; equals++) {
        }
        if (first == line.content_end || text->bytes[first] == '[' || equals == line.content_end) {
            kept = move_down(text, kept, first, line.end - first);
            continue;
        }

        uint32_t key_end = equals;
        uint32_t value = equals + 1;

        while (key_end > first && is_blank(text->bytes[key_end - 1])) {
            key_end--;
        }
        while (value < line.content_end && is_blank(text->bytes[value])) {
            value++;
        }
        kept = move_down(text, kept, first, key_end - first);
        text->bytes[kept++] = '=';
        kept = move_down(text, kept, value, line.end - value);
    }
    text->length = kept;
}

void profile_text_init(ProfileText *text, uint8_t *bytes, uint32_t capacity, uint32_t length)
{
    text->bytes = bytes;
    text->capacity = capacity;
    text->length = length;
    normalize(text);
}

bool profile_text_value(const ProfileText *text, const char *section, const char *key,
                        ProfileSpan *value_out)
{
    ProfileLine header;
    ProfileLine line;
    ProfileLineParts parts;

    if (!find_section(text, section, &header) || !find_key(text, &header, key, &line, &parts)) {
        return false;
    }
    *value_out = value_of(text, &line, &parts);

    return true;
}

bool profile_text_has_section(const ProfileText *text, const char *section)
{
    ProfileLine header;

    return find_section(text, section, &header);
}

/* A list being written: where the next byte goes, and how far any byte went. */
typedef struct ProfileList
{
    uint8_t *out;
    uint32_t size;
    uint32_t limit;
    uint32_t at;
    uint32_t extent;
} ProfileList;

static void put(ProfileList *list, const uint8_t *bytes, uint32_t count)
{
    for (uint32_t index = 0; index < count; index++, list->at++) {
        if (list->at < list->limit) {
            list->out[list->at] = bytes != NULL ? bytes[index] : 0;
            list->extent = list->at + 1;
        }
    }
}

static void put_nul(ProfileList *list, uint32_t index)
{
    if (index < list->size) {
        list->out[index] = 0;
        if (index + 1 > list->extent) {
            list->extent = index + 1;
        }
    }
}

/* The lines of a section GetPrivateProfileSectionA lists: all but the blank ones. */
static bool next_entry(const ProfileText *text, ProfileLine *line)
{
    while (next_in_section(text, line, line)) {
        if (parts_of(text, line).kind != ProfileLineBlank) {
            return true;
        }
    }

    return false;
}

/* An entry's line as it stands, up to any NUL in it. */
static uint32_t entry_length(const ProfileText *text, const ProfileLine *line)
{
    uint32_t end = line->start;

    while (end < line->content_end && text->bytes[end] != '\0') {
        end++;
    }

    return end - line->start;
}

/* The listed keys' lines of a section: neither comments nor lines without a '='. */
static bool next_listed(const ProfileText *text, ProfileLine *line, ProfileLineParts *parts)
{
    while (next_in_section(text, line, line)) {
        *parts = parts_of(text, line);
        if (parts->kind == ProfileLineKey && !parts->comment) {
            return true;
        }
    }

    return false;
}

/* How much of a list too long for @p size is kept, short of it by @p short_by. */
static uint32_t cut_limit(uint32_t size, uint32_t short_by)
{
    return size > short_by ? size - short_by : 0;
}

uint32_t profile_text_keys(const ProfileText *text, const char *section, uint8_t *out,
                           uint32_t size, uint32_t *extent_out)
{
    ProfileLine header;
    ProfileLine line;
    ProfileLineParts parts;
    uint32_t need = 0;
    bool found = find_section(text, section, &header);

    *extent_out = 0;
    if (size == 0) {
        return 0;
    }
    for (line = header; found && next_listed(text, &line, &parts);) {
        need += parts.name.length + 1;
    }

    bool fits = need + 1 <= size;
    ProfileList list = {.out = out, .size = size, .limit = fits ? need : cut_limit(size, 3)};

    for (line = header; found && next_listed(text, &line, &parts);) {
        put(&list, text->bytes + parts.name.start, parts.name.length);
        put(&list, NULL, 1);
    }
    put_nul(&list, list.limit);
    if (!fits) {
        put_nul(&list, list.limit + 1);
    }
    *extent_out = list.extent;

    return fits ? need : cut_limit(size, 2);
}

uint32_t profile_text_sections(const ProfileText *text, uint8_t *out, uint32_t size,
                               uint32_t *extent_out)
{
    ProfileLine line;
    uint32_t need = 0;

    *extent_out = 0;
    for (uint32_t at = 0; line_at(text, at, &line); at = line.end) {
        ProfileLineParts parts = parts_of(text, &line);

        if (parts.kind == ProfileLineHeader) {
            if (!parts.named) {
                return 0;
            }
            need += parts.name.length + 1;
        }
    }
    if (size == 0) {
        return 0;
    }

    bool fits = need + 2 <= size;
    ProfileList list = {.out = out, .size = size, .limit = fits ? need : cut_limit(size, 3)};

    for (uint32_t at = 0; line_at(text, at, &line); at = line.end) {
        ProfileLineParts parts = parts_of(text, &line);

        if (parts.kind == ProfileLineHeader) {
            put(&list, text->bytes + parts.name.start, parts.name.length);
            put(&list, NULL, 1);
        }
    }
    put_nul(&list, list.limit);
    if (!fits) {
        put_nul(&list, list.limit + 1);
    }
    *extent_out = list.extent;

    return fits ? need + 1 : cut_limit(size, 2);
}

uint32_t profile_text_section(const ProfileText *text, const char *section, uint8_t *out,
                              uint32_t size, uint32_t *extent_out)
{
    ProfileLine header;
    ProfileLine line;
    uint32_t need = 0;
    bool found = find_section(text, section, &header);

    *extent_out = 0;
    if (size == 0) {
        return 0;
    }
    for (line = header; found && next_entry(text, &line);) {
        need += entry_length(text, &line) + 1;
    }

    bool whole = need + 2 <= size;
    ProfileList list = {.out = out, .size = size, .limit = whole ? need : cut_limit(size, 2)};

    for (line = header; found && next_entry(text, &line);) {
        put(&list, text->bytes + line.start, entry_length(text, &line));
        put(&list, NULL, 1);
    }

    uint32_t end = list.limit;

    if (end != 0 && out[end - 1] != 0) {
        put_nul(&list, end++);
    }
    put_nul(&list, end);
    if (need == 0) {
        put_nul(&list, end + 1);
    }
    *extent_out = list.extent;

    return list.limit;
}

/* A section's last line that is not blank, its header when nothing else is. */
static ProfileLine section_last(const ProfileText *text, const ProfileLine *header)
{
    ProfileLine line = *header;
    ProfileLine last = *header;

    while (next_in_section(text, &line, &line)) {
        if (parts_of(text, &line).kind != ProfileLineBlank) {
            last = line;
        }
    }

    return last;
}

static bool has_crlf(const ProfileText *text)
{
    for (uint32_t index = 1; index < text->length; index++) {
        if (text->bytes[index - 1] == '\r' && text->bytes[index] == '\n') {
            return true;
        }
    }

    return false;
}

/* Fill a gap splice left with @p count bytes of @p bytes. */
static uint32_t fill(ProfileText *text, uint32_t at, const void *bytes, uint32_t count)
{
    memcpy(text->bytes + at, bytes, count);

    return at + count;
}

bool profile_text_set(ProfileText *text, const char *section, const char *key, const char *value)
{
    uint32_t key_length = written_length(key);
    uint32_t value_length = written_length(value);
    ProfileLine header;
    ProfileLine line;
    ProfileLineParts parts;

    if (find_section(text, section, &header)) {
        if (find_key(text, &header, key, &line, &parts)) {
            return splice(text, parts.equals + 1, line.content_end - (parts.equals + 1),
                          (const uint8_t *) value, value_length);
        }

        ProfileLine last = section_last(text, &header);

        /*
         * In a text with no CR LF, a key added after the text's last line
         * goes at its very end between two CRs (Q71INI W3, W4: a CR-only and
         * an LF-only file; PROVISIONAL: B4).
         */
        if (last.end == text->length && !has_crlf(text)) {
            uint32_t end = text->length;

            if (!splice(text, end, 0, NULL, 1 + key_length + 1 + value_length + 1)) {
                return false;
            }
            fill(text,
                 fill(text,
                      fill(text, fill(text, fill(text, end, "\r", 1), key, key_length), "=", 1),
                      value, value_length),
                 "\r", 1);
            return true;
        }

        uint32_t at = last.content_end;
        uint32_t count = 2 + key_length + 1 + value_length;

        if (!splice(text, at, 0, NULL, count)) {
            return false;
        }
        fill(text, fill(text, fill(text, fill(text, at, "\r\n", 2), key, key_length), "=", 1),
             value, value_length);
        return true;
    }

    /*
     * A new section goes after the text, a blank line between them; into a
     * text of blank lines only it goes first, the blank lines kept after it
     * (W1: Acrobat Reader 3.01's ACROREAD.INI, a CR LF made 152 bytes with
     * [OEM]'s three keys).
     */
    uint32_t section_start = leading_blanks(section);
    uint32_t name_length = written_length(section + section_start);
    bool blank_only = only_blank_lines(text);
    uint32_t lead = text->length != 0 && !blank_only ? 2U : 0U;
    uint32_t count = lead + 1 + name_length + 3 + key_length + 1 + value_length + 2;
    uint32_t at = blank_only ? 0 : text->length;

    if (!splice(text, at, 0, NULL, count)) {
        return false;
    }

    uint32_t key_start = fill(text,
                              fill(text, fill(text, fill(text, at, "\r\n", lead), "[", 1),
                                   section + section_start, name_length),
                              "]\r\n", 3);

    fill(
        text,
        fill(text, fill(text, fill(text, key_start, key, key_length), "=", 1), value, value_length),
        "\r\n", 2);

    return true;
}

void profile_text_delete_key(ProfileText *text, const char *section, const char *key)
{
    ProfileLine header;
    ProfileLine line;
    ProfileLineParts parts;

    if (find_section(text, section, &header) && find_key(text, &header, key, &line, &parts)) {
        remove_line(text, &line);
    }
}

/* A section's lines after its header, but its comments, gone. */
static void empty_section(ProfileText *text, const ProfileLine *header)
{
    ProfileLine line;
    uint32_t at = header->end;

    while (line_at(text, at, &line) && !ends_section(text, &line)) {
        ProfileLineParts parts = parts_of(text, &line);

        /* A ';' line with an '=' stays as well (PROVISIONAL: Q71INI's comment had none; B4). */
        if (parts.kind == ProfileLineKey && parts.comment) {
            at = line.end;
            continue;
        }
        if (parts.kind == ProfileLineOther && text->bytes[parts.first] == ';') {
            at = line.end;
            continue;
        }
        remove_line(text, &line);
    }
}

void profile_text_delete_section(ProfileText *text, const char *section)
{
    ProfileLine header;

    if (find_section(text, section, &header)) {
        empty_section(text, &header);
        remove_line(text, &header);
    }
}

/* The next entry of a list WritePrivateProfileSectionA was given: false past the last. */
static bool next_given(const uint8_t *lines, uint32_t length, uint32_t *start, ProfileSpan *entry)
{
    uint32_t end = *start;

    if (*start >= length || lines[*start] == 0) {
        return false;
    }
    while (end < length && lines[end] != 0) {
        end++;
    }
    entry->start = *start;
    for (entry->length = 0;
         entry->start + entry->length < end && lines[entry->start + entry->length] >= 0x20;
         entry->length++) {
    }
    *start = end + 1;

    return true;
}

/* The entries' bytes, each with a CR LF. */
static uint32_t given_length(const uint8_t *lines, uint32_t length)
{
    ProfileSpan entry;
    uint32_t count = 0;

    for (uint32_t start = 0; next_given(lines, length, &start, &entry);) {
        count += entry.length + 2;
    }

    return count;
}

/* A section there: every line after its header gone, the entries in their place. */
static bool replace_section(ProfileText *text, const ProfileLine *header, const uint8_t *lines,
                            uint32_t length)
{
    ProfileLine line;
    ProfileSpan entry;
    uint32_t end = header->end;

    while (line_at(text, end, &line) && !ends_section(text, &line)) {
        end = line.end;
    }

    uint32_t lead = header->end == header->content_end ? 2U : 0U;
    uint32_t trail = end < text->length ? 2U : 0U;
    uint32_t at = header->end;

    if (!splice(text, at, end - at, NULL, lead + given_length(lines, length) + trail)) {
        return false;
    }
    at = fill(text, at, "\r\n", lead);
    for (uint32_t start = 0; next_given(lines, length, &start, &entry);) {
        at = fill(text, fill(text, at, lines + entry.start, entry.length), "\r\n", 2);
    }
    fill(text, at, "\r\n", trail);

    return true;
}

bool profile_text_set_section(ProfileText *text, const char *section, const uint8_t *lines,
                              uint32_t length)
{
    ProfileLine header;
    ProfileSpan entry;

    if (find_section(text, section, &header)) {
        return replace_section(text, &header, lines, length);
    }

    uint32_t section_start = leading_blanks(section);
    uint32_t name_length = written_length(section + section_start);
    uint32_t lead = text->length != 0 ? 4U : 0U;
    uint32_t at = text->length;

    if (!splice(text, at, 0, NULL, lead + 1 + name_length + 1 + given_length(lines, length))) {
        return false;
    }
    at = fill(text,
              fill(text, fill(text, fill(text, at, "\r\n\r\n", lead), "[", 1),
                   section + section_start, name_length),
              "]", 1);
    for (uint32_t start = 0; next_given(lines, length, &start, &entry);) {
        at = fill(text, fill(text, at, "\r\n", 2), lines + entry.start, entry.length);
    }

    return true;
}

uint32_t profile_copy(const uint8_t *bytes, uint32_t length, uint8_t *out, uint32_t size)
{
    if (size == 0) {
        return 0;
    }
    if (length > size - 1) {
        length = size - 1;
    }
    memcpy(out, bytes, length);
    out[length] = 0;

    return length;
}

static char *put_byte(uint8_t byte, char *out)
{
    static const char digits[] = "0123456789ABCDEF";

    out[0] = digits[byte >> 4];
    out[1] = digits[byte & 0xF];

    return out + 2;
}

void profile_struct_text(const uint8_t *bytes, uint32_t length, char *out)
{
    uint8_t sum = 0;

    for (uint32_t i = 0; i < length; i++) {
        uint8_t byte = bytes[i];

        sum = (uint8_t) (sum + byte);
        out = put_byte(byte, out);
    }
    *put_byte(sum, out) = '\0';
}

static uint8_t digit_value(uint8_t digit)
{
    return digit >= '0' && digit <= '9' ? (uint8_t) (digit - '0') : (uint8_t) (digit - 7U) & 0xFU;
}

static uint8_t byte_at(const uint8_t *text)
{
    return (uint8_t) (digit_value(text[0]) << 4 | digit_value(text[1]));
}

bool profile_struct_bytes(const uint8_t *text, uint32_t length, uint8_t *out)
{
    uint8_t sum = 0;

    for (uint32_t i = 0; i < length; i++) {
        out[i] = byte_at(&text[2U * i]);
        sum = (uint8_t) (sum + out[i]);
    }

    return byte_at(&text[2U * length]) == sum;
}

int32_t profile_int(const uint8_t *bytes, uint32_t length)
{
    uint32_t index = 0;
    bool negative = false;
    uint32_t value = 0;

    while (index < length && is_blank(bytes[index])) {
        index++;
    }
    if (index < length && bytes[index] == '-') {
        negative = true;
        index++;
    }
    if (index + 1 < length && bytes[index] == '0' && (bytes[index + 1] | 0x20) == 'x') {
        for (index += 2; index < length; index++) {
            uint8_t c = bytes[index];

            if (c >= '0' && c <= '9') {
                value = value * 16U + (uint32_t) (c - '0');
            } else if ((c | 0x20) >= 'a' && (c | 0x20) <= 'f') {
                value = value * 16U + (uint32_t) ((c | 0x20) - 'a' + 10);
            } else {
                break;
            }
        }
    } else {
        for (; index < length && bytes[index] >= '0' && bytes[index] <= '9'; index++) {
            value = value * 10U + (uint32_t) (bytes[index] - '0');
        }
    }

    return (int32_t) (negative ? 0U - value : value);
}

ProfileSpan profile_unquote(const ProfileText *text, ProfileSpan value)
{
    const uint8_t *bytes = text->bytes + value.start;

    if (value.length >= 2 && (bytes[0] == '"' || bytes[0] == '\'') &&
        bytes[value.length - 1] == bytes[0]) {
        value.start++;
        value.length -= 2;
    }

    return value;
}
