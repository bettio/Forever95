/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1993, 1994 Alexandre Julliard (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

/*
 * What a program may ask about windows and change about them without
 * drawing: their relations, finding and enumerating them, the activation,
 * class longs, properties and placement. A window, index or name that is
 * not there is answered with 0 or FALSE and leaves the last error alone, as
 * IsWindow does (Q29BASE).
 */

#include "user32.h"

#include "abi.h"
#include "atoms.h"
#include "codepage.h"
#include "console.h"
#include "gui_region.h"
#include "libk.h"
#include "process.h"
#include "thread.h"
#include "user32_internal.h"

#define GCL_MENUNAME (-8)
#define GCL_HBRBACKGROUND (-10)
#define GCL_HCURSOR (-12)
#define GCL_HICON (-14)
#define GCL_HMODULE (-16)
#define GCL_CBWNDEXTRA (-18)
#define GCL_CBCLSEXTRA (-20)
#define GCL_WNDPROC (-24)
#define GCL_STYLE (-26)
#define GCW_ATOM (-32)
#define GCL_HICONSM (-34)

/* The text a window search compares: WM_GETTEXT is asked for 256 bytes (Q29BASE find). */
#define FIND_TEXT_SIZE 256U

static bool is_child(const GuiWindow *window)
{
    return window->parent != 0;
}

/*
 * By the style, as Windows 95 answers: a child's parent, the
 * desktop for one on it; a pop-up's owner; nothing for any other window,
 * one SetParent put inside another too (Q43USER, par: p_in_m NULL, to_null
 * the desktop).
 */
DWORD WINAPI u32_GetParent(DWORD hWnd)
{
    GuiCall call;
    DWORD parent = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL && user32_child_style(window->style)) {
        parent = is_child(window) ? window->parent : USER32_DESKTOP_WINDOW;
    } else if (window != NULL && (window->style & WS_POPUP) != 0) {
        parent = window->owner_hwnd;
    }

    gui_gateway_leave(&call);

    return parent;
}

/* Whether @p hWnd is below @p hWndParent through children alone; a window is not its own. */
BOOL WINAPI u32_IsChild(DWORD hWndParent, DWORD hWnd)
{
    GuiCall call;
    BOOL child = FALSE;

    gui_gateway_enter(&call, GuiOpQuery);

    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window = user32_window(hWnd);

    while (window != NULL && is_child(window) && !child) {
        child = window->parent == hWndParent ? TRUE : FALSE;
        window = gui_window_parent(windows, window);
    }

    gui_gateway_leave(&call);

    return child;
}

/*
 * The caller's own window is asked with WM_GETTEXTLENGTH; another thread's
 * title is measured as it is kept, as GetWindowTextA reads it.
 */
LONG WINAPI u32_GetWindowTextLengthA(DWORD hWnd)
{
    GuiCall call;
    uint32_t length = 0;

    gui_gateway_enter(&call, GuiOpGetWindowText);

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL && window->owner_tid == call.context.tid) {
        if (!user32_send(&call, hWnd, WM_GETTEXTLENGTH, 0, 0, &length)) {
            length = 0;
        }
    } else if (window != NULL) {
        length = (uint32_t) strlen(gui_window_text(&user32_desktop()->windows, window));
    }

    gui_gateway_leave(&call);

    return (LONG) length;
}

static bool same_text(const char *left, const char *right)
{
    for (;; left++, right++) {
        if (codepage_upper_1252((uint8_t) *left) != codepage_upper_1252((uint8_t) *right)) {
            return false;
        }
        if (*left == '\0') {
            return true;
        }
    }
}

/* A class named by an atom, by its name, or not at all. */
typedef struct FindClass
{
    bool any;
    uint16_t atom;
    char name[GUI_CLASS_NAME_SIZE];
} FindClass;

static bool class_matches(const GuiWindow *window, const FindClass *wanted)
{
    if (wanted->any) {
        return true;
    }
    if (wanted->atom != 0) {
        return window->class_atom == wanted->atom;
    }

    const GuiClass *window_class = gui_class_find_atom(
        &user32_desktop()->classes, window->owner_pid, window->class_atom, window->class_instance);

    return window_class != NULL && same_text(window_class->name, wanted->name);
}

/*
 * What a window's title is for a search: the caller's own window is asked
 * with WM_GETTEXT, as Windows 95 asks it (Q29BASE find); another thread's
 * title is read as it is kept.
 */
/* @p text cut to fit @p size bytes with its terminator. */
static void copy_cut(char *out, const char *text, uint32_t size)
{
    size_t length = strlen(text);

    if (length > size - 1) {
        length = size - 1;
    }
    memcpy(out, text, length);
    out[length] = '\0';
}

