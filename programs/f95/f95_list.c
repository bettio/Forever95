/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "f95_list.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/* A stretch of the file's text. */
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

/* The first word of a span, and what follows it, trimmed. */
static Span first_word(Span span, Span *rest)
{
    Span word = {span.start, span.start};

    while (word.end < span.end && !blank(*word.end)) {
        word.end++;
    }
    rest->start = word.end;
    rest->end = span.end;
    *rest = trimmed(*rest);

    return word;
}

static bool word_is(Span word, const char *keyword)
{
    const char *at = word.start;

    while (*keyword != '\0') {
        if (at == word.end || small(*at) != *keyword) {
            return false;
        }
        at++;
        keyword++;
    }

    return at == word.end;
}

/*
 * A short name: up to eight characters, then at most one dot and three
 * more. Real-mode DOS opens nothing else, and a path would let a list reach
 * outside its folder.
 */
static bool short_name(Span word)
{
    uint32_t base = 0;
    uint32_t extension = 0;
    bool dot = false;

    for (const char *at = word.start; at < word.end; at++) {
        char c = *at;

        if (c == '.') {
            if (dot || base == 0) {
                return false;
            }
            dot = true;
            continue;
        }
        if ((unsigned char) c <= ' ' || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' ||
            c == '"' || c == '<' || c == '>' || c == '|') {
            return false;
        }
        if (dot) {
            extension++;
        } else {
            base++;
        }
    }

    return base >= 1 && base <= 8 && extension <= 3 && (!dot || extension >= 1);
}

static bool copy_span(Span span, char *out, uint32_t out_size)
{
    uint32_t length = (uint32_t) (span.end - span.start);

    if (length + 1 > out_size) {
        return false;
    }
    for (uint32_t i = 0; i < length; i++) {
        out[i] = span.start[i];
    }
    out[length] = '\0';

    return true;
}

/* The file named first on a kernel or module line, and the rest kept as its words. */
static f95_list_result_t file_and_rest(Span body, char *file, char *rest, uint32_t rest_size)
{
    Span after;
    Span name = first_word(body, &after);

    if (name.start == name.end) {
        return F95ListNoFile;
    }
    if (!short_name(name)) {
        return F95ListBadFile;
    }
    (void) copy_span(name, file, F95_LIST_FILE_SIZE);
    if (!copy_span(after, rest, rest_size)) {
        return F95ListTooLong;
    }

    return F95ListOk;
}

static f95_list_result_t read_line(Span line, F95List *out, bool *kernel_seen)
{
    Span body;
    Span keyword = first_word(line, &body);

    if (word_is(keyword, "kernel")) {
        if (*kernel_seen) {
            return F95ListSecondKernel;
        }
        *kernel_seen = true;
        return file_and_rest(body, out->kernel, out->words, sizeof(out->words));
    }
    if (word_is(keyword, "module")) {
        if (out->modules_len == F95_LIST_MODULES_MAX) {
            return F95ListTooManyModules;
        }

        F95Module *module = &out->modules[out->modules_len];
        f95_list_result_t result =
            file_and_rest(body, module->file, module->line, sizeof(module->line));

        if (result == F95ListOk) {
            out->modules_len++;
        }
        return result;
    }

    return F95ListUnknownLine;
}

f95_list_result_t f95_list_read(const char *text, uint32_t size, F95List *out,
                                uint32_t *line_number)
{
    const char *end = text + size;
    const char *at = text;
    bool kernel_seen = false;
    uint32_t number = 0;

    out->kernel[0] = '\0';
    out->words[0] = '\0';
    out->modules_len = 0;
    *line_number = 0;

    while (at < end) {
        Span line = {at, at};

        while (line.end < end && *line.end != '\n') {
            line.end++;
        }
        at = line.end < end ? line.end + 1 : end;
        number++;
        if (line.end > line.start && line.end[-1] == '\r') {
            line.end--;
        }
        line = trimmed(line);
        if (line.start == line.end || *line.start == '#') {
            continue;
        }

        f95_list_result_t result = read_line(line, out, &kernel_seen);

        if (result != F95ListOk) {
            *line_number = number;
            return result;
        }
    }

    return kernel_seen ? F95ListOk : F95ListNoKernel;
}

/* Appends text, and says whether all of it and the terminator fit. */
static bool append(char *out, uint32_t out_size, uint32_t *length, const char *text)
{
    while (*text != '\0') {
        if (*length + 1 >= out_size) {
            return false;
        }
        out[(*length)++] = *text++;
    }
    out[*length] = '\0';

    return true;
}

bool f95_list_messages_asked(const char *tail, uint32_t length)
{
    Span rest = trimmed((Span) {tail, tail + length});

    while (rest.start < rest.end) {
        if (word_is(first_word(rest, &rest), "/messages")) {
            return true;
        }
    }

    return false;
}

bool f95_list_command_line(const char *folder, const F95List *list, bool messages, char *out,
                           uint32_t out_size)
{
    uint32_t length = 0;
    bool fits = out_size > 0;

    if (fits) {
        out[0] = '\0';
    }
    fits = fits && append(out, out_size, &length, folder);
    fits = fits && append(out, out_size, &length, list->kernel);
    fits = fits && append(out, out_size, &length, " dos");
    if (messages) {
        fits = fits && append(out, out_size, &length, " messages");
    }
    if (list->words[0] != '\0') {
        fits = fits && append(out, out_size, &length, " ");
        fits = fits && append(out, out_size, &length, list->words);
    }

    return fits;
}

bool f95_list_module_line(const char *folder, const F95Module *module, char *out, uint32_t out_size)
{
    uint32_t length = 0;
    bool fits = out_size > 0;

    if (fits) {
        out[0] = '\0';
    }
    fits = fits && append(out, out_size, &length, folder);
    fits = fits && append(out, out_size, &length, module->file);
    if (module->line[0] != '\0') {
        fits = fits && append(out, out_size, &length, " ");
        fits = fits && append(out, out_size, &length, module->line);
    }

    return fits;
}
