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

#include "codepage.h"
#include "gui_dialog.h"
#include "gui_frame.h"
#include "gui_keyboard.h"
#include "gui_menu.h"
#include "gui_metrics.h"
#include "libk.h"
#include "process.h"
#include "scheduler.h"
#include "system_sounds.h"
#include "user32_code.h"
#include "user32_internal.h"

/* MessageBeep's kind for the default sound, MB_OK. */
#define DEFAULT_BEEP 0U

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
 * Not built: arrow keys moving among a group, mnemonics and WM_NEXTDLGCTL
 * (PROVISIONAL).
 */

#define WS_TABSTOP 0x00010000U
#define WS_GROUP 0x00020000U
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

/* WM_GETDLGCODE: the key and the message for a key's question, 0 and NULL for any other. */
static uint32_t dialog_code_for(const GuiCall *call, uint32_t hwnd, uint32_t key,
                                uint32_t message_address)
{
    uint32_t code = 0;

    if (hwnd != 0) {
        user32_send(call, hwnd, WM_GETDLGCODE, key, message_address, &code);
    }

    return code;
}

static uint32_t dialog_code(const GuiCall *call, uint32_t hwnd, uint32_t message_address)
{
    return dialog_code_for(call, hwnd, 0, message_address);
}

static bool push_button(uint32_t code)
{
    return (code & (DLGC_DEFPUSHBUTTON | DLGC_UNDEFPUSHBUTTON)) != 0;
}

/* The dialog's child with a control id, or 0. */
uint32_t user32_dialog_item(uint32_t dialog, uint32_t id)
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
 * The dialog's own control a window belongs to: the window itself, or the
 * child of the dialog it sits in, as a combo box's edit sits in its combo
 * box. 0 for a window outside the dialog.
 */
static uint32_t dialog_child_of(uint32_t dialog, uint32_t hwnd)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window = user32_window(hwnd);

    for (uint32_t step = 0; step < GUI_WINDOW_CAPACITY && window != NULL; step++) {
        if (window->parent == dialog) {
            return window->hwnd;
        }
        window = gui_window_parent(windows, window);
    }

    return 0;
}

/* The dialog's controls in the order they were made. */
static uint32_t controls_of(uint32_t dialog, GuiWindowList *controls)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *parent = user32_window(dialog);

    gui_window_list_start(windows, controls);
    for (uint32_t depth = 0; parent != NULL && controls->count < GUI_WINDOW_CAPACITY; depth++) {
        const GuiWindow *child = gui_window_child_at(windows, parent, depth);

        if (child == NULL) {
            break;
        }
        gui_window_list_add(windows, controls, child);
    }

    return controls->count;
}

/* A control listed, or 0 once it is gone, as its HWND would then name nothing. */
static uint32_t control_at(const GuiWindowList *controls, uint32_t index)
{
    return gui_window_list_hwnd(&user32_desktop()->windows, controls, index);
}

/*
 * The dialog's default button made an ordinary one: every control is asked,
 * from @p start round to it, hidden and disabled ones too, and each default
 * push button made an ordinary one (Q31DLGX, arr_push and arr_destroy). A
 * start inside a control, a combo box's edit, starts from that control
 * (Q33COMBO, destroy: cd, cl, then cs).
 */
static void remove_default(const GuiCall *call, uint32_t dialog, uint32_t start)
{
    GuiWindowList controls;
    uint32_t count = controls_of(dialog, &controls);
    uint32_t at = 0;

    start = dialog_child_of(dialog, start);

    for (uint32_t index = 0; index < count; index++) {
        if (control_at(&controls, index) == start) {
            at = index;
        }
    }
    for (uint32_t step = 0; step < count; step++) {
        uint32_t control = control_at(&controls, (at + step) % count);

        if (user32_window(control) != NULL &&
            (dialog_code(call, control, 0) & DLGC_DEFPUSHBUTTON) != 0) {
            set_default(call, control, false);
        }
    }
}

/*
 * The default button, as the focus moves from @p old to @p now: the new focus
 * is asked, and nothing more when it did not move; when either is a push
 * button every default one is made ordinary; a new focus that is an ordinary
 * push button becomes the default; otherwise the dialog's default one does,
 * unless it is already, is no push button, or is disabled. A push button that
 * was the default and took the focus is left ordinary, as Windows 95 leaves it
 * (Q31DLGX, ndc_push).
 */
