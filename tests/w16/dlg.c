/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A 16-bit dialog from its template, after W1's Q101DLG: the messages its
 * procedure and a custom control get as it is made, in order; its
 * controls, its focus and Tab through IsDialogMessage; an SS_ICON static's
 * icon from the program's own resources; the dialog items' calls, a list's
 * message through SendDlgItemMessage; DWL_DLGPROC on a dialog, and index 4
 * of a plain window as data; a procedure answering FALSE with junk in DX,
 * which is not "handled"; and a modal dialog ended with its result.
 * Windows 95 gives a 3.10 program's dialog a bold font and units of 7x13,
 * where W1 measured its places; ours are the 4.0 look's.
 */
#include "kit.h"

const char w16_name[] = "W16DLG";

extern BOOL FAR PASCAL W16JunkFalse(void);

static int phase;
static int asked;
static HWND custom_hwnd;

LRESULT FAR PASCAL __export W16Custom(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_NCCREATE || msg == WM_CREATE) {
        CREATESTRUCT FAR *cs = (CREATESTRUCT FAR *) lp;

        w16_line("custom");
        w16_hex("msg", msg, 4);
        w16_dec("hinst_is_task", cs->hInstance == (HINSTANCE) w16_init[5]);
        w16_dec("hmenu", (WORD) cs->hMenu);
        w16_hex("style", cs->style, 8);
        w16_flush();
        custom_hwnd = hwnd;
    }
    if (msg == WM_GETDLGCODE && phase == 0 && !asked) {
        asked = 1;
        w16_line("custom_getdlgcode");
        w16_flush();
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

BOOL FAR PASCAL __export W16DlgProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_SETFONT) {
        w16_line("setfont");
        w16_dec("font", wp != 0);
        w16_hex("redraw", LOWORD(lp), 4);
        w16_flush();
    }
    if (msg == WM_INITDIALOG) {
        w16_line("initdialog");
        w16_dec("focus_is_edit", (HWND) wp == GetDlgItem(hdlg, 102));
        w16_hex("lp", lp, 8);
        w16_flush();
        return TRUE;
    }
    if (msg == WM_USER + 7) {
        return W16JunkFalse();
    }
    return FALSE;
}

BOOL FAR PASCAL __export W16ModalProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void) wp;
    (void) lp;
    if (msg == WM_INITDIALOG) {
        EndDialog(hdlg, 42);
        return TRUE;
    }
    return FALSE;
}

static void controls(HWND hdlg)
{
    static const int ids[] = {101, 102, 103, 104, 105, 106, 107, IDOK};
    static char cls[40];
    int i;

    for (i = 0; i < sizeof(ids) / sizeof(ids[0]); i++) {
        HWND h = GetDlgItem(hdlg, ids[i]);

        GetClassName(h, cls, sizeof(cls));
        w16_line("control");
        w16_dec("id", ids[i]);
        w16_dec("ctrl_id", GetDlgCtrlID(h));
        w16_text("class", cls);
        w16_hex("style", GetWindowLong(h, GWL_STYLE), 8);
        w16_flush();
    }
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    static char text[16];
    WNDCLASS wc;
    HWND hdlg;
    HWND f;
    RECT rc;
    MSG m;
    DWORD start;
    BOOL ok;

    wc.style = 0;
    wc.lpfnWndProc = W16Custom;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 8;
    wc.hInstance = instance;
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = NULL;
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16CUSTOM";
    RegisterClass(&wc);
    w16_line("base");
    w16_hex("units", GetDialogBaseUnits(), 8);
    w16_flush();

    hdlg = CreateDialogParam(instance, "W16DLG", NULL, (DLGPROC) W16DlgProc, 0x1234ABCDL);
    w16_line("created");
    w16_dec("dialog", hdlg != NULL);
    w16_flush();
    controls(hdlg);

    f = GetFocus();
    w16_line("focus");
    w16_dec("id", f != NULL ? GetDlgCtrlID(f) : -1);
    w16_flush();
    phase = 1;
    PostMessage(f != NULL ? f : hdlg, WM_KEYDOWN, VK_TAB, 0x000F0001L);
    PostMessage(f != NULL ? f : hdlg, WM_KEYUP, VK_TAB, 0xC00F0001L);
    start = GetTickCount();
    while (GetTickCount() - start < 500) {
        while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
            if (!IsDialogMessage(hdlg, &m)) {
                TranslateMessage(&m);
                DispatchMessage(&m);
            }
        }
    }
    f = GetFocus();
    w16_line("after_tab");
    w16_dec("id", f != NULL ? GetDlgCtrlID(f) : -1);
    w16_dec("next_of_edit", GetDlgCtrlID(GetNextDlgTabItem(hdlg, GetDlgItem(hdlg, 102), FALSE)));
    w16_flush();

    w16_line("items");
    w16_dec("icon", SendDlgItemMessage(hdlg, 107, STM_GETICON, 0, 0L) != 0);
    SetDlgItemInt(hdlg, 102, (UINT) -5, TRUE);
    GetDlgItemText(hdlg, 102, text, sizeof(text));
    w16_text("int_text", text);
    w16_dec("int", (int) GetDlgItemInt(hdlg, 102, &ok, TRUE));
    w16_dec("translated", ok);
    SetDlgItemText(hdlg, 102, "70000");
    w16_dec("too_big", (int) GetDlgItemInt(hdlg, 102, &ok, TRUE));
    w16_dec("too_big_translated", ok);
    w16_flush();
    w16_line("items_more");
    CheckDlgButton(hdlg, 106, 1);
    w16_dec("checked", IsDlgButtonChecked(hdlg, 106));
    w16_dec("added", (int) SendDlgItemMessage(hdlg, 104, LB_ADDSTRING, 0, (LPARAM) (LPSTR) "one"));
    w16_dec("count", (int) SendDlgItemMessage(hdlg, 104, LB_GETCOUNT, 0, 0L));
    rc.left = 0;
    rc.top = 0;
    rc.right = 4;
    rc.bottom = 8;
    MapDialogRect(hdlg, &rc);
    w16_dec("unit_x", rc.right);
    w16_dec("unit_y", rc.bottom);
    w16_flush();

    w16_line("procs");
    w16_dec("dlgproc_is_ours", GetWindowLong(hdlg, DWL_DLGPROC) == (LONG) (DLGPROC) W16DlgProc);
    SetWindowLong(hdlg, DWL_MSGRESULT, 0x1234L);
    w16_hex("junk_dx_unhandled", SendMessage(hdlg, WM_USER + 7, 0, 0L), 8);
    SetWindowLong(custom_hwnd, 4, 0x11112222L);
    w16_hex("plain_index4", GetWindowLong(custom_hwnd, 4), 8);
    w16_flush();

    DestroyWindow(hdlg);
    w16_line("modal");
    w16_dec("result", DialogBoxParam(instance, "W16MODAL", NULL, (DLGPROC) W16ModalProc, 0L));
    w16_flush();
    return 16;
}
