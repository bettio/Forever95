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
 * FILES.EXE, our file browser (ADR-190): one window that shows the drives,
 * then a folder's contents, one row each with its icon, name, size, type
 * and date, and opens a folder in the same window or anything else with
 * ShellExecuteA. What its parts share.
 */

#ifndef FILES_H
#define FILES_H

#include "win32.h"

/*
 * A list box holds 128 rows (USER32's cap): a folder with more shows the
 * first 127 and a row saying the rest are not shown.
 */
#define FILES_ROWS_MAX 128
#define FILES_ENTRIES_MAX (FILES_ROWS_MAX - 1)

/* Where nothing is open yet: the drives, which Windows 95 calls My Computer. */
#define FILES_COMPUTER_TITLE "My Computer"

typedef enum
{
    FilesDrive,
    FilesUp,
    FilesFolder,
    FilesProgram,
    FilesDocument,
    FilesMore
} files_kind_t;

typedef struct
{
    char name[MAX_PATH];
    files_kind_t kind;
    DWORD size;
    FILETIME written;
    /* A program's own small icon, made when it is listed and destroyed with the list. */
    HICON icon;
} FilesEntry;

typedef struct
{
    HWND window;
    HWND list;
    HINSTANCE instance;
    HGDIOBJ font;
    /* Our own pictures, from FILES.EXE's resources (16x16). */
    HICON folder;
    HICON document;
    HICON drive;
    HICON program;
    /* The folder shown, with no backslash at its end but a drive's; empty for the drives. */
    char path[MAX_PATH];
    FilesEntry entries[FILES_ENTRIES_MAX];
    int count;
    /* The entries' places in the list, in its order; a row's data is its entry's place. */
    int order[FILES_ENTRIES_MAX];
    /* Whether the folder holds more than fits. */
    BOOL more;
    /* The row a refresh selects, by its name: a folder just made or renamed; else the first. */
    char select[MAX_PATH];
    /* What the status line says: how many, and how much room is left on the drive. */
    char status[64];
} Files;

/* The list read again for files->path, and the rows put in the list box. */
void files_refresh(Files *files);

/* The full path of an entry of the folder shown. */
void files_path_of(const Files *files, const FilesEntry *entry, char *out);

/* A row of the list drawn, as WM_DRAWITEM asks. */
void files_draw_row(const Files *files, const DRAWITEMSTRUCT *item);

/* The status line drawn along the window's bottom. */
void files_paint_status(const Files *files, HDC dc);

/* How tall the status line is, and a row. */
#define FILES_STATUS_HEIGHT 20
#define FILES_ROW_HEIGHT 18

#endif /* FILES_H */
