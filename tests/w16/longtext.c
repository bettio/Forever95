/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Texts of some thousand characters on their way to an edit box that has a
 * procedure of the program's before its own, and back: what the procedure is
 * shown and what the box and the program then have. And positions past 32767
 * in a longer text.
 */

#include "kit.h"

const char w16_name[] = "W16LONGT";

#define LENGTH 3000
#define PARENT_ID 77

static FARPROC below;
static HWND parent;
static HWND box;
static char text[LENGTH + 1];
static char back[LENGTH + 2];
static const char class_name[] = "W16LongEdit";
static int listening;

static int length_of(const char FAR *at)
{
    return at == NULL ? -1 : lstrlen(at);
}

/* The procedure before the edit box's own: how long each text is that it is shown, and whether it
 * is the program's very own. */
LRESULT FAR PASCAL __export W16LongProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    LRESULT answer;

    if (listening && msg == WM_NCCREATE) {
        const CREATESTRUCT FAR *made = (const CREATESTRUCT FAR *) lp;

        w16_dec("nccreate", length_of(made->lpszName));
        w16_dec("own", made->lpszName == (const char FAR *) text);
        w16_dec("class", made->lpszClass == (const char FAR *) class_name);
    }
    if (listening && msg == WM_SETTEXT) {
        w16_dec("settext", length_of((const char FAR *) lp));
        w16_dec("own", lp == (LPARAM) (const char FAR *) text);
    }
    if (listening && msg == WM_GETTEXT) {
        w16_dec("gettext", (int) wp);
        w16_dec("own", lp == (LPARAM) (const char FAR *) back);
    }
    if (listening && msg == EM_REPLACESEL) {
        w16_dec("replace", length_of((const char FAR *) lp));
    }
    answer = CallWindowProc(below, hwnd, msg, wp, lp);

    return answer;
}

LRESULT FAR PASCAL __export W16LongParent(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    return DefWindowProc(hwnd, msg, wp, lp);
}

static void told(void)
{
    listening = 0;
    w16_dec("has", GetWindowTextLength(box));
    w16_flush();
    SetWindowText(box, "");
}

static void started(const char *tag)
{
    w16_line(tag);
    listening = 1;
}

/* What came back: its length, and whether it is the text. */
static void read_back(int answer)
{
    int at = 0;

    listening = 0;
    while (at < answer && back[at] == text[at]) {
        at++;
    }
    w16_dec("answer", answer);
    w16_dec("same", at);
    w16_dec("end", back[answer]);
    w16_flush();
    back[0] = '\0';
}

/* Lines of eight characters, ten with their ends, so that a line begins at ten times its number. */
static void positions(void)
{
    const unsigned count = 36000U;
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, count + 1UL);
    char FAR *many = (char FAR *) GlobalLock(block);
    unsigned at;

    for (at = 0; at < count; at++) {
        many[at] = at % 10U == 8U ? '\r' : at % 10U == 9U ? '\n' : (char) ('a' + at % 26U);
    }
    many[count] = '\0';
    SendMessage(box, EM_LIMITTEXT, 0, 0L);
    SetWindowText(box, many);
    w16_line("many");
    w16_hex("length", (DWORD) SendMessage(box, WM_GETTEXTLENGTH, 0, 0L), 8);
    w16_dec("lines", (int) SendMessage(box, EM_GETLINECOUNT, 0, 0L));
    w16_hex("index", (DWORD) SendMessage(box, EM_LINEINDEX, 3590, 0L), 8);
    w16_flush();
    w16_line("chosen");
    SendMessage(box, EM_SETSEL, 1, MAKELONG(35900U, 35950U));
    w16_hex("selection", (DWORD) SendMessage(box, EM_GETSEL, 0, 0L), 8);
    SendMessage(box, EM_SETSEL, 1, MAKELONG(35900U, 0xFFFFU));
    w16_hex("rest", (DWORD) SendMessage(box, EM_GETSEL, 0, 0L), 8);
    w16_flush();
    GlobalUnlock(block);
    GlobalFree(block);
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc = {0};
    int at;

    for (at = 0; at < LENGTH; at++) {
        text[at] = (char) ('A' + at % 26);
    }
    wc.lpfnWndProc = W16LongParent;
    wc.hInstance = instance;
    wc.lpszClassName = "W16LongParent";
    RegisterClass(&wc);
    GetClassInfo(NULL, "EDIT", &wc);
    below = (FARPROC) wc.lpfnWndProc;
    wc.lpfnWndProc = W16LongProc;
    wc.hInstance = instance;
    wc.lpszClassName = class_name;
    RegisterClass(&wc);
    parent = CreateWindow("W16LongParent", "p", WS_POPUP, 0, 0, 200, 100, NULL, NULL, instance,
                          NULL);
    started("made");
    box = CreateWindow(class_name, text, WS_CHILD | ES_MULTILINE | ES_AUTOVSCROLL, 0, 0, 190, 90,
                       parent, (HMENU) PARENT_ID, instance, NULL);
    told();
    started("set");
    SetWindowText(box, text);
    told();
    started("item");
    SetDlgItemText(parent, PARENT_ID, text);
    told();
    started("sent");
    SendMessage(box, WM_SETTEXT, 0, (LPARAM) (const char FAR *) text);
    told();
    started("put");
    SendDlgItemMessage(parent, PARENT_ID, EM_REPLACESEL, 0, (LPARAM) (const char FAR *) text);
    told();
    SendMessage(box, WM_SETTEXT, 0, (LPARAM) (const char FAR *) text);
    started("get");
    read_back(GetWindowText(box, back, sizeof(back)));
    started("getitem");
    read_back(GetDlgItemText(parent, PARENT_ID, back, sizeof(back)));
    started("asked");
    read_back((int) SendMessage(box, WM_GETTEXT, sizeof(back), (LPARAM) (char FAR *) back));
    started("part");
    read_back(GetWindowText(box, back, 2000));
    positions();
    DestroyWindow(parent);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
