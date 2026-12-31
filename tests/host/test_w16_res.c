/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "segments.h"
#include "vmhost_fake.h"
#include "w16_handlers.h"
#include "w16_icon.h"
#include "w16_ne.h"
#include "w16_ne_image.h"
#include "w16_template.h"

#define RT_RCDATA 10U

static VmhostFake fake;
static CpuSegments segments;
static W16Global global;
static W16Host host;
static W16Ne ne;
static Vm vm;
static uint8_t file[2048];

static const uint8_t first[] = {'r', 'e', 's', 'o', 'u', 'r', 'c', 'e', ' ', '5'};
static const uint8_t second[] = {1, 2, 3};

/* A program with two RCDATA resources, 5 and 6, and a 4 KiB segment for a stack at 800h. */
static uint16_t start(void)
{
    static const uint8_t code[] = {0xCB};
    NeImageSpec spec;
    uint16_t segment = 0;
    uint32_t base = 0;

    memset(&spec, 0, sizeof(spec));
    spec.name = "W16RES";
    spec.flags = W16_NE_MULTIPLE_DATA;
    spec.cs = 1;
    spec.segments[0] = (NeImageSegment) {0, code, sizeof(code), sizeof(code), NULL, 0};
    spec.segment_count = 1;
    spec.resources[0] = (NeImageResource) {0x8000 | RT_RCDATA, 0x8005, first, sizeof(first)};
    spec.resources[1] = (NeImageResource) {0x8000 | RT_RCDATA, 0x8006, second, sizeof(second)};
    spec.resource_count = 2;
    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    memset(&global, 0, sizeof(global));
    memset(&host, 0, sizeof(host));
    w16_global_start(&global, &vm);
    host.vm = &vm;
    host.global = &global;
    host.ne =
        w16_ne_read(file, ne_image_build(&spec, file, sizeof(file)), &ne) == W16NeOk ? &ne : NULL;
    vm.callouts_context = &host;
    if (vm.backend->memory_reserve(&vm, 0x1000, &base) && cpu_selectors_alloc(&vm, 1, &segment)) {
        CpuDescriptor descriptor = cpu_descriptor(base, 0x0FFF, CpuSegmentData16);

        (void) cpu_segments_set(&vm, segment, 1, &descriptor);
    }

    return segment;
}

/* Pushes @p words as a Pascal caller does, then the return address, and runs @p handler. */
static uint32_t call(uint16_t segment, W16Handler handler, const uint16_t *words, uint32_t count)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.ss = segment;
    regs.esp = 0x0800;
    for (uint32_t at = 0; at < count; at++) {
        (void) cpu_push16(&vm, &regs, words[at]);
    }
    (void) cpu_push16(&vm, &regs, 0x0017);
    (void) cpu_push16(&vm, &regs, 0x1234);
    (void) handler(&host, &regs);

    return (regs.eax & 0xFFFFU) | ((regs.edx & 0xFFFFU) << 16);
}

/* FindResource(0, MAKEINTRESOURCE(id), RT_RCDATA). */
static uint16_t find(uint16_t segment, uint16_t id)
{
    const uint16_t words[] = {0, 0, id, 0, RT_RCDATA};

    return (uint16_t) call(segment, k16_FindResource, words, 5);
}

/*
 * The same resource answers the same handle however often it is found, so
 * no handle runs out; a handle reads its resource's bytes, and one that
 * names no entry reads nothing.
 */