static void check_default(const GuiCall *call, uint32_t dialog, uint32_t old, uint32_t now)
{
    uint32_t now_code = now != 0 ? dialog_code(call, now, 0) : 0;

    if (old == now) {
        return;
    }

    /* A window off the dialog, the focus before the dialog had it, is not asked (Q28DLG). */
    uint32_t old_code = old != 0 && in_dialog(old, dialog) ? dialog_code(call, old, 0) : 0;

    if (push_button(old_code) || push_button(now_code)) {
        remove_default(call, dialog, now);
    }
    if ((now_code & DLGC_UNDEFPUSHBUTTON) != 0) {
        set_default(call, now, true);
        return;
    }

    uint32_t current = user32_dialog_item(dialog, default_id(call, dialog));
    const GuiWindow *button = user32_window(current);

    if (button == NULL) {
        return;
    }

    uint32_t code = dialog_code(call, current, 0);

    if ((code & DLGC_DEFPUSHBUTTON) != 0 || (code & DLGC_UNDEFPUSHBUTTON) == 0) {
        return;
    }
    button = user32_window(current);
    if (button != NULL && (button->style & WS_DISABLED) == 0) {
        set_default(call, current, true);
    }
}

void user32_dialog_check_default(const GuiCall *call, uint32_t dialog, uint32_t old, uint32_t now)
{
    check_default(call, dialog, old, now);
}

/* A dialog losing the activation takes the default frame off its buttons (Q31DLGX, arr_destroy). */
void user32_dialog_remove_default(const GuiCall *call, uint32_t dialog, uint32_t focus)
{
    remove_default(call, dialog, focus);
}

/*
 * The focus as the dialog's keys move it: a control that keeps a selection has
 * all its text selected, as (0, -2), then takes the focus (Q31DLGX, ndc_prev).
 */
static void dialog_set_focus(const GuiCall *call, uint32_t hwnd)
{
    if ((dialog_code(call, hwnd, 0) & DLGC_HASSETSEL) != 0) {
        user32_send(call, hwnd, EM_SETSEL, 0, 0xFFFFFFFEU, NULL);
    }
    user32_set_focus(call, hwnd);
}

static bool can_take_focus(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    return window != NULL && window->visible && (window->style & WS_DISABLED) == 0;
}

/*
 * GetNextDlgTabItem's walk: from @p from, or from either end when it is not
 * a control, round the controls to the next one that is shown, enabled and
 * a tab stop; @p from itself when there is none. A radio button is a tab
 * stop only while checked, as BM_SETCHECK moves the style (Q31DLGX,
 * ndc_next and ndc_prev).
 */
uint32_t user32_next_tab_stop(uint32_t dialog, uint32_t from, bool backwards)
{
    GuiWindowList controls;
    uint32_t count = controls_of(dialog, &controls);
    uint32_t at = count;

    if (count == 0) {
        return 0;
    }
    from = dialog_child_of(dialog, from);
    for (uint32_t index = 0; index < count; index++) {
        if (from != 0 && control_at(&controls, index) == from) {
            at = index;
        }
    }

    uint32_t steps = at == count ? count : count - 1;
    uint32_t base = at == count ? (backwards ? 0 : count - 1) : at;

    for (uint32_t step = 1; step <= steps; step++) {
        uint32_t index = backwards ? (base + count - step % count) % count : (base + step) % count;
        const GuiWindow *control = user32_window(control_at(&controls, index));

        if (control != NULL && can_take_focus(control_at(&controls, index)) &&
            (control->style & WS_TABSTOP) != 0) {
            return control_at(&controls, index);
        }
    }

    return at == count ? 0 : from;
}

/* Tab, or WM_NEXTDLGCTL's direction: the next tab stop takes the focus (Q31DLGX, ndc_next). */
static void tab(const GuiCall *call, uint32_t dialog, bool backwards)
{
    uint32_t old = user32_desktop()->focus;
    uint32_t next = user32_next_tab_stop(dialog, old, backwards);

    if (next == 0) {
        return;
    }
    dialog_set_focus(call, next);
    check_default(call, dialog, old, next);
}