static void title_of(const GuiCall *call, const GuiWindow *window, char *title, uint32_t size)
{
    char asked[FIND_TEXT_SIZE];
    uint32_t address = 0;
    uint32_t hwnd = window->hwnd;

    memset(asked, 0, sizeof(asked));
    if (window->owner_tid != call->context.tid) {
        copy_cut(title, gui_window_text(&user32_desktop()->windows, window), size);
        return;
    }
    title[0] = '\0';
    if (user32_send_with(call, hwnd, WM_GETTEXT, sizeof(asked), asked, sizeof(asked), &address,
                         NULL) &&
        process_copy_in(asked, (const void *) (uintptr_t) address, sizeof(asked))) {
        asked[sizeof(asked) - 1] = '\0';
        copy_cut(title, asked, size);
    }
}

/*
 * The top-level windows from the top. The system's menu window, while it is
 * hidden and out of the stacking order, is listed under the menu windows
 * open and above every other window, where Windows 95's ranks (Q82MENU lvh:
 * za=1; tpm_edge, a popup menu alone's levels above it).
 */
static void top_level_windows(GuiWindowList *list)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *system = gui_window_find(windows, windows->system_window);
    const GuiWindow *switcher = gui_window_find(windows, windows->switch_window);
    bool listed = system == NULL || gui_window_stacked(windows, system);
    bool switch_listed = switcher == NULL || gui_window_stacked(windows, switcher);

    gui_window_list_start(windows, list);
    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *window = gui_window_at_depth(windows, depth);
        bool past_menus = window == NULL || !user32_is_menu_window(window);

        /* Alt+Tab's window, hidden, just above the menu's (Q92END: #32771, then #32768). */
        if (!switch_listed && past_menus) {
            gui_window_list_add(windows, list, switcher);
            switch_listed = true;
        }
        if (!listed && past_menus) {
            gui_window_list_add(windows, list, system);
            listed = true;
        }
        if (window == NULL) {
            return;
        }
        gui_window_list_add(windows, list, window);
    }
}

uint32_t user32_find_class_window(const char *class_name)
{
    GuiWindows *windows = &user32_desktop()->windows;
    FindClass wanted;
    const GuiWindow *window;

    size_t length = strlen(class_name);

    memset(&wanted, 0, sizeof(wanted));
    memcpy(wanted.name, class_name,
           length < sizeof(wanted.name) ? length : sizeof(wanted.name) - 1U);
    for (uint32_t depth = 0; (window = gui_window_at_depth(windows, depth)) != NULL; depth++) {
        if (class_matches(window, &wanted)) {
            return window->hwnd;
        }
    }

    return 0;
}

/*
 * The first top-level window from the top whose class and title match;
 * NULL matches anything, and the names are compared without case. Only the
 * windows whose class matches are asked for their title.
 */
DWORD WINAPI u32_FindWindowA(const char *lpClassName, const char *lpWindowName)
{
    GuiCall call;
    FindClass wanted;
    char title[FIND_TEXT_SIZE];
    GuiWindowList list;
    DWORD found = 0;

    memset(&wanted, 0, sizeof(wanted));
    wanted.any = lpClassName == NULL;
    if (!wanted.any && ((uint32_t) (uintptr_t) lpClassName & 0xFFFF0000U) == 0) {
        wanted.atom = (uint16_t) (uintptr_t) lpClassName;
    } else if (!wanted.any &&
               process_user_string(wanted.name, sizeof(wanted.name), lpClassName) != UserAccessOk) {
        return 0;
    }
    if (lpWindowName != NULL &&
        process_user_string(title, sizeof(title), lpWindowName) != UserAccessOk) {
        return 0;
    }

    gui_gateway_enter(&call, GuiOpFindWindows);

    /* Listed first: asking a window its title may change the order. */
    top_level_windows(&list);
    for (uint32_t index = 0; index < list.count && found == 0; index++) {
        const GuiWindow *window = gui_window_list_at(&user32_desktop()->windows, &list, index);
        char text[FIND_TEXT_SIZE];

        if (window == NULL || !class_matches(window, &wanted)) {
            continue;
        }

        uint32_t hwnd = window->hwnd;

        if (lpWindowName == NULL) {
            found = hwnd;
            continue;
        }
        title_of(&call, window, text, sizeof(text));
        if (same_text(text, title)) {
            found = hwnd;
        }
    }

    gui_gateway_leave(&call);

    return found;
}

/*
 * FindWindowA among @p hwndParent's children in their order, the top-level
 * windows for NULL or the desktop window, starting after @p hwndChildAfter
 * or at the first. A parent that is no window, or a window to start after
 * that is not among its children, finds nothing (PROVISIONAL: unmeasured).
 */
