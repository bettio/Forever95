/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "progman_parse.h"

static bool is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static char lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char) (c - 'A' + 'a') : c;
}

static uint32_t skip_spaces(const char *text, uint32_t at)
{
    while (is_space(text[at])) {
        at++;
    }

    return at;
}

/* One argument, quoted or not, up to its comma or the closing parenthesis; its end, or 0. */
static uint32_t read_argument(const char *text, uint32_t at, char *out, bool *given, bool *quoted)
{
    uint32_t length = 0;

    at = skip_spaces(text, at);
    *quoted = text[at] == '"';
    *given = text[at] != ',' && text[at] != ')';
    if (*quoted) {
        at++;
        while (text[at] != '\0' && text[at] != '"') {
            if (length + 1 < PROGMAN_ARGUMENT_SIZE) {
                out[length++] = text[at];
            }
            at++;
        }
        if (text[at] != '"') {
            return 0;
        }
        at = skip_spaces(text, at + 1);
    } else {
        while (text[at] != '\0' && text[at] != ',' && text[at] != ')') {
            if (length + 1 < PROGMAN_ARGUMENT_SIZE) {
                out[length++] = text[at];
            }
            at++;
        }
        /* An unquoted argument loses its trailing spaces. */
        while (length > 0 && is_space(out[length - 1])) {
            length--;
        }
    }
    out[length] = '\0';

    return text[at] == ',' || text[at] == ')' ? at : 0;
}

bool progman_parse_next(const char *text, uint32_t *at, ProgmanCommand *command)
{
    uint32_t here = skip_spaces(text, *at);
    uint32_t length = 0;

    command->name[0] = '\0';
    command->count = 0;
    if (text[here] != '[') {
        return false;
    }
    here = skip_spaces(text, here + 1);
    while (text[here] != '\0' && text[here] != '(' && text[here] != ']' && !is_space(text[here])) {
        if (length + 1 < PROGMAN_NAME_SIZE) {
            command->name[length++] = text[here];
        }
        here++;
    }
    command->name[length] = '\0';
    here = skip_spaces(text, here);
    if (text[here] == '(') {
        here++;
        for (;;) {
            char ignored[PROGMAN_ARGUMENT_SIZE];
            bool given;
            bool quoted;
            uint32_t slot = command->count;
            char *out = slot < PROGMAN_ARGUMENTS_MAX ? command->arguments[slot] : ignored;

            here = read_argument(text, here, out, &given, &quoted);
            if (here == 0) {
                return false;
            }
            if (slot < PROGMAN_ARGUMENTS_MAX) {
                command->given[slot] = given;
                command->quoted[slot] = quoted;
            }
            command->count++;
            if (text[here] == ')') {
                here++;
                break;
            }
            here++;
        }
        /* "Reload()" names no argument: an empty list is none. */
        if (command->count == 1 && !command->given[0]) {
            command->count = 0;
        }
    }
    here = skip_spaces(text, here);
    if (text[here] != ']' || length == 0) {
        return false;
    }
    *at = here + 1;

    return true;
}

bool progman_is(const ProgmanCommand *command, const char *name)
{
    uint32_t at = 0;

    while (command->name[at] != '\0' && lower(command->name[at]) == lower(name[at])) {
        at++;
    }

    return command->name[at] == '\0' && name[at] == '\0';
}

int32_t progman_number(const ProgmanCommand *command, uint32_t index, int32_t fallback)
{
    const char *text;
    int32_t value = 0;
    bool negative;
    uint32_t at = 0;

    if (index >= command->count || index >= PROGMAN_ARGUMENTS_MAX || !command->given[index]) {
        return fallback;
    }
    text = command->arguments[index];
    negative = text[0] == '-';
    at = negative ? 1 : 0;
    if (text[at] < '0' || text[at] > '9') {
        return fallback;
    }
    while (text[at] >= '0' && text[at] <= '9') {
        value = value * 10 + (text[at] - '0');
        at++;
    }

    return text[at] == '\0' ? (negative ? -value : value) : fallback;
}
