/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Menus, icons and accelerator tables built from Q18RES's own resources, as
 * RC laid them out on Windows 95, and held call by call to what Windows 95
 * answered in Q18RES's menus, icons and made-up TranslateAcceleratorA steps.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "format.h"
#include "gui_font.h"
#include "gui_frame.h"
#include "gui_menu.h"
#include "gui_resource.h"
#include "resource.h"
#include "template_bytes.h"

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define Q18RES_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/../../BIN/Q18RES.EXE"

#define OWNER 7U
#define OTHER_OWNER 8U
#define INSTANCE 0x00400000U

#define WM_KEYDOWN 0x0100U
#define WM_KEYUP 0x0101U
#define WM_CHAR 0x0102U
#define WM_SYSKEYDOWN 0x0104U
#define WM_SYSCHAR 0x0106U
#define WM_TIMER 0x0113U

#define MF_BYCOMMAND 0x0000U
#define MF_ENABLED 0x0000U
#define MF_UNCHECKED 0x0000U

typedef struct
{
    uint8_t *bytes;
    uint32_t size;
    PeResourceSource source;
} Image;

static bool image_read(void *context, uint32_t rva, void *out, uint32_t size)
{
    const Image *image = context;

    if (rva > image->size || size > image->size - rva) {
        return false;
    }

    memcpy(out, image->bytes + rva, size);

    return true;
}

static bool load_q18res(Image *image)
{
    static uint8_t raw[1 << 20];
    FILE *file = fopen(Q18RES_PATH, "rb");

    if (file == NULL) {
        return false;
    }

    size_t size = fread(raw, 1, sizeof(raw), file);
    PeHeaders headers;

    fclose(file);

    if (pe_validate(raw, (uint32_t) size, PeImageWindowsExecutable, &headers) != PeOk) {
        return false;
    }

    image->size = headers.size_of_image;
    image->bytes = calloc(1, image->size);
    if (image->bytes == NULL ||
        pe_map_image(&headers, raw, (uint32_t) size, image->bytes, image->size) != PeOk) {
        return false;
    }

    image->source.read = image_read;
    image->source.context = image;
    image->source.directory_rva =
        headers.data_directory[IMAGE_DIRECTORY_ENTRY_RESOURCE].VirtualAddress;
    image->source.directory_size = headers.data_directory[IMAGE_DIRECTORY_ENTRY_RESOURCE].Size;

    return true;
}

static const uint8_t *resource(const Image *image, uint16_t type, PeResourceName name,
                               PeResourceData *data)
{
    PeResourceName type_name = pe_resource_id(type);

    if (pe_resource_find(&image->source, &type_name, &name, data) != PeResourceFound) {
        return NULL;
    }

    return image->bytes + data->rva;
}

static GuiMenus menus;

/* The memory the menus live in, which the kernel takes from frames at boot. */
static void init_menus(GuiMenus *pool)
{
    static ObjectPoolSlot slots[GUI_MENU_CAPACITY];
    static GuiMenu storage[GUI_MENU_CAPACITY];
    static GuiMenuItem items[GUI_MENU_ITEM_POOL];
    GuiMenuStore store = {slots, storage, items};

    gui_menus_init(pool, store);
}

static uint32_t load_menu(const void *bytes, uint32_t start, uint32_t end)
{
    GuiTemplate source = template_bytes(bytes, start, end);

    return gui_menu_load(&menus, OWNER, &source);
}

static void expect_answer(const char *what, uint32_t answer, uint32_t expected)
{
    host_expect_u32(what, answer, expected);
}

/* Q18RES's "menus" phase, in its order, with Windows 95's answers. */
static void test_menu_calls(const Image *image)
{
    PeResourceData data;
    const uint8_t *bytes = resource(image, 4, pe_resource_named("Q18MENU"), &data);

    host_expect("Q18MENU is there", bytes != NULL);
    if (bytes == NULL) {
        return;
    }

    init_menus(&menus);

    uint32_t menu = load_menu(bytes, 0, data.size);

    host_expect("menu loaded", menu != 0);
    host_expect_u32("menu, File, View, Help", gui_menu_live(&menus), 4);

    uint32_t file = gui_menu_submenu(&menus, menu, 0);
    uint32_t view = gui_menu_submenu(&menus, menu, 1);

    host_expect("p0", file != 0);
    host_expect("p1", view != 0);
    host_expect("p2", gui_menu_submenu(&menus, menu, 2) != 0);
    host_expect("p3", gui_menu_submenu(&menus, menu, 3) == 0);
    host_expect("item", gui_menu_submenu(&menus, file, 0) == 0);
    host_expect("sep", gui_menu_submenu(&menus, file, 1) == 0);
    host_expect("same", gui_menu_submenu(&menus, menu, 1) == view);
    host_expect_string("an item's text", gui_menu_find(&menus, file)->items[0].text,
                       "&Open\tCtrl+O");
    host_expect("the separator",
                (gui_menu_find(&menus, file)->items[1].flags & GUI_MF_SEPARATOR) != 0);

    expect_answer("check_301_off", gui_menu_check(&menus, menu, 301, MF_UNCHECKED), 8);
    expect_answer("check_301_off_again", gui_menu_check(&menus, menu, 301, MF_UNCHECKED), 0);
    expect_answer("check_301_on", gui_menu_check(&menus, menu, 301, GUI_MF_CHECKED), 0);
    expect_answer("check_301_view", gui_menu_check(&menus, view, 301, GUI_MF_CHECKED), 8);
    expect_answer("check_999", gui_menu_check(&menus, menu, 999, GUI_MF_CHECKED), GUI_MENU_NO_ITEM);
    expect_answer("check_pos_1",
                  gui_menu_check(&menus, view, 1, GUI_MF_BYPOSITION | GUI_MF_CHECKED), 0);
    expect_answer("check_pos_1_off", gui_menu_check(&menus, view, 1, GUI_MF_BYPOSITION), 8);
    expect_answer("check_pos_5",
                  gui_menu_check(&menus, view, 5, GUI_MF_BYPOSITION | GUI_MF_CHECKED),
                  GUI_MENU_NO_ITEM);
    expect_answer("check_popup",
                  gui_menu_check(&menus, menu, 1, GUI_MF_BYPOSITION | GUI_MF_CHECKED), 0);
    expect_answer("check_popup_off", gui_menu_check(&menus, menu, 1, GUI_MF_BYPOSITION), 8);
    expect_answer("check_sep", gui_menu_check(&menus, file, 1, GUI_MF_BYPOSITION | GUI_MF_CHECKED),
                  0);
    expect_answer("check_sep_off", gui_menu_check(&menus, file, 1, GUI_MF_BYPOSITION), 8);

    expect_answer("enable_302", gui_menu_enable(&menus, menu, 302, MF_ENABLED), 1);
    expect_answer("disable_302", gui_menu_enable(&menus, menu, 302, GUI_MF_DISABLED), 0);
    expect_answer("gray_302", gui_menu_enable(&menus, menu, 302, GUI_MF_GRAYED), 2);
    expect_answer("gray_302_again", gui_menu_enable(&menus, menu, 302, GUI_MF_GRAYED), 3);
    expect_answer("enable_999", gui_menu_enable(&menus, menu, 999, MF_ENABLED), GUI_MENU_NO_ITEM);
    expect_answer("gray_popup", gui_menu_enable(&menus, menu, 0, GUI_MF_BYPOSITION | GUI_MF_GRAYED),
                  0);
    expect_answer("enable_popup", gui_menu_enable(&menus, menu, 0, GUI_MF_BYPOSITION), 1);
    expect_answer("enable_pos_9", gui_menu_enable(&menus, menu, 9, GUI_MF_BYPOSITION),
                  GUI_MENU_NO_ITEM);
    expect_answer("check_after_gray", gui_menu_check(&menus, menu, 302, GUI_MF_CHECKED), 0);
    expect_answer("enable_after_check", gui_menu_enable(&menus, menu, 302, MF_ENABLED), 3);

    uint32_t popup_menu = load_menu(resource(image, 4, pe_resource_id(4), &data), 0, data.size);

    host_expect("loadmenu_number", popup_menu != 0);
    host_expect("loadmenu_number p0", gui_menu_submenu(&menus, popup_menu, 0) != 0);
    host_expect("loadmenu_number p1", gui_menu_submenu(&menus, popup_menu, 1) == 0);

    host_expect("destroy", gui_menu_destroy(&menus, menu));
    host_expect("destroy_again", !gui_menu_destroy(&menus, menu));
    host_expect("destroy_sub_after", !gui_menu_destroy(&menus, view));
    host_expect("destroy_popup", gui_menu_destroy(&menus, popup_menu));
    host_expect("destroy_null", !gui_menu_destroy(&menus, 0));
    host_expect_u32("nothing left", gui_menu_live(&menus), 0);
}

