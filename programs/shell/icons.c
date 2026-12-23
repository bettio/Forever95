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
 * Items' pictures, for every window of the shell's, on whatever thread: a
 * picture is made once, shared by all the items that show it at its size, and
 * gone with the last (ADR-637). SHGetFileInfoA makes a new icon at every call,
 * reads the whole program it is in, and the window system has room for some
 * hundreds in the whole machine, where Windows 95 keeps one system image list.
 */

#include "shell.h"

#include "type_icon.h"

#define LARGE_SIDE 32
#define SMALL_SIDE 16

/* The longest name a picture has: a path, and when the file was written and its size. */
#define PICTURE_NAME_SIZE (MAX_PATH + 32)

typedef struct Picture
{
    struct Picture *next;
    HICON icon;
    int uses;
    BOOL small;
    char name[];
} Picture;

static Picture *pictures;
static CRITICAL_SECTION lock;
static HINSTANCE shell_module;

void shell_icons_start(HINSTANCE instance)
{
    InitializeCriticalSection(&lock);
    shell_module = instance;
    /* Loaded while there is room: what an item shows when no icon can be made. */
    shell_icon_own(SHELL_ICON_DOCUMENT, FALSE);
    shell_icon_own(SHELL_ICON_DOCUMENT, TRUE);
}

HICON shell_icon_own(int number, BOOL small)
{
    int side = small ? SMALL_SIDE : LARGE_SIDE;

    return (HICON) LoadImageA(shell_module, MAKEINTRESOURCEA(number), IMAGE_ICON, side, side,
                              LR_SHARED);
}

/*
 * What a picture is one of: the place SHELL32 names for a folder or a drive;
 * all the files of a type that has one picture; or a file alone, as it was
 * last written, so that a program replaced by another shows the other's.
 */
static void name_picture(const char *path, const FILETIME *written, DWORD size, char *out)
{
    const char *extension = type_icon_extension(path);

    if (written == 0) {
        SHFILEINFOA where;

        where.szDisplayName[0] = '\0';
        where.iIcon = 0;
        SHGetFileInfoA(path, 0, &where, sizeof(where), SHGFI_ICONLOCATION);
        wsprintfA(out, "%s|%d", where.szDisplayName[0] != '\0' ? where.szDisplayName : path,
                  where.iIcon);
    } else if (type_icon_shared(extension)) {
        wsprintfA(out, "*%s", extension);
    } else {
        wsprintfA(out, "%s|%08lX%08lX%lX", path, written->dwHighDateTime, written->dwLowDateTime,
                  size);
    }
}

/* A picture that is there taken once more, or NULL; the lock held. */
static Picture *find(const char *name, BOOL small)
{
    for (Picture *picture = pictures; picture != 0; picture = picture->next) {
        if (picture->small == small && lstrcmpiA(picture->name, name) == 0) {
            picture->uses++;
            return picture;
        }
    }

    return 0;
}

HICON shell_icon_take(const char *path, const FILETIME *written, DWORD size, BOOL small)
{
    char name[PICTURE_NAME_SIZE];
    SHFILEINFOA made;
    Picture *picture;
    Picture *added;

    small = small != 0;
    name_picture(path, written, size, name);
    EnterCriticalSection(&lock);
    picture = find(name, small);
    LeaveCriticalSection(&lock);
    if (picture != 0) {
        return picture->icon;
    }

    /* Made outside the lock, since a file is read for it: another thread may have been faster. */
    made.hIcon = 0;
    SHGetFileInfoA(path, 0, &made, sizeof(made),
                   SHGFI_ICON | (small ? SHGFI_SMALLICON : SHGFI_LARGEICON));
    added = made.hIcon != 0
                ? HeapAlloc(GetProcessHeap(), 0, sizeof(Picture) + (DWORD) lstrlenA(name) + 1)
                : 0;
    if (added == 0) {
        if (made.hIcon != 0) {
            DestroyIcon(made.hIcon);
        }
        return shell_icon_own(SHELL_ICON_DOCUMENT, small);
    }
    added->icon = made.hIcon;
    added->uses = 1;
    added->small = small;
    lstrcpyA(added->name, name);
    EnterCriticalSection(&lock);
    picture = find(name, small);
    if (picture == 0) {
        added->next = pictures;
        pictures = added;
        picture = added;
        added = 0;
    }
    LeaveCriticalSection(&lock);
    if (added != 0) {
        DestroyIcon(added->icon);
        HeapFree(GetProcessHeap(), 0, added);
    }

    return picture->icon;
}

void shell_icon_release(HICON icon)
{
    Picture *gone = 0;

    EnterCriticalSection(&lock);
    for (Picture **at = &pictures; *at != 0; at = &(*at)->next) {
        if ((*at)->icon == icon) {
            if (--(*at)->uses == 0) {
                gone = *at;
                *at = gone->next;
            }
            break;
        }
    }
    LeaveCriticalSection(&lock);
    if (gone != 0) {
        DestroyIcon(gone->icon);
        HeapFree(GetProcessHeap(), 0, gone);
    }
}
