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
        gui_paint_fill(surface, &visible, window->client, fill);
        gui_paint_text(surface, &visible, window->client.left, window->client.top, window->title,
                       (uint32_t) strlen(window->title), dc->text_color, NULL);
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