/* The dialog's own copy of the menu, as TranslateAcceleratorA finds commands in it. */
static void test_command_popup(const Image *image)
{
    PeResourceData data;
    const uint8_t *bytes = resource(image, 4, pe_resource_named("Q18MENU"), &data);
    uint32_t popup;
    uint32_t position;
    uint32_t flags;

    init_menus(&menus);

    uint32_t menu = load_menu(bytes, 0, data.size);

    host_expect("301 is in the menu",
                gui_menu_command_popup(&menus, menu, 301, &popup, &position, &flags));
    host_expect("in View", popup == gui_menu_submenu(&menus, menu, 1));
    host_expect_u32("View's position", position, 1);
    host_expect_u32("checked, as the template says", flags & GUI_MF_CHECKED, GUI_MF_CHECKED);
    host_expect("302 is in the menu",
                gui_menu_command_popup(&menus, menu, 302, &popup, &position, &flags));
    host_expect_u32("grayed, as the template says", flags & GUI_MF_ENABLE_MASK, GUI_MF_GRAYED);
    host_expect("504 is not",
                !gui_menu_command_popup(&menus, menu, 504, &popup, &position, &flags));

    gui_menu_release_owner(&menus, OWNER);
    host_expect_u32("released with its owner", gui_menu_live(&menus), 0);
}

static void test_broken_templates(void)
{
    /* One popup that is never ended, then one item past the end of the bytes. */
    static const uint8_t unended[] = {0, 0, 0, 0, 0x10, 0, 'A', 0, 0, 0, 0, 0, 1, 0, 'B', 0};
    static const uint8_t extended[] = {1, 0, 4, 0, 0, 0, 0, 0};

    init_menus(&menus);
    host_expect("an unended popup is refused", load_menu(unended, 0, sizeof(unended)) == 0);
    host_expect("an extended template with no items is refused",
                load_menu(extended, 0, sizeof(extended)) == 0);
    host_expect_u32("nothing left behind", gui_menu_live(&menus), 0);

    /* Popups nested deeper than a menu may be. */
    static uint8_t deep[4 + 6 * (GUI_MENU_DEPTH + 1) + 6];
    uint32_t offset = 4;

    memset(deep, 0, sizeof(deep));
    for (uint32_t level = 0; level <= GUI_MENU_DEPTH; level++) {
        deep[offset] = 0x90;
        deep[offset + 2] = 'P';
        offset += 6;
    }
    deep[offset] = 0x80;
    deep[offset + 2] = 7;
    host_expect("too deep is refused", load_menu(deep, 0, sizeof(deep)) == 0);
    host_expect_u32("nothing left behind either", gui_menu_live(&menus), 0);
}

static GuiResources resources;

static void expect_match(const GuiAccelTable *table, const char *what, uint32_t message,
                         uint32_t wparam, GuiModifiers held, int expected)
{
    uint16_t command = 0;
    bool matched = gui_accel_match(table, message, wparam, held, &command);

    if (expected < 0) {
        host_expect(what, !matched);
    } else {
        host_expect(what, matched);
        host_expect_u32(what, command, (uint32_t) expected);
    }
}

static void test_accelerators(const Image *image)
{
    PeResourceData data;
    const uint8_t *bytes = resource(image, 9, pe_resource_named("Q18ACC"), &data);

    gui_resources_init(&resources);

    uint32_t handle = gui_accel_create(&resources, OWNER, INSTANCE, data.rva, bytes, data.size);
    const GuiAccelTable *table = gui_accel_find(&resources, handle);

    host_expect("table made", table != NULL);
    if (table == NULL) {
        return;
    }
    host_expect_u32("nine entries", table->count, 9);
    host_expect_u32("loaded again is the same",
                    gui_accel_loaded(&resources, OWNER, INSTANCE, data.rva), handle);
    host_expect_u32("not another process's",
                    gui_accel_loaded(&resources, OTHER_OWNER, INSTANCE, data.rva), 0);

    GuiModifiers none = {false, false, false};
    GuiModifiers control = {false, true, false};
    GuiModifiers control_shift = {true, true, false};
    GuiModifiers alt = {false, false, true};

    expect_match(table, "f2_down", WM_KEYDOWN, 0x71, none, 503);
    expect_match(table, "f2_up", WM_KEYUP, 0x71, none, -1);
    expect_match(table, "f2_sys", WM_SYSKEYDOWN, 0x71, none, 503);
    expect_match(table, "char_A", WM_CHAR, 'A', none, 501);
    expect_match(table, "char_a", WM_CHAR, 'a', none, -1);
    expect_match(table, "char_b", WM_CHAR, 'b', none, 502);
    expect_match(table, "char_ctrl_d", WM_CHAR, 4, none, 507);
    expect_match(table, "syschar_A", WM_SYSCHAR, 'A', none, 501);
    expect_match(table, "key_A", WM_KEYDOWN, 'A', none, -1);
    expect_match(table, "key_C_plain", WM_KEYDOWN, 'C', none, -1);
    expect_match(table, "f3_plain", WM_KEYDOWN, 0x72, none, -1);
    expect_match(table, "f3_sys_alt, Alt not held", WM_SYSKEYDOWN, 0x72, none, -1);
    expect_match(table, "timer", WM_TIMER, 77, none, -1);
    expect_match(table, "Ctrl+C", WM_KEYDOWN, 'C', control, 504);
    expect_match(table, "Ctrl+N", WM_KEYDOWN, 'N', control, 301);
    expect_match(table, "Ctrl+Shift+V", WM_KEYDOWN, 'V', control_shift, 505);
    expect_match(table, "Ctrl+V without Shift", WM_KEYDOWN, 'V', control, -1);
    expect_match(table, "Alt+F3", WM_SYSKEYDOWN, 0x72, alt, 506);
    expect_match(table, "Ctrl+F2 is not F2", WM_KEYDOWN, 0x71, control, -1);

    host_expect("a handle that is not a table", gui_accel_find(&resources, handle + 4) == NULL);
    host_expect("no bytes, no table",
                gui_accel_create(&resources, OWNER, INSTANCE, 0x1234, bytes, 4) == 0);

    host_expect("another process's to destroy",
                !gui_accel_destroy(&resources, OTHER_OWNER, handle));
    host_expect("loaded twice, it stays the first time",
                !gui_accel_destroy(&resources, OWNER, handle));
    host_expect("and is still found", gui_accel_find(&resources, handle) != NULL);
    host_expect("the second time it goes", gui_accel_destroy(&resources, OWNER, handle));
    host_expect("and is no table then", gui_accel_find(&resources, handle) == NULL &&
                                            !gui_accel_destroy(&resources, OWNER, handle));

    handle = gui_accel_create(&resources, OWNER, INSTANCE, data.rva, bytes, data.size);
    host_expect("made again", handle != 0);
    host_expect_u32("released with the owner", gui_resources_release_owner(&resources, OWNER), 1);
    host_expect_u32("nothing live", gui_resources_live(&resources), 0);
}

/*
 * GetMenuItemCount, GetMenuItemID, GetMenuState and GetMenuStringA over
 * Q18MENU, by position and by command, with a buffer that cuts the text.
 */