static void test_find_resource(void)
{
    uint16_t segment = start();
    uint16_t handle;
    uint16_t again;
    uint8_t bytes[16];

    host_expect("an NE with two resources", host.ne != NULL);
    handle = find(segment, 5);
    host_expect("resource 5 found", handle != 0);
    again = handle;
    for (uint32_t time = 0; time < 40U && again == handle; time++) {
        again = find(segment, 5);
    }
    host_expect_u32("the 41st find answers the first's handle", again, handle);
    host_expect("resource 6 has a handle of its own", find(segment, 6) != handle);
    host_expect_u32("resource 7 is not there", find(segment, 7), 0);

    const uint16_t size_words[] = {0, handle};

    host_expect_u32("its size, padded to 16 bytes",
                    call(segment, k16_SizeofResource, size_words, 2), 16);

    uint16_t block = (uint16_t) call(segment, k16_LoadResource, size_words, 2);
    const uint16_t lock_words[] = {block};
    uint32_t far = call(segment, k16_LockResource, lock_words, 1);

    host_expect("loaded", block != 0 && far != 0);
    memset(bytes, 0, sizeof(bytes));
    (void) cpu_read(&vm, (uint16_t) (far >> 16), far & 0xFFFFU, bytes, sizeof(first));
    host_expect("its bytes", memcmp(bytes, first, sizeof(first)) == 0);

    const uint16_t bad_words[] = {0, (uint16_t) (handle + 2U)};

    host_expect_u32("a handle naming no entry loads nothing",
                    call(segment, k16_LoadResource, bad_words, 2), 0);
    host_expect_u32("and has no size", call(segment, k16_SizeofResource, bad_words, 2), 0);
}

static void put_group_entry(uint8_t *at, uint32_t width, uint32_t height, uint32_t colors,
                            uint32_t bits, uint16_t id)
{
    at[0] = (uint8_t) width;
    at[1] = (uint8_t) height;
    at[2] = (uint8_t) colors;
    at[3] = 0;
    at[4] = 1;
    at[5] = 0;
    at[6] = (uint8_t) bits;
    at[7] = 0;
    memset(at + 8, 0, 4);
    at[12] = (uint8_t) id;
    at[13] = (uint8_t) (id >> 8);
}

/* A group's picture: 32 a side over any other size, then the most bits a pixel. */
static void test_icon_choice(void)
{
    uint8_t group[6 + 4 * 14] = {0, 0, 1, 0, 4, 0};
    uint16_t id = 0;

    put_group_entry(group + 6, 16, 16, 0, 8, 1);
    put_group_entry(group + 20, 32, 32, 2, 1, 2);
    put_group_entry(group + 34, 32, 32, 16, 0, 3);
    put_group_entry(group + 48, 48, 48, 0, 8, 4);
    host_expect("a group has a picture", w16_icon_choose(group, sizeof(group), false, &id));
    host_expect_u32("the 16-colour 32x32 one, its bits from its colours", id, 3);
    group[4] = 2;
    host_expect("two entries", w16_icon_choose(group, sizeof(group), false, &id));
    host_expect_u32("a 32x32 one over a deeper 16x16", id, 2);
    group[4] = 1;
    host_expect("one entry", w16_icon_choose(group, sizeof(group), false, &id));
    host_expect_u32("the first when none is 32x32", id, 1);
    group[4] = 0;
    host_expect("an empty group has none", !w16_icon_choose(group, sizeof(group), false, &id));

    uint8_t cursors[6 + 2 * 14] = {0, 0, 2, 0, 2, 0};

    /* A cursor's entry: its sides as words, the height twice the picture's. */
    memset(cursors + 6, 0, 28);
    cursors[6] = 16;
    cursors[8] = 32;
    cursors[12] = 1;
    cursors[18] = 7;
    cursors[20] = 32;
    cursors[22] = 64;
    cursors[26] = 1;
    cursors[32] = 8;
    host_expect("a cursor group", w16_icon_choose(cursors, sizeof(cursors), true, &id));
    host_expect_u32("its 32x32 picture, read from words", id, 8);
}

/*
 * A one-bit 16x2 cursor: its planes come out top row first, a word a row,
 * the AND plane over the XOR image, and its hot spot is the resource's.
 */
