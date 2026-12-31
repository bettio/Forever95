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
 * The taskbar, made of Explorer's windows as run 9's SHOTSD and Q85TRAY found
 * them (SD:10-19; 85T:18-60; ADR-220): Shell_TrayWnd at -2,452 to 642,482, a
 * topmost tool window with a sizing frame, 0x96840000 / 0x188; in it the Start
 * button (304, BS_BITMAP), the task band MSTaskSwWClass with its
 * SysTabControl32 of owner-drawn buttons, and TrayNotifyWnd (303) holding the
 * clock. The buttons come from the window system's notices to the task list
 * (RegisterShellHook type 3, ADR-216); nothing is polled. A right press on
 * the band's or the tray's free space opens the band's menu (SA3:44-50,
 * 88-96): the arrangements, Minimize All Windows and its undoing, and
 * Properties, grayed until Taskbar Properties is built. A pointer resting
 * on the Start button, a button or the clock brings up a tooltip: "Click
 * here to begin", the window's whole title, the long date (SA2:7, 38, 70).
 */

#include "shell.h"

#include "views.h"

#define TRAY_STYLE 0x96840000UL
#define TRAY_EX_STYLE 0x00000188UL
/* The bar reaches two pixels past the screen's sides and bottom. */
#define TRAY_LEFT (-2)
#define TRAY_OVERHANG 4
#define TRAY_HEIGHT 30
/* The bar's width the band's and the notification area's places below are for. */
#define TRAY_LAID_WIDTH 644
#define START_ID 304
#define NOTIFY_ID 303
#define TABS_ID 1
#define START_STYLE 0x54080D80UL
#define BAND_STYLE 0x52000000UL
#define TABS_STYLE 0x5400A700UL
#define NOTIFY_STYLE 0x56000000UL
#define NOTIFY_EX_STYLE 0x00020000UL
#define CLOCK_STYLE 0x54000000UL

/* In the tray's client, which starts at 2,456 on the screen. */
#define START_X 0
#define START_WIDTH 54
#define BAND_X 58
#define BAND_WIDTH 511
#define NOTIFY_X 573
#define NOTIFY_WIDTH 63
#define ROW_HEIGHT 22
/* The clock a pixel inside the notification area's edge, 61x20 (SD:18-19: 577,458 to 638,478). */
#define CLOCK_INSET 1
#define CLOCK_WIDTH (NOTIFY_WIDTH - 2)
#define CLOCK_HEIGHT (ROW_HEIGHT - 2)
/* The icons' top in the notification area's window: what a tip of theirs sits on (95I, tip). */
#define NOTIFY_ICONS_TOP 3
#define CLASS_DOUBLE_CLICKS 0x0008U
/* The Start button's picture: the 16x16 logo, and the word 19 pixels in (pix D01). */
#define START_PICTURE_WIDTH 45
#define START_PICTURE_HEIGHT 16
#define START_WORD_X 18

#define WM_CREATE 0x0001U
#define BN_CLICKED 0
#define BM_SETIMAGE 0x00F7U
#define BM_SETSTATE 0x00F3U
#define IMAGE_BITMAP 0
#define CLOCK_TIMER 1
#define CLOCK_MS 1000U
#define WM_POPUPSYSTEMMENU 0x0313U
#define WM_MENUCHAR 0x0120U
#define HSHELL_WINDOWCREATED 1
#define HSHELL_WINDOWDESTROYED 2
#define HSHELL_WINDOWACTIVATED 4
#define HSHELL_REDRAW 6
#define HSHELL_TASKMAN 7
/* HSHELL_WINDOWACTIVATED for a window over the whole screen. */
#define HSHELL_FULL_SCREEN_ACTIVATED 0x8004
/* The logo on the Start button, and a button's frame. */
#define LOGO_SIZE 16
#define BUTTON_FRAME 2
#define WM_ACTIVATE 0x0006U
#define WA_INACTIVE 0
#define WM_MOUSEACTIVATE_ID 0x0021U
#define HTCLIENT_AREA 1
#define MA_NOACTIVATE_ID 3
#define WM_RBUTTONUP 0x0205U
#define GWL_STYLE (-16)
#define WS_CAPTION 0x00C00000UL
#define WS_MINIMIZEBOX 0x00020000UL
#define SW_SHOWMINNOACTIVE 7
#define MF_DISABLED 0x0002U
#define TPM_RIGHTBUTTON 0x0002U
#define TASKS_MAX 64
#define WM_SETCURSOR 0x0020U
#define WM_TIMER_ID 0x0113U
#define WM_LBUTTONDOWN_ID 0x0201U
#define WM_RBUTTONDOWN_ID 0x0204U
#define TIP_TIMER 2
#define TIP_POLL_MS 100U
/* Shown once the pointer has rested the double-click time, gone ten times that later (PROVISIONAL).
 */