static void test_menu_queries(const Image *image)
{
    static GuiMenus menus;
    PeResourceData data;
    const uint8_t *bytes = resource(image, 4, pe_resource_named("Q18MENU"), &data);

    if (bytes == NULL) {
        return;
    }

    init_menus(&menus);

    uint32_t menu = load_menu(bytes, 0, data.size);
    uint32_t file = gui_menu_submenu(&menus, menu, 0);
    uint32_t view = gui_menu_submenu(&menus, menu, 1);
    char text[GUI_MENU_TEXT_SIZE];
    uint32_t length = 0;

    expect_answer("bar count", gui_menu_item_count(&menus, menu), 3);
    expect_answer("File count", gui_menu_item_count(&menus, file), 3);
    expect_answer("no menu count", gui_menu_item_count(&menus, 0x12345), GUI_MENU_NO_ITEM);

    expect_answer("Open's id", gui_menu_item_id(&menus, file, 0), 201);
    expect_answer("the separator's id", gui_menu_item_id(&menus, file, 1), 0);
    expect_answer("Exit's id", gui_menu_item_id(&menus, file, 2), 202);
    expect_answer("past the end", gui_menu_item_id(&menus, file, 3), GUI_MENU_NO_ITEM);
    expect_answer("a popup item", gui_menu_item_id(&menus, menu, 0), GUI_MENU_NO_ITEM);

    expect_answer("Alpha checked", gui_menu_state(&menus, view, 0, GUI_MF_BYPOSITION),
                  GUI_MF_CHECKED);
    expect_answer("Beta grayed, by command", gui_menu_state(&menus, menu, 302, 0), GUI_MF_GRAYED);
    expect_answer("the separator, grayed as Q82MEX's v0.0 reads",
                  gui_menu_state(&menus, file, 1, GUI_MF_BYPOSITION), GUI_MENU_SEPARATOR);
    expect_answer("View: two items and MF_POPUP",
                  gui_menu_state(&menus, menu, 1, GUI_MF_BYPOSITION), (2U << 8) | GUI_MF_POPUP);
    expect_answer("no such command", gui_menu_state(&menus, menu, 999, 0), GUI_MENU_NO_ITEM);

    memset(text, 'x', sizeof(text));
    host_expect("Open's text",
                gui_menu_string(&menus, file, 0, GUI_MF_BYPOSITION, text, 25, &length) &&
                    length == 12);
    host_expect_string("with its tab", text, "&Open\tCtrl+O");
    host_expect("by command",
                gui_menu_string(&menus, menu, 401, 0, text, 25, &length) && length == 6);
    host_expect_string("About", text, "&About");
    host_expect("cut to the buffer",
                gui_menu_string(&menus, file, 0, GUI_MF_BYPOSITION, text, 4, &length) &&
                    length == 3);
    host_expect_string("three and a terminator", text, "&Op");
    host_expect("a buffer the text's own length",
                gui_menu_string(&menus, menu, 401, 0, text, 6, &length) && length == 5);
    host_expect_string("still keeps one for the terminator", text, "&Abou");
    host_expect("a popup item's text",
                gui_menu_string(&menus, menu, 2, GUI_MF_BYPOSITION, text, 25, &length) &&
                    length == 5);
    host_expect_string("Help", text, "&Help");

    memset(text, 'x', sizeof(text));
    host_expect("nothing there",
                !gui_menu_string(&menus, file, 9, GUI_MF_BYPOSITION, text, 25, &length));
    host_expect("no room", !gui_menu_string(&menus, file, 0, GUI_MF_BYPOSITION, text, 0, &length));
    host_expect("left alone", text[0] == 'x');
}

#define TEN "0123456789"

/* A menu the window system builds itself, as a text box's context menu is. */
static void test_built_menu(void)
{
    static GuiMenus menus;

    init_menus(&menus);

    uint32_t menu = gui_menu_new(&menus, 7);
    GuiMenu *built = gui_menu_find(&menus, menu);

    host_expect("an empty menu", menu != 0 && built != NULL && built->count == 0);
    host_expect("a command", gui_menu_append(&menus, menu, GUI_MF_GRAYED, 0x304, "&Undo") &&
                                 built->count == 1 && built->items[0].id == 0x304 &&
                                 built->items[0].flags == GUI_MF_GRAYED &&
                                 strcmp(built->items[0].text, "&Undo") == 0);
    host_expect("a separator", gui_menu_append(&menus, menu, GUI_MF_SEPARATOR, 0, NULL) &&
                                   built->items[1].flags == GUI_MF_SEPARATOR &&
                                   built->items[1].text[0] == '\0');
    host_expect("no popup or end flag is kept",
                gui_menu_append(&menus, menu, GUI_MF_POPUP | GUI_MF_END, 1, "x") &&
                    built->items[2].flags == 0 && built->items[2].submenu == 0);
    host_expect("a long text is cut",
                gui_menu_append(&menus, menu, 0, 2,
                                TEN TEN TEN TEN TEN TEN TEN TEN TEN TEN TEN TEN TEN TEN) &&
                    strlen(built->items[3].text) == GUI_MENU_TEXT_SIZE - 1);
    host_expect("EnableMenuItem works on it",
                gui_menu_enable(&menus, menu, 0x304, 0) == GUI_MF_GRAYED &&
                    built->items[0].flags == 0);

    for (uint32_t index = 4; index < GUI_MENU_ITEMS; index++) {
        gui_menu_append(&menus, menu, 0, (uint16_t) index, "i");
    }
    host_expect("a full menu takes no more", !gui_menu_append(&menus, menu, 0, 99, "more"));
    host_expect("nor does no menu", !gui_menu_append(&menus, 0x12345, 0, 1, "x"));
    host_expect("it goes as any menu does",
                gui_menu_destroy(&menus, menu) && gui_menu_find(&menus, menu) == NULL);
}

/*
 * A menu a program builds and changes (Q29BASE menus): made empty and not
 * "built", items put at a position or past the end, a popup item owning its
 * menu, taken out with or without that menu, changed in place, and one
 * default item at a time.
 */
static void test_program_menu(void)
{
    static GuiMenus menus;

    init_menus(&menus);

    uint32_t bar = gui_menu_new(&menus, 7);
    uint32_t file = gui_menu_new(&menus, 7);
    uint32_t edit = gui_menu_new(&menus, 7);
    GuiMenu *menu = gui_menu_find(&menus, bar);
    GuiMenuPlace place;

    host_expect("an empty menu of the program's", menu != NULL && menu->count == 0);
    host_expect("a popup item",
                gui_menu_insert(&menus, bar, 0, GUI_MF_POPUP, 0, file, "&File", 0) &&
                    menu->items[0].submenu == file && menu->items[0].flags == GUI_MF_POPUP &&
                    menu->items[0].id == 0);
    host_expect("past the end is the end",
                gui_menu_insert(&menus, bar, 40, 0, 0x301, 0, "&Help", 0) && menu->count == 2 &&
                    menu->items[1].id == 0x301);
    host_expect("at a position, the rest move down",
                gui_menu_insert(&menus, bar, 1, GUI_MF_POPUP, 0, edit, "&Edit", 0) &&
                    menu->items[1].submenu == edit && menu->items[2].id == 0x301);
    host_expect("a popup must name a menu",
                !gui_menu_insert(&menus, bar, 0, GUI_MF_POPUP, 0, 0x12345, "x", 0));
    host_expect("an end flag is not kept",
                gui_menu_insert(&menus, file, 0, GUI_MF_END, 0x101, 0, "&New", 0) &&
                    gui_menu_state(&menus, file, 0x101, 0) == 0);

    host_expect("the Help item", gui_menu_locate(&menus, bar, 0x301, false, &place));
    host_expect("changed in place",
                gui_menu_modify(&menus, place, GUI_MF_GRAYED, 0x302, 0, "&About", 0) &&
                    menu->items[2].id == 0x302 && menu->items[2].flags == GUI_MF_GRAYED &&
                    strcmp(menu->items[2].text, "&About") == 0);
    host_expect("not to a popup of no menu",
                !gui_menu_modify(&menus, place, GUI_MF_POPUP, 0, 0x12345, "x", 0));

    gui_menu_insert(&menus, file, 1, 0, 0x102, 0, "&Open", 0);
    host_expect("the Open item", gui_menu_locate(&menus, file, 0x102, false, &place));
    gui_menu_set_default(place);
    host_expect("is the default", (gui_menu_state(&menus, file, 0x102, 0) & GUI_MF_DEFAULT) != 0);
    host_expect("New", gui_menu_locate(&menus, file, 0, true, &place));
    gui_menu_set_default(place);
    host_expect("one default at a time",
                (gui_menu_state(&menus, file, 0x101, 0) & GUI_MF_DEFAULT) != 0 &&
                    (gui_menu_state(&menus, file, 0x102, 0) & GUI_MF_DEFAULT) == 0);

    host_expect("the Edit item", gui_menu_locate(&menus, bar, 1, true, &place));
    gui_menu_take_out(&menus, place, true);
    host_expect("deleted with its menu", menu->count == 2 && menu->items[1].id == 0x302 &&
                                             gui_menu_find(&menus, edit) == NULL);
    host_expect("the File item", gui_menu_locate(&menus, bar, 0, true, &place));
    gui_menu_take_out(&menus, place, false);
    host_expect("removed, its menu kept", menu->count == 1 && gui_menu_find(&menus, file) != NULL);
    host_expect("which goes on its own",
                gui_menu_destroy(&menus, file) && gui_menu_destroy(&menus, bar));
}

