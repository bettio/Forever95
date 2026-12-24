/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * The file HOSTS in the folder of Windows: a line for each host, its address,
 * its name and others it goes by, and behind a '#' what is meant for people. It
 * is read again for each question, so a change counts at once (Q114NAD).
 */

#include "names.h"

__declspec(dllimport) HANDLE WINAPI CreateFileA(const char *lpFileName, DWORD dwDesiredAccess,
                                                DWORD dwShareMode, void *lpSecurityAttributes,
                                                DWORD dwCreationDisposition,
                                                DWORD dwFlagsAndAttributes, HANDLE hTemplateFile);
__declspec(dllimport) DWORD WINAPI GetFileSize(HANDLE hFile, DWORD *lpFileSizeHigh);
__declspec(dllimport) UINT WINAPI GetWindowsDirectoryA(char *lpBuffer, UINT uSize);

/* A line, or a word in it. */
typedef struct Span
{
    const char *at;
    const char *end;
} Span;

/* All of the file with a 0 behind it, the caller's to free, or NULL. */
static char *read_hosts(void)
{
    static const char name[] = "\\HOSTS";
    char path[MAX_PATH];
    UINT length = GetWindowsDirectoryA(path, sizeof(path) - sizeof(name));
    char *text = 0;
    DWORD got = 0;

    if (length == 0 || length >= sizeof(path) - sizeof(name)) {
        return 0;
    }
    for (UINT i = 0; i < sizeof(name); i++) {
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

static BOOL is_blank(char character)
{
    return character == ' ' || character == '\t' || character == '\r';
}

/* The next line without what is behind a '#', from where the one before ended. */
static BOOL next_line(const char **text, Span *line)
{
    const char *at = *text;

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
    *text = *at == '\n' ? at + 1 : at;

    return TRUE;
}

static BOOL next_word(Span *line, Span *word)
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

static BOOL has_name(Span names, const char *name, UINT length)
{
    Span word;

    while (next_word(&names, &word)) {
        if ((UINT) (word.end - word.at) == length && same_letters(word.at, name, length)) {
            return TRUE;
        }
    }

    return FALSE;
}

/* The address a line begins with, INADDR_NONE for a line without one, and the names behind it. */
static DWORD take_address(Span *line)
{
    Span word;
    Span names;
    Span first;

    if (!next_word(line, &word)) {
        return INADDR_NONE;
    }
    names = *line;

    /* An address ends where the word does, at a blank or at the end of the line. */
    return next_word(&names, &first) ? inet_addr(word.at) : INADDR_NONE;
}

BOOL hosts_find(const char *name, DWORD address, HostAnswer *answer)
{
    char *text = read_hosts();
    const char *at = text;
    BOOL found = FALSE;
    Span line;
    Span word;

    while (!found && text != 0 && next_line(&at, &line)) {
        DWORD its_address = take_address(&line);

        found = its_address != INADDR_NONE &&
                (name != 0 ? has_name(line, name, text_length(name)) : its_address == address);
        if (!found) {
            continue;
        }
        answer_begin(answer, sizeof(its_address));
        answer_add_address(answer, its_address);
        while (next_word(&line, &word)) {
            answer_add_name(answer, word.at, (UINT) (word.end - word.at));
        }
    }
    if (text != 0) {
        HeapFree(GetProcessHeap(), 0, text);
    }

    return found;
}
