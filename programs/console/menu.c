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
 * The console window's system menu, as Windows 95's (K03): Close shows no
 * accelerator, and after it come Edit, which opens Mark, Copy, Paste and
 * Scroll, Toolbar, checked while the toolbar shows, a separator and
 * Properties. Edit's items are grayed, since nothing here marks, copies,
 * pastes or scrolls yet, and Properties opens nothing (PROVISIONAL).
 */

#include "view.h"

void menu_extend(HWND window)
{
    HMENU system = GetSystemMenu(window, FALSE);
    HMENU edit = CreatePopupMenu();

    ModifyMenuA(system, SC_CLOSE, MF_BYCOMMAND | MF_STRING, SC_CLOSE, "&Close");
    AppendMenuA(edit, MF_GRAYED, VIEW_COMMAND_MARK, "Mar&k");
    AppendMenuA(edit, MF_GRAYED, VIEW_COMMAND_COPY, "Cop&y\tEnter");
    AppendMenuA(edit, MF_GRAYED, VIEW_COMMAND_PASTE, "&Paste");
    AppendMenuA(edit, MF_GRAYED, VIEW_COMMAND_SCROLL, "Scro&ll");
    AppendMenuA(system, MF_POPUP, (UINT) edit, "&Edit");
    AppendMenuA(system, MF_CHECKED, VIEW_COMMAND_TOOLBAR, "&Toolbar");
    AppendMenuA(system, MF_SEPARATOR, 0, 0);
    AppendMenuA(system, MF_STRING, VIEW_COMMAND_PROPERTIES, "&Properties");
}