#define BM_CLICK 0x00F5U
#define BUTTON_TYPE_MASK 0x000FU
#define BS_AUTORADIOBUTTON_TYPE 0x0009U
#define BUTTON_CHECKED 0x0003U
#define SS_NOPREFIX 0x0080U

/*
 * From no control of the dialog, the first control comes next and nothing
 * before (Q31DLGX, arr_group: null and m).
 */
uint32_t user32_next_group_item(uint32_t dialog, uint32_t from, bool backwards)
{
    GuiWindowList controls;
    uint32_t count = controls_of(dialog, &controls);
    uint32_t at = count;

    from = dialog_child_of(dialog, from);
    for (uint32_t index = 0; index < count; index++) {
        if (from != 0 && control_at(&controls, index) == from) {
            at = index;
        }
    }
    if (count == 0) {
        return 0;
    }
    if (at == count) {
        return backwards ? 0 : control_at(&controls, 0);
    }

    uint32_t start = at;
    uint32_t end = at + 1;

    while (start > 0 && (user32_window(control_at(&controls, start))->style & WS_GROUP) == 0) {
        start--;
    }
    while (end < count && (user32_window(control_at(&controls, end))->style & WS_GROUP) == 0) {
        end++;
    }

    for (uint32_t step = 1; step < end - start; step++) {
        uint32_t index = backwards ? start + (at - start + (end - start) - step) % (end - start)
                                   : start + (at - start + step) % (end - start);

        if (can_take_focus(control_at(&controls, index))) {
            return control_at(&controls, index);
        }
    }

    return control_at(&controls, at);
}

/* The focus moved as Tab moves it: an edit's text all selected, the default frame following. */
void user32_dialog_move_focus(const GuiCall *call, uint32_t dialog, uint32_t next)
{
    uint32_t old = user32_desktop()->focus;

    dialog_set_focus(call, next);
    check_default(call, dialog, old, next);
}

/*
 * A new dialog's first focus: the control is asked for its dialog code, and
 * the focus it then gets activates the dialog, so it is asked before the
 * activation (Q33COMBO, dlg: GETDLGCODE cs before m's NCACTIVATE).
 */
void user32_dialog_first_focus(const GuiCall *call, uint32_t dialog, uint32_t next)
{
    uint32_t old = user32_desktop()->focus;

    if ((dialog_code(call, next, 0) & DLGC_HASSETSEL) != 0) {
        user32_send(call, next, EM_SETSEL, 0, 0xFFFFFFFEU, NULL);
    }

    const GuiWindow *made = user32_window(dialog);

    if (made != NULL && made->parent == 0 && user32_desktop()->active != dialog) {
        user32_activate(call, dialog, WA_ACTIVE | USER32_ACTIVATE_FOR_FOCUS);
    }
    user32_set_focus(call, next);
    check_default(call, dialog, old, next);
}

/*
 * A control's mnemonic typed, with Alt or, when the focus takes no
 * characters, without: the controls are searched from the one after the
 * focus, round to it. A label hands the focus to the control after it; a
 * push button is clicked; a check box or radio button is given the focus
 * and clicked (Q24FIND, Alt+C and Alt+U); anything else takes the focus.
 * Hidden and disabled controls do not answer, nor does text with
 * SS_NOPREFIX.
 */
