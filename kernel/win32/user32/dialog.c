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
 * Not built: arrow keys moving among a group, mnemonics and WM_NEXTDLGCTL
 * (PROVISIONAL).
 */

#define WS_TABSTOP 0x00010000U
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
            uint32_t current = user32_dialog_item(dialog, default_id(call, dialog));

            if (current != now) {
                set_default(call, current, false);
            }
        }
        set_default(call, now, true);
        return;
    }

    uint32_t current = user32_dialog_item(dialog, default_id(call, dialog));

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

#define BM_CLICK 0x00F5U
#define SS_NOPREFIX 0x0080U

/* The dialog's controls in the order they were made, and where the focus is among them. */
static uint32_t controls_of(uint32_t dialog, uint32_t *controls, uint32_t capacity)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *parent = user32_window(dialog);
    uint32_t found = 0;

    for (uint32_t depth = 0; parent != NULL && found < capacity; depth++) {
        const GuiWindow *child = gui_window_child_at(windows, parent, depth);

        if (child == NULL) {
            break;
        }
        controls[found++] = child->hwnd;
    }

    return found;
}

static bool can_take_focus(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    return window != NULL && window->visible && (window->style & WS_DISABLED) == 0;
}

/* The focus moved as Tab moves it: an edit's text all selected, the default frame following. */
static void move_focus(const GuiCall *call, uint32_t dialog, uint32_t next)
{
    uint32_t old = user32_desktop()->focus;

    if ((dialog_code(call, next, 0) & DLGC_HASSETSEL) != 0) {
        user32_send(call, next, EM_SETSEL, 0, 0xFFFFFFFFU, NULL);
    }
    user32_set_focus(call, next);
    follow_default(call, dialog, old, next);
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
    uint32_t controls[GUI_WINDOW_CAPACITY];
    uint32_t count = controls_of(dialog, controls, GUI_WINDOW_CAPACITY);
    uint32_t focus = user32_desktop()->focus;
    uint32_t start = 0;

    for (uint32_t index = 0; index < count; index++) {
        if (controls[index] == focus) {
            start = index + 1;
        }
    }

    for (uint32_t step = 0; step < count; step++) {
        uint32_t at = (start + step) % count;
        const GuiWindow *control = user32_window(controls[at]);

        if (control == NULL || !can_take_focus(controls[at])) {
            continue;
        }

        uint32_t code = dialog_code(call, controls[at], 0);
        char key = gui_menu_mnemonic(control->title);

        if (key == 0 || ((code & DLGC_STATIC) != 0 && (control->style & SS_NOPREFIX) != 0) ||
            codepage_upper_1252((uint8_t) key) != codepage_upper_1252((uint8_t) character)) {
            continue;
        }

        if ((code & DLGC_STATIC) != 0) {
            for (uint32_t next = 1; next < count; next++) {
                uint32_t candidate = controls[(at + next) % count];

                if (can_take_focus(candidate) &&
                    (dialog_code(call, candidate, 0) & DLGC_STATIC) == 0) {
                    move_focus(call, dialog, candidate);
                    break;
                }
            }
        } else if (push_button(code)) {
            user32_send(call, controls[at], BM_CLICK, 0, 0, NULL);
        } else if ((code & DLGC_BUTTON) != 0) {
            follow_default(call, dialog, focus, controls[at]);
            user32_send(call, controls[at], BM_CLICK, 0, 0, NULL);
        } else {
            move_focus(call, dialog, controls[at]);
        }
        return true;
    }

    return false;
}

