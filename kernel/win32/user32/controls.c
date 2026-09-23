/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_paint.h"
#include "libk.h"
#include "process.h"
#include "system_dlls.h"
#include "user32_code.h"
#include "user32_internal.h"

/*
 * The system's window classes (ADR-082). Their procedures run here, on the
 * thread that owns the window, entered from stubs in USER32's own code, so
 * that a class's procedure is an address a program can call, compare and
 * keep, as it can with Windows 95's.
 */

/* A class's style, as the stock classes have it (PROVISIONAL until measured). */
#define CS_VREDRAW 0x0001U
#define CS_HREDRAW 0x0002U
#define CS_DBLCLKS 0x0008U
#define CS_PARENTDC 0x0080U

#define STATIC_CLASS_STYLE (CS_DBLCLKS | CS_PARENTDC)
#define BUTTON_CLASS_STYLE (CS_VREDRAW | CS_HREDRAW | CS_DBLCLKS | CS_PARENTDC)

/* A button's state, as BM_GETSTATE answers it. */
#define BST_PUSHED 0x0004U
#define BST_FOCUS 0x0008U

#define BM_GETSTATE 0x00F2U
#define BM_SETSTATE 0x00F3U

static uint32_t procedure_address(uint32_t offset)
{
    const SysDllImage *user32 = system_dll_named("USER32.dll");

    return user32 != NULL ? sysdll_image_user_code_address(user32, offset) : 0;
}

void user32_register_system_classes(GuiClassTable *classes)
{
    GuiClass entry;

    memset(&entry, 0, sizeof(entry));
    entry.style = STATIC_CLASS_STYLE;
    entry.wndproc = procedure_address(USER32_CODE_STATIC_PROC);
    entry.instance = USER32_IMAGE_BASE;
    entry.cursor = user32_arrow_cursor();
    (void) gui_class_register(classes, GUI_CLASS_SYSTEM, "STATIC", &entry);

    entry.style = BUTTON_CLASS_STYLE;
    entry.wndproc = procedure_address(USER32_CODE_BUTTON_PROC);
    (void) gui_class_register(classes, GUI_CLASS_SYSTEM, "BUTTON", &entry);
}

/* The window is painted again, from its own thread's next message. */
static void redraw(uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window != NULL) {
        user32_invalidate(window, window->window, false, false);
        user32_queue_changed(window->owner_tid);
    }
}

/*
 * A static control fills itself with the brush its parent answers
 * WM_CTLCOLORSTATIC with, and writes its text from its top left in the
 * colours the parent chose (PROVISIONAL until measured).
 */
static void paint_static(const GuiCall *call, uint32_t hwnd)
{
    PAINTSTRUCT paint;
    uint32_t hdc = user32_begin_paint(call, hwnd, &paint);
    uint32_t brush = 0;

    if (hdc == 0) {
        return;
    }

    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && window->parent != 0) {
        user32_send(call, window->parent, WM_CTLCOLORSTATIC, hdc, hwnd, &brush);
    }

    window = user32_window(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();

    if (window != NULL && dc != NULL && surface != NULL) {
        GfxColor fill;
        GuiRegion visible;

        if (!gui_brush_color(brush, &fill)) {
            fill = gui_system_color(GUI_COLOR_BTNFACE);
        }

        user32_visible(window, dc->clip, &visible);
        user32_draw_begin(&visible);
        gui_paint_fill(surface, &visible, window->client, fill);
        gui_paint_text(surface, &visible, window->client.left, window->client.top, window->title,
                       (uint32_t) strlen(window->title), dc->text_color, NULL);
        user32_draw_end();
    }

    user32_end_paint(call, hdc);
}

static uint32_t static_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                 uint32_t wparam, uint32_t lparam)
{
    switch (message) {
    case WM_PAINT:
        paint_static(call, hwnd);
        return 0;

    case WM_NCHITTEST:
        /* A label lets the pointer through to what is under it. */
        return HTTRANSPARENT;

    case WM_SETTEXT: {
        uint32_t result = user32_def_window_proc(call, hwnd, message, wparam, lparam);
        GuiWindow *window = user32_window(hwnd);

        if (window != NULL) {
            user32_invalidate(window, window->window, true, false);
            user32_queue_changed(window->owner_tid);
        }

        return result;
    }

    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}

/*
 * A push button asks its parent for colours as every control does, then
 * draws itself in the system's, as Windows 95's push buttons ignore the
 * brush (PROVISIONAL until measured).
 */
static void paint_button(const GuiCall *call, uint32_t hwnd)
{
    PAINTSTRUCT paint;
    uint32_t hdc = user32_begin_paint(call, hwnd, &paint);

    if (hdc == 0) {
        return;
    }

    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && window->parent != 0) {
        user32_send(call, window->parent, WM_CTLCOLORBTN, hdc, hwnd, NULL);
    }

    window = user32_window(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();

    if (window != NULL && dc != NULL && surface != NULL) {
        GuiRegion visible;

        user32_visible(window, dc->clip, &visible);
        user32_draw_begin(&visible);
        gui_paint_button(surface, &visible, window->window, window->title,
                         (window->control_state & BST_PUSHED) != 0,
                         (window->control_state & BST_FOCUS) != 0);
        user32_draw_end();
    }

    user32_end_paint(call, hdc);
}

/* Whether a point in the button's client coordinates is on it. */
static bool on_button(uint32_t hwnd, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    int32_t x = (int16_t) (lparam & 0xFFFFU);
    int32_t y = (int16_t) (lparam >> 16);

    return window != NULL && x >= 0 && y >= 0 && x < window->client.right - window->client.left &&
           y < window->client.bottom - window->client.top;
}

/* Sets or clears state bits, and repaints when that changes anything. */
static void button_state(uint32_t hwnd, uint32_t bits, bool set)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    uint32_t state = set ? window->control_state | bits : window->control_state & ~bits;

    if (state != window->control_state) {
        window->control_state = state;
        redraw(hwnd);
    }
}