static bool mnemonic(const GuiCall *call, uint32_t dialog, uint32_t character)
{
    GuiWindowList controls;
    uint32_t count = controls_of(dialog, &controls);
    uint32_t focus = user32_desktop()->focus;
    uint32_t focused = dialog_child_of(dialog, focus);
    uint32_t start = 0;

    for (uint32_t index = 0; index < count; index++) {
        if (focused != 0 && control_at(&controls, index) == focused) {
            start = index + 1;
        }
    }

    for (uint32_t step = 0; step < count; step++) {
        uint32_t at = (start + step) % count;
        const GuiWindow *control = user32_window(control_at(&controls, at));

        if (control == NULL || !can_take_focus(control_at(&controls, at))) {
            continue;
        }

        uint32_t code = dialog_code(call, control_at(&controls, at), 0);
        char key = gui_menu_mnemonic(gui_window_text(&user32_desktop()->windows, control));

        if (key == 0 || ((code & DLGC_STATIC) != 0 && (control->style & SS_NOPREFIX) != 0) ||
            codepage_upper_1252((uint8_t) key) != codepage_upper_1252((uint8_t) character)) {
            continue;
        }

        if ((code & DLGC_STATIC) != 0) {
            for (uint32_t next = 1; next < count; next++) {
                uint32_t candidate = control_at(&controls, (at + next) % count);

                if (can_take_focus(candidate) &&
                    (dialog_code(call, candidate, 0) & DLGC_STATIC) == 0) {
                    user32_dialog_move_focus(call, dialog, candidate);
                    break;
                }
            }
        } else if (push_button(code)) {
            user32_send(call, control_at(&controls, at), BM_CLICK, 0, 0, NULL);
        } else if ((code & DLGC_BUTTON) != 0) {
            check_default(call, dialog, focus, control_at(&controls, at));
            user32_send(call, control_at(&controls, at), BM_CLICK, 0, 0, NULL);
        } else {
            user32_dialog_move_focus(call, dialog, control_at(&controls, at));
        }
        return true;
    }

    return false;
}

/*
 * What Enter and Escape do: WM_COMMAND from the control with that id, as a
 * click on it would send. A disabled one only beeps, as an installer's Close
 * button must while it works (PROVISIONAL).
 */
static void command(const GuiCall *call, uint32_t dialog, uint32_t id)
{
    uint32_t hwnd = user32_dialog_item(dialog, id);
    const GuiWindow *control = user32_window(hwnd);

    if (control != NULL && (control->style & WS_DISABLED) != 0) {
        (void) system_sound_request(DEFAULT_BEEP);
        return;
    }
    user32_send(call, dialog, WM_COMMAND, pack(id, BN_CLICKED), hwnd, NULL);
}

/*
 * An arrow moves the focus round the focused control's group (Q31DLGX,
 * arr_*): the control it reaches is asked about the key; a push button takes
 * the focus, a radio button too and is clicked when it is an automatic one
 * not yet checked, a label does not, and anything else takes the focus.
 * The default frame follows each move.
 *
 * From Wine's IsDialogMessageW (user32/dialog.c), changed from September 2026 on.
 */
static void arrow(const GuiCall *call, uint32_t dialog, uint32_t focus, uint32_t key,
                  uint32_t message_address)
{
    uint32_t next = user32_next_group_item(dialog, focus, key == VK_LEFT || key == VK_UP);

    if (next == 0) {
        return;
    }

    uint32_t code = dialog_code_for(call, next, key, message_address);

    if ((code & DLGC_STATIC) != 0 && !push_button(code) && (code & DLGC_RADIOBUTTON) == 0) {
        return;
    }

    dialog_set_focus(call, next);
    check_default(call, dialog, focus, next);

    const GuiWindow *control = user32_window(next);

    if ((code & DLGC_RADIOBUTTON) != 0 && control != NULL &&
        (control->style & BUTTON_TYPE_MASK) == BS_AUTORADIOBUTTON_TYPE &&
        (control->control_state & BUTTON_CHECKED) == 0) {
        user32_send(call, next, BM_CLICK, TRUE, 0, NULL);
    }
}