DWORD WINAPI u32_FindWindowExA(DWORD hwndParent, DWORD hwndChildAfter, const char *lpszClass,
                               const char *lpszWindow)
{
    GuiCall call;
    FindClass wanted;
    char title[FIND_TEXT_SIZE];
    GuiWindowList list;
    GuiWindows *windows;
    DWORD found = 0;
    bool started = hwndChildAfter == 0;

    memset(&wanted, 0, sizeof(wanted));
    wanted.any = lpszClass == NULL;
    if (!wanted.any && ((uint32_t) (uintptr_t) lpszClass & 0xFFFF0000U) == 0) {
        wanted.atom = (uint16_t) (uintptr_t) lpszClass;
    } else if (!wanted.any &&
               process_user_string(wanted.name, sizeof(wanted.name), lpszClass) != UserAccessOk) {
        return 0;
    }
    if (lpszWindow != NULL &&
        process_user_string(title, sizeof(title), lpszWindow) != UserAccessOk) {
        return 0;
    }
    if (hwndParent == u32_GetDesktopWindow()) {
        hwndParent = 0;
    }

    gui_gateway_enter(&call, GuiOpFindWindows);
    windows = &user32_desktop()->windows;

    /* Listed first: asking a window its title may change the order. */
    if (hwndParent == 0) {
        top_level_windows(&list);
    } else {
        const GuiWindow *parent = gui_window_find(windows, hwndParent);

        gui_window_list_start(windows, &list);
        for (uint32_t depth = 0; parent != NULL; depth++) {
            const GuiWindow *child = gui_window_child_at(windows, parent, depth);

            if (child == NULL) {
                break;
            }
            gui_window_list_add(windows, &list, child);
        }
    }
    for (uint32_t index = 0; index < list.count && found == 0; index++) {
        const GuiWindow *window = gui_window_list_at(windows, &list, index);
        char text[FIND_TEXT_SIZE];

        if (window == NULL) {
            continue;
        }
        if (!started) {
            started = window->hwnd == hwndChildAfter;
            continue;
        }
        if (!class_matches(window, &wanted)) {
            continue;
        }
        if (lpszWindow == NULL) {
            found = window->hwnd;
            continue;
        }
        title_of(&call, window, text, sizeof(text));
        if (same_text(text, title)) {
            found = window->hwnd;
        }
    }

    gui_gateway_leave(&call);

    return found;
}

/* Where a window's client starts on the screen; the screen's own for none. */
static bool client_origin(DWORD hWnd, POINT *origin)
{
    origin->x = 0;
    origin->y = 0;
    if (hWnd == 0 || hWnd == USER32_DESKTOP_WINDOW) {
        return true;
    }

    const GuiWindow *window = user32_window(hWnd);

    if (window == NULL) {
        return false;
    }
    origin->x = window->client.left;
    origin->y = window->client.top;

    return true;
}

/*
 * The points move from one window's client coordinates to another's; the
 * answer packs the move, x in the low sixteen bits and y in the high.
 */
LONG WINAPI u32_MapWindowPoints(DWORD hWndFrom, DWORD hWndTo, POINT *lpPoints, DWORD cPoints)
{
    GuiCall call;
    POINT from;
    POINT to;
    LONG answer = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    if (client_origin(hWndFrom, &from) && client_origin(hWndTo, &to)) {
        int32_t dx = from.x - to.x;
        int32_t dy = from.y - to.y;
        bool moved = true;

        for (DWORD index = 0; index < cPoints && moved; index++) {
            POINT point;

            moved = process_copy_in(&point, &lpPoints[index], sizeof(point));
            point.x += dx;
            point.y += dy;
            moved = moved && process_copy_out(&lpPoints[index], &point, sizeof(point));
        }
        answer = (LONG) (((uint32_t) dy << 16) | ((uint32_t) dx & 0xFFFFU));
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * The window the pointer would be over at that point, a disabled or hidden
 * child counting as its parent; the desktop where no window is. The
 * caller's own window is sent WM_NCHITTEST, whose answer changes nothing
 * here (Q29BASE frompt).
 */
DWORD WINAPI u32_WindowFromPoint(LONG x, LONG y)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpFindWindows);

    const GuiWindow *window = gui_window_from_point(&user32_desktop()->windows, x, y);
    DWORD hwnd = window != NULL ? window->hwnd : USER32_DESKTOP_WINDOW;

    if (window != NULL && window->owner_tid == call.context.tid) {
        user32_send(&call, hwnd, WM_NCHITTEST, 0, ((uint32_t) y << 16) | ((uint32_t) x & 0xFFFFU),
                    NULL);
    }

    gui_gateway_leave(&call);

    return hwnd;
}

/*
 * The window a DC draws in, whichever program's: the desktop for the
 * screen's, none for a DC a program made (Q113SMAL from). Windows 95 still
 * names the window of a DC given back to its cache; here that HDC names
 * nothing.
 */
