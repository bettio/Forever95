/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "hive.h"

#define HIVE_NONE 0xFFFFFFFFU

#define REG_SZ 1U
#define REG_BINARY 3U
#define REG_DWORD 4U

typedef struct
{
    const char *name;
    uint16_t root;
    /* The key the name stands for under its root, "" for the root itself. */
    const char *prefix;
} HiveRoot;

/* The names a file may use; the writer uses the first two. */
static const HiveRoot hive_roots[] = {
    {"HKEY_LOCAL_MACHINE", REGISTRY_RECORD_ROOT_MACHINE, ""},
    {"HKEY_USERS", REGISTRY_RECORD_ROOT_USERS, ""},
    {"HKEY_CLASSES_ROOT", REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE\\Classes"},
    {"HKEY_CURRENT_USER", REGISTRY_RECORD_ROOT_USERS, ".Default"},
    {"HKEY_CURRENT_CONFIG", REGISTRY_RECORD_ROOT_MACHINE, "Config\\0001"},
};

static uint32_t length_of(const char *text)
{
    uint32_t length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static uint8_t fold(uint8_t byte)
{
    return byte >= 'a' && byte <= 'z' ? (uint8_t) (byte - 'a' + 'A') : byte;
}

static bool same_text(const uint8_t *left, uint32_t left_length, const uint8_t *right,
                      uint32_t right_length)
{
    if (left_length != right_length) {
        return false;
    }
    for (uint32_t index = 0; index < left_length; index++) {
        if (fold(left[index]) != fold(right[index])) {
            return false;
        }
    }

    return true;
}

/* ---- snapshots ---------------------------------------------------------------- */

/* One record of a snapshot, its name or path and its data. */
typedef struct
{
    const RegistryRecord *record;
    const uint8_t *name;
    const uint8_t *data;
    uint32_t next;
} HiveEntry;

static bool entry_at(const HiveRecords *records, uint32_t at, HiveEntry *out)
{
    if (at >= records->length || records->length - at < sizeof(RegistryRecord)) {
        return false;
    }

    const RegistryRecord *record = (const RegistryRecord *) (records->bytes + at);
    uint32_t bytes = REGISTRY_RECORD_BYTES(record->name_length, record->data_length);

    if (record->name_length > records->length || record->data_length > records->length ||
        bytes > records->length - at) {
        return false;
    }
    out->record = record;
    out->name = records->bytes + at + sizeof(RegistryRecord);
    out->data = out->name + record->name_length;
    out->next = at + bytes;

    return true;
}

static uint32_t find_key(const HiveRecords *records, uint16_t root, const uint8_t *path,
                         uint32_t length)
{
    HiveEntry entry;

    for (uint32_t at = 0; entry_at(records, at, &entry); at = entry.next) {
        if (entry.record->kind == REGISTRY_RECORD_KEY && entry.record->root == root &&
            same_text(entry.name, entry.record->name_length, path, length)) {
            return at;
        }
    }

    return HIVE_NONE;
}

/* The value named so among those after the key at @p key, its record's offset. */
static uint32_t find_value(const HiveRecords *records, uint32_t key, const uint8_t *name,
                           uint32_t length)
{
    HiveEntry entry;

    if (!entry_at(records, key, &entry)) {
        return HIVE_NONE;
    }
    for (uint32_t at = entry.next;
         entry_at(records, at, &entry) && entry.record->kind == REGISTRY_RECORD_VALUE;
         at = entry.next) {
        if (same_text(entry.name, entry.record->name_length, name, length)) {
            return at;
        }
    }

    return HIVE_NONE;
}

/* ---- writing ------------------------------------------------------------------ */

static void put(HiveText *out, const void *bytes, uint32_t count)
{
    for (uint32_t index = 0; index < count; index++, out->length++) {
        if (out->length < out->capacity) {
            out->bytes[out->length] = ((const char *) bytes)[index];
        }
    }
}

static void put_text(HiveText *out, const char *text)
{
    put(out, text, length_of(text));
}

static void put_hex(HiveText *out, uint32_t value, uint32_t digits)
{
    static const char hex[] = "0123456789abcdef";

    for (uint32_t index = digits; index > 0; index--) {
        put(out, &hex[(value >> (4U * (index - 1U))) & 0xFU], 1);
    }
}

/* A string between quotes, its backslashes and quotes escaped as REGEDIT does. */
static void put_quoted(HiveText *out, const uint8_t *bytes, uint32_t count)
{
    put(out, "\"", 1);
    for (uint32_t index = 0; index < count; index++) {
        if (bytes[index] == '\\' || bytes[index] == '"') {
            put(out, "\\", 1);
        }
        put(out, &bytes[index], 1);
    }
    put(out, "\"", 1);
}

static void put_header(HiveText *out, uint16_t root, const uint8_t *path, uint32_t length,
                       bool deleted)
{
    put_text(out, deleted ? "[-" : "[");
    put_text(out, hive_roots[root].name);
    if (length != 0) {
        put(out, "\\", 1);
        put(out, path, length);
    }
    put_text(out, "]\r\n");
}

/* A string the text form can hold: one NUL, at its end, and no line end in it. */
static bool string_form(const uint8_t *data, uint32_t length)
{
    if (length == 0 || data[length - 1] != 0) {
        return false;
    }
    for (uint32_t index = 0; index + 1 < length; index++) {
        if (data[index] == 0 || data[index] == '\r' || data[index] == '\n') {
            return false;
        }
    }

    return true;
}

static void put_name(HiveText *out, const uint8_t *name, uint32_t length)
{
    if (length == 0) {
        put(out, "@", 1);
    } else {
        put_quoted(out, name, length);
    }
}

/*
 * A value's line: a string as text when it can be, a DWORD of four bytes as
 * dword:, anything else as hex: or hex(n):, on one line.
 */
static void put_value(HiveText *out, const HiveEntry *value)
{
    uint32_t type = value->record->type;
    uint32_t length = value->record->data_length;

    put_name(out, value->name, value->record->name_length);
    put(out, "=", 1);
    if (type == REG_SZ && string_form(value->data, length)) {
        put_quoted(out, value->data, length - 1);
    } else if (type == REG_DWORD && length == 4) {
        put_text(out, "dword:");
        put_hex(out,
                (uint32_t) value->data[0] | ((uint32_t) value->data[1] << 8) |
                    ((uint32_t) value->data[2] << 16) | ((uint32_t) value->data[3] << 24),
                8);
    } else {
        uint32_t digits = 1;

        if (type == REG_BINARY) {
            put_text(out, "hex:");
        } else {
            while (digits < 8 && (type >> (4U * digits)) != 0) {
                digits++;
            }
            put_text(out, "hex(");
            put_hex(out, type, digits);
            put_text(out, "):");
        }
        for (uint32_t index = 0; index < length; index++) {
            if (index != 0) {
                put(out, ",", 1);
            }
            put_hex(out, value->data[index], 2);
        }
    }
    put_text(out, "\r\n");
}

static bool same_value(const HiveEntry *left, const HiveEntry *right)
{
    if (left->record->type != right->record->type ||
        left->record->data_length != right->record->data_length) {
        return false;
    }
    for (uint32_t index = 0; index < left->record->data_length; index++) {
        if (left->data[index] != right->data[index]) {
            return false;
        }
    }

    return true;
}

/* The length of a path's parent: up to its last '\', or 0 for a key under the root. */
static uint32_t parent_length(const uint8_t *path, uint32_t length)
{
    while (length > 0 && path[length - 1] != '\\') {
        length--;
    }

    return length > 0 ? length - 1 : 0;
}

/* The keys the defaults have and @p live lacks, each by its topmost. */
static void put_gone(const HiveRecords *defaults, const HiveRecords *live, uint16_t root,
                     HiveText *out)
{
    HiveEntry entry;

    for (uint32_t at = 0; entry_at(defaults, at, &entry); at = entry.next) {
        uint32_t length = entry.record->name_length;

        if (entry.record->kind != REGISTRY_RECORD_KEY || entry.record->root != root ||
            length == 0 || find_key(live, root, entry.name, length) != HIVE_NONE) {
            continue;
        }

        uint32_t parent = parent_length(entry.name, length);

        if (parent == 0 || find_key(live, root, entry.name, parent) != HIVE_NONE) {
            put_header(out, root, entry.name, length, true);
            put_text(out, "\r\n");
        }
    }
}

/* A key of @p live made or changed since the defaults: its header and the values that differ. */
static void put_changed(const HiveRecords *defaults, const HiveRecords *live, uint32_t key,
                        HiveText *out)
{
    HiveEntry entry;
    HiveEntry value;

    (void) entry_at(live, key, &entry);

    uint16_t root = entry.record->root;
    uint32_t base = find_key(defaults, root, entry.name, entry.record->name_length);
    bool headed = base == HIVE_NONE;

    if (headed) {
        put_header(out, root, entry.name, entry.record->name_length, false);
    }
    for (uint32_t at = entry.next;
         entry_at(live, at, &value) && value.record->kind == REGISTRY_RECORD_VALUE;
         at = value.next) {
        uint32_t was = base != HIVE_NONE
                           ? find_value(defaults, base, value.name, value.record->name_length)
                           : HIVE_NONE;
        HiveEntry old;

        if (was != HIVE_NONE && entry_at(defaults, was, &old) && same_value(&value, &old)) {
            continue;
        }
        if (!headed) {
            put_header(out, root, entry.name, entry.record->name_length, false);
            headed = true;
        }
        put_value(out, &value);
    }
    if (base != HIVE_NONE) {
        HiveEntry base_entry;

        (void) entry_at(defaults, base, &base_entry);
        for (uint32_t at = base_entry.next;
             entry_at(defaults, at, &value) && value.record->kind == REGISTRY_RECORD_VALUE;
             at = value.next) {
            if (find_value(live, key, value.name, value.record->name_length) != HIVE_NONE) {
                continue;
            }
            if (!headed) {
                put_header(out, root, entry.name, entry.record->name_length, false);
                headed = true;
            }
            put_name(out, value.name, value.record->name_length);
            put_text(out, "=-\r\n");
        }
    }
    if (headed) {
        put_text(out, "\r\n");
    }
}

void hive_difference(const HiveRecords *defaults, const HiveRecords *live, uint16_t root,
                     HiveText *out)
{
    HiveEntry entry;

    put_text(out, "REGEDIT4\r\n\r\n");
    put_gone(defaults, live, root, out);
    for (uint32_t at = 0; entry_at(live, at, &entry); at = entry.next) {
        if (entry.record->kind == REGISTRY_RECORD_KEY && entry.record->root == root) {
            put_changed(defaults, live, at, out);
        }
    }
}

/* ---- reading ------------------------------------------------------------------ */

/* Where the reader is: the text, its place in it, and the line it is on. */
typedef struct
{
    const char *text;
    uint32_t length;
    uint32_t at;
    uint32_t line;
} HiveReader;

static bool is_blank(char byte)
{
    return byte == ' ' || byte == '\t';
}

/* Where the current line's words end: before its LF, and a CR before that. */
static uint32_t words_end(const HiveReader *reader)
{
    uint32_t end = reader->at;

    while (end < reader->length && reader->text[end] != '\n') {
        end++;
    }
    if (end > reader->at && reader->text[end - 1] == '\r') {
        end--;
    }

    return end;
}

static void next_line(HiveReader *reader)
{
    while (reader->at < reader->length && reader->text[reader->at] != '\n') {
        reader->at++;
    }
    if (reader->at < reader->length) {
        reader->at++;
    }
    reader->line++;
}

static void skip_blanks(HiveReader *reader, uint32_t end)
{
    while (reader->at < end && is_blank(reader->text[reader->at])) {
        reader->at++;
    }
}

/* Only blanks are left before @p end. */
static bool nothing_but_blanks(HiveReader *reader, uint32_t end)
{
    skip_blanks(reader, end);

    return reader->at == end;
}

/* Only blanks lie between @p from and @p end. */
static bool blanks_only(const char *text, uint32_t from, uint32_t end)
{
    while (from < end && is_blank(text[from])) {
        from++;
    }

    return from == end;
}

static int hex_digit(char byte)
{
    if (byte >= '0' && byte <= '9') {
        return byte - '0';
    }
    if ((byte | 0x20) >= 'a' && (byte | 0x20) <= 'f') {
        return (byte | 0x20) - 'a' + 10;
    }

    return -1;
}

/* A header's root and path, joined into the scratch's path under the root's prefix. */
static bool read_header(const char *spec, uint32_t length, uint16_t *root_out, char *path)
{
    uint32_t name_end = 0;

    while (name_end < length && spec[name_end] != '\\') {
        name_end++;
    }
    for (uint32_t index = 0; index < sizeof(hive_roots) / sizeof(hive_roots[0]); index++) {
        const HiveRoot *root = &hive_roots[index];
        uint32_t prefix = length_of(root->prefix);
        uint32_t rest = name_end < length ? length - name_end - 1 : 0;
        uint32_t at = 0;

        if (!same_text((const uint8_t *) spec, name_end, (const uint8_t *) root->name,
                       length_of(root->name))) {
            continue;
        }
        if (prefix + 1 + rest > REGISTRY_RECORD_PATH_MAX || (name_end < length && rest == 0)) {
            return false;
        }
        for (uint32_t index2 = 0; index2 < prefix; index2++) {
            path[at++] = root->prefix[index2];
        }
        if (rest != 0 && prefix != 0) {
            path[at++] = '\\';
        }
        for (uint32_t index2 = 0, part = 0; index2 < rest; index2++) {
            char byte = spec[name_end + 1 + index2];

            if (byte == '\\') {
                if (part == 0) {
                    return false;
                }
                part = 0;
            } else if (++part > HIVE_NAME_MAX) {
                return false;
            }
            path[at++] = byte;
        }
        if (rest != 0 && spec[length - 1] == '\\') {
            return false;
        }
        path[at] = '\0';
        *root_out = root->root;
        return true;
    }

    return false;
}

/* A quoted string's bytes, unescaped, into @p out; the reader past its closing quote. */
static bool read_quoted(HiveReader *reader, uint32_t end, char *out, uint32_t capacity,
                        uint32_t *length_out)
{
    uint32_t length = 0;

    if (reader->at >= end || reader->text[reader->at] != '"') {
        return false;
    }
    for (reader->at++; reader->at < end; reader->at++) {
        char byte = reader->text[reader->at];

        if (byte == '"') {
            reader->at++;
            *length_out = length;
            return true;
        }
        if (byte == '\\') {
            if (++reader->at >= end) {
                return false;
            }
            byte = reader->text[reader->at];
        }
        if (length >= capacity) {
            return false;
        }
        out[length++] = byte;
    }

    return false;
}

/* hex: bytes, two digits each, commas between, going on past a '\' at a line's end. */
static bool read_hex_list(HiveReader *reader, uint32_t end, uint8_t *out, uint32_t *length_out)
{
    uint32_t length = 0;

    skip_blanks(reader, end);
    if (reader->at == end) {
        *length_out = 0;
        return true;
    }
    for (;;) {
        skip_blanks(reader, end);
        if (end - reader->at < 2 || hex_digit(reader->text[reader->at]) < 0 ||
            hex_digit(reader->text[reader->at + 1]) < 0 || length > HIVE_DATA_MAX) {
            return false;
        }
        out[length++] = (uint8_t) (hex_digit(reader->text[reader->at]) * 16 +
                                   hex_digit(reader->text[reader->at + 1]));
        reader->at += 2;
        skip_blanks(reader, end);
        if (reader->at == end) {
            *length_out = length;
            return true;
        }
        if (reader->text[reader->at] != ',') {
            return false;
        }
        reader->at++;
        skip_blanks(reader, end);
        if (reader->at < end && reader->text[reader->at] == '\\' &&
            blanks_only(reader->text, reader->at + 1, end)) {
            next_line(reader);
            end = words_end(reader);
        }
    }
}

/* What a value's line said, decoded into the scratch: its name, then its data or none. */
static bool read_value(HiveReader *reader, uint32_t end, HiveScratch *scratch, uint32_t *type_out,
                       uint32_t *length_out, bool *deleted_out)
{
    uint32_t name_length = 0;
    uint32_t length = 0;
    uint32_t type;

    *deleted_out = false;
    if (reader->text[reader->at] == '@') {
        reader->at++;
    } else if (!read_quoted(reader, end, scratch->name, HIVE_NAME_MAX, &name_length)) {
        return false;
    }
    scratch->name[name_length] = '\0';
    if (reader->at >= end || reader->text[reader->at] != '=') {
        return false;
    }
    reader->at++;
    if (end - reader->at >= 1 && reader->text[reader->at] == '-') {
        reader->at++;
        *deleted_out = true;
        return nothing_but_blanks(reader, end);
    }
    if (reader->at < end && reader->text[reader->at] == '"') {
        if (!read_quoted(reader, end, (char *) scratch->data, HIVE_DATA_MAX, &length) ||
            !nothing_but_blanks(reader, end)) {
            return false;
        }
        scratch->data[length++] = 0;
        type = REG_SZ;
    } else if (end - reader->at >= 6 && same_text((const uint8_t *) reader->text + reader->at, 6,
                                                  (const uint8_t *) "dword:", 6)) {
        uint32_t number = 0;

        reader->at += 6;
        for (uint32_t digit = 0; digit < 8; digit++, reader->at++) {
            if (reader->at >= end || hex_digit(reader->text[reader->at]) < 0) {
                return false;
            }
            number = number * 16U + (uint32_t) hex_digit(reader->text[reader->at]);
        }
        if (!nothing_but_blanks(reader, end)) {
            return false;
        }
        for (uint32_t byte = 0; byte < 4; byte++) {
            scratch->data[byte] = (uint8_t) (number >> (8U * byte));
        }
        length = 4;
        type = REG_DWORD;
    } else if (end - reader->at >= 4 && same_text((const uint8_t *) reader->text + reader->at, 3,
                                                  (const uint8_t *) "hex", 3)) {
        reader->at += 3;
        type = REG_BINARY;
        if (reader->text[reader->at] == '(') {
            type = 0;
            for (reader->at++; reader->at < end && hex_digit(reader->text[reader->at]) >= 0;
                 reader->at++) {
                type = type * 16U + (uint32_t) hex_digit(reader->text[reader->at]);
            }
            if (reader->at >= end || reader->text[reader->at] != ')') {
                return false;
            }
            reader->at++;
        }
        if (reader->at >= end || reader->text[reader->at] != ':') {
            return false;
        }
        reader->at++;
        if (!read_hex_list(reader, end, scratch->data, &length)) {
            return false;
        }
    } else {
        return false;
    }
    *type_out = type;
    *length_out = length;

    return true;
}

hive_result_t hive_read(const char *text, uint32_t length, const HiveSink *sink,
                        HiveScratch *scratch, uint32_t *line_out)
{
    HiveReader reader = {.text = text, .length = length, .line = 1};
    bool headed = false;
    bool in_key = false;

    for (; reader.at < reader.length || !headed; next_line(&reader)) {
        uint32_t end = words_end(&reader);

        *line_out = reader.line;
        skip_blanks(&reader, end);
        if (!headed) {
            if (reader.at == reader.length) {
                return HiveBadText;
            }
            if (reader.at == end) {
                continue;
            }
            if (end - reader.at < 8 || !same_text((const uint8_t *) text + reader.at, 8,
                                                  (const uint8_t *) "REGEDIT4", 8)) {
                return HiveBadText;
            }
            reader.at += 8;
            if (!nothing_but_blanks(&reader, end)) {
                return HiveBadText;
            }
            headed = true;
            continue;
        }
        if (reader.at == end || text[reader.at] == ';') {
            continue;
        }
        if (text[reader.at] == '[') {
            uint32_t close = end;
            bool deleted;
            uint16_t root;

            while (close > reader.at && is_blank(text[close - 1])) {
                close--;
            }
            if (text[close - 1] != ']' || close - reader.at < 2) {
                return HiveBadText;
            }
            deleted = text[reader.at + 1] == '-';

            uint32_t spec = reader.at + 1 + (deleted ? 1U : 0U);

            if (close - 1 < spec ||
                !read_header(text + spec, close - 1 - spec, &root, scratch->path) ||
                (deleted && scratch->path[0] == '\0')) {
                return HiveBadText;
            }
            in_key = !deleted;
            if (sink != NULL && !sink->key(sink->context, root, scratch->path, deleted)) {
                return HiveNotApplied;
            }
            continue;
        }
        if ((text[reader.at] != '@' && text[reader.at] != '"') || !in_key) {
            return HiveBadText;
        }

        uint32_t type = 0;
        uint32_t data_length = 0;
        bool deleted;

        if (!read_value(&reader, end, scratch, &type, &data_length, &deleted)) {
            *line_out = reader.line;
            return HiveBadText;
        }
        if (sink != NULL && !sink->value(sink->context, scratch->name, type,
                                         deleted ? NULL : scratch->data, data_length)) {
            return HiveNotApplied;
        }
    }

    return HiveOk;
}