/* The system menu as Q27KMENU read it: closed, opened restored, opened maximized. */
static void test_system_menu(void)
{
    static GuiMenus menus;
    static const uint16_t ids[] = {0xF120, 0xF010, 0xF000, 0xF020, 0xF030, 0, 0xF060};
    char text[GUI_MENU_TEXT_SIZE];
    uint32_t length = 0;

    init_menus(&menus);

    uint32_t outer = gui_menu_system_create(&menus, OWNER, false);
    uint32_t popup = gui_menu_submenu(&menus, outer, 0);

    host_expect("two menus", outer != 0 && popup != 0 && gui_menu_live(&menus) == 2);
    expect_answer("one outer item", gui_menu_item_count(&menus, outer), 1);
    expect_answer("its popup item", gui_menu_state(&menus, outer, 0, GUI_MF_BYPOSITION),
                  (7U << 8) | GUI_MF_POPUP);
    expect_answer("seven items", gui_menu_item_count(&menus, popup), 7);
    for (uint32_t index = 0; index < 7; index++) {
        expect_answer("id", gui_menu_item_id(&menus, popup, index), ids[index]);
    }
    expect_answer("fresh Restore", gui_menu_state(&menus, popup, 0, GUI_MF_BYPOSITION), 0);
    expect_answer("fresh Close", gui_menu_state(&menus, popup, 6, GUI_MF_BYPOSITION), 0);
    expect_answer("the separator", gui_menu_state(&menus, popup, 5, GUI_MF_BYPOSITION), 0x803);
    host_expect("Close's text",
                gui_menu_string(&menus, popup, 0xF060, 0, text, sizeof(text), &length) &&
                    length == 13);
    host_expect_string("with Alt+F4 after a tab", text, "&Close\tAlt+F4");
    host_expect("Minimize's mnemonic",
                gui_menu_string(&menus, popup, 3, GUI_MF_BYPOSITION, text, sizeof(text), &length) &&
                    strcmp(text, "Mi&nimize") == 0);

    GuiMenuSystemState restored = {false, true, true, true};
    GuiMenuSystemState maximized = {true, true, true, true};

    gui_menu_system_ready(&menus, popup, restored);
    expect_answer("Restore grayed", gui_menu_state(&menus, popup, 0xF120, 0), 3);
    expect_answer("Move", gui_menu_state(&menus, popup, 0xF010, 0), 0);
    expect_answer("Size", gui_menu_state(&menus, popup, 0xF000, 0), 0);
    expect_answer("Minimize", gui_menu_state(&menus, popup, 0xF020, 0), 0);
    expect_answer("Maximize", gui_menu_state(&menus, popup, 0xF030, 0), 0);
    expect_answer("Close the default", gui_menu_state(&menus, popup, 0xF060, 0), 0x1000);

    gui_menu_system_ready(&menus, popup, maximized);
    expect_answer("Restore enabled", gui_menu_state(&menus, popup, 0xF120, 0), 0);
    expect_answer("no Move", gui_menu_state(&menus, popup, 0xF010, 0), 3);
    expect_answer("no Size", gui_menu_state(&menus, popup, 0xF000, 0), 3);
    expect_answer("Minimize still", gui_menu_state(&menus, popup, 0xF020, 0), 0);
    expect_answer("no Maximize", gui_menu_state(&menus, popup, 0xF030, 0), 3);

    expect_answer("the program grays Close", gui_menu_enable(&menus, popup, 0xF060, GUI_MF_GRAYED),
                  0);
    gui_menu_system_ready(&menus, popup, restored);
    expect_answer("and it stays grayed", gui_menu_state(&menus, popup, 0xF060, 0), 0x1001);

    GuiMenuSystemState fixed = {false, false, false, false};

    gui_menu_system_ready(&menus, popup, fixed);
    expect_answer("no Size without a sizing frame", gui_menu_state(&menus, popup, 0xF000, 0), 3);
    expect_answer("no Minimize without its box", gui_menu_state(&menus, popup, 0xF020, 0), 3);
    expect_answer("no Maximize without its box", gui_menu_state(&menus, popup, 0xF030, 0), 3);

    host_expect("both go with the outer menu",
                gui_menu_destroy(&menus, outer) && gui_menu_live(&menus) == 0);
}

/*
 * An MDI client's child's own, as on Windows 95 (PROVISIONAL): Ctrl+F4 closes
 * it, Next comes last.
 */
static void test_mdi_system_menu(void)
{
    static GuiMenus menus;
    char close[GUI_MENU_TEXT_SIZE];
    char next[GUI_MENU_TEXT_SIZE];
    uint32_t length = 0;

    init_menus(&menus);

    uint32_t popup = gui_menu_submenu(&menus, gui_menu_system_create(&menus, OWNER, true), 0);

    expect_answer("nine items", gui_menu_item_count(&menus, popup), 9);
    expect_answer("Close after the first line", gui_menu_item_id(&menus, popup, 6), 0xF060);
    expect_answer("a line of its own", gui_menu_state(&menus, popup, 7, GUI_MF_BYPOSITION), 0x803);
    expect_answer("Next last", gui_menu_item_id(&menus, popup, 8), 0xF040);
    host_expect("their texts",
                gui_menu_string(&menus, popup, 0xF060, 0, close, sizeof(close), &length) &&
                    gui_menu_string(&menus, popup, 0xF040, 0, next, sizeof(next), &length));
    host_expect_string("Close by Ctrl+F4", close, "&Close\tCtrl+F4");
    host_expect_string("Next by Ctrl+F6", next, "Nex&t\tCtrl+F6");
}

/* A menu of @p count items, each a command's text or NULL for a separator. */
static uint32_t menu_of(GuiMenus *menus, const char *const *texts, uint32_t count)
{
    uint32_t menu = gui_menu_new(menus, OWNER);

    for (uint32_t index = 0; index < count; index++) {
        (void) gui_menu_append(menus, menu, texts[index] != NULL ? 0 : GUI_MF_SEPARATOR,
                               (uint16_t) (index + 1), texts[index]);
    }

    return menu;
}

static void expect_popup(GuiMenus *menus, const char *what, const char *const *texts,
                         uint32_t count, int32_t width, int32_t height)
{
    GfxFace face = gui_font_interface_face(GuiFontMenu);
    uint32_t menu = menu_of(menus, texts, count);
    int32_t got_width = 0;
    int32_t got_height = 0;
    char message[120];

    gui_menu_popup_size(gui_menu_find(menus, menu), &face, &got_width, &got_height);
    snprintf(message, sizeof(message), "%s: %d by %d, Windows 95's %d by %d", what, got_width,
             got_height, width, height);
    host_expect(message, got_width == width && got_height == height);
    (void) gui_menu_destroy(menus, menu);
}

