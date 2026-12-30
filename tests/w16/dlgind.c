/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Dialogs from a template in memory: modeless ones with and without a
 * parameter, a modal one, and what a template of nonsense answers.
 */
#include "kit.h"

const char w16_name[] = "W16DLGIN";

static LPARAM given;
static int initialized;

BOOL FAR PASCAL __export W16MemoryBox(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    (void) wp;
    if (msg != WM_INITDIALOG) {
        return FALSE;
    }
    initialized++;
    given = lp;
    if (GetProp(hwnd, "never") == NULL && GetDlgItem(hwnd, 101) != NULL) {
        EndDialog(hwnd, 42);
    }

    return TRUE;
}

/* A dialog of one label of the number @p id at @p at. */
static void lay(LPBYTE at, int id)
{
    static const BYTE box[] = {0, 0, 0, 0x80, 1, 10, 0, 10, 0, 60, 0,    40,   0,   0,   0,   'b',
                               0, 5, 0, 5,    0, 20, 0, 8,  0, 0,  0,    0,    0,   0,   0x50, 0x82,
                               'o', 'n', 'e', 0, 0};
    int index;

    for (index = 0; index < sizeof(box); index++) {
        at[index] = box[index];
    }
    at[25] = (BYTE) id;
}

static void told(const char *tag, HWND hwnd)
{
    char text[12];

    text[0] = 0;
    w16_line(tag);
    w16_dec("made", hwnd != NULL);
    if (hwnd != NULL) {
        GetDlgItemText(hwnd, 100, text, sizeof(text));
        w16_text("label", text);
        w16_dec("instance", GetWindowWord(hwnd, GWW_HINSTANCE) == w16_init[5]);
        DestroyWindow(hwnd);
    }
    w16_dec("initialized", initialized);
    w16_hex("given", given, 8);
    w16_flush();
    initialized = 0;
    given = 0;
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 64);
    LPBYTE at = GlobalLock(block);
    static BYTE near_by[80];

    lay(at, 100);
    told("plain", CreateDialogIndirect(instance, at, NULL, (DLGPROC) W16MemoryBox));
    told("param", CreateDialogIndirectParam(instance, at, NULL, (DLGPROC) W16MemoryBox,
                                            0x12345678L));
    lay(near_by + 7, 100);
    told("within", CreateDialogIndirect(instance, near_by + 7, NULL, (DLGPROC) W16MemoryBox));
    lay(at, 101);
    GlobalUnlock(block);
    w16_line("modal");
    w16_dec("answer", DialogBoxIndirect(instance, block, NULL, (DLGPROC) W16MemoryBox));
    w16_dec("initialized", initialized);
    w16_flush();
    GlobalFree(block);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