/*
 * A press takes the capture, so the button hears where the pointer goes
 * until it is released, and the focus, and pushes the button in.
 */
static uint32_t button_press(const GuiCall *call, uint32_t hwnd)
{
    user32_desktop()->capture = hwnd;
    user32_set_focus(call, hwnd);
    button_state(hwnd, BST_PUSHED, true);

    return 0;
}

/*
 * A release gives the capture back and lets the button out; released on the
 * button, it tells its parent it was clicked, with its id and
 * BN_CLICKED (PROVISIONAL until measured).
 */
static uint32_t button_release(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    User32Desktop *state = user32_desktop();
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || state->capture != hwnd) {
        return 0;
    }

    bool clicked = (window->control_state & BST_PUSHED) != 0 && on_button(hwnd, lparam);
    uint32_t parent = window->parent;
    uint32_t command = (window->id & 0xFFFFU) | ((uint32_t) BN_CLICKED << 16);

    state->capture = 0;
    button_state(hwnd, BST_PUSHED, false);

    if (clicked && parent != 0) {
        user32_send(call, parent, WM_COMMAND, command, hwnd, NULL);
    }

    return 0;
}

static uint32_t button_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                 uint32_t wparam, uint32_t lparam)
{
    switch (message) {
    case WM_PAINT:
        paint_button(call, hwnd);
        return 0;

    case WM_ERASEBKGND:
        /* The face is drawn with the rest of the button. */
        return TRUE;

    case WM_SETTEXT: {
        uint32_t result = user32_def_window_proc(call, hwnd, message, wparam, lparam);

        redraw(hwnd);
        return result;
    }

    case WM_SETFOCUS:
        button_state(hwnd, BST_FOCUS, true);
        return 0;

    case WM_KILLFOCUS:
        button_state(hwnd, BST_FOCUS | BST_PUSHED, false);
        return 0;

    case BM_GETSTATE: {
        const GuiWindow *window = user32_window(hwnd);

        return window != NULL ? window->control_state : 0;
    }

    case BM_SETSTATE:
        button_state(hwnd, BST_PUSHED, wparam != 0);
        return 0;

    case WM_LBUTTONDOWN:
        return button_press(call, hwnd);

    case WM_MOUSEMOVE:
        if (user32_desktop()->capture == hwnd) {
            button_state(hwnd, BST_PUSHED, on_button(hwnd, lparam));
        }
        return 0;

    case WM_LBUTTONUP:
        return button_release(call, hwnd, lparam);

    case WM_CAPTURECHANGED:
        button_state(hwnd, BST_PUSHED, false);
        return 0;

    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}

/*
 * A procedure serves only its own thread's windows, as every window
 * procedure runs on the thread that owns the window; anything else is
 * answered 0.
 */
uint32_t user32_class_procedure(uint32_t class_id, uint32_t arguments_address)
{
    GuiCall call;
    uint32_t arguments[4];
    uint32_t result = 0;

    gui_gateway_enter(&call, GuiOpClassProcedure);

    if (process_copy_in(arguments, (const void *) (uintptr_t) arguments_address,
                        sizeof(arguments))) {
        const GuiWindow *window = user32_window(arguments[0]);

        if (window != NULL && window->owner_tid == call.context.tid) {
            switch (class_id) {
            case USER32_CLASS_STATIC:
                result =
                    static_procedure(&call, arguments[0], arguments[1], arguments[2], arguments[3]);
                break;
            case USER32_CLASS_BUTTON:
                result =
                    button_procedure(&call, arguments[0], arguments[1], arguments[2], arguments[3]);
                break;
            default:
                result = user32_def_window_proc(&call, arguments[0], arguments[1], arguments[2],
                                                arguments[3]);
                break;
            }
        }
    }

    gui_gateway_leave(&call);

    return result;
}

/*
 * The window is sent WM_SETTEXT with the program's own string, and the
 * answer is its procedure's. Only the caller's own windows can be told
 * (PROVISIONAL: Windows 95 sends to another thread's).
 */
BOOL WINAPI u32_SetWindowTextA(DWORD hWnd, const char *lpString)
{
    GuiCall call;
    uint32_t result = 0;

    gui_gateway_enter(&call, GuiOpSetWindowText);

    if (!user32_send(&call, hWnd, WM_SETTEXT, 0, (uint32_t) (uintptr_t) lpString, &result)) {
        result = 0;
    }

    gui_gateway_leave(&call);

    return result != 0 ? TRUE : FALSE;
}