#define TIP_GONE_TIMES 11U
#define TIP_TEXT 128
#define LOCALE_USER_DEFAULT 0x0400UL
#define DATE_LONGDATE 0x00000002UL
#define START_TIP "Click here to begin"

/* What a tooltip is about. */
enum
{
    TOOL_NONE,
    TOOL_START,
    TOOL_BUTTON,
    TOOL_ICON,
    TOOL_CLOCK
};

/* The band's menu's commands. */
enum
{
    BAND_ADJUST_DATE_TIME = 1,
    BAND_CASCADE,
    BAND_TILE_HORIZONTALLY,
    BAND_TILE_VERTICALLY,
    BAND_MINIMIZE_ALL,
    BAND_UNDO_MINIMIZE_ALL,
    BAND_PROPERTIES
};

static Shell *tray_shell;
static HWND tray;
/* The notification area's icons, which widen it. */
static HWND start;
static HWND band;
static HWND tabs;
static HWND notify_area;
static HWND clock;
static UINT shellhook;
static HGDIOBJ start_picture;
/* The windows Minimize All Windows minimized, top first, while it can be undone. */
static HWND minimized_all[TASKS_MAX];
static int minimized_all_count;
static BOOL undo_ready;
/* Whether a window over the whole screen has the taskbar under it. */
static BOOL lowered;
static HWND tip;
static int tip_tool;
static int tip_button;
static DWORD tip_since;
static BOOL tip_shown;
/* Shown and gone, or put away by a press: not again until the pointer moves to another tool. */
static BOOL tip_done;

