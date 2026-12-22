/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Item ID lists made from paths and read back as paths. ILCreateFromPath
 * makes a list of a path of any depth: here one of forty folders, a letter
 * each, whose list is 727 bytes.
 */

#include "app_support.h"

__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName, void *lpAttributes);
__declspec(dllimport) unsigned char *__stdcall ILCreateFromPath(const char *pszPath);
__declspec(dllimport) int __stdcall SHGetPathFromIDListA(const unsigned char *pidl, char *pszPath);
__declspec(dllimport) void __stdcall SHFree(void *pv);

#define DEEP_FOLDERS 40

static char line[512];
static unsigned long used;

static void put(const char *text)
{
    while (*text != '\0' && used < sizeof(line) - 1) {
        line[used++] = *text++;
    }
}

static void put_number(unsigned long value)
{
    char digits[11];
    unsigned long at = sizeof(digits) - 1;

    digits[at] = '\0';
    do {
        digits[--at] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    put(&digits[at]);
}

static void end_line(void)
{
    unsigned long written;

    put("\r\n");
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, used, &written, 0);
    used = 0;
}

static unsigned long item_size(const unsigned char *item)
{
    return item[0] | (unsigned long) item[1] << 8;
}

/* A list's items and bytes, and the path it is read back as. */
static void show_list(const char *what, const unsigned char *list)
{
    static char path[260];
    unsigned long items = 0;
    unsigned long size = 0;
    int answer;

    while (item_size(list + size) != 0) {
        size += item_size(list + size);
        items++;
    }
    path[0] = '?';
    path[1] = '\0';
    answer = SHGetPathFromIDListA(list, path);
    put(what);
    put(": ");
    put_number(items);
    put(" items ");
    put_number(size + 2);
    put(answer == 1 ? " bytes <" : " bytes refused <");
    put(path);
    put(">");
    end_line();
}

static void show_path(const char *what, const char *path)
{
    unsigned char *list = ILCreateFromPath(path);

    if (list == 0) {
        put(what);
        put(": no list");
        end_line();
        return;
    }
    show_list(what, list);
    SHFree(list);
}

void mainCRTStartup(void)
{
    static char deep[3 + 2 * DEEP_FOLDERS];
    unsigned long length = 2;

    deep[0] = 'C';
    deep[1] = ':';
    for (int folder = 0; folder < DEEP_FOLDERS; folder++) {
        deep[length++] = '\\';
        deep[length++] = (char) ('A' + folder % 26);
        deep[length] = '\0';
        if (!CreateDirectoryA(deep, 0)) {
            put("no folder made");
            end_line();
        }
    }
    show_path("deep", deep);
    show_path("file", "C:\\FOLD\\README.TXT");
    show_path("nowhere", "C:\\FOLD\\NOWHERE.TXT");

    ExitProcess(0);
}
