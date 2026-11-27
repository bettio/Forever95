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

/* My Computer's and the Recycle Bin's names among folders. */
#define FOLDER_DRIVES "::DRIVES"
#define FOLDER_BIN "::BITBUCKET"

/* A folder to open: by its key, as asked, with the show command; made is set once its window is. */
typedef struct
{
    char key[MAX_PATH];
    char path[MAX_PATH];
    int show;
    HANDLE made;
} FolderOpen;

/* The windows' class, CabinetWClass. */
BOOL folder_window_register(HINSTANCE instance);

/* The window, made and shown on the calling thread; 0 when it could not be. */
HWND folder_window_make(HINSTANCE instance, const FolderOpen *open);

/* The window's thread's messages, until it is closed. */
void folder_window_loop(HWND window);

/* What a folder window's SHELLDLL_DefView hears, the desktop's procedure handing it over. */
LRESULT folder_view_message(HWND view, UINT message, WPARAM wparam, LPARAM lparam);

#endif /* FOLDER_H */
