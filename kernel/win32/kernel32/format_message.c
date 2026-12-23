/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "format_message.h"

#include <stddef.h>

#include "libk.h"

/* An insert as long as wvsprintfA makes one, which formats it, and its NUL. */
#define INSERT_SIZE 1025U
#define INSERT_FORMAT_SIZE 32U
#define INSERT_DEFAULT_FORMAT "s"

/* A table's blocks are read up to this many. */
#define TABLE_BLOCKS_MAX 4096U
#define TABLE_HEADER_SIZE 4U
#define TABLE_BLOCK_SIZE 12U
#define TABLE_ENTRY_HEADER_SIZE 4U
#define TABLE_ENTRY_UNICODE 0x0001U

typedef struct Output
{
    char *out;
    uint32_t size;
    uint32_t length;
    bool fits;
    /* The width lines wrap at, 0 for none, and where the line being written starts. */
    uint32_t wrap;
    uint32_t line_start;
} Output;

static void put(Output *output, char c)
{
    if (output->length + 1 >= output->size) {
        output->fits = false;
        return;
    }
    output->out[output->length++] = c;
}

static void put_break(Output *output)
{
    put(output, '\r');
    put(output, '\n');
    output->line_start = output->length;
}

/*
 * A line grown past the width breaks at its last space, which the break
 * replaces, or where it is when it has none (PROVISIONAL: never measured).
 */
static void wrap(Output *output)
{
    if (output->wrap == 0 || output->length - output->line_start <= output->wrap) {
        return;
    }

    uint32_t space = output->length;

    while (space > output->line_start && output->out[space - 1] != ' ') {
        space--;
    }
    if (space > output->line_start) {
        uint32_t tail = output->length - space;

        if (output->length + 1 >= output->size) {
            output->fits = false;
            return;
        }
        memmove(&output->out[space + 1], &output->out[space], tail);
        output->out[space - 1] = '\r';
        output->out[space] = '\n';
        output->length++;
        output->line_start = space + 1;
        return;
    }

    char last = output->out[--output->length];

    put_break(output);
    put(output, last);
}

static void put_wrapped(Output *output, char c)
{
    put(output, c);
    wrap(output);
}

/* %1 to %99, the digits after the %, and the printf format between !s after them, if any. */
static const char *read_insert(const char *at, uint32_t *number_out, char *format, bool *formatted)
{
    uint32_t number = (uint32_t) (*at++ - '0');

    if (*at >= '0' && *at <= '9') {
        number = number * 10U + (uint32_t) (*at++ - '0');
    }
    *number_out = number;
    *formatted = false;
    memcpy(format, INSERT_DEFAULT_FORMAT, sizeof(INSERT_DEFAULT_FORMAT));
    if (*at == '!') {
        const char *end = at + 1;

        while (*end != '\0' && *end != '!') {
            end++;
        }
        if (*end == '!' && (uint32_t) (end - at - 1) < INSERT_FORMAT_SIZE) {
            memcpy(format, at + 1, (size_t) (end - at - 1));
            format[end - at - 1] = '\0';
            *formatted = true;
            at = end + 1;
        }
    }

    return at;
}

/*
 * The escapes are Windows's documented ones, as Q80SHL measured them: %%
 * is %, %n a line break, %0 ends the text there, and %1 to %99 its
 * inserts, each formatted as its !format! says, s when none (80:476-483).
 * Any other character after a % stands for itself (% , %. and %! among
 * them). Inserts passed through are written back as they were. With a
 * width, the text's own line breaks are dropped and only %n breaks a line,
 * besides the width itself (PROVISIONAL: never measured).
 */
bool format_message(const char *text, const FormatMessageInserts *inserts, uint32_t width,
                    char *out, uint32_t size, uint32_t *length_out)
{
    static char inserted[INSERT_SIZE];
    Output output = {out, size, 0, size > 0, 0, 0};

    if (width != FORMAT_MESSAGE_WIDTH_AS_WRITTEN && width != FORMAT_MESSAGE_WIDTH_JOINED) {
        output.wrap = width;
    }

    for (const char *at = text; *at != '\0' && output.fits;) {
        if (*at != '%') {
            if (width == FORMAT_MESSAGE_WIDTH_AS_WRITTEN || (*at != '\r' && *at != '\n')) {
                put_wrapped(&output, *at);
            }
            at++;
            continue;
        }

        const char *escape = ++at;

        if (*escape == '\0' || *escape == '0') {
            break;
        }
        if (*escape == 'n') {
            put_break(&output);
            at++;
            continue;
        }
        if (*escape < '1' || *escape > '9') {
            put_wrapped(&output, *escape);
            at++;
            continue;
        }

        char format[INSERT_FORMAT_SIZE];
        uint32_t number;
        bool formatted;

        at = read_insert(escape, &number, format, &formatted);
        if (inserts == NULL) {
            put_wrapped(&output, '%');
            for (const char *kept = escape; kept < at; kept++) {
                put_wrapped(&output, *kept);
            }
            continue;
        }

        uint32_t length = 0;

        if (!inserts->insert(inserts->context, number, format, inserted, sizeof(inserted),
                             &length)) {
            return false;
        }
        for (uint32_t index = 0; index < length; index++) {
            put_wrapped(&output, inserted[index]);
        }
    }

    if (!output.fits) {
        return false;
    }
    out[output.length] = '\0';
    *length_out = output.length;

    return true;
}