DWORD WINAPI u32_WindowFromDC(DWORD hDC)
{
    GuiCall call;
    DWORD hwnd = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hDC);

    if (dc != NULL && !dc->memory && !dc->information && !dc->created) {
        hwnd = dc->hwnd != 0 ? dc->hwnd : USER32_DESKTOP_WINDOW;
    }

    gui_gateway_leave(&call);

    return hwnd;
}

/* Each window's own: a child has none of its parent's (Q113SMAL help). */
BOOL WINAPI u32_SetWindowContextHelpId(DWORD hWnd, DWORD dwContextHelpId)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpWindowLong);

    GuiWindow *window = user32_window(hWnd);

    if (window != NULL) {
        window->help_id = dwContextHelpId;
    }

    gui_gateway_leave(&call);

    return window != NULL ? TRUE : FALSE;
}

DWORD WINAPI u32_GetWindowContextHelpId(DWORD hWnd)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hWnd);
    DWORD help_id = window != NULL ? window->help_id : 0;

    gui_gateway_leave(&call);

    return help_id;
}

DWORD WINAPI u32_GetWindowThreadProcessId(DWORD hWnd, DWORD *lpdwProcessId)
{
    GuiCall call;
    DWORD thread = 0;
    DWORD process = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hWnd);

    /*
     * A console's window says it is its program's, not its view's (Q57CON
     * `own`); the thread stays the view's (PROVISIONAL). A menu the view
     * opens is the view's: Q57CON's K03 lists the console window alone of
     * the program's while its system menu is open.
     */
    if (window != NULL) {
        thread = window->owner_tid;
        process = user32_is_menu_window(window) ? window->owner_pid
                                                : console_reported_pid(window->owner_pid);
    }

    gui_gateway_leave(&call);

    if (thread != 0 && lpdwProcessId != NULL) {
        (void) process_copy_out(lpdwProcessId, &process, sizeof(process));
    }

    return thread;
}

/* Whichever window is active, whoever owns it. */
DWORD WINAPI u32_GetForegroundWindow(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    DWORD active = user32_desktop()->active;

    gui_gateway_leave(&call);

    return active;
}

/*
 * One of the caller's top-level windows becomes the active one; the answer
 * is the caller's active window before, or NULL. A child changes nothing,
 * and NULL gives the activation to the window that would have it next
 * (Q113ACT given_child, given_null). Another thread's window is refused
 * (PROVISIONAL until Q29BASE) unless the two are attached, and NULL does not
 * leave the program (PROVISIONAL).
 */
DWORD WINAPI u32_SetActiveWindow(DWORD hWnd)
{
    GuiCall call;
    DWORD before = 0;

    gui_gateway_enter(&call, GuiOpActivate);

    User32Desktop *state = user32_desktop();
    const GuiWindow *active = user32_window(state->active);

    if (active != NULL && user32_same_input(active->owner_tid, call.context.tid)) {
        before = state->active;
    }
    if (hWnd == 0 && before != 0) {
        hWnd = user32_next_active(before, GuiLeavesHidden);
    }

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL && user32_same_input(window->owner_tid, call.context.tid) &&
        !is_child(window) && hWnd != state->active) {
        user32_activate(&call, hWnd, WA_ACTIVE);
    }

    gui_gateway_leave(&call);

    return before;
}

