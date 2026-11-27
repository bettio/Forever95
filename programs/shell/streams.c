/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * What a folder window keeps of itself at its close and finds at its next
 * open, as Explorer keeps it (ADR-227; run 11's SHOTSV6, R11 §3 and §15):
 * its show command, normal rectangle, view and bars in CabView (64 bytes),
 * its view and sort in DefView's ViewView (28 bytes), both REG_BINARY in a
 * numbered subkey of Explorer\Streams; and Details' four column widths,
 * shared by every file folder, in Explorer\DirectoryCols. The bytes Windows
 * 95 left unexplained are written 0.
 *
 * Which number a folder has is our own StreamMRU's (PROVISIONAL: run 11 did
 * not dump Windows 95's): the folders' keys as REG_SZ values "0" to "f", and
 * MRUList, their digits most recently written first. A seventeenth folder
 * takes the least recent one's number.
 */

#include "shell.h"

#include "folder.h"

#define EXPLORER_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer"
#define STREAM_MRU_KEY EXPLORER_KEY "\\StreamMRU"
#define STREAMS_MAX 16
#define CAB_VIEW_SIZE 64
#define VIEW_VIEW_SIZE 28
#define COLUMNS_SIZE 8
#define REG_SZ 1UL
#define REG_BINARY 3UL
#define ERROR_SUCCESS 0L
/* CabView's offsets (SHOTSV6:97-102). */
#define CAB_SHOW 8
#define CAB_MINIMIZED 12
#define CAB_NORMAL 28
#define CAB_VIEW 44
#define CAB_BARS 52
/* ViewView's offsets (SHOTSV6:104-106): no widths (0) and no positions (at its end). */
#define VIEW_VIEW 4
#define VIEW_WIDTHS 12
#define VIEW_POSITIONS 14
#define VIEW_SORT 16
#define VIEW_DIRECTION 20
#define VIEW_CLICKED 24

static CRITICAL_SECTION lock;

static int text_length(const char *text)
{
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static void put_word(BYTE *bytes, int at, WORD value)
{
    bytes[at] = (BYTE) (value & 0xFFU);
    bytes[at + 1] = (BYTE) (value >> 8);
}

static void put_dword(BYTE *bytes, int at, DWORD value)
{
    put_word(bytes, at, (WORD) (value & 0xFFFFU));
    put_word(bytes, at + 2, (WORD) (value >> 16));
}

static WORD get_word(const BYTE *bytes, int at)
{
    return (WORD) (bytes[at] | (bytes[at + 1] << 8));
}

static DWORD get_dword(const BYTE *bytes, int at)
{
    return get_word(bytes, at) | ((DWORD) get_word(bytes, at + 2) << 16);
}

static char digit_of(int number)
{
    return (char) (number < 10 ? '0' + number : 'a' + number - 10);
}

static int number_of(char digit)
{
    if (digit >= '0' && digit <= '9') {
        return digit - '0';
    }

    return digit >= 'a' && digit < 'a' + STREAMS_MAX - 10 ? digit - 'a' + 10 : -1;
}

static void read_list(HKEY mru, char list[STREAMS_MAX + 1])
{
    DWORD type = 0;
    DWORD size = STREAMS_MAX + 1;

    if (RegQueryValueExA(mru, "MRUList", 0, &type, (BYTE *) list, &size) != ERROR_SUCCESS ||
        type != REG_SZ) {
        size = 0;
    }
    list[size < STREAMS_MAX ? size : STREAMS_MAX] = '\0';
}

/* The folder's number in the list, or -1. */
static int find_number(HKEY mru, const char *list, const char *key)
{
    for (int at = 0; list[at] != '\0'; at++) {
        char name[2] = {list[at], '\0'};
        char kept[MAX_PATH];
        DWORD type = 0;
        DWORD size = sizeof(kept);

        if (number_of(list[at]) >= 0 &&
            RegQueryValueExA(mru, name, 0, &type, (BYTE *) kept, &size) == ERROR_SUCCESS &&
            type == REG_SZ && lstrcmpiA(kept, key) == 0) {
            return number_of(list[at]);
        }
    }

    return -1;
}

/* A number for the folder, first in the list now: its own, a free one, or the least recent's. */
static int take_number(HKEY mru, const char *key)
{
    char list[STREAMS_MAX + 1];
    char moved[STREAMS_MAX + 1];
    int number;
    int length;
    int at = 1;

    read_list(mru, list);
    length = text_length(list);
    number = find_number(mru, list, key);
    if (number < 0 && length < STREAMS_MAX) {
        for (number = 0; number < STREAMS_MAX; number++) {
            int used = 0;

            for (int index = 0; index < length; index++) {
                used = used || number_of(list[index]) == number;
            }
            if (!used) {
                break;
            }
        }
    } else if (number < 0) {
        number = number_of(list[length - 1]);
    }
    moved[0] = digit_of(number);
    for (int index = 0; index < length && at < STREAMS_MAX; index++) {
        if (list[index] != moved[0]) {
            moved[at++] = list[index];
        }
    }
    moved[at] = '\0';

    char name[2] = {moved[0], '\0'};

    RegSetValueExA(mru, name, 0, REG_SZ, (const BYTE *) key, (DWORD) text_length(key) + 1);
    RegSetValueExA(mru, "MRUList", 0, REG_SZ, (const BYTE *) moved, (DWORD) at + 1);

    return number;
}

static HKEY stream_key(int number, BOOL make)
{
    char name[96];
    HKEY key = 0;
    LONG answer;

    wsprintfA(name, "%s\\Streams\\%d", EXPLORER_KEY, number);
    answer = make ? RegCreateKeyA(HKEY_CURRENT_USER, name, &key)
                  : RegOpenKeyA(HKEY_CURRENT_USER, name, &key);

    return answer == ERROR_SUCCESS ? key : 0;
}

BOOL folder_stream_read(const char *folder_key, FolderStream *stream)
{
    char list[STREAMS_MAX + 1];
    BYTE cab[CAB_VIEW_SIZE];
    BYTE view[VIEW_VIEW_SIZE];
    DWORD type = 0;
    DWORD size = CAB_VIEW_SIZE;
    HKEY mru;
    HKEY key;
    int number;
    BOOL found;

    EnterCriticalSection(&lock);
    number = -1;
    if (RegOpenKeyA(HKEY_CURRENT_USER, STREAM_MRU_KEY, &mru) == ERROR_SUCCESS) {
        read_list(mru, list);
        number = find_number(mru, list, folder_key);
        RegCloseKey(mru);
    }
    key = number >= 0 ? stream_key(number, FALSE) : 0;
    LeaveCriticalSection(&lock);
    if (key == 0) {
        return FALSE;
    }
    found = RegQueryValueExA(key, "CabView", 0, &type, cab, &size) == ERROR_SUCCESS &&
            type == REG_BINARY && size == CAB_VIEW_SIZE && get_dword(cab, 0) == CAB_VIEW_SIZE;
    if (found) {
        stream->show = (int) get_dword(cab, CAB_SHOW);
        stream->normal.left = (LONG) get_dword(cab, CAB_NORMAL);
        stream->normal.top = (LONG) get_dword(cab, CAB_NORMAL + 4);
        stream->normal.right = (LONG) get_dword(cab, CAB_NORMAL + 8);
        stream->normal.bottom = (LONG) get_dword(cab, CAB_NORMAL + 12);
        stream->view = get_dword(cab, CAB_VIEW);
        stream->bars = get_dword(cab, CAB_BARS);
        stream->sort_column = 0;
        stream->sort_direction = 1;
        size = VIEW_VIEW_SIZE;
        if (RegQueryValueExA(key, "ViewView", 0, &type, view, &size) == ERROR_SUCCESS &&
            type == REG_BINARY && size == VIEW_VIEW_SIZE &&
            get_word(view, 0) == VIEW_VIEW_SIZE) {
            stream->sort_column = (int) get_dword(view, VIEW_SORT);
            stream->sort_direction = (int) get_dword(view, VIEW_DIRECTION);
        }
    }
    RegCloseKey(key);

    return found;
}

void folder_stream_write(const char *folder_key, const FolderStream *stream)
{
    BYTE cab[CAB_VIEW_SIZE];
    BYTE view[VIEW_VIEW_SIZE];
    HKEY mru;
    HKEY key = 0;

    for (int at = 0; at < CAB_VIEW_SIZE; at++) {
        cab[at] = 0;
    }
    for (int at = 0; at < VIEW_VIEW_SIZE; at++) {
        view[at] = 0;
    }
    put_dword(cab, 0, CAB_VIEW_SIZE);
    put_dword(cab, CAB_SHOW, (DWORD) stream->show);
    for (int at = CAB_MINIMIZED; at < CAB_NORMAL; at += 4) {
        put_dword(cab, at, 0xFFFFFFFFUL);
    }
    put_dword(cab, CAB_NORMAL, (DWORD) stream->normal.left);
    put_dword(cab, CAB_NORMAL + 4, (DWORD) stream->normal.top);
    put_dword(cab, CAB_NORMAL + 8, (DWORD) stream->normal.right);
    put_dword(cab, CAB_NORMAL + 12, (DWORD) stream->normal.bottom);
    put_dword(cab, CAB_VIEW, stream->view);
    put_dword(cab, CAB_BARS, stream->bars);
    put_word(view, 0, VIEW_VIEW_SIZE);
    put_dword(view, VIEW_VIEW, stream->view);
    put_word(view, VIEW_WIDTHS, 0);
    put_word(view, VIEW_POSITIONS, VIEW_VIEW_SIZE);
    put_dword(view, VIEW_SORT, (DWORD) stream->sort_column);
    put_dword(view, VIEW_DIRECTION, (DWORD) stream->sort_direction);
    put_dword(view, VIEW_CLICKED, (DWORD) stream->sort_column);

    EnterCriticalSection(&lock);
    if (RegCreateKeyA(HKEY_CURRENT_USER, STREAM_MRU_KEY, &mru) == ERROR_SUCCESS) {
        key = stream_key(take_number(mru, folder_key), TRUE);
        RegCloseKey(mru);
    }
    if (key != 0) {
        RegSetValueExA(key, "CabView", 0, REG_BINARY, cab, CAB_VIEW_SIZE);
        RegSetValueExA(key, "ViewView", 0, REG_BINARY, view, VIEW_VIEW_SIZE);
        RegCloseKey(key);
    }
    LeaveCriticalSection(&lock);
}

BOOL folder_columns_read(int widths[FOLDER_COLUMNS])
{
    BYTE bytes[COLUMNS_SIZE];
    DWORD type = 0;
    DWORD size = COLUMNS_SIZE;
    HKEY key;
    BOOL found;

    if (RegOpenKeyA(HKEY_CURRENT_USER, EXPLORER_KEY, &key) != ERROR_SUCCESS) {
        return FALSE;
    }
    found = RegQueryValueExA(key, "DirectoryCols", 0, &type, bytes, &size) == ERROR_SUCCESS &&
            type == REG_BINARY && size == COLUMNS_SIZE;
    RegCloseKey(key);
    for (int column = 0; found && column < FOLDER_COLUMNS; column++) {
        widths[column] = get_word(bytes, 2 * column);
    }

    return found;
}

void folder_columns_write(const int widths[FOLDER_COLUMNS])
{
    BYTE bytes[COLUMNS_SIZE];
    HKEY key;

    for (int column = 0; column < FOLDER_COLUMNS; column++) {
        put_word(bytes, 2 * column, (WORD) widths[column]);
    }
    if (RegCreateKeyA(HKEY_CURRENT_USER, EXPLORER_KEY, &key) == ERROR_SUCCESS) {
        RegSetValueExA(key, "DirectoryCols", 0, REG_BINARY, bytes, COLUMNS_SIZE);
        RegCloseKey(key);
    }
}

void folder_streams_start(void)
{
    InitializeCriticalSection(&lock);
}