static void test_icon_planes(void)
{
    uint8_t resource[4 + 40 + 8 + 2 * 4 + 2 * 4];
    uint8_t planes[16];
    W16IconPicture picture;

    memset(resource, 0, sizeof(resource));
    resource[0] = 3;
    resource[2] = 1;
    resource[4] = 40;
    resource[8] = 16;
    resource[12] = 4;
    resource[16] = 1;
    resource[18] = 1;
    resource[4 + 40 + 4] = 0xFF;
    resource[4 + 40 + 5] = 0xFF;
    resource[4 + 40 + 6] = 0xFF;
    /* The XOR image: bottom row 0x80 0x01, top row 0x40 0x02. */
    resource[52] = 0x80;
    resource[53] = 0x01;
    resource[56] = 0x40;
    resource[57] = 0x02;
    /* The AND plane: bottom row 0x0F 0xF0, top row 0xF0 0x0F. */
    resource[60] = 0x0F;
    resource[61] = 0xF0;
    resource[64] = 0xF0;
    resource[65] = 0x0F;
    host_expect("a cursor's picture", w16_icon_picture(resource, sizeof(resource), true, &picture));
    host_expect_u32("16 wide", picture.width, 16);
    host_expect_u32("2 high, half its DIB", picture.height, 2);
    host_expect_u32("its hot spot's x", picture.hot_x, 3);
    host_expect_u32("its hot spot's y", picture.hot_y, 1);
    host_expect_u32("four rows of a word", w16_icon_planes(&picture, true, planes, sizeof(planes)),
                    8);

    const uint8_t expected[] = {0xF0, 0x0F, 0x0F, 0xF0, 0x40, 0x02, 0x80, 0x01};

    host_expect("AND top row first, then XOR top row first",
                memcmp(planes, expected, sizeof(expected)) == 0);
    host_expect_u32("too small a buffer takes nothing", w16_icon_planes(&picture, true, planes, 7),
                    0);
    host_expect("a picture cut short is refused",
                !w16_icon_picture(resource, sizeof(resource) - 1, true, &picture));
}

/*
 * A 16-bit MENU template as Win32's: a popup's items nested to its MF_END,
 * each string widened, a 1252 byte to its own code point.
 */
static void test_menu_template(void)
{
    /* Each template one line an item, as its bytes lie. */
    /* clang-format off */
    static const uint8_t menu16[] = {
        0, 0, 0, 0,                         /* the header */
        0x10, 0, '&', 'F', 0,               /* POPUP "&F" */
        0, 0, 101, 0, 'O', 0,               /* MENUITEM "O", 101 */
        0x80, 0, 102, 0, 'X', 0,            /* MENUITEM "X", 102, ending the popup */
        0x81, 0, 103, 0, 0x80, 0,           /* MENUITEM "\x80", 103, GRAYED, the last */
    };
    static const uint8_t menu32[] = {
        0, 0, 0, 0,
        0x10, 0, '&', 0, 'F', 0, 0, 0,
        0, 0, 101, 0, 'O', 0, 0, 0,
        0x80, 0, 102, 0, 'X', 0, 0, 0,
        0x81, 0, 103, 0, 0xAC, 0x20, 0, 0,
    };
    /* clang-format on */
    uint8_t out[64];

    host_expect_u32("its bytes", w16_menu_template(menu16, sizeof(menu16), out, sizeof(out)),
                    sizeof(menu32));
    host_expect("items and strings as Win32 lays them out",
                memcmp(out, menu32, sizeof(menu32)) == 0);
    host_expect_u32("a template cut short makes none",
                    w16_menu_template(menu16, sizeof(menu16) - 1, out, sizeof(out)), 0);
    host_expect_u32("nor one with no room",
                    w16_menu_template(menu16, sizeof(menu16), out, sizeof(menu32) - 1), 0);
    host_expect_u32("1252's 9Fh", w16_ansi_unicode(0x9F), 0x0178);
    host_expect_u32("and its A0h", w16_ansi_unicode(0xA0), 0x00A0);
}

/*
 * A 16-bit DIALOG template as Win32's: the item count a word, each item
 * DWORD-aligned with its style first, class bytes as atoms, a numbered
 * text as 0xFFFF and the number, the extra bytes after their count; and an
 * SS_ICON static's icon number found.
 */
