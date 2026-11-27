/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/* Changing a folder's files, the desktop's and the folder windows' alike (fileops.c). */

#ifndef FILEOPS_H
#define FILEOPS_H

#include "win32.h"

typedef enum
{
    FileopsRenamed,
    /* A box said why, and the edit is to come back with what was typed. */
    FileopsRefused,
    FileopsFailed
} fileops_rename_t;

/* @p folder and @p name joined with one backslash; FALSE when too long. */
BOOL fileops_join(char *out, const char *folder, const char *name);

/*
 * New > Folder makes "New Folder", then "New Folder (2)"; New > Text Document
 * "New Text Document.txt", empty (SW16:11, 66, 106-124); its name in @p name.
 */
BOOL fileops_make_new(const char *folder, BOOL make_folder, char name[MAX_PATH]);

/*
 * @p name, shown as @p shown, renamed as @p typed: refused with Windows 95's
 * boxes, owned by @p owner, when empty, holding a character no name may, or
 * taken (SW7:16-101; SW15:78-99); a hidden registered extension put back.
 */
fileops_rename_t fileops_rename(HWND owner, const char *folder, const char *name, const char *shown,
                                const char *typed, char renamed[MAX_PATH]);

/*
 * The names in @p folder into the Recycle Bin, or with @p for_good gone, as
 * SHFileOperationA does it and asks first, its boxes owned by @p owner; TRUE
 * when it went through.
 */
BOOL fileops_delete(HWND owner, const char *folder, const char *const *names, int count,
                    BOOL for_good);

#endif /* FILEOPS_H */
