/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 */

#include "shell32.h"

#include "gui_gateway.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

#define ABOUT_TEXT_SIZE 128U
#define ABOUT_CAPTION_SIZE 64U
#define ABOUT_NAME_SIZE 48U

/* Append @p text to what @p out holds, cut to its size. */
static void append(char *out, uint32_t size, const char *text)
{
    uint32_t length = (uint32_t) strlen(out);

    while (*text != '\0' && length + 1 < size) {
        out[length++] = *text++;
    }
    out[length] = '\0';
}

/*
 * An about box as a message box of the system's: "About" and the program's
 * name for its title, the name and what the program adds for its text, and
 * OK (PROVISIONAL: Windows 95's is a dialog of its own, with the program's
 * icon and the system's details, and was not measured). A name with a '#'
 * gives the title before it and the first line after, as ShellAboutA reads
 * it. The answer is TRUE once the box is closed.
 */
LONG WINAPI sh32_ShellAboutA(DWORD hWnd, const char *szApp, const char *szOtherStuff, DWORD hIcon)
{
    GuiCall call;
    char name[ABOUT_NAME_SIZE];
    char other[ABOUT_TEXT_SIZE];
    char caption[ABOUT_CAPTION_SIZE];
    char text[ABOUT_TEXT_SIZE];
    LONG shown = FALSE;

    (void) hIcon;

    gui_gateway_enter(&call, GuiOpMessageBox);

    name[0] = '\0';
    other[0] = '\0';
    if (szApp != NULL && process_user_string(name, sizeof(name), szApp) != UserAccessOk) {
        name[0] = '\0';
    }
    if (szOtherStuff != NULL &&
        process_user_string(other, sizeof(other), szOtherStuff) != UserAccessOk) {
        other[0] = '\0';
    }

    const char *first_line = name;

    for (char *at = name; *at != '\0'; at++) {
        if (*at == '#') {
            *at = '\0';
            first_line = at + 1;
            break;
        }
    }

    caption[0] = '\0';
    append(caption, sizeof(caption), "About ");
    append(caption, sizeof(caption), name);
    text[0] = '\0';
    append(text, sizeof(text), first_line);
    if (other[0] != '\0') {
        append(text, sizeof(text), "\n");
        append(text, sizeof(text), other);
    }

    shown = user32_message_box(&call, hWnd, text, caption, 0) != 0 ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return shown;
}
