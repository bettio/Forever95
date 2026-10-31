/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "libk.h"
#include "user32_internal.h"

/*
 * There is no clipboard yet (PROVISIONAL): it opens and closes, and it is
 * always empty, so a program grays its Paste and finds nothing to paste.
 */
BOOL WINAPI u32_OpenClipboard(DWORD hWndNewOwner)
{
    (void) hWndNewOwner;

    return TRUE;
}

BOOL WINAPI u32_CloseClipboard(void)
{
    return TRUE;
}

BOOL WINAPI u32_IsClipboardFormatAvailable(DWORD format)
{
    (void) format;

    return FALSE;
}

DWORD WINAPI u32_GetClipboardData(DWORD uFormat)
{
    (void) uFormat;

    return 0;
}

/*
 * The text an edit box cuts or copies, which it pastes back: the clipboard's
 * CF_TEXT as far as the boxes are concerned, until the clipboard calls are
 * real (NP4) and see it too. It lives in the kernel image, so a program that
 * copies and ends leaves no memory taken behind it.
 */
#define CLIPBOARD_TEXT_SIZE 0x10000U

static char clipboard_text[CLIPBOARD_TEXT_SIZE];
static uint32_t clipboard_length;
static bool clipboard_holds_text;

void user32_clipboard_put_text(const char *bytes, uint32_t length)
{
    if (length > CLIPBOARD_TEXT_SIZE) {
        length = CLIPBOARD_TEXT_SIZE;
    }
    memcpy(clipboard_text, bytes, length);
    clipboard_length = length;
    clipboard_holds_text = true;
}

const char *user32_clipboard_text(uint32_t *length_out)
{
    *length_out = clipboard_holds_text ? clipboard_length : 0;

    return clipboard_holds_text ? clipboard_text : NULL;
}