#define COUNT(items) ((uint32_t) (sizeof(items) / sizeof((items)[0])))

/*
 * Where items go, in the menu font, as run 3's shots of Windows 95 measured
 * them: each popup as wide as its widest label and 48 pixels, or and its
 * widest accelerator and 54; the accelerators 8 past the widest label; a
 * bar's items 12 wider than their labels, rounded up to bytes in a window
 * whose class has CS_BYTEALIGNCLIENT (Notepad's).
 */
static void test_geometry(void)
{
    static GuiMenus menus;
    static const char *const calc_edit[] = {"&Copy\tCtrl+C", "&Paste\tCtrl+V"};
    static const char *const calc_view[] = {"&Scientific", "S&tandard"};
    static const char *const calc_help[] = {"&Help Topics ", NULL, "&About Calculator"};
    static const char *const notepad_file[] = {"&New",        "&Open...", "&Save",
                                               "Save &As...", NULL,       "Page Se&tup...",
                                               "&Print",      NULL,       "E&xit"};
    static const char *const notepad_edit[] = {
        "&Undo\tCtrl+Z",  NULL,           "Cu&t\tCtrl+X", "&Copy\tCtrl+C",
        "&Paste\tCtrl+V", "De&lete\tDel", NULL,           "Select &All",
        "Time/&Date\tF5", NULL,           "&Word Wrap"};
    static const char *const notepad_search[] = {"&Find...", "Find &Next\tF3"};
    static const char *const notepad_help[] = {"&Help Topics", NULL, "&About Notepad"};
    static const char *const edit_context[] = {"&Undo",  NULL,      "Cu&t", "&Copy",
                                               "&Paste", "&Delete", NULL,   "Select &All"};
    static const char *const calc_bar[] = {"&Edit", "&View", "&Help"};
    static const char *const notepad_bar[] = {"&File", "&Edit", "&Search", "&Help"};
    GfxFace face = gui_font_interface_face(GuiFontMenu);

    init_menus(&menus);
    expect_popup(&menus, "CALC's Edit", calc_edit, COUNT(calc_edit), 109, 40);
    expect_popup(&menus, "CALC's View", calc_view, COUNT(calc_view), 91, 40);
    expect_popup(&menus, "CALC's Help", calc_help, COUNT(calc_help), 126, 49);
    expect_popup(&menus, "Notepad's File", notepad_file, COUNT(notepad_file), 113, 143);
    expect_popup(&menus, "Notepad's Edit", notepad_edit, COUNT(notepad_edit), 137, 169);
    expect_popup(&menus, "Notepad's Search", notepad_search, COUNT(notepad_search), 111, 40);
    expect_popup(&menus, "Notepad's Help", notepad_help, COUNT(notepad_help), 120, 49);
    expect_popup(&menus, "a text box's", edit_context, COUNT(edit_context), 92, 126);

    uint32_t edit = menu_of(&menus, notepad_edit, COUNT(notepad_edit));

    host_expect_u32("Notepad's Edit's accelerators, 84 into an item",
                    (uint32_t) gui_menu_accelerator_left(gui_menu_find(&menus, edit), &face), 84);
    (void) gui_menu_destroy(&menus, edit);

    uint32_t outer = gui_menu_system_create(&menus, OWNER, false);
    uint32_t system = gui_menu_submenu(&menus, outer, 0);
    int32_t width = 0;
    int32_t height = 0;

    /* Its Close is the default item, measured bold, still narrower than Maximize. */
    gui_menu_popup_size(gui_menu_find(&menus, system), &face, &width, &height);
    host_expect("the system menu, 127 by 117", width == 127 && height == 117);
    /* Restore the default, as a minimized window's: measured bold, 2 wider (Q95ACT3 m_min). */
    gui_menu_set_default((GuiMenuPlace) {gui_menu_find(&menus, system), 0});
    gui_menu_popup_size(gui_menu_find(&menus, system), &face, &width, &height);
    host_expect("Restore its default, 129 wide", width == 129);
    gui_menu_set_default((GuiMenuPlace) {gui_menu_find(&menus, system), 6});
    host_expect_u32("its accelerator 72 into an item",
                    (uint32_t) gui_menu_accelerator_left(gui_menu_find(&menus, system), &face), 72);
    (void) gui_menu_destroy(&menus, outer);

    RECT bar = {43, 61, 316, 80};
    uint32_t calc = menu_of(&menus, calc_bar, COUNT(calc_bar));
    const GuiMenu *calc_menu = gui_menu_find(&menus, calc);

    host_expect_u32("CALC's View, 30 in",
                    (uint32_t) gui_menu_bar_item(calc_menu, bar, 1, &face, false).left, 73);
    host_expect_u32("its Help, 65 in",
                    (uint32_t) gui_menu_bar_item(calc_menu, bar, 2, &face, false).left, 108);
    host_expect_u32("a point at 72 is on Edit",
                    gui_menu_bar_hit(calc_menu, bar, 72, 70, &face, false), 0);

    RECT notepad_rect = {44, 62, 556, 81};
    uint32_t notepad = menu_of(&menus, notepad_bar, COUNT(notepad_bar));
    const GuiMenu *notepad_menu = gui_menu_find(&menus, notepad);
    RECT help = gui_menu_bar_item(notepad_menu, notepad_rect, 3, &face, true);

    host_expect_u32("Notepad's Edit, a byte-aligned window's, at 76",
                    (uint32_t) gui_menu_bar_item(notepad_menu, notepad_rect, 1, &face, true).left,
                    76);
    host_expect_u32("its Search at 108",
                    (uint32_t) gui_menu_bar_item(notepad_menu, notepad_rect, 2, &face, true).left,
                    108);
    host_expect("its Help from 156 to 196", help.left == 156 && help.right == 196);
    host_expect_u32("a point at 75 is still on File",
                    gui_menu_bar_hit(notepad_menu, notepad_rect, 75, 70, &face, true), 0);
    (void) gui_menu_destroy(&menus, calc);
    (void) gui_menu_destroy(&menus, notepad);
    host_expect_u32("nothing left", gui_menu_live(&menus), 0);
}

/*
 * Owner-drawn items as Q39ODRAW's: a popup of three asked 60, 70 and 80 wide
 * and 20 high has rows 92 wide inside its frame (rc=0,0,92,20 and
 * 0,20,92,40), and a bar's item asked 80 wide is 92 wide after "&Plain"
 * (rc=39,23,131,41, the bar starting 4 in and 23 down).
 */
