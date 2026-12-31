/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a shell hears of the windows on the desktop (ADR-216): the roles
 * SHELL32's RegisterShellHook gives windows, and the registered "SHELLHOOK"
 * message posted to the windows that listen, as run 9 measured them (Q84HOOK
 * under Program Manager, Q83TRAY under Explorer).
 */

#include "gui_shell_hook.h"
#include "libk.h"
#include "shell_page.h"
#include "user32_internal.h"

#define SHELL_HOOK_NOT_HEARD 0xFFFFFFFCU
/*
 * What type 3 answered on Windows 95, which means nothing (Q84HOOK: 32728,
 * Program Manager's own type-2 call too; PROVISIONAL, and masked in the
 * traces).
 */
#define SHELL_HOOK_WORD 32728U

static GuiShellHooks *hooks(void)
{
    return &user32_desktop()->shell_hooks;
}

uint32_t user32_shell_register(uint32_t hwnd, uint32_t type)
{
    bool live = user32_window(hwnd) != NULL;

    switch (type) {
    case 0:
        gui_shell_hooks_forget(hooks(), hwnd);
        return 1;
    case 1:
        if (live) {
            (void) gui_shell_hooks_add(hooks(), hwnd, GUI_SHELL_LISTENS);
        }
        return SHELL_HOOK_NOT_HEARD;
    case 2:
        if (live) {
            (void) gui_shell_hooks_add(hooks(), hwnd, GUI_SHELL_PROGMAN);
        }
        return hwnd;
    case 3:
        if (live) {
            (void) gui_shell_hooks_add(hooks(), hwnd, GUI_SHELL_TASKMAN);
        }
        return SHELL_HOOK_WORD;
    case 4:
        return gui_shell_hooks_count(hooks(), GUI_SHELL_TASKMAN) == 0 ? 1U : 0U;
    case 5:
        return 1;
    default:
        return SHELL_HOOK_NOT_HEARD;
    }
}

/*
 * The listening windows are told only while minimized windows are hidden
 * (ARW_HIDE), as a taskbar asks for: under Program Manager's metrics a
 * type-3 window heard nothing (Q84HOOK 19-24, 61-65).
 */
void user32_shell_tell(uint32_t code, uint32_t hwnd)
{
    User32Desktop *state = user32_desktop();

    if ((state->minimized_arrange & USER32_ARW_HIDE) == 0) {
        return;
    }

    uint32_t message = user32_register_message("SHELLHOOK");
    uint32_t listener;

    for (uint32_t index = 0;
         (listener = gui_shell_hooks_nth(hooks(), GUI_SHELL_LISTENS | GUI_SHELL_TASKMAN, index)) !=
         0;
         index++) {
        (void) user32_post_window(listener, message, code, hwnd);
    }
}

static bool listed(const GuiWindow *window)
{
    return gui_shell_listed(window, user32_window(window->owner_hwnd));
}

void user32_shell_tell_listed(uint32_t code, const GuiWindow *window)
{
    if (window != NULL && listed(window)) {
        user32_shell_tell(code, window->hwnd);
    }
}

/*
 * HSHELL_GETMINRECT is sent, not posted, as a listed window is minimized and
 * as it is restored. Its lParam is a flat pointer to {WORD hwnd, WORD 0, a
 * 16-bit RECT}, which a tray fills with the window's button (Q83TRAY:
 * 223,456,383,478) and which stays 0 unanswered (Q84HOOK). Each listener is
 * sent it in the order they came, the later seeing what the earlier wrote
 * (Q83TRAY: the probe's window read Explorer's rectangle). The block is the
 * calling thread's in the shell's page. A listener of another thread is sent
 * it only from an operation that may wait for the answer (PROVISIONAL: from
 * any other, the rectangle stays 0 and the window does not zoom).
 */
bool user32_shell_min_rect(const GuiCall *call, uint32_t hwnd, RECT *rect_out)
{
    User32Desktop *state = user32_desktop();
    const GuiWindow *window = user32_window(hwnd);
    uint32_t listeners[GUI_SHELL_HOOK_CAPACITY];
    uint32_t count = 0;
    uint32_t listener;

    if ((state->minimized_arrange & USER32_ARW_HIDE) == 0 || window == NULL || !listed(window)) {
        return false;
    }
    while (count < GUI_SHELL_HOOK_CAPACITY &&
           (listener =
                gui_shell_hooks_nth(hooks(), GUI_SHELL_LISTENS | GUI_SHELL_TASKMAN, count)) != 0) {
        listeners[count++] = listener;
    }
    if (count == 0) {
        return false;
    }

    uint32_t block = shell_page_block() + SHELL_PAGE_MINRECT;
    uint16_t words[6] = {(uint16_t) hwnd, 0, 0, 0, 0, 0};
    uint32_t message = user32_register_message("SHELLHOOK");

    memcpy(shell_page_bytes(block), words, sizeof(words));
    for (uint32_t index = 0; index < count; index++) {
        const GuiWindow *target = user32_window(listeners[index]);
        uint32_t answer;

        if (target == NULL) {
            continue;
        }
        if (target->owner_tid == call->context.tid) {
            user32_send(call, listeners[index], message, HSHELL_GETMINRECT, block, NULL);
        } else if (gui_op_may_block(call->op)) {
            (void) user32_send_between(call, target, message, HSHELL_GETMINRECT, block, SMTO_NORMAL,
                                       false, 0, &answer);
        }
    }

    int16_t rect[4];

    memcpy(rect, shell_page_bytes(block) + 4U, sizeof(rect));
    *rect_out = (RECT) {rect[0], rect[1], rect[2], rect[3]};

    return rect_out->right > rect_out->left && rect_out->bottom > rect_out->top;
}

/*
 * A program that ends holding the active window leaves nothing active, and
 * the shell's desktop is asked to take it with the registered
 * "ACTIVATESHELLWINDOW", whatever the metrics (Q84HOOK 25-27).
 */
void user32_shell_activate_desktop(void)
{
    uint32_t message = user32_register_message("ACTIVATESHELLWINDOW");
    uint32_t desktop;

    for (uint32_t index = 0;
         (desktop = gui_shell_hooks_nth(hooks(), GUI_SHELL_PROGMAN, index)) != 0; index++) {
        (void) user32_post_window(desktop, message, 0, 0);
    }
}

bool user32_shell_is_desktop(uint32_t hwnd)
{
    uint32_t desktop;

    for (uint32_t index = 0;
         (desktop = gui_shell_hooks_nth(hooks(), GUI_SHELL_PROGMAN, index)) != 0; index++) {
        if (desktop == hwnd) {
            return true;
        }
    }

    return false;
}

void user32_shell_forget(uint32_t hwnd)
{
    gui_shell_hooks_forget(hooks(), hwnd);
}

void user32_shell_release(uint32_t pid)
{
    GuiShellHooks *table = hooks();

    for (uint32_t index = table->count; index-- > 0;) {
        const GuiWindow *window = user32_window(table->hooks[index].hwnd);

        if (window == NULL || window->owner_pid == pid) {
            gui_shell_hooks_forget(table, table->hooks[index].hwnd);
        }
    }
}

uint32_t user32_shell_live(void)
{
    return hooks()->count;
}
