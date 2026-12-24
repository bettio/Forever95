/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#include "tables.h"

#include "names.h"

__declspec(dllimport) HANDLE WINAPI CreateFileA(const char *lpFileName, DWORD dwDesiredAccess,
                                                DWORD dwShareMode, void *lpSecurityAttributes,
                                                DWORD dwCreationDisposition,
                                                DWORD dwFlagsAndAttributes, HANDLE hTemplateFile);
__declspec(dllimport) DWORD WINAPI GetFileSize(HANDLE hFile, DWORD *lpFileSizeHigh);
__declspec(dllimport) UINT WINAPI GetWindowsDirectoryA(char *lpBuffer, UINT uSize);

/* All of the file with a 0 behind it, the caller's to free, or NULL. */
static char *read_file(const char *name)
{
    char path[MAX_PATH];
    UINT name_size = text_length(name) + 1U;
    UINT length = GetWindowsDirectoryA(path, sizeof(path) - name_size);
    char *text = 0;
    DWORD got = 0;

    if (length == 0 || length >= sizeof(path) - name_size) {
        return 0;
    }
    for (UINT i = 0; i < name_size; i++) {
        path[length + i] = name[i];
    }

    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }

    DWORD size = GetFileSize(file, 0);

    if (size != 0xFFFFFFFFUL) {
        text = HeapAlloc(GetProcessHeap(), 0, size + 1UL);
    }
    if (text != 0) {
        /* What cannot be read is not there. */
        text[ReadFile(file, text, size, &got, 0) ? got : 0] = '\0';
    }
    CloseHandle(file);

    return text;
}

BOOL table_open(Table *table, const char *name)
{
    table->text = read_file(name);
    table->next = table->text;

    return table->text != 0;
}

void table_close(Table *table)
{
    HeapFree(GetProcessHeap(), 0, table->text);
}

BOOL table_line(Table *table, Span *line)
{
    const char *at = table->next;

    if (*at == '\0') {
        return FALSE;
    }
    line->at = at;
    while (*at != '\0' && *at != '\n' && *at != '#') {
        at++;
    }
    line->end = at;
    while (*at != '\0' && *at != '\n') {
        at++;
    }
    table->next = *at == '\n' ? at + 1 : at;

    return TRUE;
}

static BOOL is_blank(char character)
{
    return character == ' ' || character == '\t' || character == '\r';
}

BOOL next_word(Span *line, Span *word)
{
    while (line->at != line->end && is_blank(*line->at)) {
        line->at++;
    }
    word->at = line->at;
    while (line->at != line->end && !is_blank(*line->at)) {
        line->at++;
    }
    word->end = line->at;

    return word->at != word->end;
}

BOOL word_is(const Span *word, const char *text)
{
    UINT length = (UINT) (word->end - word->at);

    return text_length(text) == length && same_letters(word->at, text, length);
}

DWORD word_number(Span *word)
{
    DWORD number = 0;

    while (word->at != word->end && *word->at >= '0' && *word->at <= '9') {
        number = number * 10UL + (DWORD) (*word->at++ - '0');
    }

    return number;
}
