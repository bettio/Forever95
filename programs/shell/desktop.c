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
 * The desktop, made of Explorer's windows as run 9's SHOTSD found them
 * (SD:8-30, ADR-220): Progman over the whole screen at the bottom of the
 * stack, 0x96000000 and a tool window; SHELLDLL_DefView inside it over the
 * work area, and the SysListView32 numbered 1 that fills the view, holding
 * My Computer and the Recycle Bin. The desktop is the shell's (RegisterShellHook
 * type 2): the window system leaves it where it is as it is activated, and
 * asks it to take the activation when a program ends holding it. A right
 * press shows the item's menu or the background's, as SHOTSD read them
 * (SD:152-162, 194-201; SD2:35-44), the rows nothing here does yet grayed.
 */

#include "shell.h"

#include "views.h"

#define DESKTOP_STYLE 0x96000000UL
#define DESKTOP_EX_STYLE 0x00000080UL
#define VIEW_STYLE 0x56010000UL
#define LIST_STYLE 0x52002A40UL
#define LIST_ID 1

#define WM_WINDOWPOSCHANGING 0x0046U
#define WM_ACTIVATE 0x0006U
#define WA_INACTIVE 0
#define TPM_RIGHTBUTTON 0x0002U
/* Grayed as Explorer grays the desktop's rows: MF_GRAYED alone (st=0x1, SD:199; SD2:38-39). */
#define ROW_UNBUILT (MF_STRING | MF_GRAYED)

/* The context menus' commands. */
enum
{
    MENU_OPEN = 1,
    MENU_UNBUILT,
    MENU_ARRANGE_BY_NAME,
    MENU_ARRANGE_BY_TYPE,
    MENU_ARRANGE_BY_SIZE,
    MENU_ARRANGE_BY_DATE,
    MENU_LINE_UP
};
#define HWND_BOTTOM ((HWND) 1)

/* The desktop's items, in their order (SD:27-30). */
enum
{
    DESKTOP_COMPUTER,
    DESKTOP_BIN
};

/* WINDOWPOS, as WM_WINDOWPOSCHANGING points at it. */
typedef struct
{
    HWND hwnd;
    HWND hwndInsertAfter;
    int x;
    int y;
    int cx;
    int cy;
    UINT flags;
} DESKTOP_WINDOWPOS;

static HWND desktop;
static HWND view;
static HWND list;
static UINT activate_shell;

/* My Computer opens our file browser until folder windows are built; the bin opens nothing yet. */
static void open_item(int item)
{
    if (listview_data(list, item) == DESKTOP_COMPUTER) {
        WinExec("FILES.EXE", SW_SHOWNORMAL);
    }
}

/*
 * An item's menu (SD:152-162, 194-201), Open the default: My Computer's
 * opens the file browser; everything else, the Recycle Bin's Open among it,
 * waits for the folder windows and is grayed.
 */
static HMENU item_menu(int item)
{
    HMENU menu = CreatePopupMenu();

    if (listview_data(list, item) == DESKTOP_COMPUTER) {
        AppendMenuA(menu, MF_STRING, MENU_OPEN, "&Open");
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "&Explore");
        AppendMenuA(menu, MF_SEPARATOR, 0, 0);
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "Map &Network Drive...");
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "&Disconnect Network Drive...");
        AppendMenuA(menu, MF_SEPARATOR, 0, 0);
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "Create &Shortcut");
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "Rena&me");
    } else {
        AppendMenuA(menu, ROW_UNBUILT, MENU_OPEN, "&Open");
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "&Explore");
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "Empty Recycle &Bin");
        AppendMenuA(menu, MF_SEPARATOR, 0, 0);
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "Create &Shortcut");
    }
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "P&roperties");
    SetMenuDefaultItem(menu, MENU_OPEN, FALSE);

    return menu;
}

/*
 * The background's menu (SD2:35-44): the arrangements, which with the two
 * items in their places have nothing to move, and the rest grayed.
 */
static HMENU background_menu(void)
{
    HMENU menu = CreatePopupMenu();
    HMENU arrange = CreatePopupMenu();

    AppendMenuA(arrange, MF_STRING, MENU_ARRANGE_BY_NAME, "by &Name");
    AppendMenuA(arrange, MF_STRING, MENU_ARRANGE_BY_TYPE, "by &Type");
    AppendMenuA(arrange, MF_STRING, MENU_ARRANGE_BY_SIZE, "by Si&ze");
    AppendMenuA(arrange, MF_STRING, MENU_ARRANGE_BY_DATE, "by &Date");
    AppendMenuA(arrange, MF_SEPARATOR, 0, 0);
    AppendMenuA(arrange, ROW_UNBUILT, MENU_UNBUILT, "&Auto Arrange");
    AppendMenuA(menu, MF_POPUP, (UINT) arrange, "Arrange &Icons");
    AppendMenuA(menu, MF_STRING, MENU_LINE_UP, "Lin&e up Icons");
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "&Paste");
    AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "Paste &Shortcut");
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "Ne&w");
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "P&roperties");

    return menu;
}

