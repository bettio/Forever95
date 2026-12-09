/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "command.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

static bool blank(char c)
{
    return c == ' ' || c == '\t';
}

bool command_split(const char *line, CommandSplit *split_out)
{
    const char *at = line;

    while (blank(*at)) {
        at++;
    }
    if (*at == '\0') {
        return false;
    }
    if (*at == '"') {
        const char *start = ++at;

        while (*at != '\0' && *at != '"') {
            at++;
        }
        split_out->program = start;
        split_out->length = (uint32_t) (at - start);
        split_out->rest = *at == '"' ? at + 1 : at;
    } else {
        const char *start = at;

        while (*at != '\0' && !blank(*at)) {
            at++;
        }
        split_out->program = start;
        split_out->length = (uint32_t) (at - start);
        split_out->rest = at;
    }

    return split_out->length != 0;
}

uint32_t command_tail(const CommandSplit *split, char *tail_out)
{
    uint32_t length = 0;

    while (length < COMMAND_TAIL_MAX && split->rest[length] != '\0') {
        tail_out[length] = split->rest[length];
        length++;
    }
    tail_out[length] = '\0';

    return length;
}

uint32_t command_name(const CommandSplit *split, char *name_out, uint32_t size)
{
    uint32_t start = 0;
    uint32_t length = 0;

    for (uint32_t at = 0; at < split->length; at++) {
        char c = split->program[at];

        if (c == '\\' || c == '/' || c == ':') {
            start = at + 1;
        }
    }
    while (start + length < split->length && split->program[start + length] != '.' &&
           length + 1 < size) {
        name_out[length] = split->program[start + length];
        length++;
    }
    if (size != 0) {
        name_out[length] = '\0';
    }

    return length;
}
