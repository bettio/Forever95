/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Hot keys as Q113HOT and Q113HOTM registered them: which are refused, what
 * a number used again does, which press is whose, and what goes with a
 * window and with a thread.
 */

#include "host_test.h"

#include <string.h>

#include "gui_hot_key.h"
#include "gui_keyboard.h"

#define ONE 0x282U
#define TWO 0x286U
#define THREAD 7U
#define OTHER_THREAD 8U

#define VK_F6 0x75U
#define VK_F7 0x76U
#define VK_F11 0x7AU
#define VK_F12 0x7BU

#define KEYS_MAX 8

static GuiHotKey storage[KEYS_MAX];

/* A table of KEYS_MAX keys at most. */
static void *room_for(void *old, size_t old_bytes, size_t bytes, size_t *size_out, void *context)
{
    (void) old;
    (void) old_bytes;
    (void) context;
    if (bytes == 0 || bytes > sizeof(storage)) {
        return NULL;
    }
    *size_out = sizeof(storage);

    return storage;
}

static bool register_key(GuiTable *keys, uint32_t hwnd, uint32_t tid, uint32_t id,
                         uint32_t modifiers, uint32_t vk)
{
    GuiHotKey key = {hwnd, tid, id, modifiers, vk};

    return gui_hot_key_register(keys, &key);
}

static uint32_t whose(const GuiTable *keys, uint32_t modifiers, uint32_t vk)
{
    const GuiHotKey *key = gui_hot_key_find(keys, modifiers, vk);

    return key != NULL ? key->id : 0;
}

static void test_registering(void)
{
    GuiTable keys;

    gui_table_init(&keys, sizeof(GuiHotKey), room_for, NULL);
    host_expect("a key", register_key(&keys, ONE, THREAD, 0x7CB, GUI_MOD_CONTROL, VK_F11));
    host_expect("not twice", !register_key(&keys, ONE, THREAD, 0x7CB, GUI_MOD_CONTROL, VK_F11));
    host_expect("nor by another number",
                !register_key(&keys, ONE, THREAD, 0x7CC, GUI_MOD_CONTROL, VK_F11));
    host_expect("nor by another window",
                !register_key(&keys, TWO, THREAD, 0x7CC, GUI_MOD_CONTROL, VK_F11));
    host_expect_u32("so one key", keys.count, 1);

    host_expect("the number with another key",
                register_key(&keys, ONE, THREAD, 0x7CB, GUI_MOD_CONTROL, VK_F12));
    host_expect_u32("is still one", keys.count, 1);
    host_expect_u32("the new one", whose(&keys, GUI_MOD_CONTROL, VK_F12), 0x7CB);
    host_expect_u32("the old one free", whose(&keys, GUI_MOD_CONTROL, VK_F11), 0);

    host_expect("the number for another window",
                register_key(&keys, TWO, THREAD, 0x7CB, GUI_MOD_CONTROL, VK_F11));
    host_expect("with more modifiers",
                register_key(&keys, ONE, THREAD, 0x7CD, GUI_MOD_CONTROL | GUI_MOD_SHIFT, VK_F11));
    host_expect("the number with no window",
                register_key(&keys, 0, THREAD, 0x7CB, GUI_MOD_ALT, VK_F11));
    host_expect("and for another thread",
                register_key(&keys, 0, OTHER_THREAD, 0x7CB, GUI_MOD_ALT, VK_F12));
    host_expect_u32("five keys", keys.count, 5);

    host_expect("another window's number", !gui_hot_key_unregister(&keys, TWO, THREAD, 0x7CD));
    host_expect("another thread's", !gui_hot_key_unregister(&keys, 0, 9, 0x7CB));
    host_expect("a thread's own", gui_hot_key_unregister(&keys, 0, THREAD, 0x7CB));
    host_expect("once", !gui_hot_key_unregister(&keys, 0, THREAD, 0x7CB));
    host_expect_u32("the other thread keeps its own", whose(&keys, GUI_MOD_ALT, VK_F12), 0x7CB);
    host_expect("a number is whole", register_key(&keys, ONE, THREAD, 0x10005, 0, VK_F6));
    host_expect("not its low word", !gui_hot_key_unregister(&keys, ONE, THREAD, 5));
}

