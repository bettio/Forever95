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
 * A folder window (folder.c) and what folders.c, which opens them, hands it
 * (ADR-227).
 */

#ifndef FOLDER_H
#define FOLDER_H

#include "win32.h"

/* My Computer's, the Recycle Bin's and the Control Panel's names among folders. */
#define FOLDER_DRIVES "::DRIVES"
#define FOLDER_BIN "::BITBUCKET"
#define FOLDER_CONTROLS "::CONTROLS"

/* A folder to open: by its key, as asked, with the show command; made is set once its window is. */
typedef struct
{
    char key[MAX_PATH];
    char path[MAX_PATH];
    int show;
    HANDLE made;
} FolderOpen;

/* Details' columns of a file folder, whose widths every file folder shares. */
#define FOLDER_COLUMNS 4
/* CabView's bars: run 11 saw 0xC0 with both shown (which is which is PROVISIONAL). */
#define FOLDER_BAR_STATUS 0x40UL
#define FOLDER_BAR_TOOLBAR 0x80UL

/* What a folder window keeps of itself at its close; its view is FVM_'s, 1 large icons to 4 details. */
typedef struct
{
    int show;
    RECT normal;
    DWORD view;
    DWORD bars;
    int sort_column;
    /* 1 ascending; -1 turned round (PROVISIONAL). */
    int sort_direction;
} FolderStream;

/* A change SHELL32 told the shell (SHChangeNotify, ADR-228): its event and two paths. */
typedef struct
{
    DWORD event;
    char path[MAX_PATH];
    char other[MAX_PATH];
} FolderChange;

/* The windows' class, CabinetWClass. */
BOOL folder_window_register(HINSTANCE instance);

/* The window, made and shown on the calling thread; 0 when it could not be. */
HWND folder_window_make(HINSTANCE instance, const FolderOpen *open);

/* The window's thread's messages, until it is closed. */
void folder_window_loop(HWND window);

/*
 * A change handed to @p window, from another thread, when its folder holds
 * the item; the window takes it within the two seconds its own changes take.
 */
void folder_window_told(HWND window, const FolderChange *change);

/* @p window's folder read again within the two seconds its own changes take, from any thread. */
void folder_window_reread(HWND window);

/*
 * @p window to the front, restored if minimized, and active, by its own
 * thread once the caller has gone on: ShellExecuteA returns before the
 * window it names comes up, the foreground as it was (SV4:5-117; SW19 exec).
 */
void folder_window_raise(HWND window);

/* What a folder window's SHELLDLL_DefView hears, the desktop's procedure handing it over. */
LRESULT folder_view_message(HWND view, UINT message, WPARAM wparam, LPARAM lparam);

/* What the folder of this key kept at its last close; FALSE when nothing. */
BOOL folder_stream_read(const char *key, FolderStream *stream);

/* The folder's stream written, its number now the most recent. */
void folder_stream_write(const char *key, const FolderStream *stream);

/* DirectoryCols' widths; FALSE when there are none yet. */
BOOL folder_columns_read(int widths[FOLDER_COLUMNS]);

void folder_columns_write(const int widths[FOLDER_COLUMNS]);

void folder_streams_start(void);

#endif /* FOLDER_H */
