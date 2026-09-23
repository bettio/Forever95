/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1993, 1994, 1996 Alexandre Julliard (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

#include "user32.h"

#include "gui_keyboard.h"
#include "libk.h"
#include "process.h"
#include "user32_code.h"
#include "user32_internal.h"

/*
 * The dialog manager's keyboard, for a window a program treats as a dialog
 * by calling IsDialogMessageA in its loop (ADR-098). Everything for the
 * window or its children is the dialog's to take: Tab moves the focus
 * among the controls with WS_TABSTOP, in the order they were made, and
 * selects all of an EDIT's text as it arrives; Enter presses the default
 * button, Escape Cancel; and the default button's black frame follows the
 * focus among the push buttons. Everything else is translated and handed
 * back to be dispatched in the program's own mode (Q16EDIT).
 *
 * Not built: arrow keys moving among a group, mnemonics, WM_NEXTDLGCTL and
 * dialogs made from templates (PROVISIONAL).
 */

#define WS_TABSTOP 0x00010000U
#define WS_DISABLED 0x08000000U
#define BM_SETSTYLE 0x00F4U

#define DIALOG_NOT_MINE 0U
#define DIALOG_TAKEN 1U
#define DIALOG_DISPATCH 2U

static uint32_t pack(uint32_t low, uint32_t high)
{
    return (low & 0xFFFFU) | (high << 16);
}

/* Whether @p hwnd is the dialog or sits on it. */
static bool in_dialog(uint32_t hwnd, uint32_t dialog)
{
    GuiWindows *windows = &user32_desktop()->windows;

    for (const GuiWindow *window = user32_window(hwnd); window != NULL;
         window = gui_window_parent(windows, window)) {
        if (window->hwnd == dialog) {
            return true;
        }
    }

    return false;
}

static uint32_t dialog_code(const GuiCall *call, uint32_t hwnd, uint32_t message_address)
{
    uint32_t code = 0;

    if (hwnd != 0) {
        user32_send(call, hwnd, WM_GETDLGCODE, 0, message_address, &code);
    }

    return code;
}

static bool push_button(uint32_t code)
{
    return (code & (DLGC_DEFPUSHBUTTON | DLGC_UNDEFPUSHBUTTON)) != 0;
}

/* The dialog's child with a control id, or 0. */
static uint32_t item(uint32_t dialog, uint32_t id)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *parent = user32_window(dialog);

    for (uint32_t depth = 0; parent != NULL; depth++) {
        const GuiWindow *child = gui_window_child_at(windows, parent, depth);

        if (child == NULL) {
            return 0;
        }
        if ((child->id & 0xFFFFU) == id) {
            return child->hwnd;
        }
    }

    return 0;
}

/* The default button's id: what DM_GETDEFID answers, or IDOK when it says nothing. */
static uint32_t default_id(const GuiCall *call, uint32_t dialog)
{
    uint32_t answer = 0;

    user32_send(call, dialog, DM_GETDEFID, 0, 0, &answer);

    return (answer >> 16) == DC_HASDEFID ? answer & 0xFFFFU : IDOK;
}

static void set_default(const GuiCall *call, uint32_t hwnd, bool is_default)
{
    if (hwnd != 0) {
        user32_send(call, hwnd, BM_SETSTYLE, is_default ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON, TRUE,
                    NULL);
    }
}

/*
 * As the focus moves from @p old to @p now, the default frame moves with it
 * onto a push button, or back to the dialog's default one when it leaves
 * them; only between two push buttons is the dialog not asked which that is
 * (Q16EDIT, click and tab1 to tab3).
 */
static void follow_default(const GuiCall *call, uint32_t dialog, uint32_t old, uint32_t now)
{
    uint32_t old_code = dialog_code(call, old, 0);
    uint32_t now_code = dialog_code(call, now, 0);

    if (push_button(now_code)) {
        if (push_button(old_code)) {
            if (old != now) {
                set_default(call, old, false);
            }
        } else {
            uint32_t current = item(dialog, default_id(call, dialog));

            if (current != now) {
                set_default(call, current, false);
            }
        }
        set_default(call, now, true);
        return;
    }

    uint32_t current = item(dialog, default_id(call, dialog));

    if (push_button(old_code)) {
        set_default(call, old, false);
        set_default(call, current, true);
    }
}

/* The dialog's children that Tab stops at, in the order they were made. */
static uint32_t tab_stops(uint32_t dialog, uint32_t *stops, uint32_t capacity)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *parent = user32_window(dialog);
    uint32_t found = 0;

    for (uint32_t depth = 0; parent != NULL && found < capacity; depth++) {
        const GuiWindow *child = gui_window_child_at(windows, parent, depth);

        if (child == NULL) {
            break;
        }
        if (child->visible && (child->style & WS_TABSTOP) != 0 &&
            (child->style & WS_DISABLED) == 0) {
            stops[found++] = child->hwnd;
        }
    }

    return found;
}

