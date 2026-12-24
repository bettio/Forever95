/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#include "nettext.h"

#include "winsock_api.h"

/* Of one line; the longest here is a page's, behind its bar. */
#define LINE_SIZE 256U
/* A longer line of somebody else's goes on in the next: a window has 80 columns, the bar in two. */
#define SHOWN_WIDTH 77U

static char line[LINE_SIZE];
static DWORD line_length;

static void put(char character)
{
    DWORD written;

    line[line_length++] = character;
    if (character == '\n' || line_length == LINE_SIZE) {
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, line_length, &written, 0);
        line_length = 0;
    }
}

void say(const char *text)
{
    for (; *text != '\0'; text++) {
        if (*text == '\n') {
            put('\r');
        }
        put(*text);
    }
}

void say_number(DWORD number)
{
    char digits[11];
    DWORD first = sizeof(digits) - 1U;

    digits[first] = '\0';
    do {
        digits[--first] = (char) ('0' + number % 10U);
        number /= 10U;
    } while (number != 0);
    say(digits + first);
}

void say_address(DWORD address)
{
    for (int part = 0; part < 4; part++) {
        say(part != 0 ? "." : "");
        say_number(address >> 8 * part & 0xFFUL);
    }
}

void say_error(int error)
{
    switch (error) {
    case WSAEAFNOSUPPORT:
    case WSANO_DATA:
    case WSAENETDOWN:
        say("this PC has no network\n");
        return;
    case WSATRY_AGAIN:
        say("no name server knows it, or none answers\n");
        return;
    case WSAENETUNREACH:
        say("there is no way there: is the cable in?\n");
        return;
    case WSAECONNREFUSED:
        say("the connection was refused\n");
        return;
    case WSAETIMEDOUT:
    case WSAEHOSTUNREACH:
        say("nobody answers\n");
        return;
    case WSAECONNRESET:
        say("the other side cut the connection\n");
        return;
    default:
        say("error ");
        say_number((DWORD) error);
        say("\n");
    }
}

void show_end(Shown *shown)
{
    if (shown->width != 0) {
        say("\n");
        shown->lines++;
        shown->width = 0;
    }
}

void show(Shown *shown, const char *text, DWORD length, DWORD lines_max)
{
    for (DWORD i = 0; i < length && shown->lines < lines_max; i++) {
        if (text[i] == '\n') {
            /* An empty line too is one. */
            if (shown->width == 0) {
                say("|");
                shown->width = 1;
            }
            show_end(shown);
        } else if (text[i] != '\r') {
            if (shown->width == 0) {
                say("| ");
            }
            put(text[i] >= ' ' && text[i] < 0x7F ? text[i] : '?');
            if (++shown->width == SHOWN_WIDTH) {
                show_end(shown);
            }
        }
    }
}

const char *arguments_of(const char *command_line)
{
    BOOL quoted = *command_line == '"';

    if (quoted) {
        command_line++;
    }
    while (*command_line != '\0' && *command_line != (quoted ? '"' : ' ')) {
        command_line++;
    }
    if (*command_line == '"') {
        command_line++;
    }
    while (*command_line == ' ') {
        command_line++;
    }

    return command_line;
}

BOOL read_number(const char **text, DWORD most, DWORD *number)
{
    const char *at = *text;

    *number = 0;
    while (*at >= '0' && *at <= '9' && *number <= most) {
        *number = *number * 10U + (DWORD) (*at++ - '0');
    }

    BOOL some = at != *text && *number <= most;

    *text = at;

    return some;
}
