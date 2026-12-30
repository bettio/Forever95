/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Controls numbered from 8000h up, which 16-bit code takes for negative or
 * not as it likes: made by CreateWindow and by a dialog's template, found and
 * used by every call that takes a number.
 */
#include "kit.h"

const char w16_name[] = "W16HIGHI";

static BYTE box[] = {
    0,    0, 0, 0x80, 2, 10, 0, 10, 0, 80, 0, 60, 0, 0, 0, 0, /* two items */
    5,    0, 5, 0,    40, 0, 12, 0, 0x01, 0x80, 3, 0, 0, 0x50, 0x80, 'o', 'n', 'e', 0, 0, /* 8001h */
    5,    0, 20, 0,   40, 0, 12, 0, 0xFF, 0xFF, 0, 0, 0, 0x50, 0x82, 't', 'w', 'o', 0, 0, /* FFFFh */
};

static void item(HWND parent, int id)
{
    HWND hwnd = GetDlgItem(parent, id);
    char text[12];

    w16_hex("id", (WORD) id, 4);
    w16_dec("found", hwnd != NULL);
    w16_hex("told", hwnd != NULL ? (WORD) GetDlgCtrlID(hwnd) : 0, 4);
    text[0] = 0;
    GetDlgItemText(parent, id, text, sizeof(text));
    w16_text("text", text);
}

static void used(HWND parent, int id)
{
    BOOL right;
    char text[12];

    w16_line("used");
    w16_hex("id", (WORD) id, 4);
    SetDlgItemInt(parent, id, 1234, TRUE);
    w16_dec("int", GetDlgItemInt(parent, id, &right, TRUE));
    w16_dec("right", right);
    SetDlgItemText(parent, id, "new");
    w16_dec("length", (int) SendDlgItemMessage(parent, id, WM_GETTEXTLENGTH, 0, 0L));
    GetWindowText(GetDlgItem(parent, id), text, sizeof(text));
    w16_text("text", text);
    w16_flush();
}

BOOL FAR PASCAL __export W16HighBox(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    (void) wp;
    (void) lp;
    if (msg != WM_INITDIALOG) {
        return FALSE;
    }
    w16_line("dialog");
    item(hwnd, (int) 0x8001);
    item(hwnd, -1);
    w16_flush();
    CheckDlgButton(hwnd, (int) 0x8001, 1);
    w16_line("checked");
    w16_dec("is", IsDlgButtonChecked(hwnd, (int) 0x8001));
    w16_flush();
    EndDialog(hwnd, 1);

    return TRUE;
}

static HWND radio(HWND parent, int id)
{
    return CreateWindow("BUTTON", "", WS_CHILD | BS_RADIOBUTTON, 0, 0, 10, 10, parent, (HMENU) id,
                        (HINSTANCE) w16_init[5], NULL);
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    HWND parent = CreateWindow("STATIC", "", WS_POPUP, 0, 0, 100, 100, NULL, NULL, instance, NULL);
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, sizeof(box));
    LPBYTE at = GlobalLock(block);
    HWND child;
    int index;

    child = CreateWindow("EDIT", "first", WS_CHILD, 0, 0, 50, 20, parent, (HMENU) 0x8000, instance,
                         NULL);
    CreateWindow("EDIT", "last", WS_CHILD, 0, 20, 50, 20, parent, (HMENU) 0xFFFF, instance, NULL);
    w16_line("windows");
    item(parent, (int) 0x8000);
    item(parent, -1);
    w16_flush();
    used(parent, (int) 0x8000);
    used(parent, -1);
    w16_line("word");
    w16_hex("was", SetWindowWord(child, GWW_ID, 0x9000), 4);
    w16_hex("is", GetWindowWord(child, GWW_ID), 4);
    w16_dec("found", GetDlgItem(parent, (int) 0x9000) == child);
    w16_flush();
    for (index = 0; index < 3; index++) {
        radio(parent, (int) (0xA000 + index));
    }
    CheckRadioButton(parent, (int) 0xA000, (int) 0xA002, (int) 0xA001);
    w16_line("radio");
    for (index = 0; index < 3; index++) {
        w16_dec("is", IsDlgButtonChecked(parent, (int) (0xA000 + index)));
    }
    w16_flush();
    for (index = 0; index < sizeof(box); index++) {
        at[index] = box[index];
    }
    GlobalUnlock(block);
    DialogBoxIndirectParam(instance, block, NULL, (DLGPROC) W16HighBox, 0L);
    GlobalFree(block);
    DestroyWindow(parent);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
