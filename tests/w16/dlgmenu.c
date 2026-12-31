/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Dialogs whose templates name a menu of the module's: by its name, by its
 * number, one the module has not, and in a class of the program's own. What
 * the procedure hears up to WM_INITDIALOG, whether the menu is there by then,
 * and what the window measures beside the same dialog without a menu.
 */
#include "kit.h"

const char w16_name[] = "W16DLGMN";

#define HEARD 12

static UINT heard[HEARD];
static int heard_count;
static BOOL menu_first;
static BOOL menu_init;
static BOOL listening;

BOOL FAR PASCAL __export W16MenuProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    (void) wp;
    (void) lp;
    if (!listening) {
        return FALSE;
    }
    if (heard_count == 0) {
        menu_first = GetMenu(hwnd) != NULL;
    }
    if (heard_count < HEARD) {
        heard[heard_count++] = msg;
    }
    if (msg == WM_INITDIALOG) {
        menu_init = GetMenu(hwnd) != NULL;
        listening = FALSE;
    }

    return msg == WM_INITDIALOG;
}

LRESULT FAR PASCAL __export W16MenuClass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    return DefDlgProc(hwnd, msg, wp, lp);
}

static void measure(HWND hwnd, RECT *window, RECT *client, RECT *button)
{
    GetWindowRect(hwnd, window);
    GetClientRect(hwnd, client);
    GetWindowRect(GetDlgItem(hwnd, 5), button);
    ScreenToClient(hwnd, (LPPOINT) &button->left);
}

/* The dialog @p name, beside the one named @p plain, which is alike but has no menu. */
static void dialog(HINSTANCE instance, const char *name, const char *plain)
{
    HWND without = CreateDialog(instance, plain, NULL, NULL);
    RECT window, client, button, window0, client0, button0;
    HWND hwnd;
    int at;

    heard_count = 0;
    menu_first = menu_init = FALSE;
    listening = TRUE;
    hwnd = CreateDialog(instance, name, NULL, W16MenuProc);
    listening = FALSE;
    w16_line(name);
    w16_dec("made", hwnd != NULL);
    for (at = 0; at < heard_count; at++) {
        w16_hex("heard", heard[at], 4);
    }
    w16_dec("first", menu_first);
    w16_dec("init", menu_init);
    w16_dec("items", GetMenuItemCount(GetMenu(hwnd)));
    w16_flush();
    measure(hwnd, &window, &client, &button);
    measure(without, &window0, &client0, &button0);
    w16_line("size");
    w16_dec("wide", window.right - window.left == window0.right - window0.left);
    w16_dec("client", client.right == client0.right && client.bottom == client0.bottom);
    w16_dec("taller",
            (window.bottom - window.top) - (window0.bottom - window0.top));
    w16_dec("bar", GetSystemMetrics(SM_CYMENU));
    w16_dec("place", window.left == window0.left && window.top == window0.top);
    w16_dec("button", button.left == button0.left && button.top == button0.top);
    w16_flush();
    DestroyWindow(hwnd);
    DestroyWindow(without);
}

int w16_main(void)
{
    HINSTANCE instance = GetModuleHandle(w16_name);
    WNDCLASS wc;

    wc.style = 0;
    wc.lpfnWndProc = W16MenuClass;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = DLGWINDOWEXTRA;
    wc.hInstance = instance;
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = COLOR_WINDOW + 1;
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16MenuDialog";
    w16_line("class");
    w16_dec("made", RegisterClass(&wc) != 0);
    w16_flush();
    dialog(instance, "ByName", "Plain");
    dialog(instance, "ByNumber", "Small");
    dialog(instance, "Missing", "Plain");
    dialog(instance, "OwnClass", "Plain");
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
