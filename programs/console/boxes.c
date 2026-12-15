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
 * The two boxes the window of a DOS program shows, as Windows 95's does: a
 * question before it closes a program that takes no close command, and a
 * notice at the first key typed at a program that has ended. Each is a
 * message box the window owns, titled as the window is, so the window is
 * disabled while it shows.
 *
 * The words are this program's own. They are made to fill the boxes as
 * Windows 95's fill them, in the message font: the question three
 * paragraphs in nine lines, its widest 324 pixels, the notice three lines,
 * its widest 322 with the blank it breaks at. So the boxes come out as
 * large as Windows 95's, 399 by 204 and 398 by 126.
 */
#include "view.h"

#define TITLE_SIZE 256

static const char close_question[] =
    "This program does not notice that its window is being closed.  The safe way out is its own "
    "quit or exit command.\n\n"
    "Ending it from here is like switching the computer off while it works: the files the "
    "program has open may be left incomplete, and whatever it has not saved is lost.\n\n"
    "Do you want to end this program now and lose whatever it has not saved?";

static const char ended_notice[] =
    "This MS-DOS program has ended.  Its window stays open so that you may see what it left on "
    "the screen; close it with the Close button in its corner when you are done.";

BOOL boxes_ask_close(HWND window)
{
    char title[TITLE_SIZE];

    GetWindowTextA(window, title, sizeof(title));

    return MessageBoxA(window, close_question, title,
                       MB_YESNO | MB_ICONEXCLAMATION | MB_DEFBUTTON2) == IDYES;
}

void boxes_tell_ended(HWND window)
{
    char title[TITLE_SIZE];

    GetWindowTextA(window, title, sizeof(title));
    (void) MessageBoxA(window, ended_notice, title, MB_OK | MB_ICONEXCLAMATION);
}
