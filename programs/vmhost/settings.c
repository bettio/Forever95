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

#include <stddef.h>
#include <stdint.h>

#include "win32.h"

#include "appsinf.h"
#include "pif.h"

#define INF_FILE "\\INF\\APPS.INF"
/* Windows 95's own file is 62,339 bytes; one past a megabyte is some other file. */
#define INF_SIZE_MOST 0x100000UL
#define INVALID_FILE_SIZE 0xFFFFFFFFUL
/* Enable's word for "close on exit", which one of Windows 95's entries has (MW.EXE). */
#define CLOSE_ON_EXIT "cwe"
/* "Prevent MS-DOS-based programs from detecting Windows": 38 entries, 27 of them installers. */
#define HIDE_WINDOWS "lie"
#define PIF_SUFFIX ".PIF"
/* The Windows directory's own place for PIFs. */
#define PIF_PLACE "\\PIF"
/* Windows 95's own files are 967 bytes; what a longer one holds past this is not read. */
#define PIF_BYTES_MOST 2048UL
#define SYSTEM_INI "SYSTEM.INI"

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

/* The PIF named @p stem in @p directory, when one is there and reads as one. */
static BOOL pif_in(const char *directory, const char *stem, PifFile *pif_out)
{
    static uint8_t bytes[PIF_BYTES_MOST];
    char path[SETTINGS_PATH_SIZE];
    DWORD got = 0;
    HANDLE file;
    BOOL read;

    path[0] = '\0';
    if (directory[0] == '\0' || !append(path, sizeof(path), directory) ||
        (path[length_of(path) - 1] != '\\' && !append(path, sizeof(path), "\\")) ||
        !append(path, sizeof(path), stem) || !append(path, sizeof(path), PIF_SUFFIX)) {
        return FALSE;
    }
    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    read = ReadFile(file, bytes, sizeof(bytes), &got, 0) && pif_read(bytes, got, pif_out);
    CloseHandle(file);

    return read;
}

/* The environment's PATH, its directories with semicolons between them, or NULL. */
static const char *path_list(void)
{
    const char *string = GetEnvironmentStrings();

    while (string != NULL && *string != '\0') {
        if ((string[0] | 0x20) == 'p' && (string[1] | 0x20) == 'a' && (string[2] | 0x20) == 't' &&
            (string[3] | 0x20) == 'h' && string[4] == '=') {
            return string + 5;
        }
        string += length_of(string) + 1;
    }

    return NULL;
}

static BOOL pif_on_path(const char *stem, PifFile *pif_out)
{
    char directory[SETTINGS_PATH_SIZE];
    const char *list = path_list();

    while (list != NULL && *list != '\0') {
        DWORD length = 0;

        while (list[length] != '\0' && list[length] != ';') {
            length++;
        }
        if (length != 0 && length < sizeof(directory)) {
            for (DWORD i = 0; i < length; i++) {
                directory[i] = list[i];
            }
            directory[length] = '\0';
            if (pif_in(directory, stem, pif_out)) {
                return TRUE;
            }
        }
        list += length;
        if (*list == ';') {
            list++;
        }
    }

    return FALSE;
}

/*
 * The program's PIF, from the first of the places Windows 95 looks in that
 * has one, in its order (D2, W8): the current directory, the program's own,
 * the Windows directory's PIF, the Windows directory, and the PATH's. A
 * file of the name that is no PIF is passed over (PROVISIONAL: D2 put only
 * whole ones there).
 */
static BOOL find_pif(const char *directory, const char *stem, PifFile *pif_out)
{
    char place[SETTINGS_PATH_SIZE];
    char pifs[SETTINGS_PATH_SIZE];
    DWORD length = GetCurrentDirectoryA(sizeof(place), place);

    if (length != 0 && length < sizeof(place) && pif_in(place, stem, pif_out)) {
        return TRUE;
    }
    if (pif_in(directory, stem, pif_out)) {
        return TRUE;
    }
    if (GetWindowsDirectoryA(place, sizeof(place)) != 0) {
        pifs[0] = '\0';
        if (append(pifs, sizeof(pifs), place) && append(pifs, sizeof(pifs), PIF_PLACE) &&
            pif_in(pifs, stem, pif_out)) {
            return TRUE;
        }
        if (pif_in(place, stem, pif_out)) {
            return TRUE;
        }
    }

    return pif_on_path(stem, pif_out);
}