/*
 * At the pointer, kept on the screen by the menu itself (SD:124). The list
 * has already chosen the item under the press, or cleared the choice on the
 * background (SD:188-192; SD2:29-33).
 */
static void context_menu(void)
{
    POINT pointer;
    POINT inside;
    HMENU menu;
    int item;
    UINT chosen;

    GetCursorPos(&pointer);
    inside = pointer;
    ScreenToClient(list, &inside);
    item = listview_hit(list, inside.x, inside.y);
    menu = item >= 0 ? item_menu(item) : background_menu();
    chosen = (UINT) TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD,
                                   pointer.x, pointer.y, 0, view, 0);
    DestroyMenu(menu);
    if (chosen == MENU_OPEN && item >= 0) {
        open_item(item);
    }
}

static LRESULT WINAPI view_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NOTIFY) {
        const NMHDR *header = (const NMHDR *) lparam;

        if (header->hwndFrom == list && (header->code == NM_DBLCLK || header->code == NM_RETURN)) {
            open_item(listview_focused(list));
        } else if (header->hwndFrom == list && header->code == NM_RCLICK) {
            context_menu();
        }
        return 0;
    }
    if (message == WM_SETFOCUS) {
        SetFocus(list);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static LRESULT WINAPI desktop_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    /* Explorer's desktop keeps itself over the whole screen, and leaves its place alone. */
    if (message == WM_WINDOWPOSCHANGING) {
        DESKTOP_WINDOWPOS *position = (DESKTOP_WINDOWPOS *) lparam;

        position->x = 0;
        position->y = 0;
        position->cx = SHELL_SCREEN_WIDTH;
        position->cy = SHELL_SCREEN_HEIGHT;
        return 0;
    }
    if (message == WM_SETFOCUS) {
        SetFocus(list);
        return 0;
    }
    if (message == WM_ACTIVATE && LOWORD(wparam) != WA_INACTIVE) {
        shell_tray_none_active();
    }
    if (activate_shell != 0 && message == activate_shell) {
        SetForegroundWindow(hwnd);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static BOOL register_class(HINSTANCE instance, const char *name, WNDPROC procedure)
{
    WNDCLASSA window_class;
    char *fill = (char *) &window_class;

    for (unsigned index = 0; index < sizeof(window_class); index++) {
        fill[index] = 0;
    }
    window_class.lpfnWndProc = procedure;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorA(0, IDC_ARROW);
    window_class.lpszClassName = name;

    return RegisterClassA(&window_class) != 0;
}

/* The list's view lies over the work area, under the taskbar (SD:20-22). */
void shell_desktop_fit(const RECT *work)
{
    if (view != 0) {
        MoveWindow(view, work->left, work->top, work->right - work->left,
                   work->bottom - work->top, TRUE);
        MoveWindow(list, 0, 0, work->right - work->left, work->bottom - work->top, TRUE);
    }
}

BOOL shell_desktop_make(HINSTANCE instance, const RECT *work)
{
    /* LV_ITEM: mask, iItem, iSubItem, state, stateMask. */
    DWORD focus[5] = {0, 0, 0, LVIS_FOCUSED, LVIS_FOCUSED};

    if (!views_register(instance) || !register_class(instance, "Progman", desktop_procedure) ||
        !register_class(instance, "SHELLDLL_DefView", view_procedure)) {
        return FALSE;
    }

    activate_shell = RegisterWindowMessageA("ACTIVATESHELLWINDOW");
    /* Made hidden and shown without the activation, which ends as the measured 0x96000000. */
    desktop = CreateWindowExA(DESKTOP_EX_STYLE, "Progman", "Program Manager",
                              DESKTOP_STYLE & ~0x10000000UL, 0, 0, SHELL_SCREEN_WIDTH,
                              SHELL_SCREEN_HEIGHT, 0, 0, instance, 0);
    if (desktop == 0) {
        return FALSE;
    }
    view = CreateWindowExA(0, "SHELLDLL_DefView", "", VIEW_STYLE, work->left, work->top,
                           work->right - work->left, work->bottom - work->top, desktop, 0,
                           instance, 0);
    list = CreateWindowExA(0, "SysListView32", "", LIST_STYLE, 0, 0, work->right - work->left,
                           work->bottom - work->top, view, (HMENU) LIST_ID, instance, 0);
    if (view == 0 || list == 0) {
        return FALSE;
    }

    listview_add(list, "My Computer", LoadIconA(instance, MAKEINTRESOURCEA(SHELL_ICON_COMPUTER)),
                 DESKTOP_COMPUTER);
    listview_add(list, "Recycle Bin", LoadIconA(instance, MAKEINTRESOURCEA(SHELL_ICON_BIN)),
                 DESKTOP_BIN);
    /* At rest My Computer has the focus, not the selection (SD:27). */
    SendMessageA(list, LVM_SETITEMSTATE, 0, (LPARAM) focus);

    RegisterShellHook(desktop, 2);
    SetWindowPos(desktop, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
    ShowWindow(desktop, SW_SHOWNOACTIVATE);
    UpdateWindow(desktop);

    return TRUE;
}

HWND shell_desktop(void)
{
    return desktop;
}