static int text_length(const char *text)
{
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

/* The tab of a window, or -1. */
static int tab_of(HWND window)
{
    int count = (int) SendMessageA(tabs, TCM_GETITEMCOUNT, 0, 0);

    for (int index = 0; index < count; index++) {
        TC_ITEM item;

        item.mask = TCIF_PARAM;
        item.lParam = 0;
        SendMessageA(tabs, TCM_GETITEMA, (WPARAM) index, (LPARAM) &item);
        if ((HWND) item.lParam == window) {
            return index;
        }
    }

    return -1;
}

/* The band's buttons fill it, as wide as it is (95I), or take no room at all with none (SD:15). */
static void fit_tabs(void)
{
    int count = (int) SendMessageA(tabs, TCM_GETITEMCOUNT, 0, 0);
    RECT room;

    GetClientRect(band, &room);
    MoveWindow(tabs, 0, 0, count > 0 ? room.right : 0, count > 0 ? room.bottom : 0, TRUE);
}

/* A frame that can be put away: it is what the window of a program for Windows 3.x needs. */
static BOOL framed(HWND window)
{
    DWORD style = (DWORD) GetWindowLongA(window, GWL_STYLE);

    return (style & WS_CAPTION) != 0 && (style & (WS_SYSMENU | WS_MINIMIZEBOX)) != 0;
}

static BOOL made_before_95(HWND window)
{
    DWORD process = 0;

    GetWindowThreadProcessId(window, &process);

    return GetProcessVersion(process) < 0x00040000UL;
}

/*
 * Whether a window that was there before the taskbar has a button: when it is
 * owned by nobody and no tool window (85T, SA), with a title or none, as
 * Paint's View Bitmap (SHOTSPA8, PA39); any other that asks for it with
 * WS_EX_APPWINDOW (95B); and one of a program for Windows 3.x by its frame
 * and its owner's (Q121BAR). Of every later one the notices say so.
 */
static BOOL deserves_button(HWND window)
{
    DWORD style = (DWORD) GetWindowLongA(window, GWL_EXSTYLE);
    HWND owner = GetWindow(window, GW_OWNER);

    if ((style & (WS_EX_APPWINDOW | WS_EX_TOOLWINDOW)) != 0) {
        return (style & WS_EX_APPWINDOW) != 0;
    }

    return made_before_95(window) ? framed(window) && (owner == 0 || !framed(owner)) : owner == 0;
}

static void add_button(HWND window)
{
    TC_ITEM item;

    if (tab_of(window) >= 0 || window == tray || window == shell_desktop() ||
        !IsWindowVisible(window)) {
        return;
    }
    /* A button holds no text of its own: it draws its window's (SHOTS' shotti). */
    item.mask = TCIF_PARAM;
    item.lParam = (LPARAM) window;
    SendMessageA(tabs, TCM_INSERTITEMA, (WPARAM) SendMessageA(tabs, TCM_GETITEMCOUNT, 0, 0),
                 (LPARAM) &item);
    fit_tabs();
}

static void remove_button(HWND window)
{
    int index = tab_of(window);

    if (index >= 0) {
        SendMessageA(tabs, TCM_DELETEITEM, (WPARAM) index, 0);
        fit_tabs();
    }
}

/* The active window's button is pushed; none while the tray or the desktop is (SA3:40). */
static void show_active(HWND window)
{
    SendMessageA(tabs, TCM_SETCURSEL, (WPARAM) tab_of(window), 0);
}

static void retitle(HWND window)
{
    RECT button;
    int index = tab_of(window);

    if (index >= 0 && SendMessageA(tabs, TCM_GETITEMRECT, (WPARAM) index, (LPARAM) &button)) {
        InvalidateRect(tabs, &button, FALSE);
    }
}

/*
 * The taskbar under a window over the whole screen, as Explorer's is: at the
 * bottom, no longer topmost, and back on top once another window is active;
 * each only when that changes. The desktop stays under it: Windows 95 kept
 * Explorer's under the taskbar (SHOTSPA8, PA39).
 */
static void lie_under(BOOL under)
{
    if (under != lowered) {
        lowered = under;
        SetWindowPos(tray, under ? HWND_BOTTOM : HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
        if (under && shell_desktop() != 0) {
            SetWindowPos(shell_desktop(), HWND_BOTTOM, 0, 0, 0, 0,
                         SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
        }
    }
}

/* What the task list hears of the windows (ADR-216). */
static void hear(UINT code, HWND window)
{
    switch (code) {
    case HSHELL_WINDOWCREATED:
        add_button(window);
        break;
    case HSHELL_WINDOWDESTROYED:
        remove_button(window);
        break;
    case HSHELL_FULL_SCREEN_ACTIVATED:
        /* Explorer lies under one without a system menu, as Paint's View Bitmap is. */
        lie_under((GetWindowLongA(window, GWL_STYLE) & WS_SYSMENU) == 0);
        show_active(window);
        add_button(window);
        if (window != 0 && tab_of(window) >= 0) {
            undo_ready = FALSE;
        }
        break;
    case HSHELL_WINDOWACTIVATED:
        lie_under(FALSE);
        show_active(window);
        /* One that deserves a button only now, its style changed since it was
         * shown, gets it, but not pushed (Q121BAR). */
        add_button(window);
        /* A window brought back some other way ends what Undo Minimize All would undo
         * (PROVISIONAL). */
        if (window != 0 && tab_of(window) >= 0) {
            undo_ready = FALSE;
        }
        break;
    case HSHELL_REDRAW:
        retitle(window);
        break;
    case HSHELL_TASKMAN:
        PostMessageA(tray, WM_COMMAND, START_ID | (BN_CLICKED << 16), (LPARAM) start);
        break;
    default:
        break;
    }
}

/* The windows already there when the shell starts, bottom first, in the order they came. */
static BOOL WINAPI list_existing(HWND window, LPARAM parameter)
{
    HWND *found = (HWND *) parameter;

    for (int index = 0; index < 64; index++) {
        if (found[index] == 0) {
            found[index] = window;
            break;
        }
    }

    return TRUE;
}

static void add_existing(void)
{
    static HWND found[64];

    EnumWindows(list_existing, (LPARAM) found);
    for (int index = 63; index >= 0; index--) {
        if (found[index] != 0 && deserves_button(found[index])) {
            add_button(found[index]);
        }
    }
    show_active(GetForegroundWindow());
}

/* The windows with buttons, top first, as the arrangements take them (SA3:173-176, 209-212). */
static BOOL WINAPI list_task(HWND window, LPARAM parameter)
{
    HWND *found = (HWND *) parameter;

    if (tab_of(window) < 0) {
        return TRUE;
    }
    for (int index = 0; index < TASKS_MAX; index++) {
        if (found[index] == 0) {
            found[index] = window;
            break;
        }
    }

    return TRUE;
}

static int tasks_top_first(HWND *found)
{
    int count = 0;

    for (int index = 0; index < TASKS_MAX; index++) {
        found[index] = 0;
    }
    EnumWindows(list_task, (LPARAM) found);
    while (count < TASKS_MAX && found[count] != 0) {
        count++;
    }

    return count;
}

/*
 * Every window with a button and a minimize box, minimized without the
 * activation, off the screen as ARW_HIDE puts them (SA3:52-59); the list is
 * kept for Undo Minimize All, which restores them bottom first (PROVISIONAL:
 * the undoing's order was not measured).
 */
static void minimize_all(void)
{
    HWND found[TASKS_MAX];
    int count = tasks_top_first(found);

    minimized_all_count = 0;
    for (int index = 0; index < count; index++) {
        HWND window = found[index];

        if (IsIconic(window) || (GetWindowLongA(window, GWL_STYLE) & (LONG) WS_MINIMIZEBOX) == 0) {
            continue;
        }
        minimized_all[minimized_all_count++] = window;
        ShowWindow(window, SW_SHOWMINNOACTIVE);
    }
    undo_ready = TRUE;
}

static void undo_minimize_all(void)
{
    for (int index = minimized_all_count - 1; index >= 0; index--) {
        if (IsIconic(minimized_all[index])) {
            ShowWindow(minimized_all[index], SW_RESTORE);
        }
    }
    minimized_all_count = 0;
    undo_ready = FALSE;
}

/*
 * The band's menu at the pointer, the tray active so that no window is
 * (SA3:40). After Minimize All the arrangements and Minimize All are grayed,
 * and Undo Minimize All follows (SA3:88-96). Over the clock it starts with
 * Adjust Date/Time, as Explorer's does, grayed until there is a Date/Time box
 * (its separator PROVISIONAL).
 */
static void band_menu(BOOL over_clock)
{
    HMENU menu = CreatePopupMenu();
    UINT spent = undo_ready ? MF_GRAYED | MF_DISABLED : 0;
    HWND found[TASKS_MAX];
    POINT pointer;
    UINT chosen;
    int count;

    GetCursorPos(&pointer);
    if (over_clock) {
        AppendMenuA(menu, MF_STRING | MF_GRAYED | MF_DISABLED, BAND_ADJUST_DATE_TIME,
                    "&Adjust Date/Time");
        AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    }
    AppendMenuA(menu, MF_STRING | spent, BAND_CASCADE, "&Cascade");
    AppendMenuA(menu, MF_STRING | spent, BAND_TILE_HORIZONTALLY, "Tile &Horizontally");
    AppendMenuA(menu, MF_STRING | spent, BAND_TILE_VERTICALLY, "Tile &Vertically");
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(menu, MF_STRING | spent, BAND_MINIMIZE_ALL, "&Minimize All Windows");
    if (undo_ready) {
        AppendMenuA(menu, MF_STRING, BAND_UNDO_MINIMIZE_ALL, "&Undo Minimize All");
    }
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(menu, MF_STRING | MF_GRAYED | MF_DISABLED, BAND_PROPERTIES, "P&roperties");
    SetForegroundWindow(tray);
    chosen = (UINT) TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD, pointer.x,
                                   pointer.y, 0, tray, 0);
    DestroyMenu(menu);

    count = tasks_top_first(found);
    if (chosen == BAND_CASCADE) {
        CascadeWindows(0, 0, 0, (UINT) count, found);
    } else if (chosen == BAND_TILE_HORIZONTALLY || chosen == BAND_TILE_VERTICALLY) {
        TileWindows(0, chosen == BAND_TILE_HORIZONTALLY ? MDITILE_HORIZONTAL : MDITILE_VERTICAL, 0,
                    (UINT) count, found);
    } else if (chosen == BAND_MINIMIZE_ALL) {
        minimize_all();
    } else if (chosen == BAND_UNDO_MINIMIZE_ALL) {
        undo_minimize_all();
    }
}

static HWND window_of_tab(int index)
{
    TC_ITEM item;

    item.mask = TCIF_PARAM;
    item.lParam = 0;
    if (index < 0 || !SendMessageA(tabs, TCM_GETITEMA, (WPARAM) index, (LPARAM) &item)) {
        return 0;
    }

    return (HWND) item.lParam;
}

/* The tool under the pointer, and for a button or an icon which one. */
static int tool_at(POINT pointer, int *button)
{
    HWND window = WindowFromPoint(pointer);
    POINT inside = pointer;

    *button = -1;
    if (window == start) {
        return TOOL_START;
    }
    if (window == clock) {
        return TOOL_CLOCK;
    }
    if (window == tabs) {
        ScreenToClient(tabs, &inside);
        *button = (int) SendMessageA(tabs, TCM_HITTEST, 0, (LPARAM) &inside);
        return *button >= 0 ? TOOL_BUTTON : TOOL_NONE;
    }
    if (window == notify_area) {
        ScreenToClient(notify_area, &inside);
        *button = shell_notify_icon_at((int) inside.x, (int) inside.y);
        return *button >= 0 ? TOOL_ICON : TOOL_NONE;
    }

    return TOOL_NONE;
}

/*
 * A button's face drawn as Explorer draws it (run 9's A02, A03 and A27): its
 * window's caption inside the frame, so that its icon and title are the ones
 * the window's own caption shows, a pushed one a row lower, dithered and with
 * its title bold. TRUE when the title is whole.
 */
static BOOL draw_face(HDC dc, HWND window, RECT box, BOOL pushed)
{
    InflateRect(&box, -BUTTON_FRAME, -BUTTON_FRAME);
    if (pushed) {
        OffsetRect(&box, 0, 1);
    }

    return DrawCaptionTempA(window, dc, &box, pushed ? tray_shell->bold : tray_shell->normal, 0, 0,
                            DC_ICON | DC_TEXT | DC_INBUTTON | (pushed ? DC_ACTIVE : 0U));
}

/* Whether a button cuts its window's title: what its face answers, drawn where none shows. */
static BOOL title_cut(int index)
{
    HWND window = window_of_tab(index);
    HDC nowhere = CreateCompatibleDC(0);
    BOOL pushed = index == (int) SendMessageA(tabs, TCM_GETCURSEL, 0, 0);
    BOOL cut = FALSE;
    RECT box;

    if (window != 0 && SendMessageA(tabs, TCM_GETITEMRECT, (WPARAM) index, (LPARAM) &box)) {
        cut = !draw_face(nowhere, window, box, pushed);
    }
    DeleteDC(nowhere);

    return cut;
}

/*
 * The tooltip's words, and the top of the tool it sits on, on the screen. A
 * button has none where its title shows whole (95T:43-52).
 */
static int tip_words(int tool, int button, char *words, int size)
{
    RECT place;

    words[0] = '\0';
    if (tool == TOOL_START) {
        lstrcpynA(words, START_TIP, size);
        GetWindowRect(start, &place);
    } else if (tool == TOOL_CLOCK) {
        GetDateFormatA(LOCALE_USER_DEFAULT, DATE_LONGDATE, 0, 0, words, size);
        GetWindowRect(clock, &place);
    } else if (tool == TOOL_ICON) {
        lstrcpynA(words, shell_notify_tip(button), size);
        GetWindowRect(notify_area, &place);
        place.top += NOTIFY_ICONS_TOP;
    } else {
        if (title_cut(button)) {
            GetWindowTextA(window_of_tab(button), words, size);
        }
        GetWindowRect(tabs, &place);
    }

    return (int) place.top;
}

static void tip_away(void)
{
    tips_hide(tip);
    tip_shown = FALSE;
}

/*
 * Followed from the cursor's notices while the pointer moves over the tray,
 * and from a timer while it rests: a new tool starts the wait over; resting
 * long enough shows the tip, longer puts it away; the pointer off every tool
 * stops the timer.
 */
static void tip_track(void)
{
    POINT pointer;
    int button;
    int tool;
    DWORD delay = GetDoubleClickTime();

    GetCursorPos(&pointer);
    tool = tool_at(pointer, &button);
    if (tool != tip_tool || button != tip_button) {
        tip_away();
        tip_tool = tool;
        tip_button = button;
        tip_since = GetTickCount();
        tip_done = FALSE;
        if (tool == TOOL_NONE) {
            KillTimer(tray, TIP_TIMER);
        } else {
            SetTimer(tray, TIP_TIMER, TIP_POLL_MS, 0);
        }
        return;
    }
    if (tool == TOOL_NONE || tip_done) {
        return;
    }

    DWORD rested = GetTickCount() - tip_since;

    if (!tip_shown && rested >= delay) {
        char words[TIP_TEXT];
        int top = tip_words(tool, button, words, sizeof(words));

        if (words[0] != '\0') {
            tips_show(tip, words, (int) pointer.x, top);
            tip_shown = TRUE;
        }
    } else if (tip_shown && rested >= delay * TIP_GONE_TIMES) {
        tip_away();
        tip_done = TRUE;
    }
}

/* A press puts the tip away until the pointer moves to another tool. */
static void tip_pressed(void)
{
    tip_away();
    tip_done = TRUE;
}

/*
 * A press on a button brings its window up, restored if it was minimized; or
 * the popup that was last active of it, as Explorer does, where that one is
 * shown. The window under an open box is disabled, and in front takes no key.
 */
static void bring_up(HWND window)
{
    HWND popup = GetLastActivePopup(window);

    if (IsWindowVisible(popup)) {
        window = popup;
    }
    if (IsIconic(window)) {
        ShowWindow(window, SW_RESTORE);
    } else {
        SetForegroundWindow(window);
    }
}

/*
 * The face, then the frame round it, as the pushed one's face reaches a row
 * of the frame; a pushed button has a white row over the dither (W22).
 */
static void draw_button(const DRAWITEMSTRUCT *draw)
{
    BOOL pushed = (draw->itemState & ODS_SELECTED) != 0;
    RECT box = draw->rcItem;

    draw_face(draw->hDC, (HWND) draw->itemData, box, pushed);
    if (pushed) {
        RECT top = {box.left + BUTTON_FRAME, box.top + BUTTON_FRAME, box.right - BUTTON_FRAME,
                    box.top + BUTTON_FRAME + 1};

        FillRect(draw->hDC, &top, GetSysColorBrush(COLOR_3DHILIGHT));
    }
    DrawEdge(draw->hDC, &box, pushed ? EDGE_SUNKEN : EDGE_RAISED, BF_RECT | BF_SOFT);
}

static LRESULT WINAPI band_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    /* The band past its buttons, or with none, opens the band's menu as the tray does. */
    if (message == WM_RBUTTONUP) {
        band_menu(FALSE);
        return 0;
    }
    if (message == WM_DRAWITEM) {
        draw_button((const DRAWITEMSTRUCT *) lparam);
        return TRUE;
    }
    if (message == WM_NOTIFY) {
        const NMHDR *header = (const NMHDR *) lparam;
        POINT pointer;

        GetCursorPos(&pointer);
        /*
         * The press activates the tray, which clears the pushed button, so a
         * press on the active window's button is a change of button and gives
         * it the activation back (A04 is A03). A notice of that window's
         * activation posted before the tray's and heard after it pushes the
         * button again, and the press then finds it current: NM_CLICK treats
         * it the same (PROVISIONAL: no test orders the notices so).
         */
        if (header->code == TCN_SELCHANGE || header->code == NM_CLICK) {
            HWND window = window_of_tab((int) SendMessageA(tabs, TCM_GETCURSEL, 0, 0));

            if (window != 0) {
                bring_up(window);
            }
        } else if (header->code == NM_RCLICK) {
            POINT inside = pointer;
            int index;

            ScreenToClient(tabs, &inside);
            index = (int) SendMessageA(tabs, TCM_HITTEST, 0, (LPARAM) &inside);
            /* The window's own process shows its system menu at the pointer (SA:145-146). */
            if (window_of_tab(index) != 0) {
                PostMessageA(window_of_tab(index), WM_POPUPSYSTEMMENU, 0,
                             (pointer.x & 0xFFFF) | (pointer.y << 16));
            } else {
                band_menu(FALSE);
            }
        }
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* The time as the clock shows it, "h:mm AM", black and in the middle (pix D01). */
static LRESULT WINAPI clock_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_RBUTTONUP) {
        band_menu(TRUE);
        return 0;
    }
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(hwnd, &paint);
        SYSTEMTIME now;
        char time[16];
        RECT client;

        GetLocalTime(&now);
        time[0] = '\0';
        GetTimeFormatA(0, TIME_NOSECONDS, &now, 0, time, sizeof(time));
        GetClientRect(hwnd, &client);
        FillRect(dc, &client, GetSysColorBrush(COLOR_3DFACE));
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
        SelectObject(dc, tray_shell->normal);
        DrawTextA(dc, time, text_length(time), &client, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        EndPaint(hwnd, &paint);
        return 0;
    }
    if (message == WM_TIMER) {
        SYSTEMTIME now;
        static WORD shown_minute = 0xFFFF;

        GetLocalTime(&now);
        if (now.wMinute != shown_minute) {
            shown_minute = now.wMinute;
            InvalidateRect(hwnd, 0, TRUE);
        }
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int tray_width(void)
{
    return shell_screen_width() + TRAY_OVERHANG;
}

/* How much wider than the bar its children's places are for. */
static int tray_wider(void)
{
    return tray_width() - TRAY_LAID_WIDTH;
}

/*
 * The band, then the notification area at the bar's right with the clock at
 * the area's right: the icons widen the area to the left, a wider screen
 * widens the band, and the band and its buttons give the room up (95I).
 */
static void lay_out(void)
{
    int extra = shell_notify_icons_width();

    MoveWindow(band, BAND_X, 0, BAND_WIDTH + tray_wider() - extra, ROW_HEIGHT, TRUE);
    fit_tabs();
    MoveWindow(notify_area, NOTIFY_X + tray_wider() - extra, 0, NOTIFY_WIDTH + extra, ROW_HEIGHT,
               TRUE);
    MoveWindow(clock, CLOCK_INSET + extra, CLOCK_INSET, CLOCK_WIDTH, CLOCK_HEIGHT, TRUE);
}

static LRESULT WINAPI tray_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (shellhook != 0 && message == shellhook) {
        hear((UINT) wparam, (HWND) lparam);
        return 0;
    }
    /*
     * The screen's mode changed (ADR-405): the bar along its new bottom edge,
     * as wide, and the work area above it again, as Explorer's taskbar went
     * (V1, Q105SWCH: -2,572,802,602 at 800x600).
     */
    if (message == WM_DISPLAYCHANGE) {
        MoveWindow(hwnd, TRAY_LEFT, shell_bar_top(), tray_width(), TRAY_HEIGHT, TRUE);
        lay_out();
        shell_work_area_place();
        return 0;
    }
    if (message == WM_COMMAND && LOWORD(wparam) == START_ID) {
        /* Opened by Ctrl+Esc as by a click, the tray active, so that the menu has the keys. */
        SetForegroundWindow(hwnd);
        SendMessageA(start, BM_SETSTATE, TRUE, 0);
        tray_shell->start_down = TRUE;
        if (!shell_start_menu(tray_shell)) {
            PostQuitMessage(0);
        }
        tray_shell->start_down = FALSE;
        SendMessageA(start, BM_SETSTATE, FALSE, 0);
        return 0;
    }
    if (message == WM_MENUCHAR) {
        return shell_start_char(wparam, lparam);
    }
    if (message == WM_RBUTTONUP) {
        band_menu(FALSE);
        return 0;
    }
    if (message == WM_SETCURSOR) {
        UINT mouse = HIWORD(lparam);

        if (mouse == WM_LBUTTONDOWN_ID || mouse == WM_RBUTTONDOWN_ID) {
            tip_pressed();
        } else {
            tip_track();
        }
        /* A child's own cursor is left to it. */
        if ((HWND) wparam != hwnd) {
            return FALSE;
        }
    }
    if (message == WM_TIMER_ID && wparam == TIP_TIMER) {
        tip_track();
        return 0;
    }
    /* A press on the bar leaves the active window active (95I, d2). */
    if (message == WM_MOUSEACTIVATE_ID && LOWORD(lparam) == HTCLIENT_AREA) {
        return MA_NOACTIVATE_ID;
    }
    /* No button is pressed while the tray is active (SA3:40). */
    if (message == WM_ACTIVATE && LOWORD(wparam) != WA_INACTIVE) {
        show_active(0);
    }
    if (message == WM_MEASUREITEM) {
        shell_start_measure((MEASUREITEMSTRUCT *) lparam);
        return TRUE;
    }
    if (message == WM_DRAWITEM) {
        shell_start_draw(tray_shell, (const DRAWITEMSTRUCT *) lparam);
        return TRUE;
    }
    if (message == WM_COPYDATA) {
        return shell_tray_copydata((const COPYDATASTRUCT *) lparam);
    }
    /* Alt+F4: the bar never closes, it offers to end the session (PROVISIONAL). */
    if (message == WM_SYSCOMMAND && (wparam & SC_COMMAND) == SC_CLOSE) {
        ExitWindowsDialog(hwnd);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/*
 * The Start button's face: the logo and "Start" in bold, a bitmap as
 * Explorer's is (pix D01: the logo's ink from 6 and the word's from 25 to
 * 50 of the screen, the button at 2), the word's cell at the picture's top
 * (run 11's W22 in Windows 95's font: its ink from row 462 with the logo's).
 */
static HGDIOBJ make_start_picture(void)
{
    HDC screen = GetDC(tray);
    HDC dc = CreateCompatibleDC(screen);
    HGDIOBJ picture = CreateCompatibleBitmap(screen, START_PICTURE_WIDTH, START_PICTURE_HEIGHT);
    HGDIOBJ old = SelectObject(dc, picture);
    RECT whole = {0, 0, START_PICTURE_WIDTH, START_PICTURE_HEIGHT};
    RECT words = {START_WORD_X, 0, START_PICTURE_WIDTH, START_PICTURE_HEIGHT};

    HGDIOBJ logo = LoadImageA(tray_shell->instance, MAKEINTRESOURCEA(SHELL_BITMAP_LOGO),
                              IMAGE_BITMAP, 0, 0, 0);

    FillRect(dc, &whole, GetSysColorBrush(COLOR_3DFACE));
    /* Windows 95's logo where the build has it, else ours. */
    if (logo != 0) {
        HDC from = CreateCompatibleDC(screen);
        HGDIOBJ old_from = SelectObject(from, logo);

        BitBlt(dc, 0, 0, LOGO_SIZE, LOGO_SIZE, from, 0, 0, SRCCOPY);
        SelectObject(from, old_from);
        DeleteDC(from);
        DeleteObject(logo);
    } else {
        DrawIconEx(dc, 0, 0, tray_shell->logo, LOGO_SIZE, LOGO_SIZE, 0, 0, DI_NORMAL);
    }
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    SelectObject(dc, tray_shell->bold);
    DrawTextA(dc, "Start", 5, &words, DT_LEFT | DT_SINGLELINE);
    SelectObject(dc, old);
    DeleteDC(dc);
    ReleaseDC(tray, screen);

    return picture;
}

static BOOL register_class(HINSTANCE instance, const char *name, UINT style, WNDPROC procedure)
{
    WNDCLASSA window_class;
    char *fill = (char *) &window_class;

    for (unsigned index = 0; index < sizeof(window_class); index++) {
        fill[index] = 0;
    }
    window_class.style = style;
    window_class.lpfnWndProc = procedure;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorA(0, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_3DFACE + 1);
    window_class.lpszClassName = name;

    return RegisterClassA(&window_class) != 0;
}

BOOL shell_tray_make(Shell *shell)
{
    HINSTANCE instance = shell->instance;

    tray_shell = shell;
    if (!register_class(instance, "Shell_TrayWnd", 0, tray_procedure) ||
        !register_class(instance, "MSTaskSwWClass", 0, band_procedure) ||
        !register_class(instance, "TrayNotifyWnd", CLASS_DOUBLE_CLICKS, shell_notify_procedure) ||
        !register_class(instance, "TrayClockWClass", 0, clock_procedure)) {
        return FALSE;
    }

    shellhook = RegisterWindowMessageA("SHELLHOOK");
    tray =
        CreateWindowExA(TRAY_EX_STYLE, "Shell_TrayWnd", "", TRAY_STYLE & ~0x10000000UL, TRAY_LEFT,
                        shell_bar_top(), tray_width(), TRAY_HEIGHT, 0, 0, instance, 0);
    if (tray == 0) {
        return FALSE;
    }
    shell->bar = tray;
    /*
     * Explorer's order, which a program walking the bar's children sees: the
     * Start button, with no text of its own (its face is a picture), the
     * notification area and its clock, then the task band (SHOTS' shotc).
     */
    start = CreateWindowExA(0, "Button", "", START_STYLE, START_X, 0, START_WIDTH, ROW_HEIGHT, tray,
                            (HMENU) START_ID, instance, 0);
    notify_area =
        CreateWindowExA(NOTIFY_EX_STYLE, "TrayNotifyWnd", "", NOTIFY_STYLE, NOTIFY_X + tray_wider(),
                        0, NOTIFY_WIDTH, ROW_HEIGHT, tray, (HMENU) NOTIFY_ID, instance, 0);
    clock = CreateWindowExA(0, "TrayClockWClass", "", CLOCK_STYLE, CLOCK_INSET, CLOCK_INSET,
                            CLOCK_WIDTH, CLOCK_HEIGHT, notify_area, (HMENU) NOTIFY_ID, instance, 0);
    band = CreateWindowExA(0, "MSTaskSwWClass", "", BAND_STYLE, BAND_X, 0,
                           BAND_WIDTH + tray_wider(), ROW_HEIGHT, tray, 0, instance, 0);
    tabs = CreateWindowExA(0, "SysTabControl32", "", TABS_STYLE, 0, 0, 0, 0, band, (HMENU) TABS_ID,
                           instance, 0);
    if (start == 0 || band == 0 || tabs == 0 || notify_area == 0 || clock == 0) {
        return FALSE;
    }

    tip = tips_make(instance, 0);
    shell_start_prepare(shell);
    start_picture = make_start_picture();
    SendMessageA(start, BM_SETIMAGE, IMAGE_BITMAP, (LPARAM) start_picture);
    SetTimer(clock, CLOCK_TIMER, CLOCK_MS, 0);
    add_existing();

    /* The task list hears of the windows; minimized windows go off the screen for it. */
    RegisterShellHook(tray, 3);
    ShowWindow(tray, SW_SHOWNOACTIVATE);
    UpdateWindow(tray);

    return TRUE;
}

void shell_tray_icons_changed(void)
{
    lay_out();
    InvalidateRect(notify_area, 0, TRUE);
}

void shell_tray_end(void)
{
    if (tray != 0) {
        RegisterShellHook(tray, 0);
    }
    if (start_picture != 0) {
        DeleteObject(start_picture);
    }
}

void shell_tray_none_active(void)
{
    show_active(0);
}

RECT shell_start_rect(void)
{
    RECT rect = {2, 4, 2 + START_WIDTH, 4 + ROW_HEIGHT};

    return rect;
}