/* From Wine's IsDialogMessageW (user32/dialog.c), changed from September 2026 on. */
static uint32_t key_down(const GuiCall *call, uint32_t dialog, const MSG *message,
                         uint32_t message_address)
{
    uint32_t focus = user32_desktop()->focus;
    uint32_t code = dialog_code_for(call, focus, message->wParam, message_address);

    if ((code & DLGC_WANTALLKEYS) == 0) {
        switch (message->wParam) {
        case VK_TAB:
            if ((code & DLGC_WANTTAB) == 0) {
                tab(call, dialog, (user32_desktop()->key_state[VK_SHIFT] & GUI_KEY_DOWN) != 0);
                return DIALOG_TAKEN;
            }
            break;
        case VK_RETURN: {
            /*
             * Whether the focus is the default push button is asked again,
             * without the key (Q33COMBO, enter_shut: GETDLGCODE w=0 l=0,
             * DM_GETDEFID). One that is not, as SetFocus leaves it, does not
             * count (PROVISIONAL).
             */
            bool button = (dialog_code_for(call, focus, 0, 0) & DLGC_DEFPUSHBUTTON) != 0;
            const GuiWindow *focused = user32_window(focus);
            uint32_t id =
                button && focused != NULL ? focused->id & 0xFFFFU : default_id(call, dialog);

            command(call, dialog, id);
            return DIALOG_TAKEN;
        }
        case VK_ESCAPE:
            command(call, dialog, IDCANCEL);
            return DIALOG_TAKEN;
        case VK_LEFT:
        case VK_UP:
        case VK_RIGHT:
        case VK_DOWN:
            if ((code & DLGC_WANTARROWS) == 0) {
                arrow(call, dialog, focus, message->wParam, message_address);
                return DIALOG_TAKEN;
            }
            break;
        default:
            break;
        }
    }

    (void) user32_translate(call, message);

    return DIALOG_DISPATCH;
}

/* From Wine's IsDialogMessageW (user32/dialog.c), changed from September 2026 on. */
uint32_t user32_dialog_key(const GuiCall *call, uint32_t dialog, const MSG *message,
                           uint32_t message_address)
{
    const GuiWindow *window = user32_window(dialog);

    if (window == NULL || window->owner_tid != call->context.tid ||
        !in_dialog(message->hwnd, dialog)) {
        return DIALOG_NOT_MINE;
    }

    switch (message->message) {
    case WM_KEYDOWN:
        return key_down(call, dialog, message, message_address);
    case WM_CHAR: {
        /*
         * A character is the control's when it wants characters, Enter and
         * Escape typed in an edit included (Q33COMBO, type_esc: the Escape
         * typed is asked about, then the edit has it). Otherwise a mnemonic,
         * or a character only Tab, Enter or Escape would make, is the
         * dialog's.
         */
        uint32_t code =
            dialog_code_for(call, user32_desktop()->focus, message->wParam, message_address);

        if ((code & (DLGC_WANTCHARS | DLGC_WANTALLKEYS)) != 0) {
            return DIALOG_DISPATCH;
        }
        if (message->wParam == '\t' || message->wParam == '\r' || message->wParam == 0x1B) {
            return DIALOG_TAKEN;
        }
        return mnemonic(call, dialog, message->wParam) ? DIALOG_TAKEN : DIALOG_DISPATCH;
    }
    /*
     * Every key message dispatched is translated first: Alt let go after
     * keypad digits makes a character (Q33COMBO, altdn_d).
     */
    case WM_SYSKEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYUP:
        (void) user32_translate(call, message);
        return DIALOG_DISPATCH;
    case WM_SYSCHAR:
        return mnemonic(call, dialog, message->wParam) ? DIALOG_TAKEN : DIALOG_DISPATCH;
    case WM_LBUTTONDOWN:
        /* The default frame is settled before the control takes the focus (Q16EDIT, click). */
        if (message->hwnd != user32_desktop()->focus && message->hwnd != dialog) {
            check_default(call, dialog, user32_desktop()->focus, message->hwnd);
        }
        return DIALOG_DISPATCH;
    default:
        return DIALOG_DISPATCH;
    }
}

uint32_t user32_dialog_message(uint32_t dialog, uint32_t message_address)
{
    GuiCall call;
    MSG message;
    uint32_t result = DIALOG_NOT_MINE;

    gui_gateway_enter(&call, GuiOpDialogMessage);

    /* The message filters see it first, the program's own MSG (PROVISIONAL). */
    if (process_copy_in(&message, (const void *) (uintptr_t) message_address, sizeof(message))) {
        if (user32_call_msg_filter(&call, message_address, USER32_MSGF_DIALOGBOX)) {
            result = DIALOG_TAKEN;
        } else {
            result = user32_dialog_key(&call, dialog, &message, message_address);
        }
    }

    gui_gateway_leave(&call);

    return result;
}

/*
 * A message sent to one of the caller's own windows is answered by its
 * procedure at once; another thread's waits for that thread to answer it,
 * however long that takes (ADR-202, Q63WIN serve). A window that is no
 * window, or whose thread has ended, answers 0.
 */