static void test_owner_drawn(void)
{
    static GuiMenus menus;
    GfxFace face = gui_font_interface_face(GuiFontMenu);
    int32_t width = 0;
    int32_t height = 0;

    init_menus(&menus);

    uint32_t popup = gui_menu_new(&menus, OWNER);

    for (uint32_t index = 0; index < 3U; index++) {
        (void) gui_menu_insert(&menus, popup, GUI_MENU_ITEMS, GUI_MF_OWNERDRAW,
                               (uint16_t) (300U + index), 0, "", 10U + index);
    }

    GuiMenu *menu = gui_menu_find(&menus, popup);

    for (uint32_t index = 0; index < 3U; index++) {
        menu->items[index].drawn_width = (uint16_t) (60U + 10U * index);
        menu->items[index].drawn_height = 20;
        menu->items[index].measured = true;
    }
    gui_menu_popup_size(menu, &face, &width, &height);
    host_expect("three owner-drawn items, 98 by 66", width == 98 && height == 66);

    RECT second = gui_menu_popup_item(menu, (RECT) {0, 0, 98, 66}, 1);

    host_expect("the second's row, 92 by 20 inside the frame",
                second.left == 3 && second.top == 23 && second.right == 95 && second.bottom == 43);
    host_expect_u32("its value kept", menu->items[1].data, 11);
    host_expect("an owner-drawn item has no text", menu->items[1].text[0] == '\0');

    uint32_t bar = gui_menu_new(&menus, OWNER);

    (void) gui_menu_insert(&menus, bar, GUI_MENU_ITEMS, 0, 400, 0, "&Plain", 0);
    (void) gui_menu_insert(&menus, bar, GUI_MENU_ITEMS, GUI_MF_OWNERDRAW, 401, 0, "", 20);

    GuiMenu *bar_menu = gui_menu_find(&menus, bar);

    bar_menu->items[1].drawn_width = 80;
    bar_menu->items[1].drawn_height = 20;
    bar_menu->items[1].measured = true;

    RECT strip = {4, 23, 616, 42};
    RECT item = gui_menu_bar_item(bar_menu, strip, 1, &face, false);

    host_expect("the bar's item at 39,23 to 131,41, as high as any",
                item.left == 39 && item.top == 23 && item.right == 131 && item.bottom == 41);
    host_expect("a plain item's value is not kept",
                gui_menu_insert(&menus, bar, GUI_MENU_ITEMS, 0, 402, 0, "x", 99) &&
                    gui_menu_find(&menus, bar)->items[2].data == 0);
    (void) gui_menu_destroy(&menus, popup);
    (void) gui_menu_destroy(&menus, bar);
    host_expect_u32("nothing left", gui_menu_live(&menus), 0);
}

/*
 * The pool's limits: every menu made, each menu to its most items, and the
 * shared items to their last, filled one menu at a time and then side by
 * side; a process's menus give their items back as it ends.
 */
static void test_item_pool(void)
{
    static uint32_t handles[GUI_MENU_CAPACITY];
    const uint32_t full_menus = GUI_MENU_ITEM_POOL / GUI_MENU_ITEMS;
    bool made = true;
    bool filled = true;

    init_menus(&menus);
    for (uint32_t menu = 0; menu < GUI_MENU_CAPACITY; menu++) {
        handles[menu] = gui_menu_new(&menus, OWNER);
        made = made && handles[menu] != 0;
    }
    host_expect_u32("512 menus", GUI_MENU_CAPACITY, 512);
    host_expect("every menu is made", made);
    host_expect("one more is refused", gui_menu_new(&menus, OWNER) == 0);

    for (uint32_t menu = 0; menu < full_menus; menu++) {
        for (uint32_t item = 0; item < GUI_MENU_ITEMS; item++) {
            filled = filled && gui_menu_append(&menus, handles[menu], 0, (uint16_t) item, "x");
        }
    }
    host_expect_u32("4,096 items in all", GUI_MENU_ITEM_POOL, 4096);
    host_expect("menus of 256 items each take every item, filled one by one", filled);
    host_expect("a full menu takes no more",
                !gui_menu_append(&menus, handles[0], 0, 1, "x") &&
                    gui_menu_item_count(&menus, handles[0]) == GUI_MENU_ITEMS);
    host_expect("with every item taken, another menu gets none",
                !gui_menu_append(&menus, handles[full_menus], 0, 1, "x"));
    (void) gui_menu_destroy(&menus, handles[1]);
    host_expect("a menu destroyed gives its items back",
                gui_menu_append(&menus, handles[full_menus], 0, 1, "x"));
    host_expect_u32("a process's menus all go", gui_menu_release_owner(&menus, OWNER),
                    GUI_MENU_CAPACITY - 1U);

    for (uint32_t menu = 0; menu < full_menus; menu++) {
        handles[menu] = gui_menu_new(&menus, OWNER);
    }
    for (uint32_t item = 0; item < GUI_MENU_ITEMS / 2U; item++) {
        for (uint32_t menu = 0; menu < full_menus; menu++) {
            filled = filled && gui_menu_append(&menus, handles[menu], 0, (uint16_t) item, "y");
        }
    }
    host_expect("menus of 128 fill side by side, after the pool was given back", filled);

    bool kept = true;

    for (uint32_t menu = 0; menu < full_menus; menu++) {
        const GuiMenu *found = gui_menu_find(&menus, handles[menu]);

        for (uint32_t item = 0; item < GUI_MENU_ITEMS / 2U; item++) {
            kept = kept && found->items[item].id == item && found->items[item].text[0] == 'y';
        }
    }
    host_expect("items keep their order and text as their menus move", kept);
    (void) gui_menu_release_owner(&menus, OWNER);
    host_expect_u32("nothing left", gui_menu_live(&menus), 0);

    char text[GUI_MENU_TEXT_SIZE + 8];
    uint32_t menu = gui_menu_new(&menus, OWNER);

    memset(text, 'a', sizeof(text) - 1);
    text[sizeof(text) - 1] = '\0';
    host_expect("a text of 127 characters is kept whole, a longer one cut there",
                gui_menu_append(&menus, menu, 0, 1, text) &&
                    strlen(gui_menu_find(&menus, menu)->items[0].text) == 127);
    (void) gui_menu_destroy(&menus, menu);
}

/* Its version and the size of what follows, before that. */
#define TEMPLATE_HEADER_SIZE 4U

/* A template built as Q82MENU builds its own, a word at a time. */
typedef struct
{
    uint32_t words[128];
    uint32_t length;
} Template;

static void tpl_word(Template *tpl, uint32_t value)
{
    uint8_t *bytes = (uint8_t *) tpl->words;

    bytes[tpl->length] = (uint8_t) value;
    bytes[tpl->length + 1] = (uint8_t) (value >> 8);
    tpl->length += 2;
}

static void tpl_dword(Template *tpl, uint32_t value)
{
    tpl_word(tpl, value & 0xFFFFU);
    tpl_word(tpl, value >> 16);
}

static void tpl_text(Template *tpl, const char *text)
{
    for (; *text != '\0'; text++) {
        tpl_word(tpl, (uint8_t) *text);
    }
    tpl_word(tpl, 0);
}

static void tpl_ex(Template *tpl, uint32_t type, uint32_t state, uint32_t id, uint32_t info,
                   const char *text, uint32_t help)
{
    tpl_dword(tpl, type);
    tpl_dword(tpl, state);
    tpl_dword(tpl, id);
    tpl_word(tpl, info);
    tpl_text(tpl, text);
    if ((tpl->length & 2U) != 0) {
        tpl_word(tpl, 0);
    }
    if ((info & 1U) != 0) {
        tpl_dword(tpl, help);
    }
}

/* Q82MEX's bar: File (a popup with help id 1001), Plain, and Help right-justified. */
static void build_extended(Template *tpl, uint32_t version)
{
    memset(tpl, 0, sizeof(*tpl));
    tpl_word(tpl, version);
    tpl_word(tpl, 4);
    tpl_dword(tpl, 900);
    tpl_ex(tpl, 0, 0, 100, 0x01, "&File", 1001);
    tpl_ex(tpl, 0x200, 0x08, 101, 0, "&Radio A", 0);
    tpl_ex(tpl, 0x200, 0, 102, 0, "Radio &B", 0);
    tpl_ex(tpl, 0x800, 0, 0, 0, "", 0);
    tpl_ex(tpl, 0, 0x1000, 103, 0, "&Default", 0);
    tpl_ex(tpl, 0, 0x03, 104, 0, "&Grayed", 0);
    tpl_ex(tpl, 0, 0x80, 105, 0, "Hi&lite", 0);
    tpl_ex(tpl, 0x40, 0, 106, 0, "Brea&k", 0);
    tpl_ex(tpl, 0, 0, 107, 0x81, "&Sub", 1007);
    tpl_ex(tpl, 0, 0, 108, 0x80, "Sub &One", 0);
    tpl_ex(tpl, 0, 0, 110, 0, "&Plain", 0);
    tpl_ex(tpl, 0x4000, 0, 111, 0x80, "&Help", 0);
}

