/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * D2CON: the Win32 console program the DOS exploration run D2 started from
 * COMMAND.COM and its batch files (T05, T09, T17, S06), rebuilt so that the
 * same batch files run here. Its words after its name, carried out in order:
 * "w=SECONDS" waits; "x=CODE" is its exit code; "e=TEXT" writes TEXT and a
 * line end to its standard output, "r=TEXT" to its standard error ('_' is a
 * blank); "i" copies its standard input's lines to its output, each in
 * brackets; "t=TITLE" sets its console's title. It needs no C library.
 */

#include "app_support.h"

__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) int __stdcall SetConsoleTitleA(const char *lpConsoleTitle);

#define WORD_SIZE 260UL
#define LINE_SIZE 512UL

/* The next word of @p from, quotes kept as they come; NULL at the end. */
static const char *next_word(const char *from, char *into)
{
    unsigned long n = 0;

    while (*from == ' ' || *from == '\t') {
        from++;
    }
    if (*from == '\0') {
        return 0;
    }
    while (*from != '\0' && *from != ' ' && *from != '\t' && n + 1 < WORD_SIZE) {
        into[n++] = *from++;
    }
    into[n] = '\0';

    return from;
}

static unsigned long number(const char *text)
{
    unsigned long value = 0;

    while (*text >= '0' && *text <= '9') {
        value = value * 10UL + (unsigned long) (*text - '0');
        text++;
    }

    return value;
}

/* TEXT with '_' as a blank, and CR LF after it. */
static void say(void *out, char *text)
{
    for (char *at = text; *at != '\0'; at++) {
        if (*at == '_') {
            *at = ' ';
        }
    }
    (void) app_write_text(out, text);
    (void) app_write(out, "\r\n", 2);
}

/* Standard input's lines, each written "[line]" and CR LF. */
static void copy_lines(void *in, void *out)
{
    static char line[LINE_SIZE];
    unsigned long length = 0;
    char c;
    unsigned long got;

    while (ReadFile(in, &c, 1, &got, 0) && got == 1) {
        if (c == '\n') {
            if (length > 0 && line[length - 1] == '\r') {
                length--;
            }
            (void) app_write(out, "[", 1);
            (void) app_write(out, line, length);
            (void) app_write(out, "]\r\n", 3);
            length = 0;
        } else if (length + 1 < LINE_SIZE) {
            line[length++] = c;
        }
    }
    if (length > 0) {
        (void) app_write(out, "[", 1);
        (void) app_write(out, line, length);
        (void) app_write(out, "]\r\n", 3);
    }
}

void mainCRTStartup(void);

void mainCRTStartup(void)
{
    static char word[WORD_SIZE];
    const char *at = GetCommandLineA();
    void *out = GetStdHandle(STD_OUTPUT_HANDLE);
    void *error = GetStdHandle(STD_ERROR_HANDLE);
    unsigned int code = 0;

    at = next_word(at, word);
    while (at != 0 && (at = next_word(at, word)) != 0) {
        if (word[0] == 'w' && word[1] == '=') {
            Sleep(number(word + 2) * 1000UL);
        } else if (word[0] == 'x' && word[1] == '=') {
            code = (unsigned int) number(word + 2);
        } else if (word[0] == 'e' && word[1] == '=') {
            say(out, word + 2);
        } else if (word[0] == 'r' && word[1] == '=') {
            say(error, word + 2);
        } else if (word[0] == 'i' && word[1] == '\0') {
            copy_lines(GetStdHandle(STD_INPUT_HANDLE), out);
        } else if (word[0] == 't' && word[1] == '=') {
            (void) SetConsoleTitleA(word + 2);
        }
    }
    ExitProcess(code);
}
