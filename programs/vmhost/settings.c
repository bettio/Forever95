/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "settings.h"

#include "win32.h"

#include "appsinf.h"

#define INF_FILE "\\INF\\APPS.INF"
/* Windows 95's own file is 62,339 bytes; one past a megabyte is some other file. */
#define INF_SIZE_MOST 0x100000UL
#define INVALID_FILE_SIZE 0xFFFFFFFFUL
/* Enable's word for "close on exit", which one of Windows 95's entries has (MW.EXE). */
#define CLOSE_ON_EXIT "cwe"

static DWORD length_of(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

/* @p from after what @p to holds, if both fit its @p size. */
static BOOL append(char *to, DWORD size, const char *from)
{
    DWORD at = length_of(to);
    DWORD more = length_of(from);

    if (at + more + 1 > size) {
        return FALSE;
    }
    for (DWORD i = 0; i <= more; i++) {
        to[at + i] = from[i];
    }

    return TRUE;
}

/* Whether a file of that name is in the program's directory, which is the context. */
static bool beside(void *context, const char *file)
{
    char path[SETTINGS_PATH_SIZE];
    DWORD attributes;
    DWORD length;

    path[0] = '\0';
    if (!append(path, sizeof(path), context)) {
        return false;
    }
    length = length_of(path);
    if ((length != 0 && path[length - 1] != '\\' && !append(path, sizeof(path), "\\")) ||
        !append(path, sizeof(path), file)) {
        return false;
    }
    attributes = GetFileAttributesA(path);

    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

/* What APPS.INF says of the program named @p name, whose directory is @p directory. */
static BOOL known(const char *directory, const char *name, AppsInfEntry *entry_out)
{
    char inf[SETTINGS_PATH_SIZE];
    BOOL found = FALSE;
    HANDLE file;
    DWORD size;
    DWORD got = 0;
    char *text;

    if (GetWindowsDirectoryA(inf, sizeof(inf)) == 0 || !append(inf, sizeof(inf), INF_FILE)) {
        return FALSE;
    }
    file = CreateFileA(inf, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    size = GetFileSize(file, 0);
    if (size != INVALID_FILE_SIZE && size != 0 && size <= INF_SIZE_MOST) {
        text = VirtualAlloc(0, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (text != 0) {
            found = ReadFile(file, text, size, &got, 0) &&
                    apps_inf_find(text, got, name, beside, (void *) directory, entry_out);
            VirtualFree(text, 0, MEM_RELEASE);
        }
    }
    CloseHandle(file);

    return found;
}

void settings_read(const char *path, DosSettings *settings_out)
{
    char directory[SETTINGS_PATH_SIZE];
    AppsInfEntry entry;
    DWORD name = 0;
    DWORD at;

    settings_out->title[0] = '\0';
    settings_out->directory[0] = '\0';
    settings_out->has_params = FALSE;
    settings_out->params[0] = '\0';
    settings_out->close_on_exit = FALSE;
    for (at = 0; path[at] != '\0' && at + 1 < sizeof(directory); at++) {
        directory[at] = path[at];
        if (path[at] == '\\') {
            name = at + 1;
        }
    }
    if (path[at] != '\0' || name == 0) {
        return;
    }
    /* The directory without the backslash before the name; a root keeps its own, as "C:\". */
    directory[name > 3 ? name - 1 : name] = '\0';
    if (!known(directory, path + name, &entry)) {
        return;
    }
    lstrcpynA(settings_out->title, entry.title, sizeof(settings_out->title));
    if (!entry.starts_in_place) {
        lstrcpynA(settings_out->directory, directory, sizeof(settings_out->directory));
    }
    settings_out->close_on_exit = apps_inf_enables(&entry, CLOSE_ON_EXIT);
    /* Params' "?" has Windows 95 ask for them in a box (D2, R1), which is not built: none then. */
    if (entry.has_params && !(entry.params[0] == '?' && entry.params[1] == '\0')) {
        settings_out->has_params = TRUE;
        lstrcpynA(settings_out->params, entry.params, sizeof(settings_out->params));
    }
}