/* Q82MEX's MENUEX phases: what an extended template gives, item by item. */
static void test_extended_template(void)
{
    static Template tpl;

    init_menus(&menus);
    build_extended(&tpl, 1);
    host_expect_u32("the template is 360 bytes, as Q82MEX's", tpl.length, 360);

    uint32_t bar = load_menu(tpl.words, 0, tpl.length);
    GuiMenu *menu = gui_menu_find(&menus, bar);

    host_expect("an extended template loads", menu != NULL && menu->count == 3);
    if (menu == NULL) {
        return;
    }
    host_expect_u32("the bar's help id", menu->help_id, 900);
    host_expect("File keeps its own id and opens its popup",
                menu->items[0].own_id && menu->items[0].id == 100 && menu->items[0].submenu != 0);
    host_expect_u32("File's state, its popup's count above the popup bit",
                    gui_menu_state(&menus, bar, 0, GUI_MF_BYPOSITION), 0x810);
    host_expect_u32("a popup item has no command", gui_menu_item_id(&menus, bar, 0),
                    GUI_MENU_NO_ITEM);
    host_expect_u32("Help is right-justified", gui_menu_state(&menus, bar, 2, GUI_MF_BYPOSITION),
                    0x4000);

    uint32_t file = menu->items[0].submenu;
    GuiMenu *popup = gui_menu_find(&menus, file);

    host_expect_u32("File's popup has its help id", popup->help_id, 1001);
    host_expect_u32("a checked radio item", gui_menu_state(&menus, file, 0, GUI_MF_BYPOSITION),
                    0x208);
    host_expect_u32("a separator reads grayed whatever the template says",
                    gui_menu_state(&menus, file, 2, GUI_MF_BYPOSITION), 0x803);
    host_expect_u32("the default", gui_menu_state(&menus, file, 3, GUI_MF_BYPOSITION), 0x1000);
    host_expect_u32("MFS_GRAYED as written", gui_menu_state(&menus, file, 4, GUI_MF_BYPOSITION),
                    0x3);
    host_expect_u32("MFS_HILITE as written", gui_menu_state(&menus, file, 5, GUI_MF_BYPOSITION),
                    0x80);
    host_expect_u32("a column break", gui_menu_state(&menus, file, 6, GUI_MF_BYPOSITION), 0x40);

    GuiMenuPlace place;

    host_expect("a command finds a popup item by its own id",
                gui_menu_locate(&menus, bar, 107, false, &place) && place.menu == popup &&
                    place.position == 7);
    host_expect("and still the commands under it",
                gui_menu_locate(&menus, bar, 108, false, &place) &&
                    place.menu->handle == popup->items[7].submenu);
    host_expect_u32("Sub's popup has its help id",
                    gui_menu_find(&menus, popup->items[7].submenu)->help_id, 1007);
    (void) gui_menu_destroy(&menus, bar);

    build_extended(&tpl, 2);
    host_expect("version 2 is refused", load_menu(tpl.words, 0, tpl.length) == 0);
    build_extended(&tpl, 1);
    host_expect("a template cut short is refused", load_menu(tpl.words, 0, tpl.length - 4) == 0);
    host_expect("no template is refused", load_menu(tpl.words, 0, 0) == 0);

    /* Off a DWORD, its items lie on those of memory all the same: two bytes on from the header. */
    static uint8_t moved[sizeof(tpl.words) + 4];
    uint32_t header_end = TEMPLATE_HEADER_SIZE + 4U;

    memcpy(moved + 2, tpl.words, header_end);
    memcpy(moved + 2 + header_end + 2, (const uint8_t *) tpl.words + header_end,
           tpl.length - header_end);
    bar = load_menu(moved, 2, tpl.length + 4U);
    host_expect("one that starts off a DWORD loads",
                bar != 0 && gui_menu_item_count(&menus, bar) == 3);
    (void) gui_menu_destroy(&menus, bar);

    /* As in a menu of REGEDIT's, a popup item with no text is a line that keeps its menu. */
    memset(&tpl, 0, sizeof(tpl));
    tpl_word(&tpl, 1);
    tpl_word(&tpl, 4);
    tpl_dword(&tpl, 0);
    tpl_ex(&tpl, 0, 0, 0xFFFFFFFFU, 0x81, "", 0);
    tpl_ex(&tpl, 0, 0, 0x8000, 0x80, "&Key", 0);
    bar = load_menu(tpl.words, 0, tpl.length);
    menu = gui_menu_find(&menus, bar);
    host_expect("a popup item with no text loads", menu != NULL && menu->count == 1);
    if (menu != NULL) {
        host_expect("it reads as a grayed separator, its id cut to 16 bits",
                    (menu->items[0].flags & GUI_MENU_SEPARATOR) == GUI_MENU_SEPARATOR &&
                        menu->items[0].id == 0xFFFF);
        host_expect("and keeps its menu",
                    gui_menu_submenu(&menus, bar, 0) != 0 &&
                        gui_menu_item_count(&menus, gui_menu_submenu(&menus, bar, 0)) == 1);
    }
    (void) gui_menu_destroy(&menus, bar);

    /* The 1994 form: its separator reads grayed too (Q82MEX v0.0). */
    memset(&tpl, 0, sizeof(tpl));
    tpl_word(&tpl, 0);
    tpl_word(&tpl, 0);
    tpl_word(&tpl, GUI_MF_POPUP);
    tpl_text(&tpl, "&File");
    tpl_word(&tpl, GUI_MF_CHECKED);
    tpl_word(&tpl, 201);
    tpl_text(&tpl, "&Open");
    tpl_word(&tpl, 0);
    tpl_word(&tpl, 0);
    tpl_text(&tpl, "");
    tpl_word(&tpl, GUI_MF_GRAYED | GUI_MF_END);
    tpl_word(&tpl, 202);
    tpl_text(&tpl, "E&xit");
    tpl_word(&tpl, GUI_MF_RIGHTJUSTIFY | GUI_MF_END);
    tpl_word(&tpl, 203);
    tpl_text(&tpl, "&Help");
    bar = load_menu(tpl.words, 0, tpl.length);
    host_expect("the plain form loads", bar != 0 && gui_menu_item_count(&menus, bar) == 2);
    host_expect_u32("its separator's state is 3",
                    gui_menu_state(&menus, gui_menu_submenu(&menus, bar, 0), 1, GUI_MF_BYPOSITION),
                    0x803);
    host_expect("its popup item has no id of its own",
                !gui_menu_find(&menus, bar)->items[0].own_id);
    (void) gui_menu_destroy(&menus, bar);
    host_expect_u32("nothing left", gui_menu_live(&menus), 0);
}

/*
 * Q82MDRW's breaks and Q82MEX's bar e: columns 4 pixels apart, each as wide
 * as its widest item; a bar's right-justified run ends at its right edge,
 * and a break inside the run drops the rest a row where it was (MN07, MN08).
 */
