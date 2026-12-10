/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "w16_handlers.h"

static W16Host host;

static bool is_window(void *context, uint32_t hwnd)
{
    (void) context;
    return (hwnd >> 16) != 0;
}

static bool find_window(void *context, uint16_t low, uint32_t *hwnd_out)
{
    (void) context;
    (void) low;
    (void) hwnd_out;
    return false;
}

static const W16Os os = {.is_window = is_window, .find_window = find_window};

static void start(void)
{
    memset(&host, 0, sizeof(host));
    host.os = &os;
}

static W16Message to16(uint32_t hwnd, uint32_t message, uint32_t wparam, uint32_t lparam,
                       w16_message_t *how)
{
    const W16Message in = {hwnd, message, wparam, lparam};
    W16Converted out;

    memset(&out, 0, sizeof(out));
    *how = w16_message_to16(&host, &in, &out);
    return out.message;
}

static W16Message to32(uint32_t hwnd, uint32_t message, uint32_t wparam, uint32_t lparam,
                       w16_message_t *how)
{
    const W16Message in = {hwnd, message, wparam, lparam};
    W16Converted out;

    memset(&out, 0, sizeof(out));
    *how = w16_message_to32(&host, &in, &out);
    return out.message;
}

/*
 * The halves Win16 packs into lParam that Win32 packs into wParam, as W1's
 * Q101MS16 saw a 32-bit sender's messages arrive (WM_COMMAND wp=1234
 * lp=000501E4; WM_CTLCOLOR lp=000301E4) and Q101MS32 a 16-bit sender's
 * (WM_HSCROLL wp=004D0004, WM_MENUSELECT wp=00100042), and back.
 */
static void test_packed(void)
{
    w16_message_t how;
    W16Message m;

    start();
    m = to16(0x00030286, 0x0111, 0x00051234, 0x000201E4, &how);
    host_expect("WM_COMMAND converted", how == W16MessageConverted);
    host_expect_u32("its window cut", m.hwnd, 0x0286);
    host_expect_u32("its id in wParam", m.wparam, 0x1234);
    host_expect_u32("the control and code in lParam", m.lparam, 0x000501E4);
    m = to32(0x0286, 0x0111, 0x1234, 0x000501E4, &how);
    host_expect_u32("back: id and code in wParam", m.wparam, 0x00051234);
    host_expect_u32("the control widened", m.lparam, 0x000201E4);
    host_expect_u32("the window widened", m.hwnd, 0x00030286);

    m = to16(0x00030286, 0x0135, 0x00070405, 0x000201E4, &how);
    host_expect_u32("WM_CTLCOLORBTN is WM_CTLCOLOR", m.message, 0x0019);
    host_expect_u32("its DC cut", m.wparam, 0x0405);
    host_expect_u32("the control and type 3", m.lparam, 0x000301E4);
    m = to32(0x0286, 0x0019, 0x0405, 0x000601E4, &how);
    host_expect_u32("type 6 is WM_CTLCOLORSTATIC", m.message, 0x0138);
    host_expect_u32("its DC widened", m.wparam, 0x00070405);
    host_expect_u32("the control widened", m.lparam, 0x000201E4);
    m = to32(0x0286, 0x0019, 0x0405, 0x000701E4, &how);
    host_expect("a type past STATIC is not built", how == W16MessageUnbuilt);

    m = to16(0x00030286, 0x0114, 0x004D0004, 0x000201E4, &how);
    host_expect_u32("WM_HSCROLL's code in wParam", m.wparam, 0x0004);
    host_expect_u32("its position and control in lParam", m.lparam, 0x01E4004D);
    m = to32(0x0286, 0x0115, 0x0004, 0x01E4004D, &how);
    host_expect_u32("back: code and position", m.wparam, 0x004D0004);
    host_expect_u32("the control widened", m.lparam, 0x000201E4);

    (void) w16_object16(&host, W16HandleMenu, 0x000809A5);
    m = to16(0x00030286, 0x011F, 0x00100042, 0x000809A5, &how);
    host_expect_u32("WM_MENUSELECT's item", m.wparam, 0x0042);
    host_expect_u32("its flags and menu", m.lparam, 0x09A50010);
    m = to32(0x0286, 0x011F, 0x0042, 0x09A50010, &how);
    host_expect_u32("back: item and flags", m.wparam, 0x00100042);
    host_expect_u32("the menu widened", m.lparam, 0x000809A5);

    m = to16(0x00030286, 0x0006, 0x00010002, 0x000201E4, &how);
    host_expect_u32("WM_ACTIVATE's state", m.wparam, 0x0002);
    host_expect_u32("the other window and minimized", m.lparam, 0x000101E4);

    m = to16(0x00030286, 0x0210, 0x00070001, 0x000201E4, &how);
    host_expect_u32("WM_PARENTNOTIFY's event", m.wparam, 0x0001);
    host_expect_u32("the child and its id", m.lparam, 0x000701E4);
    m = to16(0x00030286, 0x0210, 0x0201, 0x00140028, &how);
    host_expect_u32("a press's point passes", m.lparam, 0x00140028);
}