/* As Windows documents it: SetWindowPos to the top, moving and sizing nothing. */
BOOL WINAPI u32_BringWindowToTop(DWORD hWnd)
{
    return u32_SetWindowPos(hWnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
}

/* The children of @p parent and theirs, each before its own, top down. */
static void collect_children(GuiWindows *windows, const GuiWindow *parent, GuiWindowList *list)
{
    for (uint32_t depth = 0; list->count < GUI_WINDOW_CAPACITY; depth++) {
        const GuiWindow *child = gui_window_child_at(windows, parent, depth);

        if (child == NULL) {
            return;
        }
        gui_window_list_add(windows, list, child);
        collect_children(windows, child, list);
    }
}

/*
 * The windows are listed before the first call, so a callback that makes or
 * destroys windows changes nothing in the walk; one destroyed before its
 * turn is skipped. The walk ends early when a callback answers FALSE, and
 * the answer is the last callback's, FALSE when none was called (Q29BASE
 * enumr).
 */
static BOOL call_each(GuiCall *call, const GuiWindowList *list, uint32_t procedure, uint32_t lparam)
{
    BOOL last = FALSE;

    for (uint32_t index = 0; index < list->count; index++) {
        const GuiWindow *window = gui_window_list_at(&user32_desktop()->windows, list, index);

        if (window == NULL) {
            continue;
        }

        uint32_t arguments[2] = {window->hwnd, lparam};
        uint32_t answer = 0;

        if (!gui_gateway_call_procedure(call, procedure, arguments, 2, &answer)) {
            process_abort("window enumeration depth");
        }
        if (answer == 0) {
            return FALSE;
        }
        last = TRUE;
    }

    return last;
}

BOOL WINAPI u32_EnumWindows(DWORD lpEnumFunc, LONG lParam)
{
    GuiCall call;
    GuiWindowList list;

    gui_gateway_enter(&call, GuiOpFindWindows);

    top_level_windows(&list);

    BOOL answer = call_each(&call, &list, lpEnumFunc, (uint32_t) lParam);

    gui_gateway_leave(&call);

    return answer;
}

/*
 * No parent at all is FALSE on Windows 95, with nobody called and the last
 * error left alone (Q93THRD childnull); later Windows lists the top-level
 * windows instead.
 */
BOOL WINAPI u32_EnumChildWindows(DWORD hWndParent, DWORD lpEnumFunc, LONG lParam)
{
    if (hWndParent == 0) {
        return FALSE;
    }

    GuiCall call;
    GuiWindowList list;
    BOOL answer = FALSE;

    gui_gateway_enter(&call, GuiOpFindWindows);

    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *parent = user32_window(hWndParent);

    if (parent != NULL) {
        gui_window_list_start(windows, &list);
        collect_children(windows, parent, &list);
        answer = call_each(&call, &list, lpEnumFunc, (uint32_t) lParam);
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * The thread's top-level windows in Z order, hidden ones among them and
 * children never; a thread with none, thread 0 and an id no thread has are
 * FALSE with nobody called, and the last error is never touched (Q93THRD).
 */
BOOL WINAPI u32_EnumThreadWindows(DWORD dwThreadId, DWORD lpfn, LONG lParam)
{
    GuiCall call;
    GuiWindowList list;

    gui_gateway_enter(&call, GuiOpFindWindows);

    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window;

    gui_window_list_start(windows, &list);
    for (uint32_t depth = 0; (window = gui_window_at_depth(windows, depth)) != NULL; depth++) {
        if (dwThreadId != 0 && window->owner_tid == dwThreadId) {
            gui_window_list_add(windows, &list, window);
        }
    }

    BOOL answer = call_each(&call, &list, lpfn, (uint32_t) lParam);

    gui_gateway_leave(&call);

    return answer;
}

static const GuiClass *class_of(const GuiWindow *window)
{
    return gui_class_find_atom(&user32_desktop()->classes, window->owner_pid, window->class_atom,
                               window->class_instance);
}

/* Where in a class a GCL_ index's value is kept, or GCL_NONE. */
#define GCL_NONE ((size_t) -1)

static size_t class_long_offset(LONG index)
{
    switch (index) {
    case GCL_MENUNAME:
        return offsetof(GuiClass, menu_name);
    case GCL_HBRBACKGROUND:
        return offsetof(GuiClass, background);
    case GCL_HCURSOR:
        return offsetof(GuiClass, cursor);
    case GCL_HICON:
        return offsetof(GuiClass, icon);
    case GCL_HMODULE:
        return offsetof(GuiClass, instance);
    case GCL_CBWNDEXTRA:
        return offsetof(GuiClass, window_extra);
    case GCL_CBCLSEXTRA:
        return offsetof(GuiClass, class_extra);
    case GCL_WNDPROC:
        return offsetof(GuiClass, wndproc);
    case GCL_STYLE:
        return offsetof(GuiClass, style);
    case GCL_HICONSM:
        return offsetof(GuiClass, icon_small);
    default:
        return GCL_NONE;
    }
}

static bool class_extra_holds(const GuiClass *window_class, LONG index)
{
    uint32_t size = window_class->class_extra > 0 ? (uint32_t) window_class->class_extra : 0;

    if (size > GUI_CLASS_EXTRA_SIZE) {
        size = GUI_CLASS_EXTRA_SIZE;
    }

    return index >= 0 && (uint32_t) index + sizeof(uint32_t) <= size;
}

DWORD WINAPI u32_GetClassLongA(DWORD hWnd, LONG nIndex)
{
    GuiCall call;
    uint32_t value = 0;

    gui_gateway_enter(&call, GuiOpWindowLong);

    const GuiWindow *window = user32_window(hWnd);
    const GuiClass *window_class = window != NULL ? class_of(window) : NULL;
    size_t offset = class_long_offset(nIndex);

    if (window_class != NULL && nIndex == GCW_ATOM) {
        value = window_class->atom;
    } else if (window_class != NULL && class_extra_holds(window_class, nIndex)) {
        memcpy(&value, &window_class->extra[nIndex], sizeof(value));
    } else if (window_class != NULL && offset != GCL_NONE) {
        memcpy(&value, (const uint8_t *) window_class + offset, sizeof(value));
    }

    gui_gateway_leave(&call);

    return value;
}

/* The windows of a class keep copies of its style and brush, which follow it. */
static void follow_class(const GuiClass *window_class)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t cursor = 0;

    for (GuiWindow *window = gui_window_next(windows, &cursor); window != NULL;
         window = gui_window_next(windows, &cursor)) {
        if (class_of(window) == window_class) {
            window->class_style = window_class->style;
            window->background = window_class->background;
        }
    }
}

/*
 * Only a class the caller's process registered can be changed; the answer
 * is the value before. A new procedure is for windows made from then on,
 * each window keeping its own, and the extra byte counts stay as registered
 * (PROVISIONAL until Q29BASE).
 */
/*
 * A small icon the class made from its icon is made again from a new icon,
 * and goes when the program names one of its own (PROVISIONAL: Q37ICON set
 * neither).
 */
static void follow_class_icon(const GuiCall *call, GuiClass *window_class, LONG index, uint32_t old)
{
    if ((index != GCL_HICON && index != GCL_HICONSM) || !window_class->icon_small_made) {
        return;
    }

    uint32_t made = index == GCL_HICON ? window_class->icon_small : old;

    if (index == GCL_HICON) {
        window_class->icon_small =
            window_class->icon != 0 ? user32_icon_small_of(call, window_class->icon) : 0;
        window_class->icon_small_made = window_class->icon_small != 0;
    } else {
        window_class->icon_small_made = false;
    }
    user32_icon_forget(made);
}

DWORD WINAPI u32_SetClassLongA(DWORD hWnd, LONG nIndex, LONG dwNewLong)
{
    GuiCall call;
    uint32_t old = 0;
    uint32_t value = (uint32_t) dwNewLong;

    gui_gateway_enter(&call, GuiOpWindowLong);

    const GuiWindow *window = user32_window(hWnd);
    GuiClass *window_class = window != NULL
                                 ? gui_class_owned(&user32_desktop()->classes, call.context.pid,
                                                   window->class_atom, window->class_instance)
                                 : NULL;
    size_t offset = class_long_offset(nIndex);

    bool mine = window != NULL && window_class != NULL && window->owner_pid == call.context.pid;

    if (mine && class_extra_holds(window_class, nIndex)) {
        memcpy(&old, &window_class->extra[nIndex], sizeof(old));
        memcpy(&window_class->extra[nIndex], &value, sizeof(value));
    } else if (mine && offset != GCL_NONE && nIndex != GCL_CBWNDEXTRA && nIndex != GCL_CBCLSEXTRA) {
        uint8_t *kept = (uint8_t *) window_class + offset;

        memcpy(&old, kept, sizeof(old));
        memcpy(kept, &value, sizeof(value));
        follow_class(window_class);
        follow_class_icon(&call, window_class, nIndex, old);
    }

    gui_gateway_leave(&call);

    return old;
}

/*
 * A property's name is a global atom, as Win32 documents it: a string is
 * looked up in the machine's global atom table, an integer atom is itself,
 * and setting a property by a string adds the string there, the property
 * holding that reference until it is taken off or its window goes
 * (PROVISIONAL: those counts are NT's, unmeasured on Windows 95). So a
 * property set by its name is found by its atom, as COMCTL32 finds the
 * subclass property it set by name (Q48CCA, updown). False for a name that
 * cannot be read or is empty (Q29BASE props), and for one that names no
 * atom when only looking; *held_out says whether a reference was taken.
 */
static bool property_atom(const char *lpString, bool adding, uint16_t *atom_out, bool *held_out)
{
    uint32_t value = (uint32_t) (uintptr_t) lpString;
    char name[ATOM_NAME_SIZE];

    *held_out = false;
    if ((value & 0xFFFF0000U) == 0) {
        *atom_out = (uint16_t) value;
        return *atom_out != 0;
    }
    if (process_user_string(name, sizeof(name), lpString) != UserAccessOk || name[0] == '\0') {
        return false;
    }
    if (atoms_integer(name, atom_out)) {
        return *atom_out != 0;
    }
    if (adding) {
        *atom_out = atoms_add(atoms_machine(), ATOMS_GLOBAL, name);
        *held_out = *atom_out != 0;
    } else {
        *atom_out = atoms_find(atoms_machine(), ATOMS_GLOBAL, name);
    }

    return *atom_out != 0;
}

void user32_release_property_atom(uint16_t atom)
{
    atoms_delete(atoms_machine(), ATOMS_GLOBAL, atom);
}

/* The desktop's window takes properties as any other does; the tables here have no entry for it. */
static bool takes_properties(uint32_t hwnd)
{
    return hwnd == USER32_DESKTOP_WINDOW || user32_window(hwnd) != NULL;
}

BOOL WINAPI u32_SetPropA(DWORD hWnd, const char *lpString, DWORD hData)
{
    GuiCall call;
    uint16_t atom = 0;
    bool held = false;
    bool spare = false;
    BOOL set = FALSE;

    gui_gateway_enter(&call, GuiOpWindowLong);

    if (takes_properties(hWnd) && property_atom(lpString, true, &atom, &held)) {
        set =
            gui_prop_set(&user32_desktop()->props, hWnd, atom, hData, held, &spare) ? TRUE : FALSE;
        if (held && (set == FALSE || spare)) {
            user32_release_property_atom(atom);
        }
    }

    gui_gateway_leave(&call);

    return set;
}

DWORD WINAPI u32_GetPropA(DWORD hWnd, const char *lpString)
{
    GuiCall call;
    uint16_t atom = 0;
    bool held = false;
    uint32_t value = 0;

    gui_gateway_enter(&call, GuiOpWindowLong);

    if (!takes_properties(hWnd) || !property_atom(lpString, false, &atom, &held) ||
        !gui_prop_get(&user32_desktop()->props, hWnd, atom, &value)) {
        value = 0;
    }

    gui_gateway_leave(&call);

    return value;
}

DWORD WINAPI u32_RemovePropA(DWORD hWnd, const char *lpString)
{
    GuiCall call;
    uint16_t atom = 0;
    bool held = false;
    bool was_held = false;
    uint32_t value = 0;

    gui_gateway_enter(&call, GuiOpWindowLong);

    if (!takes_properties(hWnd) || !property_atom(lpString, false, &atom, &held) ||
        !gui_prop_remove(&user32_desktop()->props, hWnd, atom, &value, &was_held)) {
        value = 0;
    } else if (was_held) {
        user32_release_property_atom(atom);
    }

    gui_gateway_leave(&call);

    return value;
}

/*
 * Each property's name and value to the program, until it answers FALSE; the
 * answer is the last one's, and -1 for a window with no property, as
 * documented. The name is a string in the program's memory (a program that
 * calls EnumPropsA from Visual Basic reads one). It may take off the property
 * it is told of. PROVISIONAL: the order, and what is told of a property set
 * under an integer atom, which is "#" and its number here.
 */
static LONG each_property(uint32_t hwnd, uint32_t procedure, const LONG *lparam)
{
    GuiCall call;
    LONG last = -1;
    uint32_t place = 0;
    uint16_t atom;
    uint32_t value;

    gui_gateway_enter(&call, GuiOpFindWindows);

    while (last != 0 && takes_properties(hwnd) &&
           gui_prop_next(&user32_desktop()->props, hwnd, &place, &atom, &value)) {
        char name[ATOM_NAME_SIZE];

        if (!atoms_name(atoms_machine(), ATOMS_GLOBAL, atom, name)) {
            continue;
        }

        uint32_t arguments[4] = {hwnd, 0, value, lparam != NULL ? (uint32_t) *lparam : 0};
        uint32_t answer = 0;

        if (!gui_gateway_call_procedure_with(&call, procedure, arguments, lparam != NULL ? 4U : 3U,
                                             name, (uint32_t) strlen(name) + 1U, 1, &answer)) {
            process_abort("property enumeration depth");
        }
        last = (LONG) answer;
    }

    gui_gateway_leave(&call);

    return last;
}

LONG WINAPI u32_EnumPropsA(DWORD hWnd, DWORD lpEnumFunc)
{
    return each_property(hWnd, lpEnumFunc, NULL);
}

LONG WINAPI u32_EnumPropsExA(DWORD hWnd, DWORD lpEnumFunc, LONG lParam)
{
    return each_property(hWnd, lpEnumFunc, &lParam);
}

/* A window's rectangle where its parent's client starts, or on the screen. */
static RECT parent_relative(GuiWindows *windows, const GuiWindow *window, RECT rect)
{
    const GuiWindow *parent = gui_window_parent(windows, window);

    if (parent != NULL) {
        rect = gui_rect_offset(rect, -parent->client.left, -parent->client.top);
    }

    return rect;
}

/* What WINDOWPLACEMENT's flags say of a maximized window. */
#define WPF_RESTORETOMAXIMIZED 0x0002U

/*
 * A structure whose length is not its own is refused and left alone
 * (Q29BASE len0). The minimized and maximized positions are where the
 * window last was put so, once it has been (Q29BASE place; Q41MDIB, mintop:
 * show=2, min=0,456).
 */
BOOL WINAPI u32_GetWindowPlacement(DWORD hWnd, WINDOWPLACEMENT *lpwndpl)
{
    GuiCall call;
    WINDOWPLACEMENT place;
    BOOL answer = FALSE;

    if (!process_copy_in(&place, lpwndpl, sizeof(place)) || place.length != sizeof(place)) {
        return FALSE;
    }

    gui_gateway_enter(&call, GuiOpQuery);

    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL) {
        bool maximized = (window->style & WS_MAXIMIZE) != 0;
        bool minimized = (window->style & WS_MINIMIZE) != 0;

        memset(&place, 0, sizeof(place));
        place.length = sizeof(place);
        place.flags =
            maximized || (minimized && window->restore_maximized) ? WPF_RESTORETOMAXIMIZED : 0;
        place.showCmd = minimized ? SW_SHOWMINIMIZED : maximized ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
        place.ptMinPosition = window->minimized_at;
        place.ptMaxPosition = window->maximized_at;
        place.rcNormalPosition = parent_relative(
            windows, window, maximized || minimized ? window->restored : window->window);
        answer = TRUE;
    }

    gui_gateway_leave(&call);

    if (answer && !process_copy_out(lpwndpl, &place, sizeof(place))) {
        answer = FALSE;
    }

    return answer;
}

/*
 * The normal rectangle is where the window goes, or where a maximized or
 * minimized one goes back to; SW_SHOWMAXIMIZED maximizes it and
 * SW_SHOWMINIMIZED minimizes it (PROVISIONAL: never measured). A hidden
 * window is then shown as ShowWindow shows one: REGEDIT shows its main
 * window by SetWindowPlacement alone when it finds its View value (SHOTSR's
 * R01; PROVISIONAL: SW_HIDE on a shown window, and the other commands'
 * activation).
 */
/*
 * A top-level window's normal rectangle that would leave it wholly off the
 * work area across or down is slid back to the work area's near edge, its
 * size kept: Paint places its frame at CW_USEDEFAULT's coordinates the
 * first time (PROVISIONAL: Wine's rule; Windows 95's is unmeasured).
 */
/* From Wine's make_rect_onscreen (win32u/window.c), changed December 2026. */
static RECT onto_work_area(RECT rect, RECT work)
{
    int32_t width = rect.right - rect.left;
    int32_t height = rect.bottom - rect.top;

    if (rect.right <= work.left) {
        rect.left = work.left;
        rect.right = work.left + width;
    } else if (rect.left >= work.right) {
        rect.right = work.right;
        rect.left = work.right - width;
    }
    if (rect.bottom <= work.top) {
        rect.top = work.top;
        rect.bottom = work.top + height;
    } else if (rect.top >= work.bottom) {
        rect.bottom = work.bottom;
        rect.top = work.bottom - height;
    }

    return rect;
}

BOOL WINAPI u32_SetWindowPlacement(DWORD hWnd, const WINDOWPLACEMENT *lpwndpl)
{
    GuiCall call;
    WINDOWPLACEMENT place;
    BOOL answer = FALSE;

    if (!process_copy_in(&place, lpwndpl, sizeof(place))) {
        return FALSE;
    }

    gui_gateway_enter(&call, GuiOpMoveWindow);

    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindow *window = user32_window(hWnd);

    /* Another thread's top-level window too, as ShowWindow places one (ADR-202). */
    if (window != NULL && (window->owner_tid == call.context.tid || window->parent == 0)) {
        const GuiWindow *parent = gui_window_parent(windows, window);
        RECT normal = place.rcNormalPosition;

        if (parent != NULL) {
            normal = gui_rect_offset(normal, parent->client.left, parent->client.top);
        } else {
            normal = onto_work_area(normal, user32_desktop()->work_area);
        }
        if ((window->style & WS_MINIMIZE) != 0) {
            window->restored = normal;
            /* How it opens, now or later, is this call's to say, whatever it was before. */
            window->restore_maximized = false;
            (void) user32_show_command(&call, hWnd, (LONG) place.showCmd);
            window = user32_window(hWnd);
            if (window != NULL && (window->style & WS_MINIMIZE) != 0) {
                window->restore_maximized = (place.flags & WPF_RESTORETOMAXIMIZED) != 0;
            }
        } else if ((window->style & WS_MAXIMIZE) != 0) {
            window->restored = normal;
            if (place.showCmd != SW_SHOWMAXIMIZED) {
                user32_restore_window(&call, hWnd);
            }
        } else {
            bool same_size =
                normal.right - normal.left == window->window.right - window->window.left &&
                normal.bottom - normal.top == window->window.bottom - window->window.top;
            uint32_t flags =
                SWP_NOZORDER | SWP_NOACTIVATE | (same_size ? USER32_SWP_SIZE_KEPT : 0U);

            user32_place_window(&call, hWnd, normal, flags);
            if (place.showCmd == SW_SHOWMAXIMIZED) {
                user32_maximize_window(&call, hWnd);
            } else if (place.showCmd == SW_SHOWMINIMIZED) {
                user32_minimize_window(&call, hWnd);
            }
        }
        window = user32_window(hWnd);
        if (window != NULL && !window->visible && place.showCmd != SW_HIDE) {
            user32_show_window(&call, hWnd);
        }
        answer = TRUE;
    }

    gui_gateway_leave(&call);

    return answer;
}