static void test_columns_and_rows(void)
{
    GfxFace face = gui_font_interface_face(GuiFontMenu);
    uint32_t popup;
    uint32_t bar;
    int32_t width;
    int32_t height;

    init_menus(&menus);
    popup = gui_menu_new(&menus, OWNER);
    (void) gui_menu_append(&menus, popup, 0, 1, "One");
    (void) gui_menu_append(&menus, popup, 0, 2, "Two");
    (void) gui_menu_append(&menus, popup, GUI_MF_MENUBREAK, 3, "Three wide");
    (void) gui_menu_append(&menus, popup, 0, 4, "Four");
    (void) gui_menu_append(&menus, popup, GUI_MF_MENUBARBREAK, 5, "Five");

    const GuiMenu *menu = gui_menu_find(&menus, popup);
    RECT at = {100, 50, 100, 50};

    gui_menu_popup_size(menu, &face, &width, &height);
    at.right = at.left + width;
    at.bottom = at.top + height;

    RECT one = gui_menu_popup_item(menu, at, 0);
    RECT two = gui_menu_popup_item(menu, at, 1);
    RECT three = gui_menu_popup_item(menu, at, 2);
    RECT four = gui_menu_popup_item(menu, at, 3);
    RECT five = gui_menu_popup_item(menu, at, 4);

    host_expect("three columns", gui_menu_has_columns(menu) && one.top == three.top &&
                                     three.top == five.top && two.top == one.bottom &&
                                     four.top == three.bottom);
    host_expect("each 4 pixels after the one before",
                three.left == one.right + 4 && five.left == three.right + 4);
    host_expect("each as wide as its widest item",
                three.right - three.left > one.right - one.left && four.right == three.right);
    host_expect("the popup holds them all, as high as the tallest",
                five.right == at.right - 3 && height == 6 + 2 * 17);
    host_expect("a point finds its column's item",
                gui_menu_popup_hit(menu, at, four.left + 2, four.top + 2) == 3);
    (void) gui_menu_destroy(&menus, popup);

    bar = gui_menu_new(&menus, OWNER);
    (void) gui_menu_append(&menus, bar, 0, 1, "&x");
    (void) gui_menu_append(&menus, bar, 0, 2, "&y");
    (void) gui_menu_append(&menus, bar, GUI_MF_RIGHTJUSTIFY, 3, "&Help");
    (void) gui_menu_append(&menus, bar, GUI_MF_MENUBREAK, 4, "&Dropped");

    RECT strip = {44, 83, 456, 102};
    const GuiMenu *bar_menu = gui_menu_find(&menus, bar);
    RECT help = gui_menu_bar_item(bar_menu, strip, 2, &face, false);
    RECT dropped = gui_menu_bar_item(bar_menu, strip, 3, &face, false);

    host_expect_u32("two rows", gui_menu_bar_rows(bar_menu, strip, &face, false), 2);
    host_expect("the run ends at the right edge, the break a row down where it was",
                dropped.left == help.right && dropped.right == strip.right &&
                    dropped.top == strip.top + GUI_MENU_BAR_ITEM_HEIGHT && help.top == strip.top);
    host_expect("the first items at the left",
                gui_menu_bar_item(bar_menu, strip, 0, &face, false).left == strip.left);
    (void) gui_menu_destroy(&menus, bar);
}

/* What @p letter does with @p selected selected, and the item it answers, when it answers one. */
static void expect_letter(const GuiMenu *menu, const char *what, uint32_t selected, uint32_t letter,
                          gui_menu_letter_t wanted, uint32_t wanted_position)
{
    uint32_t position = GUI_MENU_NO_POSITION;
    gui_menu_letter_t answer = gui_menu_letter(menu, selected, letter, &position);

    host_expect_u32(what, (uint32_t) answer, (uint32_t) wanted);
    host_expect_u32(what, position, wanted_position);
}

/* @p menu's items made anew, with @p texts and nothing else. */
static void set_texts(GuiMenu *menu, const char *const *texts, uint32_t count)
{
    memset(menu->items, 0, count * sizeof(menu->items[0]));
    menu->count = count;
    for (uint32_t index = 0; index < count; index++) {
        strcpy(menu->items[index].text, texts[index]);
    }
}

/*
 * The item a letter works: a marked letter before one an unmarked text begins
 * with, the next after the selected item, grayed ones passed over.
 */
static void test_letters(void)
{
    const uint32_t none = GUI_MENU_NO_POSITION;
    static GuiMenuItem items[7];
    GuiMenu menu = {.items = items};
    const char *const marked[] = {"Copy...", "Source...",      "&Open",       "&Save as",
                                  "Rest",    "Fish && &Chips", "Fish && Rice"};
    const char *const unmarked[] = {"&Open", "Source...", "Copy...", "  Save", "\bSide"};
    const char *const drawn[] = {"&Drawn", "&Drawn", "&Drawn"};

    set_texts(&menu, marked, 7);
    expect_letter(&menu, "a marked letter, though another begins with it", none, 's',
                  GuiMenuLetterOne, 3);
    expect_letter(&menu, "a mark after an ampersand shown", none, 'c', GuiMenuLetterOne, 5);
    expect_letter(&menu, "in either case", none, 'O', GuiMenuLetterOne, 2);
    expect_letter(&menu, "the first letter of the one text with no mark", none, 'f',
                  GuiMenuLetterOne, 6);
    expect_letter(&menu, "a letter of none", none, 'q', GuiMenuLetterNone, none);
    expect_letter(&menu, "no letter", none, 0, GuiMenuLetterNone, none);
    expect_letter(NULL, "no menu", none, 's', GuiMenuLetterNone, none);

    /* With no mark, those that begin with the letter take turns. */
    set_texts(&menu, unmarked, 5);
    expect_letter(&menu, "the first that begins with it", none, 's', GuiMenuLetterMany, 1);
    expect_letter(&menu, "the next, past its spaces", 1, 'S', GuiMenuLetterMany, 3);
    expect_letter(&menu, "the next, which stands at the right", 3, 's', GuiMenuLetterMany, 4);
    expect_letter(&menu, "and round to the first", 4, 's', GuiMenuLetterMany, 1);
    expect_letter(&menu, "the selected one, when no other does", 0, 'o', GuiMenuLetterOne, 0);

    /* A grayed one is passed over, and does not count among those that share the letter. */
    items[1].flags = GUI_MF_GRAYED;
    expect_letter(&menu, "the first that is not grayed", none, 's', GuiMenuLetterMany, 3);
    items[4].flags = GUI_MF_DISABLED;
    expect_letter(&menu, "the only one that is not", none, 's', GuiMenuLetterOne, 3);
    expect_letter(&menu, "that one selected already", 3, 's', GuiMenuLetterOne, 3);
    items[3].flags = GUI_MF_GRAYED;
    expect_letter(&menu, "none that is not", none, 's', GuiMenuLetterGrayed, none);

    set_texts(&menu, drawn, 3);
    items[0].flags = GUI_MF_SEPARATOR;
    items[1].flags = GUI_MF_BITMAP;
    items[2].flags = GUI_MF_OWNERDRAW;
    expect_letter(&menu, "a text that is not shown", none, 'd', GuiMenuLetterNone, none);
    items[0].flags = 0;
    items[0].text[0] = '\0';
    expect_letter(&menu, "no letter, beside an item with no text", none, 0, GuiMenuLetterNone,
                  none);
    menu.count = 0;
    expect_letter(&menu, "no items", none, 'd', GuiMenuLetterNone, none);
}

/*
 * What a frame's bar shows for its maximized MDI child is told by the number
 * in the item's bitmap, 1 to 7, and by nothing else: a program's own bitmap
 * is a handle far above them, and an item with none has 0 there.
 */
static void test_bar_pictures(void)
{
    GuiMenuItem item;

    memset(&item, 0, sizeof(item));
    item.flags = GUI_MF_BITMAP;
    host_expect("a bitmap of none is no picture", !gui_menu_picture(&item));
    item.bitmap = GUI_MENU_PICTURE_SYSTEM;
    host_expect("the child's icon is one", gui_menu_picture(&item));
    item.bitmap = GUI_MENU_PICTURE_MINIMIZE_GRAYED;
    host_expect("and the last of the buttons", gui_menu_picture(&item));
    item.bitmap = GUI_MENU_PICTURE_MINIMIZE_GRAYED + 1U;
    host_expect("a program's own bitmap is not", !gui_menu_picture(&item));
    item.flags = 0;
    item.bitmap = GUI_MENU_PICTURE_SYSTEM;
    host_expect("nor an item that shows no bitmap", !gui_menu_picture(&item));
}

void test_gui_menu(void)
{
    test_letters();
    test_bar_pictures();
    test_columns_and_rows();
    test_extended_template();
    test_item_pool();
    test_built_menu();
    test_program_menu();
    test_system_menu();
    test_mdi_system_menu();
    test_geometry();
    test_owner_drawn();

    static Image image;

    host_expect("Q18RES.EXE loads", load_q18res(&image));
    if (image.bytes == NULL) {
        return;
    }

    test_menu_calls(&image);
    test_menu_queries(&image);
    test_command_popup(&image);
    test_broken_templates();
    test_accelerators(&image);
}