/* Every modifier named and no other (Q113HOTM, modifiers), either side's. */
static void test_modifiers(void)
{
    static const struct
    {
        const char *name;
        uint8_t vk;
        uint8_t modifier;
    } cases[] = {
        {"Alt", VK_MENU, GUI_MOD_ALT},
        {"Ctrl", VK_CONTROL, GUI_MOD_CONTROL},
        {"Shift", VK_SHIFT, GUI_MOD_SHIFT},
        {"the left Windows key", VK_LWIN, GUI_MOD_WIN},
        {"the right Windows key", VK_RWIN, GUI_MOD_WIN},
    };
    uint8_t state[GUI_KEY_COUNT];

    memset(state, GUI_KEY_TOGGLED, sizeof(state));
    host_expect_u32("a toggle is no modifier", gui_hot_key_modifiers(state), 0);
    for (uint32_t index = 0; index < sizeof(cases) / sizeof(cases[0]); index++) {
        state[cases[index].vk] |= GUI_KEY_DOWN;
        host_expect_u32(cases[index].name, gui_hot_key_modifiers(state), cases[index].modifier);
        state[cases[index].vk] &= (uint8_t) ~GUI_KEY_DOWN;
    }
    state[VK_CONTROL] |= GUI_KEY_DOWN;
    state[VK_SHIFT] |= GUI_KEY_DOWN;
    host_expect_u32("two of them", gui_hot_key_modifiers(state), GUI_MOD_CONTROL | GUI_MOD_SHIFT);

    GuiTable keys;

    gui_table_init(&keys, sizeof(GuiHotKey), room_for, NULL);
    (void) register_key(&keys, ONE, THREAD, 1, GUI_MOD_CONTROL, VK_F11);
    host_expect_u32("its own modifiers", whose(&keys, GUI_MOD_CONTROL, VK_F11), 1);
    host_expect_u32("one more", whose(&keys, GUI_MOD_CONTROL | GUI_MOD_SHIFT, VK_F11), 0);
    host_expect_u32("none", whose(&keys, 0, VK_F11), 0);
    host_expect_u32("another key", whose(&keys, GUI_MOD_CONTROL, VK_F12), 0);
}

static void test_forgetting(void)
{
    GuiTable keys;

    gui_table_init(&keys, sizeof(GuiHotKey), room_for, NULL);
    (void) register_key(&keys, ONE, THREAD, 1, 0, VK_F6);
    (void) register_key(&keys, TWO, OTHER_THREAD, 2, 0, VK_F7);
    (void) register_key(&keys, ONE, THREAD, 3, 0, VK_F11);
    (void) register_key(&keys, 0, THREAD, 4, 0, VK_F12);

    gui_hot_key_forget_window(&keys, ONE);
    host_expect_u32("both of a window's go", keys.count, 2);
    host_expect_u32("another window's stays", whose(&keys, 0, VK_F7), 2);
    host_expect_u32("the thread's own stays", whose(&keys, 0, VK_F12), 4);

    gui_hot_key_forget_thread(&keys, THREAD);
    host_expect_u32("the thread's own goes", keys.count, 1);
    host_expect_u32("another thread's stays", whose(&keys, 0, VK_F7), 2);
    gui_hot_key_forget_thread(&keys, OTHER_THREAD);
    host_expect_u32("a window's goes with its thread", keys.count, 0);
}

static void test_full(void)
{
    GuiTable keys;

    gui_table_init(&keys, sizeof(GuiHotKey), room_for, NULL);
    for (uint32_t index = 0; index < KEYS_MAX; index++) {
        host_expect("a key more", register_key(&keys, ONE, THREAD, index, 0, 'A' + index));
    }
    host_expect("no memory for the next", !register_key(&keys, ONE, THREAD, KEYS_MAX, 0, 'Z'));
    host_expect("a number used again needs none",
                register_key(&keys, ONE, THREAD, KEYS_MAX - 1, 0, 'Z'));
    host_expect_u32("and is the new key's", whose(&keys, 0, 'Z'), KEYS_MAX - 1);
}

void test_gui_hot_key(void)
{
    test_registering();
    test_modifiers();
    test_forgetting();
    test_full();
}