bool user32_send_any(GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                     uint32_t lparam, uint32_t *result_out)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t result = 0;
    bool answered;

    if (window != NULL && window->owner_tid != call->context.tid) {
        answered = user32_send_between(call, window, message, wparam, lparam, SMTO_NORMAL, false, 0,
                                       &result);
    } else {
        answered = user32_send(call, hwnd, message, wparam, lparam, &result);
    }
    if (result_out != NULL) {
        *result_out = answered ? result : 0;
    }

    return answered;
}

void user32_broadcast_windows(GuiWindowList *list, bool owned)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window;

    gui_window_list_start(windows, list);
    for (uint32_t depth = 0; (window = gui_window_at_depth(windows, depth)) != NULL; depth++) {
        if (window->parent == 0 && window->owner_tid != 0 && (owned || window->owner_hwnd == 0)) {
            gui_window_list_add(windows, list, window);
        }
    }
}

/* SendMessageTimeoutA's wait is counted in the PIT's ticks, rounded up. */
#define MILLISECONDS_PER_TICK 10U

typedef enum
{
    BroadcastSend,
    BroadcastTimeout,
    BroadcastNotify
} broadcast_kind_t;

/*
 * A message sent to HWND_BROADCAST's windows one at a time, each answered
 * before the next: a busy thread's holds the caller up (W3: Q103BCH, 3729
 * ms for a thread asleep 4 s), which answers what is sent to it meanwhile.
 * With a time, each window is given all of it (PROVISIONAL: W3 measured one
 * busy window). A notice waits for no thread but the caller's own. No
 * window's answer comes back.
 */
static void broadcast(GuiCall *call, broadcast_kind_t kind, uint32_t message, uint32_t wparam,
                      uint32_t lparam, uint32_t flags, uint32_t timeout)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindowList list;

    user32_broadcast_windows(&list, true);
    for (uint32_t index = 0; index < list.count; index++) {
        const GuiWindow *window = gui_window_list_at(windows, &list, index);
        uint32_t answer = 0;

        if (window == NULL) {
            continue;
        }
        if (window->owner_tid == call->context.tid) {
            (void) user32_send(call, window->hwnd, message, wparam, lparam, &answer);
        } else if (kind == BroadcastNotify) {
            user32_notify(window, message, wparam, lparam);
        } else {
            uint32_t deadline =
                scheduler_ticks() + (timeout + MILLISECONDS_PER_TICK - 1) / MILLISECONDS_PER_TICK;

            (void) user32_send_between(call, window, message, wparam, lparam,
                                       kind == BroadcastTimeout ? flags : SMTO_NORMAL,
                                       kind == BroadcastTimeout, deadline, &answer);
        }
    }
}

/* To HWND_BROADCAST: every window sent the message, and 1 (W2). */
DWORD WINAPI u32_SendMessageA(DWORD hWnd, DWORD Msg, DWORD wParam, DWORD lParam)
{
    GuiCall call;
    uint32_t result = 0;

    gui_gateway_enter(&call, GuiOpSendMessage);
    if (user32_is_broadcast(hWnd)) {
        broadcast(&call, BroadcastSend, Msg, wParam, lParam, SMTO_NORMAL, 0);
        result = 1;
    } else {
        (void) user32_send_any(&call, hWnd, Msg, wParam, lParam, &result);
    }
    gui_gateway_leave(&call);

    return result;
}

/*
 * What a destroyed window leaves in the result: Windows 95 writes a value
 * Q80SHL could only tell was neither 0 nor an icon (80:128), so any other
 * value does (PROVISIONAL).
 */
#define DEAD_WINDOW_RESULT 0xFFFFFFFFU

/*
 * As TASKMAN asks a task for its icon (Q80SHL smto): a window of the caller's
 * thread answers at once, another thread's within the time given or not at
 * all. A thread busy inside a message makes the caller wait the whole time,
 * whatever the flags, and answers 0 with 0 in the result; a message that
 * timed out is never delivered later; SMTO_BLOCK only stops the caller from
 * answering what others send it while it waits. A NULL result is not written
 * to, and the last error is never touched. To HWND_BROADCAST: every window
 * sent the message with the time each, 1, and 0 in the result (W2).
 */