static void tab(const GuiCall *call, uint32_t dialog, bool backwards)
{
    uint32_t stops[GUI_WINDOW_CAPACITY];
    uint32_t count = tab_stops(dialog, stops, GUI_WINDOW_CAPACITY);
    uint32_t old = user32_desktop()->focus;
    uint32_t at = count;

    if (count == 0) {
        return;
    }

    for (uint32_t index = 0; index < count; index++) {
        if (stops[index] == old) {
            at = index;
        }
    }

    uint32_t next;

    if (at == count) {
        next = backwards ? stops[count - 1] : stops[0];
    } else {
        next = stops[(at + (backwards ? count - 1 : 1)) % count];
    }

    if ((dialog_code(call, next, 0) & DLGC_HASSETSEL) != 0) {
        user32_send(call, next, EM_SETSEL, 0, 0xFFFFFFFFU, NULL);
    }
    user32_set_focus(call, next);
    follow_default(call, dialog, old, next);
}

/* WM_COMMAND to the dialog from the control with that id, as a click on it would send. */
static void command(const GuiCall *call, uint32_t dialog, uint32_t id)
{
    user32_send(call, dialog, WM_COMMAND, pack(id, BN_CLICKED), item(dialog, id), NULL);
}

/* From Wine's IsDialogMessageW (user32/dialog.c), changed from September 2026 on. */
static uint32_t key_down(const GuiCall *call, uint32_t dialog, const MSG *message,
                         uint32_t message_address)
{
    uint32_t focus = user32_desktop()->focus;
    uint32_t code = dialog_code(call, focus, message_address);

    if ((code & DLGC_WANTALLKEYS) == 0) {
        switch (message->wParam) {
        case VK_TAB:
            if ((code & DLGC_WANTTAB) == 0) {
                tab(call, dialog, (user32_desktop()->key_state[VK_SHIFT] & GUI_KEY_DOWN) != 0);
                return DIALOG_TAKEN;
            }
            break;
        case VK_RETURN: {
            const GuiWindow *focused = user32_window(focus);
            uint32_t id = push_button(code) && focused != NULL ? focused->id & 0xFFFFU
                                                               : default_id(call, dialog);

            command(call, dialog, id);
            return DIALOG_TAKEN;
        }
        case VK_ESCAPE:
            command(call, dialog, IDCANCEL);
            return DIALOG_TAKEN;
        default:
            break;
        }
    }

    (void) user32_translate(call, message);

    return DIALOG_DISPATCH;
}

uint32_t user32_dialog_message(uint32_t dialog, uint32_t message_address)
{
    GuiCall call;
    MSG message;
    uint32_t result = DIALOG_NOT_MINE;

    gui_gateway_enter(&call, GuiOpDialogMessage);

    const GuiWindow *window = user32_window(dialog);

    if (window != NULL && window->owner_tid == call.context.tid &&
        process_copy_in(&message, (const void *) (uintptr_t) message_address, sizeof(message)) &&
        in_dialog(message.hwnd, dialog)) {
        switch (message.message) {
        case WM_KEYDOWN:
            result = key_down(&call, dialog, &message, message_address);
            break;
        case WM_CHAR:
            /* A character only Tab, Enter or Escape would make belongs to the dialog. */
            result = message.wParam == '\t' || message.wParam == '\r' || message.wParam == 0x1B
                         ? DIALOG_TAKEN
                         : DIALOG_DISPATCH;
            break;
        case WM_LBUTTONDOWN:
            /* The default frame is settled before the control takes the focus (Q16EDIT, click). */
            if (message.hwnd != user32_desktop()->focus && message.hwnd != dialog) {
                follow_default(&call, dialog, user32_desktop()->focus, message.hwnd);
            }
            result = DIALOG_DISPATCH;
            break;
        default:
            result = DIALOG_DISPATCH;
            break;
        }
    }

    gui_gateway_leave(&call);

    return result;
}

/*
 * A message sent to one of the caller's own windows, answered by its
 * procedure; another thread's would need the send between threads, and is
 * answered 0 (PROVISIONAL).
 */
DWORD WINAPI u32_SendMessageA(DWORD hWnd, DWORD Msg, DWORD wParam, DWORD lParam)
{
    GuiCall call;
    uint32_t result = 0;

    gui_gateway_enter(&call, GuiOpSendMessage);

    if (!user32_send(&call, hWnd, Msg, wParam, lParam, &result)) {
        result = 0;
    }

    gui_gateway_leave(&call);

    return result;
}