static bool table_read(const FormatMessageTable *table, uint32_t offset, void *out, uint32_t size)
{
    return offset <= table->size && size <= table->size - offset &&
           table->read(table->context, offset, out, size);
}

static bool table_text(const FormatMessageTable *table, uint32_t offset, uint32_t length,
                       bool unicode, char *out, uint32_t size)
{
    uint32_t written = 0;
    uint32_t step = unicode ? 2U : 1U;

    for (uint32_t at = 0; at + step <= length; at += step) {
        uint8_t bytes[2] = {0, 0};

        if (!table_read(table, offset + at, bytes, step)) {
            return false;
        }

        uint32_t code = unicode ? (uint32_t) bytes[0] | ((uint32_t) bytes[1] << 8) : bytes[0];

        if (code == 0) {
            break;
        }
        if (written + 1 >= size) {
            return false;
        }
        out[written++] = code > 0xFFU ? '?' : (char) code;
    }
    out[written] = '\0';

    return true;
}

bool format_message_table_find(const FormatMessageTable *table, uint32_t id, char *out,
                               uint32_t size)
{
    uint32_t blocks;

    if (size == 0 || !table_read(table, 0, &blocks, sizeof(blocks))) {
        return false;
    }

    for (uint32_t block = 0; block < blocks && block < TABLE_BLOCKS_MAX; block++) {
        uint32_t range[3];

        if (!table_read(table, TABLE_HEADER_SIZE + block * TABLE_BLOCK_SIZE, range,
                        sizeof(range))) {
            return false;
        }
        if (id < range[0] || id > range[1]) {
            continue;
        }

        uint32_t offset = range[2];
        uint16_t header[2];

        for (uint32_t skipped = range[0];; skipped++) {
            if (!table_read(table, offset, header, sizeof(header)) ||
                header[0] < TABLE_ENTRY_HEADER_SIZE) {
                return false;
            }
            if (skipped == id) {
                break;
            }
            offset += header[0];
        }

        return table_text(table, offset + TABLE_ENTRY_HEADER_SIZE,
                          header[0] - TABLE_ENTRY_HEADER_SIZE,
                          (header[1] & TABLE_ENTRY_UNICODE) != 0, out, size);
    }

    return false;
}

/*
 * The system's texts for the errors a program can meet here, as Windows 95's
 * FormatMessageA gives them, line breaks and all; Q80SHL read 2, 5, 87 and
 * 1400 there (80:485-488).
 */
static const struct
{
    uint32_t id;
    const char *text;
} system_texts[] = {
    {0, "The operation completed successfully.\r\n"},
    {1, "Incorrect function.\r\n"},
    {2, "The system cannot find the file specified.\r\n"},
    {3, "The system cannot find the path specified.\r\n"},
    {4, "The system cannot open the file.\r\n"},
    {5, "Access is denied.\r\n"},
    {6, "The handle is invalid.\r\n"},
    {8, "Not enough storage is available to process this command.\r\n"},
    {11, "An attempt was made to load a program with an\r\nincorrect format.\r\n"},
    {14, "Not enough storage is available to complete this operation.\r\n"},
    {15, "The system cannot find the drive specified.\r\n"},
    {18, "There are no more files.\r\n"},
    {31, "A device attached to the system is not functioning.\r\n"},
    {32, "The process cannot access the file because\r\nit is being used by another process.\r\n"},
    {80, "The file exists.\r\n"},
    {87, "The parameter is incorrect.\r\n"},
    {111, "The file name is too long.\r\n"},
    {112, "There is not enough space on the disk.\r\n"},
    {122, "The data area passed to a system call is too\r\nsmall.\r\n"},
    {123, "The filename, directory name, or volume label syntax is incorrect.\r\n"},
    {126, "The specified module could not be found.\r\n"},
    {127, "The specified procedure could not be found.\r\n"},
    {183, "Cannot create a file when that file already exists.\r\n"},
    {193, "%1 is not a valid Win32 application.\r\n"},
    {267, "The directory name is invalid.\r\n"},
    {998, "Invalid access to memory location.\r\n"},
    {1114, "A dynamic link library (DLL) initialization routine failed.\r\n"},
    {1155, "No application is associated with the specified file for this operation.\r\n"},
    {1157, "One of the library files needed to run this application cannot be found.\r\n"},
    {1400, "Invalid window handle.\r\n"},
};

const char *format_message_system(uint32_t id)
{
    for (size_t index = 0; index < sizeof(system_texts) / sizeof(system_texts[0]); index++) {
        if (system_texts[index].id == id) {
            return system_texts[index].text;
        }
    }

    return NULL;
}