/* Windows, DCs and menus in wParam; WM_USER and registered messages as W1 measured them. */
static void test_passed(void)
{
    w16_message_t how;
    W16Message m;

    start();
    m = to16(0x00030286, 0x0007, 0x0004028A, 0, &how);
    host_expect_u32("WM_SETFOCUS's other window cut", m.wparam, 0x028A);
    m = to16(0x00030286, 0x0014, 0x00070405, 0, &how);
    host_expect_u32("WM_ERASEBKGND's DC cut", m.wparam, 0x0405);
    host_expect_u32("and widened back", to32(0x0286, 0x0014, 0x0405, 0, &how).wparam, 0x00070405);
    m = to16(0x00030286, 0x0117, 0x000809A5, 0x00010002, &how);
    host_expect_u32("WM_INITMENUPOPUP's menu cut", m.wparam, 0x09A5);
    host_expect_u32("its index and system flag pass", m.lparam, 0x00010002);
    m = to16(0x00030286, 0x0401, 0xABCD1234, 0x9ABC0001, &how);
    host_expect_u32("WM_USER+1's wParam cut", m.wparam, 0x1234);
    host_expect_u32("its lParam whole", m.lparam, 0x9ABC0001);
    m = to32(0x0286, 0x0401, 0xABCD, 0x9ABC0001, &how);
    host_expect_u32("and zero-extended back", m.wparam, 0x0000ABCD);
    m = to16(0x00030286, 0xC105, 0x11110001, 0x9ABC0001, &how);
    host_expect_u32("a registered message passes", m.message, 0xC105);
}

/* What Win16 lacks never reaches 16-bit code. */
static void test_lacking(void)
{
    static const uint32_t lacking[] = {0x004E, 0x007B, 0x007C, 0x007D, 0x007F,
                                       0x0080, 0x0214, 0x0231, 0x0281, 0x0317};
    w16_message_t how;
    uint32_t refused = 0;

    start();
    for (uint32_t at = 0; at < sizeof(lacking) / sizeof(lacking[0]); at++) {
        (void) to16(0x00030286, lacking[at], 0, 0, &how);
        refused += how == W16MessageLacking;
    }
    host_expect_u32("Win32's own messages lacking", refused, sizeof(lacking) / sizeof(lacking[0]));
    (void) to16(0x00030286, 0x000F, 0, 0, &how);
    host_expect("WM_PAINT converted", how == W16MessageConverted);
}

/* An answer's kind: a word, a signed word, a handle, or a LONG. */
static void test_answers(void)
{
    const W16Message ctlcolor = {0x00030286, 0x0138, 0, 0};
    const W16Message create = {0x00030286, 0x0001, 0, 0};
    const W16Message hit = {0x00030286, 0x0084, 0, 0};
    const W16Message drag = {0x00030286, 0x0037, 0, 0};
    const W16Message menuchar = {0x00030286, 0x0120, 0, 0};
    const W16Message length16 = {0x0286, 0x000E, 0, 0};
    const W16Message create16 = {0x0286, 0x0001, 0, 0};
    char name[W16_MESSAGE_NAME_SIZE];

    start();
    host_expect_u32("a brush from AX alone", w16_answer_to32(&host, &ctlcolor, 0xDEAD0FA3), 0x0FA3);
    host_expect_u32("WM_CREATE's -1", w16_answer_to32(&host, &create, 0x1234FFFF), 0xFFFFFFFF);
    host_expect_u32("HTERROR", w16_answer_to32(&host, &hit, 0x0000FFFE), 0xFFFFFFFE);
    (void) w16_object16(&host, W16HandleIcon, 0x00051603);
    host_expect_u32("an icon widened", w16_answer_to32(&host, &drag, 0x77771603), 0x00051603);
    host_expect_u32("a LONG whole", w16_answer_to32(&host, &menuchar, 0x00020001), 0x00020001);
    host_expect_u32("a length's word", w16_answer_to16(&host, &length16, 0x00000123), 0x0123);
    host_expect_u32("a signed answer whole in DX:AX", w16_answer_to16(&host, &create16, 0xFFFFFFFF),
                    0xFFFFFFFF);
    w16_message_name(0x0019, name, sizeof(name));
    host_expect_string("a message named", name, "USER!MSG_0019");
}

void test_w16_msg(void)
{
    test_packed();
    test_passed();
    test_lacking();
    test_answers();
}