/* WM_COMMAND to the dialog from the control with that id, as a click on it would send. */
static void command(const GuiCall *call, uint32_t dialog, uint32_t id)
{
    user32_send(call, dialog, WM_COMMAND, pack(id, BN_CLICKED), user32_dialog_item(dialog, id),
                NULL);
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
    case WM_CHAR:
        /* A character only Tab, Enter or Escape would make belongs to the dialog. */
        if (message->wParam == '\t' || message->wParam == '\r' || message->wParam == 0x1B) {
            return DIALOG_TAKEN;
        }
        if ((dialog_code(call, user32_desktop()->focus, message_address) & DLGC_WANTCHARS) == 0 &&
            mnemonic(call, dialog, message->wParam)) {
            return DIALOG_TAKEN;
        }
        return DIALOG_DISPATCH;
    case WM_SYSKEYDOWN:
        (void) user32_translate(call, message);
        return DIALOG_DISPATCH;
    case WM_SYSCHAR:
        return mnemonic(call, dialog, message->wParam) ? DIALOG_TAKEN : DIALOG_DISPATCH;
    case WM_LBUTTONDOWN:
        /* The default frame is settled before the control takes the focus (Q16EDIT, click). */
        if (message->hwnd != user32_desktop()->focus && message->hwnd != dialog) {
            follow_default(call, dialog, user32_desktop()->focus, message->hwnd);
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

    if (process_copy_in(&message, (const void *) (uintptr_t) message_address, sizeof(message))) {
        result = user32_dialog_key(&call, dialog, &message, message_address);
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

#define WS_EX_CONTROLPARENT 0x00010000U
#define BM_SETCHECK 0x00F1U

/* A template's x of -32768 is CW_USEDEFAULT, as RC writes it. */
#define TEMPLATE_USE_DEFAULT (-32768)

/* The system font's base units, for a template that names no font (PROVISIONAL). */
#define SYSTEM_FONT_BASE_X 8
#define SYSTEM_FONT_BASE_Y 16

/* A template's own copy: loading its menu reuses the buffer it was read into. */
static uint8_t template_bytes[4096];

/* A class a template names: a string, or one of the system's by number. */
static bool template_class(const GuiDialogName *name, char *out, uint32_t out_size)
{
    static const char *const system_classes[] = {"BUTTON", "EDIT", "STATIC"};
    const char *text = name->text;

    if (name->by_id) {
        if (name->id < 0x80U || name->id > 0x82U) {
            return false;
        }
        text = system_classes[name->id - 0x80U];
    }

    if (text[0] == '\0' || strlen(text) >= out_size) {
        return false;
    }

    memcpy(out, text, strlen(text) + 1);

    return true;
}

static uint32_t create_controls(const GuiCall *call, uint32_t dialog, uint32_t instance,
                                const GuiDialogTemplate *header, uint32_t offset, uint32_t size)
{
    const GuiWindow *window = user32_window(dialog);
    int32_t base_x = window->dialog_base_x;
    int32_t base_y = window->dialog_base_y;

    for (uint32_t index = 0; index < header->count; index++) {
        GuiDialogItem control;
        char class_name[GUI_CLASS_NAME_SIZE];

        if (!gui_dialog_item(template_bytes, size, &offset, &control) ||
            !template_class(&control.window_class, class_name, sizeof(class_name))) {
            return false;
        }

        User32Create request = {
            .ex_style = control.ex_style | WS_EX_NOPARENTNOTIFY,
            .window_class =
                gui_class_find(&user32_desktop()->classes, call->context.pid, class_name),
            .style = control.style,
            .x = gui_dialog_x(control.x, base_x),
            .y = gui_dialog_y(control.y, base_y),
            .width = gui_dialog_x(control.cx, base_x),
            .height = gui_dialog_y(control.cy, base_y),
            .parent = dialog,
            .menu = control.id,
            .instance = instance,
            .name = control.title.by_id ? "" : control.title.text,
            .class_name = class_name,
        };

        if (user32_window(dialog) == NULL || user32_create_window(call, &request) == 0) {
            return false;
        }
    }

    return true;
}

/*
 * A dialog made from a DIALOG template: a window of the template's class,
 * sized so that its client is the template's size in dialog units, with
 * every control of the template made on it in order. Only what the
 * Calculator does was measured: a template that names a class of its own,
 * and no dialog procedure (Q18RES). Such a dialog is told nothing but what
 * CreateWindowExA tells any window: no WM_SETFONT and no WM_INITDIALOG,
 * since only the dialog manager's own procedure would pass them on. A
 * template with no class, or a dialog procedure, needs that procedure,
 * which is not built, and is refused (PROVISIONAL).
 */
DWORD WINAPI u32_CreateDialogParamA(DWORD hInstance, const char *lpTemplateName, DWORD hWndParent,
                                    DWORD lpDialogFunc, DWORD dwInitParam)
{
    GuiCall call;
    PeResourceData data;
    GuiDialogTemplate header;
    uint32_t offset;
    char class_name[GUI_CLASS_NAME_SIZE];
    uint32_t hwnd = 0;

    (void) dwInitParam;

    gui_gateway_enter(&call, GuiOpCreateDialog);

    const uint8_t *bytes = lpDialogFunc == 0 ? user32_resource_bytes(hInstance, PE_RESOURCE_DIALOG,
                                                                     lpTemplateName, &data)
                                             : NULL;

    if (bytes == NULL || data.size > sizeof(template_bytes)) {
        gui_gateway_leave(&call);
        return 0;
    }

    memcpy(template_bytes, bytes, data.size);

    if (!gui_dialog_header(template_bytes, data.size, &header, &offset) ||
        header.window_class.by_id ||
        !template_class(&header.window_class, class_name, sizeof(class_name))) {
        gui_gateway_leave(&call);
        return 0;
    }

    bool font = (header.style & GUI_DS_SETFONT) != 0;
    int32_t base_x = font ? GUI_DIALOG_BASE_X : SYSTEM_FONT_BASE_X;
    int32_t base_y = font ? GUI_DIALOG_BASE_Y : SYSTEM_FONT_BASE_Y;
    uint32_t ex_style = header.ex_style | WS_EX_CONTROLPARENT;
    RECT client = {0, 0, gui_dialog_x(header.cx, base_x), gui_dialog_y(header.cy, base_y)};
    RECT outer = gui_metrics_adjust(header.style, ex_style, client);
    uint32_t menu = 0;

    if (header.menu.by_id || header.menu.text[0] != '\0') {
        PeResourceName name = header.menu.by_id ? pe_resource_id(header.menu.id)
                                                : pe_resource_named(header.menu.text);

        menu = user32_load_menu(&call, hInstance, &name);
    }

    User32Create request = {
        .ex_style = ex_style,
        .window_class = gui_class_find(&user32_desktop()->classes, call.context.pid, class_name),
        .style = header.style & ~WS_VISIBLE,
        .x = header.x == TEMPLATE_USE_DEFAULT ? GUI_USE_DEFAULT : gui_dialog_x(header.x, base_x),
        .y = gui_dialog_y(header.y, base_y),
        .width = outer.right - outer.left,
        .height = outer.bottom - outer.top,
        .parent = hWndParent,
        .menu = menu,
        .instance = hInstance,
        .name = header.title.by_id ? "" : header.title.text,
        .class_name = class_name,
    };

    hwnd = user32_create_window(&call, &request);

    if (hwnd == 0) {
        if (menu != 0) {
            gui_menu_destroy(&user32_desktop()->menus, menu);
        }
        gui_gateway_leave(&call);
        return 0;
    }

    GuiWindow *window = user32_window(hwnd);

    window->dialog_base_x = base_x;
    window->dialog_base_y = base_y;

    if (!create_controls(&call, hwnd, hInstance, &header, offset, data.size)) {
        user32_destroy_window(&call, hwnd);
        gui_gateway_leave(&call);
        return 0;
    }

    if ((header.style & WS_VISIBLE) != 0 && user32_window(hwnd) != NULL) {
        user32_show_window(&call, hwnd);
    }

    gui_gateway_leave(&call);

    return user32_window(hwnd) != NULL ? hwnd : 0;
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

DWORD WINAPI u32_GetDlgItem(DWORD hDlg, LONG nIDDlgItem)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    uint32_t hwnd = user32_dialog_item(hDlg, (uint32_t) nIDDlgItem & 0xFFFFU);

    gui_gateway_leave(&call);

    return hwnd;
}

BOOL WINAPI u32_SetDlgItemTextA(DWORD hDlg, LONG nIDDlgItem, const char *lpString)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDialogItem);

    uint32_t hwnd = user32_dialog_item(hDlg, (uint32_t) nIDDlgItem & 0xFFFFU);
    BOOL told =
        hwnd != 0 && user32_send(&call, hwnd, WM_SETTEXT, 0, (uint32_t) (uintptr_t) lpString, NULL)
            ? TRUE
            : FALSE;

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
        user32_send(&call, hwnd, BM_SETCHECK, uCheck, 0, NULL);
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

    if (hwnd == 0 || !user32_send(&call, hwnd, Msg, wParam, lParam, &result)) {
        result = 0;
    }

    gui_gateway_leave(&call);

    return result;
}

/*
 * There is no DialogBoxParamA, whose loop the result would end, so a dialog
 * is only hidden, as Windows ends a modeless one, and the result is not kept
 * (PROVISIONAL).
 */
BOOL WINAPI u32_EndDialog(DWORD hDlg, LONG nResult)
{
    (void) nResult;

    if (u32_IsWindow(hDlg) == FALSE) {
        return FALSE;
    }
    u32_ShowWindow(hDlg, SW_HIDE);

    return TRUE;
}