DWORD WINAPI u32_SendMessageTimeoutA(DWORD hWnd, DWORD Msg, DWORD wParam, DWORD lParam,
                                     DWORD fuFlags, DWORD uTimeout, DWORD lpdwResult)
{
    GuiCall call;
    uint32_t result = 0;
    DWORD answer = 0;

    gui_gateway_enter(&call, GuiOpSendMessage);

    const GuiWindow *window = user32_window(hWnd);

    if (user32_is_broadcast(hWnd)) {
        broadcast(&call, BroadcastTimeout, Msg, wParam, lParam, fuFlags, uTimeout);
        answer = 1;
    } else if (window == NULL) {
        result = DEAD_WINDOW_RESULT;
    } else if (window->owner_tid == call.context.tid) {
        answer = user32_send(&call, hWnd, Msg, wParam, lParam, &result) ? 1 : 0;
    } else {
        uint32_t deadline =
            scheduler_ticks() + (uTimeout + MILLISECONDS_PER_TICK - 1) / MILLISECONDS_PER_TICK;

        answer = user32_send_between(&call, window, Msg, wParam, lParam, fuFlags, true, deadline,
                                     &result)
                     ? 1
                     : 0;
        if (answer == 0) {
            result = 0;
        }
    }

    if (lpdwResult != 0) {
        (void) process_copy_out((void *) (uintptr_t) lpdwResult, &result, sizeof(result));
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * Whether the caller is answering a message another thread sent it (Q63WIN
 * serve: insend=1 in the procedure answering another process's send).
 */
BOOL WINAPI u32_InSendMessage(void)
{
    GuiCall call;
    BOOL answer;

    gui_gateway_enter(&call, GuiOpQuery);
    answer = user32_in_send(&call) ? TRUE : FALSE;
    gui_gateway_leave(&call);

    return answer;
}

/*
 * A window of the calling thread is sent the message at once. Another
 * thread's is left a notice its own thread delivers when it next asks for
 * a message, and the caller does not wait for it (Q43USER, notify: TRUE
 * both times, the other thread's procedure not yet called when it
 * returned, and called once after). Not a window: FALSE (PROVISIONAL).
 * To HWND_BROADCAST: every window told, and TRUE (W2).
 */
BOOL WINAPI u32_SendNotifyMessageA(DWORD hWnd, DWORD Msg, DWORD wParam, DWORD lParam)
{
    GuiCall call;
    BOOL answer = FALSE;

    gui_gateway_enter(&call, GuiOpSendMessage);

    const GuiWindow *window = user32_window(hWnd);

    if (user32_is_broadcast(hWnd)) {
        broadcast(&call, BroadcastNotify, Msg, wParam, lParam, SMTO_NORMAL, 0);
        answer = TRUE;
    } else if (window != NULL) {
        if (window->owner_tid == call.context.tid) {
            (void) user32_send(&call, hWnd, Msg, wParam, lParam, NULL);
        } else {
            user32_notify(window, Msg, wParam, lParam);
        }
        answer = TRUE;
    }

    gui_gateway_leave(&call);

    return answer;
}

#define BM_SETCHECK 0x00F1U

/*
 * The system font's base units, the average of its 52 letters across and its
 * height down (Q35FONT base: 8, 16), in the low and high words.
 */
LONG WINAPI u32_GetDialogBaseUnits(void)
{
    GuiCall call;
    GuiFontRequest request;
    GfxFace face;

    gui_gateway_enter(&call, GuiOpQuery);

    (void) gui_gdi_font_request(&user32_desktop()->gdi, gui_gdi_stock(GUI_STOCK_SYSTEM_FONT),
                                &request);
    face = gui_font_choose(gfx_font_at(0), gfx_font_count(), &request);

    gui_gateway_leave(&call);

    return (LONG) (((uint32_t) gfx_face_height(&face) << 16) |
                   ((uint32_t) gui_font_base_width(&face) & 0xFFFFU));
}

/*
 * Every field on its own, with the dialog's base units: a dialog unit
 * across is a quarter of one, down an eighth, rounded half up (Q18RES).
 * A window that was not made from a template has none (PROVISIONAL).
 */
BOOL WINAPI u32_MapDialogRect(DWORD hDlg, RECT *lpRect)
{
    GuiCall call;
    RECT rect;
    BOOL mapped = FALSE;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hDlg);

    if (window != NULL && window->dialog_base_x != 0 &&
        process_copy_in(&rect, lpRect, sizeof(rect))) {
        rect.left = gui_dialog_x(rect.left, window->dialog_base_x);
        rect.right = gui_dialog_x(rect.right, window->dialog_base_x);
        rect.top = gui_dialog_y(rect.top, window->dialog_base_y);
        rect.bottom = gui_dialog_y(rect.bottom, window->dialog_base_y);
        mapped = process_copy_out(lpRect, &rect, sizeof(rect)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return mapped;
}

/* The whole id is compared: one past 16 bits names no control (Q31DLGX, ex_create). */
DWORD WINAPI u32_GetDlgItem(DWORD hDlg, LONG nIDDlgItem)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    uint32_t hwnd = user32_dialog_item(hDlg, (uint32_t) nIDDlgItem);

    gui_gateway_leave(&call);

    return hwnd;
}

/*
 * Another thread's dialog's item too, as SendMessageA would tell it
 * (ADR-202); another process's item keeps the text alone (Q100DLGX).
 */
BOOL WINAPI u32_SetDlgItemTextA(DWORD hDlg, LONG nIDDlgItem, const char *lpString)
{
    GuiCall call;
    BOOL told = FALSE;

    gui_gateway_enter(&call, GuiOpDialogItem);

    uint32_t hwnd = user32_dialog_item(hDlg, (uint32_t) nIDDlgItem & 0xFFFFU);

    if (hwnd != 0 && user32_text_kept_only(&call, hwnd)) {
        told = user32_keep_program_text(hwnd, lpString) ? TRUE : FALSE;
    } else if (hwnd != 0) {
        told = user32_send_any(&call, hwnd, WM_SETTEXT, 0, (uint32_t) (uintptr_t) lpString, NULL)
                   ? TRUE
                   : FALSE;
    }

    gui_gateway_leave(&call);

    return told;
}

/*
 * Every control from the first id to the last is checked or unchecked, so
 * an id outside the range checks nothing; the answer is TRUE whatever is
 * there (Q18RES).
 */
BOOL WINAPI u32_CheckRadioButton(DWORD hDlg, LONG nIDFirstButton, LONG nIDLastButton,
                                 LONG nIDCheckButton)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDialogItem);

    uint32_t first = (uint32_t) nIDFirstButton & 0xFFFFU;
    uint32_t last = (uint32_t) nIDLastButton & 0xFFFFU;

    for (uint32_t id = first; id <= last; id++) {
        uint32_t hwnd = user32_dialog_item(hDlg, id);

        if (hwnd != 0) {
            user32_send(&call, hwnd, BM_SETCHECK, id == (uint32_t) nIDCheckButton ? 1U : 0U, 0,
                        NULL);
        }
    }

    gui_gateway_leave(&call);

    return TRUE;
}

/* TRUE even when there is no such control (Q18RES). */
BOOL WINAPI u32_CheckDlgButton(DWORD hDlg, LONG nIDButton, DWORD uCheck)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDialogItem);

    uint32_t hwnd = user32_dialog_item(hDlg, (uint32_t) nIDButton & 0xFFFFU);

    if (hwnd != 0) {
        (void) user32_send_any(&call, hwnd, BM_SETCHECK, uCheck, 0, NULL);
    }

    gui_gateway_leave(&call);

    return TRUE;
}

/* SendMessageA to the item, or 0 when the dialog has none with that id. */
DWORD WINAPI u32_SendDlgItemMessageA(DWORD hDlg, LONG nIDDlgItem, DWORD Msg, DWORD wParam,
                                     DWORD lParam)
{
    GuiCall call;
    uint32_t result = 0;

    gui_gateway_enter(&call, GuiOpDialogItem);

    uint32_t hwnd = user32_dialog_item(hDlg, (uint32_t) nIDDlgItem & 0xFFFFU);

    if (hwnd == 0 || !user32_send_any(&call, hwnd, Msg, wParam, lParam, &result)) {
        result = 0;
    }

    gui_gateway_leave(&call);

    return result;
}