/*
 * The system keeps the text of the INI file it read last, and an editor that
 * saves the file does not tell it. A write of nothing at all has it let go of
 * that text, as on Windows 95 (ADR-191).
 */
BOOL settings_popf_restores(void)
{
    WritePrivateProfileStringA(0, 0, 0, SYSTEM_INI);

    return GetPrivateProfileIntA("Forever95", "PopfRestoresInterrupts", 1, SYSTEM_INI) != 0;
}

void settings_from_pif(const PifFile *pif, DosSettings *settings_out)
{
    lstrcpynA(settings_out->title, pif->title, sizeof(settings_out->title));
    lstrcpynA(settings_out->directory, pif->directory, sizeof(settings_out->directory));
    settings_out->has_params = pif->params[0] != '\0';
    lstrcpynA(settings_out->params, pif->params, sizeof(settings_out->params));
    settings_out->close_on_exit = pif->close_on_exit;
    settings_out->warns = pif->warns;
    /* Its own flag for this is not read: no file that has it was measured (B8's list). */
    settings_out->hides_windows = FALSE;
    settings_out->xms_kilobytes =
        pif->xms_kilobytes == PIF_NO_LIMIT ? XMS_NO_LIMIT : pif->xms_kilobytes;
    settings_out->dpmi_kilobytes =
        pif->dpmi_kilobytes == PIF_NO_LIMIT ? DPMI_NO_LIMIT : pif->dpmi_kilobytes;
}

void settings_read(const char *path, DosSettings *settings_out)
{
    char directory[SETTINGS_PATH_SIZE];
    char stem[SETTINGS_PATH_SIZE];
    AppsInfEntry entry;
    PifFile pif;
    DWORD name = 0;
    DWORD dot = 0;
    DWORD at;

    settings_out->title[0] = '\0';
    settings_out->directory[0] = '\0';
    settings_out->has_params = FALSE;
    settings_out->params[0] = '\0';
    settings_out->close_on_exit = FALSE;
    settings_out->warns = TRUE;
    settings_out->hides_windows = FALSE;
    settings_out->xms_kilobytes = XMS_NO_LIMIT;
    settings_out->dpmi_kilobytes = DPMI_NO_LIMIT;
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
    /* The name without its extension, which is a PIF's name. */
    for (at = 0; path[name + at] != '\0'; at++) {
        stem[at] = path[name + at];
        if (stem[at] == '.') {
            dot = at;
        }
    }
    stem[dot != 0 ? dot : at] = '\0';
    /*
     * A PIF is all of the program's settings, and APPS.INF is not asked once
     * there is one: a PIF beside a program the list knows gave the window
     * its own title and the program none of the list's memory limits (D2,
     * W6). The same is taken for the list's directory and parameters
     * (PROVISIONAL: D2's PIF and its list's line agreed on both). A PIF's
     * own program field is not looked at: the file was found by the name of
     * the program that is starting, and one made for a copy serves every
     * program of the name (D2, W6).
     */
    if (find_pif(directory, stem, &pif)) {
        settings_from_pif(&pif, settings_out);
        return;
    }
    if (!known(directory, path + name, &entry)) {
        return;
    }
    lstrcpynA(settings_out->title, entry.title, sizeof(settings_out->title));
    if (!entry.starts_in_place) {
        lstrcpynA(settings_out->directory, directory, sizeof(settings_out->directory));
    }
    settings_out->close_on_exit = apps_inf_enables(&entry, CLOSE_ON_EXIT);
    settings_out->hides_windows = apps_inf_enables(&entry, HIDE_WINDOWS);
    if (entry.xms_memory.given && entry.xms_memory.kilobytes != APPS_INF_MEMORY_ALL) {
        settings_out->xms_kilobytes = (DWORD) entry.xms_memory.kilobytes;
    }
    if (entry.dpmi_memory.given && entry.dpmi_memory.kilobytes != APPS_INF_MEMORY_ALL) {
        settings_out->dpmi_kilobytes = (DWORD) entry.dpmi_memory.kilobytes;
    }
    /*
     * Params' "?" has Windows 95 ask for them in a box (D2, R1). STAND-IN: the
     * box is not built, and the program gets none.
     */
    if (entry.has_params && !(entry.params[0] == '?' && entry.params[1] == '\0')) {
        settings_out->has_params = TRUE;
        lstrcpynA(settings_out->params, entry.params, sizeof(settings_out->params));
    }
}