static void test_dialog_template(void)
{
    /* Each template one line a field or an item, as its bytes lie. */
    /* clang-format off */
    static const uint8_t dialog16[] = {
        0x40, 0, 0, 0x80, 2, 10, 0, 20, 0, 100, 0, 50, 0,  /* DS_SETFONT | WS_POPUP, 2 items */
        0, 0, 'D', 0, 8, 0, 'M', 'S', 0,                   /* no menu or class, "D", 8 "MS" */
        1, 0, 2, 0, 3, 0, 4, 0, 101, 0, 3, 0, 0, 0x50,     /* 101: SS_ICON | WS_CHILD|VISIBLE */
        0x82, 0xFF, 7, 0, 0,                               /* static, icon 7, no extra */
        5, 0, 6, 0, 7, 0, 8, 0, 1, 0, 1, 0, 1, 0x50,       /* 1: BS_DEFPUSHBUTTON, WS_TABSTOP */
        0x80, 'O', 'K', 0, 2, 0xAA, 0xBB,                  /* button, "OK", two extra bytes */
    };
    static const uint8_t dialog32[] = {
        0x40, 0, 0, 0x80, 0, 0, 0, 0, 2, 0, 10, 0, 20, 0, 100, 0, 50, 0,
        0, 0, 0, 0, 'D', 0, 0, 0, 8, 0, 'M', 0, 'S', 0, 0, 0,
        0, 0,
        3, 0, 0, 0x50, 0, 0, 0, 0, 1, 0, 2, 0, 3, 0, 4, 0, 101, 0,
        0xFF, 0xFF, 0x82, 0, 0xFF, 0xFF, 7, 0, 0, 0,
        1, 0, 1, 0x50, 0, 0, 0, 0, 5, 0, 6, 0, 7, 0, 8, 0, 1, 0,
        0xFF, 0xFF, 0x80, 0, 'O', 0, 'K', 0, 0, 0, 2, 0, 0xAA, 0xBB,
    };
    /* clang-format on */
    uint8_t out[128];
    W16DialogFound found;

    host_expect_u32("its bytes",
                    w16_dialog_template(dialog16, sizeof(dialog16), out, sizeof(out), &found),
                    sizeof(dialog32));
    host_expect("laid out as Win32's", memcmp(out, dialog32, sizeof(dialog32)) == 0);
    host_expect_u32("one icon static", found.icon_count, 1);
    host_expect_u32("its item", found.icons[0].item, 101);
    host_expect_u32("its icon's number", found.icons[0].icon, 7);
    host_expect_u32("a template cut short makes none",
                    w16_dialog_template(dialog16, sizeof(dialog16) - 1, out, sizeof(out), &found),
                    0);
    host_expect_u32(
        "nor one with no room",
        w16_dialog_template(dialog16, sizeof(dialog16), out, sizeof(dialog32) - 1, &found), 0);
}

/* A menu that a DIALOG's header names, by a text and by a number: told, and none in Win32's. */
static void test_dialog_menu(void)
{
    /* clang-format off */
    static const uint8_t named16[] = {
        0, 0, 0, 0x80, 0, 10, 0, 20, 0, 100, 0, 50, 0, 'M', '1', 0, 0, 'D', 0,
    };
    static const uint8_t numbered16[] = {
        0, 0, 0, 0x80, 0, 10, 0, 20, 0, 100, 0, 50, 0, 0xFF, 7, 1, 0, 'D', 0,
    };
    static const uint8_t dialog32[] = {
        0, 0, 0, 0x80, 0, 0, 0, 0, 0, 0, 10, 0, 20, 0, 100, 0, 50, 0,
        0, 0, 0, 0, 'D', 0, 0, 0,
    };
    /* clang-format on */
    uint8_t out[64];
    W16DialogFound found;

    host_expect_u32("a named menu's bytes",
                    w16_dialog_template(named16, sizeof(named16), out, sizeof(out), &found),
                    sizeof(dialog32));
    host_expect("with no menu for USER32", memcmp(out, dialog32, sizeof(dialog32)) == 0);
    host_expect("its name", found.menu_name != NULL && strcmp(found.menu_name, "M1") == 0);
    host_expect_u32("and no number", found.menu_number, 0);
    host_expect_u32("a numbered menu's bytes",
                    w16_dialog_template(numbered16, sizeof(numbered16), out, sizeof(out), &found),
                    sizeof(dialog32));
    host_expect("the same", memcmp(out, dialog32, sizeof(dialog32)) == 0);
    host_expect("no name", found.menu_name == NULL);
    host_expect_u32("its number", found.menu_number, 0x0107);
    host_expect_u32("a name that does not end makes none",
                    w16_dialog_template(named16, 15, out, sizeof(out), &found), 0);
}

void test_w16_res(void)
{
    test_find_resource();
    test_icon_choice();
    test_icon_planes();
    test_menu_template();
    test_dialog_template();
    test_dialog_menu();
}
