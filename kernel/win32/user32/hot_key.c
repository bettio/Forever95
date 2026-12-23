/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Hot keys (ADR-665): a key with its modifiers that is one window's, or one
 * thread's, wherever the focus is. The press is taken where every key's
 * message is decided, before it is anybody's, and becomes a posted
 * WM_HOTKEY; its release goes on to the focus (Q113HOT, Q113HOTM).
 */

#include "user32.h"

#include "frames.h"
#include "gui_hot_key.h"
#include "user32_internal.h"

static GuiTable hot_keys;

void user32_hot_keys_init(PhysAllocator *allocator)
{
    gui_table_init(&hot_keys, sizeof(GuiHotKey), frame_table_room, allocator);
}

/*
 * Only the caller's own window, or none for the caller itself, and any
 * number, modifiers and key, all kept as given. A refusal leaves the last
 * error alone (Q113HOT).
 */
BOOL WINAPI u32_RegisterHotKey(DWORD hWnd, LONG id, UINT fsModifiers, UINT vk)
{
    GuiCall call;
    bool registered = false;

    gui_gateway_enter(&call, GuiOpHotKey);

    const GuiWindow *window = user32_window(hWnd);

    if (hWnd == 0 || (window != NULL && window->owner_tid == call.context.tid)) {
        const GuiHotKey key = {hWnd, call.context.tid, (uint32_t) id, fsModifiers, vk};

        registered = gui_hot_key_register(&hot_keys, &key);
    }

    gui_gateway_leave(&call);

    return registered ? TRUE : FALSE;
}

BOOL WINAPI u32_UnregisterHotKey(DWORD hWnd, LONG id)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpHotKey);

    bool had = gui_hot_key_unregister(&hot_keys, hWnd, call.context.tid, (uint32_t) id);

    gui_gateway_leave(&call);

    return had ? TRUE : FALSE;
}

/* A held key's repeats are presses like the first (Q113HOTM, held). */
bool user32_hot_key_pressed(uint32_t vk)
{
    const GuiHotKey *key =
        gui_hot_key_find(&hot_keys, gui_hot_key_modifiers(user32_desktop()->keyboard.state), vk);

    if (key == NULL) {
        return false;
    }

    uint32_t lparam = (key->modifiers & 0xFFFFU) | (key->vk << 16);

    if (key->hwnd != 0) {
        (void) user32_post_window(key->hwnd, WM_HOTKEY, key->id, lparam);
    } else {
        const Thread *thread = thread_find(key->tid);

        if (thread != NULL) {
            (void) user32_post_thread(process_id(thread->process), key->tid, WM_HOTKEY, key->id,
                                      lparam);
        }
    }

    return true;
}

void user32_hot_keys_forget_window(uint32_t hwnd)
{
    gui_hot_key_forget_window(&hot_keys, hwnd);
}

void user32_hot_keys_forget_thread(uint32_t tid)
{
    gui_hot_key_forget_thread(&hot_keys, tid);
}

uint32_t user32_hot_keys_live(void)
{
    return hot_keys.count;
}
