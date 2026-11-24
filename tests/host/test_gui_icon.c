/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Icons and cursors as objects: the system's fixed handles, a process's
 * shared loads found again, a destroyed handle told from one that never
 * was, and a process's objects freed at its end.
 */

#include "host_test.h"

#include "gui_icon.h"
#include "icon.h"

#define OWNER 7U
#define OTHER 9U
#define INSTANCE 0x00400000U

static GuiIcons icons;

static void test_system(void)
{
    bool cursor;
    uint32_t index;

    host_expect("IDI_APPLICATION", gui_icon_system(32512) != 0);
    host_expect("past the system icons", gui_icon_system(32512 + GUI_IDI_COUNT) == 0);
    host_expect("IDI_WINLOGO is the logo",
                gui_icon_system_index(gui_icon_system(32517), &cursor, &index) && !cursor &&
                    index == GfxIconWinLogo);
    host_expect("IDC_ARROW is the arrow",
                gui_icon_system_index(gui_cursor_system(32512), &cursor, &index) && cursor &&
                    index == GfxCursorArrow);
    host_expect("IDC_SIZE names nothing", gui_cursor_system(32640) == 0);
    host_expect("IDC_ICON names nothing", gui_cursor_system(32641) == 0);
    host_expect("IDC_SIZENWSE", gui_icon_system_index(gui_cursor_system(32642), &cursor, &index) &&
                                    index == GfxCursorSizeNWSE);
    host_expect("IDC_HELP", gui_icon_system_index(gui_cursor_system(32651), &cursor, &index) &&
                                index == GfxCursorHelp);
    host_expect("an unknown cursor", gui_cursor_system(32649) == 0);
    /* The handles every cursor had before keep their values. */
    host_expect_u32("the arrow's handle", gui_cursor_system(32512), 0x1500);
    host_expect_u32("the I-beam's handle", gui_cursor_system(32513), 0x1504);
    host_expect_u32("IDC_APPSTARTING's handle", gui_cursor_system(32650), 0x1534);
    host_expect("a handle in IDC_SIZE's place is none",
                !gui_icon_system_index(0x1514, &cursor, &index));
}

static void test_objects(void)
{
    uint32_t slot;
    GuiIcon *made;
    GuiIcon key = {0};

    gui_icons_init(&icons);
    made = gui_icon_create(&icons, OWNER, &slot);
    host_expect("an object is made", made != NULL);

    uint32_t handle = made->handle;

    made->shared = true;
    made->instance = INSTANCE;
    made->resource = 0x100;
    made->width = 32;
    made->height = 32;

    key = *made;
    host_expect("a shared load is found again", gui_icon_find_shared(&icons, OWNER, &key) == made);
    key.width = 16;
    host_expect("not at another size", gui_icon_find_shared(&icons, OWNER, &key) == NULL);
    key.width = 32;
    key.cursor = true;
    host_expect("not as a cursor", gui_icon_find_shared(&icons, OWNER, &key) == NULL);
    key.cursor = false;
    host_expect("not by another process", gui_icon_find_shared(&icons, OTHER, &key) == NULL);
    made->shared = false;
    host_expect("not when it is not shared", gui_icon_find_shared(&icons, OWNER, &key) == NULL);

    host_expect("its handle finds it", gui_icon_find(&icons, handle, NULL) == made);
    host_expect("it was not destroyed", !gui_icon_was(&icons, handle));
    host_expect("freed", gui_icon_free(&icons, handle));
    host_expect("gone", gui_icon_find(&icons, handle, NULL) == NULL);
    host_expect("its handle was an icon", gui_icon_was(&icons, handle));
    host_expect("not freed twice", !gui_icon_free(&icons, handle));
    host_expect("a handle that never was one", !gui_icon_was(&icons, 0x1234));
    host_expect("a system icon is not a destroyed one", !gui_icon_was(&icons, 0x1580));
}

static uint32_t released[GUI_ICON_CAPACITY];
static uint32_t released_count;

static void note_release(uint32_t slot, void *context)
{
    (void) context;
    released[released_count++] = slot;
}

static void test_release(void)
{
    uint32_t slots[3];

    gui_icons_init(&icons);
    gui_icon_create(&icons, OWNER, &slots[0]);
    gui_icon_create(&icons, OTHER, &slots[1]);
    gui_icon_create(&icons, OWNER, &slots[2]);
    host_expect_u32("two of the owner's", gui_icon_owned(&icons, OWNER), 2);

    released_count = 0;
    host_expect_u32("both released", gui_icons_release_owner(&icons, OWNER, note_release, NULL), 2);
    host_expect("each told with its slot",
                released_count == 2 && ((released[0] == slots[0] && released[1] == slots[2]) ||
                                        (released[0] == slots[2] && released[1] == slots[0])));
    host_expect_u32("the other's kept", gui_icons_live(&icons), 1);

    uint32_t slot;

    for (uint32_t index = 1; index < GUI_ICON_CAPACITY; index++) {
        gui_icon_create(&icons, OWNER, &slot);
    }
    host_expect("the table is full", gui_icon_create(&icons, OWNER, &slot) == NULL);
}

/*
 * A full table's handles: the first 64 slots keep the values they had when
 * there were no more, the rest are past the accelerator tables (0x1703 to
 * 0x173F), and every one finds its own icon.
 */
static void test_bands(void)
{
    uint32_t slot;
    bool apart = true;
    bool found = true;
    bool kept = true;

    gui_icons_init(&icons);
    for (uint32_t index = 0; index < GUI_ICON_CAPACITY; index++) {
        GuiIcon *made = gui_icon_create(&icons, OWNER, &slot);

        if (made == NULL) {
            host_expect("every slot is made", false);
            return;
        }

        uint32_t low = made->handle & 0xFFFFU;

        if (low >= 0x1700U && low < 0x1800U) {
            apart = false;
        }
        if (slot < 64U && low != 0x1603U + 4U * slot) {
            kept = false;
        }
        if (gui_icon_find(&icons, made->handle, NULL) != made) {
            found = false;
        }
    }
    host_expect("the first 64 keep their handles", kept);
    host_expect("none takes an accelerator table's", apart);
    host_expect("each finds its icon", found);
    host_expect("an accelerator table's handle is no icon",
                gui_icon_find(&icons, 0x1703U, NULL) == NULL);
}

void test_gui_icon(void)
{
    test_system();
    test_objects();
    test_release();
    test_bands();
}
