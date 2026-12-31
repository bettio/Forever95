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

/* 32-bit memory: the tests' own buffers, each at a flat address of its own. */
#define FLAT_BASE 0x00600000U
#define FLAT_SPAN 0x10000U
#define FLAT_BUFFERS 16U

static VmhostFake fake;
static CpuSegments segments;
static W16Global global;
static W16Host host;
static Vm vm;
static uint16_t stack;
static const void *flat_buffers[FLAT_BUFFERS];
static uint32_t flat_count;

static uint32_t flat_address(void *context, const void *pointer)
{
    (void) context;
    for (uint32_t at = 0; at < flat_count; at++) {
        if (flat_buffers[at] == pointer) {
            return FLAT_BASE + at * FLAT_SPAN;
        }
    }
    if (flat_count == FLAT_BUFFERS) {
        return 0;
    }
    flat_buffers[flat_count] = pointer;
    return FLAT_BASE + flat_count++ * FLAT_SPAN;
}

static uint8_t *flat_pointer(uint32_t address)
{
    uint32_t at = (address - FLAT_BASE) / FLAT_SPAN;

    return at < flat_count ? (uint8_t *) (uintptr_t) flat_buffers[at] + (address % FLAT_SPAN)
                           : NULL;
}

static bool flat_read(void *context, uint32_t address, void *out, uint32_t size)
{
    uint8_t *bytes = flat_pointer(address);

    (void) context;
    if (bytes == NULL) {
        return false;
    }
    memcpy(out, bytes, size);
    return true;
}

static bool flat_write(void *context, uint32_t address, const void *bytes, uint32_t size)
{
    uint8_t *out = flat_pointer(address);

    (void) context;
    if (out == NULL) {
        return false;
    }
    memcpy(out, bytes, size);
    return true;
}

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

/* The controls the tests' windows are, by their low words. */
static w16_control_t control_of(void *context, uint32_t hwnd)
{
    (void) context;
    switch (hwnd & 0xFFFFU) {
    case 0x0401:
        return W16ControlListBox;
    case 0x0402:
        return W16ControlListBoxData;
    case 0x0403:
        return W16ControlEdit;
    case 0x0404:
        return W16ControlStatic;
    case 0x0405:
        return W16ControlButton;
    case 0x0406:
        return W16ControlComboBox;
    default:
        return W16ControlNone;
    }
}

/* The procedure of EDIT's class, whatever the window's class is called. */
#define EDIT_PROC 0x00ED1700U

static w16_control_t control_with(void *context, uint32_t proc32, uint32_t hwnd)
{
    (void) context;
    (void) hwnd;
    return proc32 == EDIT_PROC ? W16ControlEdit : W16ControlNone;
}

/* 0x0403 is an edit box inside a combo box of the window 0x0286. */
static bool combo_hands_on(void *context, uint32_t hwnd, uint32_t asker)
{
    (void) context;
    return (hwnd & 0xFFFFU) == 0x0286 && (asker & 0xFFFFU) == 0x0403;
}

/* What the list in test_row_text says of its rows: the length of row 2 alone. */
static uint32_t row_length;

static uint32_t send_to(void *context, uint32_t hwnd, uint32_t message, uint32_t wparam,
                        uint32_t lparam)
{
    (void) context;
    (void) hwnd;
    (void) lparam;

    return (message == 0x018A || message == 0x0149) && wparam == 2 ? row_length : 0xFFFFFFFFU;
}

static const W16Os os = {.is_window = is_window,
                         .find_window = find_window,
                         .control_of = control_of,
                         .control_with = control_with,
                         .combo_hands_on = combo_hands_on,
                         .flat_read = flat_read,
                         .flat_write = flat_write,
                         .flat_address = flat_address,
                         .send = send_to};

static void start(void)
{
    uint32_t base = 0;

    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    memset(&global, 0, sizeof(global));
    memset(&host, 0, sizeof(host));
    w16_global_start(&global, &vm);
    host.vm = &vm;
    host.global = &global;
    host.os = &os;
    host.task.hinstance = 0x262E;
    flat_count = 0;
    if (vm.backend->memory_reserve(&vm, 0x1000, &base) && cpu_selectors_alloc(&vm, 1, &stack)) {
        CpuDescriptor descriptor = cpu_descriptor(base, 0x0FFF, CpuSegmentData16);

        (void) cpu_segments_set(&vm, stack, 1, &descriptor);
    }
}

static GuestRegs stack_at(uint32_t sp)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.ss = stack;
    regs.esp = sp;
    return regs;
}

static uint32_t word_at(uint32_t far, uint32_t at)
{
    uint16_t value = 0;

    (void) cpu_read16(&vm, (uint16_t) (far >> 16), (far & 0xFFFFU) + at, &value);
    return value;
}

static uint32_t dword_at(uint32_t far, uint32_t at)
{
    return word_at(far, at) | word_at(far, at + 2U) << 16;
}

static uint32_t long_at(const uint8_t *bytes, uint32_t at)
{
    return (uint32_t) bytes[at] | (uint32_t) bytes[at + 1U] << 8 | (uint32_t) bytes[at + 2U] << 16 |
           (uint32_t) bytes[at + 3U] << 24;
}

static void put_long(uint8_t *bytes, uint32_t at, uint32_t value)
{
    bytes[at] = (uint8_t) value;
    bytes[at + 1U] = (uint8_t) (value >> 8);
    bytes[at + 2U] = (uint8_t) (value >> 16);
    bytes[at + 3U] = (uint8_t) (value >> 24);
}

static bool text_is(uint32_t far, const char *wanted)
{
    uint32_t length = 0;
    const char *text = cpu_string_at(&vm, (uint16_t) (far >> 16), far & 0xFFFFU, &length);

    return text != NULL && strcmp(text, wanted) == 0;
}

static W16Message to16(uint32_t hwnd, uint32_t message, uint32_t wparam, uint32_t lparam,
                       w16_message_t *how)
{
    const W16Message in = {hwnd, message, wparam, lparam};
    W16Converted out;
    GuestRegs regs = stack_at(0x0800);

    memset(&out, 0, sizeof(out));
    *how = w16_message_to16(&host, &in, &out, &regs);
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

    /* The kind is the control's class (run.w16_ctlcolor). */
    m = to16(0x00030286, 0x0138, 0x00070405, 0x00020405, &how);
    host_expect_u32("a check box asks as a button", m.lparam, 0x00030405);
    m = to16(0x00030287, 0x0138, 0x00070405, 0x00020403, &how);
    host_expect_u32("a disabled edit box as an edit box", m.lparam, 0x00010403);
    host_expect("and is heard", how == W16MessageConverted);
    m = to16(0x00030286, 0x0133, 0x00070405, 0x00020406, &how);
    host_expect_u32("a combo box as a list", m.lparam, 0x00020406);
    (void) to16(0x00030286, 0x0133, 0x00070405, 0x00020403, &how);
    host_expect("what is inside one is not heard", how == W16MessageLacking);
    host.color_passed = 0x00020403;
    (void) to16(0x00030286, 0x0133, 0x00070405, 0x00020403, &how);
    host_expect("unless 16-bit code hands it on", how == W16MessageConverted);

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
    static const uint32_t lacking[] = {0x004E, 0x007B, 0x007C, 0x007D, 0x007F, 0x0080,
                                       0x020A, 0x0214, 0x0231, 0x0281, 0x0317};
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
    (void) to16(0x00030286, 0x0209, 0, 0, &how);
    host_expect("and a middle button's double click", how == W16MessageConverted);
}

/* An answer's kind: a word, a signed word, a handle, or a LONG. */
static void test_answers(void)
{
    const W16Message ctlcolor = {0x00030286, 0x0138, 0, 0};
    const W16Message create = {0x00030286, 0x0001, 0, 0};
    const W16Message hit = {0x00030286, 0x0084, 0, 0};
    const W16Message drag = {0x00030286, 0x0037, 0, 0};
    const W16Message menuchar = {0x00030286, 0x0120, 0, 0};
    const W16Message list_data = {0x00030286, 0x0199, 1, 0};
    const W16Message combo_data = {0x00030286, 0x0150, 1, 0};
    const W16Message list_count = {0x00030286, 0x018B, 0, 0};
    const W16Message line_index = {0x00030286, 0x00BB, 3590, 0};
    const W16Message length16 = {0x0286, 0x000E, 0, 0};
    const W16Message create16 = {0x0286, 0x0001, 0, 0};
    char name[W16_MESSAGE_NAME_SIZE];

    start();
    host_expect_u32("a brush from AX alone", w16_answer_to32(&host, &ctlcolor, 0xDEAD0FA3, NULL),
                    0x0FA3);
    host_expect_u32("WM_CREATE's -1", w16_answer_to32(&host, &create, 0x1234FFFF, NULL),
                    0xFFFFFFFF);
    host_expect_u32("HTERROR", w16_answer_to32(&host, &hit, 0x0000FFFE, NULL), 0xFFFFFFFE);
    (void) w16_object16(&host, W16HandleIcon, 0x00051603);
    host_expect_u32("an icon widened", w16_answer_to32(&host, &drag, 0x77771603, NULL), 0x00051603);
    host_expect_u32("a LONG whole", w16_answer_to32(&host, &menuchar, 0x00020001, NULL),
                    0x00020001);
    host_expect_u32("a list's item's data whole",
                    w16_answer_to32(&host, &list_data, 0x030F0266, NULL), 0x030F0266);
    host_expect_u32("a combo box's too", w16_answer_to32(&host, &combo_data, 0x030F0266, NULL),
                    0x030F0266);
    host_expect_u32("a list's count signed", w16_answer_to32(&host, &list_count, 0x030FFFFF, NULL),
                    0xFFFFFFFF);
    host_expect_u32("a line's place past 32767", w16_answer_to32(&host, &line_index, 0x8C3C, NULL),
                    0x00008C3C);
    host_expect_u32("no such line", w16_answer_to32(&host, &line_index, 0xFFFF, NULL), 0xFFFFFFFF);
    host_expect_u32("a length's word", w16_answer_to16(&host, &length16, 0x00000123, NULL), 0x0123);
    host_expect_u32("a signed answer whole in DX:AX",
                    w16_answer_to16(&host, &create16, 0xFFFFFFFF, NULL), 0xFFFFFFFF);
    w16_message_name(0x0019, name, sizeof(name));
    host_expect_string("a message named", name, "USER!MSG_0019");
}

/*
 * A window's creation, as W1's Q101MS16 saw it on Windows 95: CREATESTRUCT
 * (params=11223344, cy=200, cx=300, y=20, x=20, style=10CF0000, name, class,
 * ex=00000100) and MINMAXINFO (max 648x488 at (-4,-4), tracks 112x27 to
 * 652x492), copied below the task's stack, and MINMAXINFO's changes back.
 */
static void test_create(void)
{
    static const char name[] = "W1 16";
    static const char class_name[] = "W1MSG16";
    uint8_t create[48];
    uint8_t minmax[40] = {0};
    static const int32_t points[10] = {0, 0, 648, 488, -4, -4, 112, 27, 652, 492};
    W16Converted converted;
    GuestRegs regs;
    uint32_t far;

    start();
    memset(create, 0, sizeof(create));
    put_long(create, 0, 0x11223344);
    put_long(create, 4, 0x00400000);
    put_long(create, 16, 200);
    put_long(create, 20, 300);
    put_long(create, 24, 20);
    put_long(create, 28, 20);
    put_long(create, 32, 0x10CF0000);
    put_long(create, 36, flat_address(NULL, name));
    put_long(create, 40, flat_address(NULL, class_name));
    put_long(create, 44, 0x00000100);
    regs = stack_at(0x0800);
    {
        const W16Message in = {0x00030286, 0x0081, 0, flat_address(NULL, create)};

        host_expect("WM_NCCREATE converted",
                    w16_message_to16(&host, &in, &converted, &regs) == W16MessageConverted);
    }
    far = converted.message.lparam;
    host_expect_u32("below the stack", far >> 16, stack);
    host_expect_u32("SP lowered past it", regs.esp, far & 0xFFFFU);
    host_expect_u32("params", dword_at(far, 0), 0x11223344);
    host_expect_u32("the task's instance", word_at(far, 4), 0x262E);
    host_expect_u32("cy", word_at(far, 10), 200);
    host_expect_u32("cx", word_at(far, 12), 300);
    host_expect_u32("y", word_at(far, 14), 20);
    host_expect_u32("x", word_at(far, 16), 20);
    host_expect_u32("style", dword_at(far, 18), 0x10CF0000);
    host_expect("its name", text_is(dword_at(far, 22), "W1 16"));
    host_expect("its class", text_is(dword_at(far, 26), "W1MSG16"));
    host_expect_u32("ex", dword_at(far, 30), 0x00000100);

    put_long(create, 28, 0x80000000);
    put_long(create, 32, 0x50810000);
    put_long(create, 8, 0x69);
    put_long(create, 40, 0x0000C16E);
    regs = stack_at(0x0800);
    {
        const W16Message in = {0x00030286, 0x0001, 0, flat_address(NULL, create)};

        (void) w16_message_to16(&host, &in, &converted, &regs);
    }
    far = converted.message.lparam;
    host_expect_u32("CW_USEDEFAULT", word_at(far, 16), 0x8000);
    host_expect_u32("a child's id as its menu", word_at(far, 6), 0x0069);
    host_expect_u32("a class atom stays one", dword_at(far, 26), 0x0000C16E);

    for (uint32_t at = 0; at < 10U; at++) {
        put_long(minmax, 4U * at, (uint32_t) points[at]);
    }
    regs = stack_at(0x0800);
    {
        const W16Message in = {0x00030286, 0x0024, 0, flat_address(NULL, minmax)};

        (void) w16_message_to16(&host, &in, &converted, &regs);
        far = converted.message.lparam;
        host_expect_u32("max width", word_at(far, 4), 648);
        host_expect_u32("max x", word_at(far, 8), 0xFFFC);
        host_expect_u32("max track height", word_at(far, 18), 492);
        (void) cpu_write16(&vm, (uint16_t) (far >> 16), (far & 0xFFFFU) + 16U, 600);
        (void) w16_answer_to32(&host, &in, 0, &converted);
    }
    host_expect_u32("a change copied back", long_at(minmax, 32), 600);
    host_expect_u32("the rest kept", long_at(minmax, 16), 0xFFFFFFFC);
}

/* WINDOWPOS and NCCALCSIZE as W1 saw them (flags=0043, rect=20,20,320,220), and back. */
static void test_placement(void)
{
    uint8_t pos[28];
    uint8_t rect[16];
    W16Converted converted;
    GuestRegs regs;
    uint32_t far;

    start();
    (void) w16_window16(&host, 0x00030286);
    put_long(pos, 0, 0x00030286);
    put_long(pos, 4, 0xFFFFFFFF);
    put_long(pos, 8, 10);
    put_long(pos, 12, (uint32_t) -5);
    put_long(pos, 16, 300);
    put_long(pos, 20, 200);
    put_long(pos, 24, 0x0043);
    regs = stack_at(0x0800);
    {
        const W16Message in = {0x00030286, 0x0046, 0, flat_address(NULL, pos)};

        (void) w16_message_to16(&host, &in, &converted, &regs);
        far = converted.message.lparam;
        host_expect_u32("its window", word_at(far, 0), 0x0286);
        host_expect_u32("HWND_TOPMOST as a word", word_at(far, 2), 0xFFFF);
        host_expect_u32("y", word_at(far, 6), 0xFFFB);
        host_expect_u32("flags", word_at(far, 12), 0x0043);
        (void) cpu_write16(&vm, (uint16_t) (far >> 16), (far & 0xFFFFU) + 8U, 250);
        (void) w16_answer_to32(&host, &in, 0, &converted);
    }
    host_expect_u32("a changed width back", long_at(pos, 16), 250);
    host_expect_u32("HWND_TOPMOST back", long_at(pos, 4), 0xFFFFFFFF);
    host_expect_u32("y back", long_at(pos, 12), (uint32_t) -5);

    put_long(rect, 0, 20);
    put_long(rect, 4, 20);
    put_long(rect, 8, 320);
    put_long(rect, 12, 220);
    regs = stack_at(0x0800);
    {
        const W16Message in = {0x00030286, 0x0083, 0, flat_address(NULL, rect)};

        (void) w16_message_to16(&host, &in, &converted, &regs);
        far = converted.message.lparam;
        host_expect_u32("NCCALCSIZE's right", word_at(far, 4), 320);
        (void) cpu_write16(&vm, (uint16_t) (far >> 16), (far & 0xFFFFU) + 2U, 39);
        (void) w16_answer_to32(&host, &in, 0, &converted);
    }
    host_expect_u32("its client's top back", long_at(rect, 4), 39);
}

/* Texts: WM_SETTEXT's copied below the stack; WM_GETTEXT's buffer there, copied back. */
static void test_texts(void)
{
    static const char sent[] = "From32";
    char got[16];
    W16Converted converted;
    GuestRegs regs;
    uint32_t far;

    start();
    regs = stack_at(0x0800);
    {
        const W16Message in = {0x00030286, 0x000C, 0, flat_address(NULL, sent)};

        (void) w16_message_to16(&host, &in, &converted, &regs);
        host_expect("WM_SETTEXT's text copied", text_is(converted.message.lparam, "From32"));
    }
    memset(got, 'x', sizeof(got));
    regs = stack_at(0x0800);
    {
        const W16Message in = {0x00030286, 0x000D, sizeof(got), flat_address(NULL, got)};

        (void) w16_message_to16(&host, &in, &converted, &regs);
        far = converted.message.lparam;
        host_expect_u32("WM_GETTEXT's room", converted.message.wparam, sizeof(got));
        (void) cpu_write(&vm, (uint16_t) (far >> 16), far & 0xFFFFU, "TEXT16", 7);
        host_expect_u32("its length answered", w16_answer_to32(&host, &in, 6, &converted), 6);
    }
    host_expect("the text copied back", strcmp(got, "TEXT16") == 0);

    regs = stack_at(0x0200);
    {
        const W16Message in = {0x00030286, 0x000C, 0, flat_address(NULL, sent)};

        host_expect("no room below the stack: not converted",
                    w16_message_to16(&host, &in, &converted, &regs) == W16MessageUnbuilt);
    }
}

/*
 * A row's text that 32-bit code asks of a list with a 16-bit procedure: room
 * below the stack for as much as the list says, and the text copied back. Not
 * built: a row that is not there, one longer than any room, one that is data.
 */
static void test_row_text(void)
{
    char got[16];
    W16Converted converted;
    GuestRegs regs;
    uint32_t far;
    W16Message in = {0x00030401, 0x0189, 2, 0};

    start();
    in.lparam = flat_address(NULL, got);
    memset(got, 'x', sizeof(got));
    row_length = 6;
    regs = stack_at(0x0800);
    host_expect("a row's text converted",
                w16_message_to16(&host, &in, &converted, &regs) == W16MessageConverted);
    host_expect_u32("LB_GETTEXT as Win16's", converted.message.message, 0x040A);
    host_expect_u32("room for the text and its NUL", converted.size, 7);
    far = converted.message.lparam;
    (void) cpu_write(&vm, (uint16_t) (far >> 16), far & 0xFFFFU, "folder", 7);
    host_expect_u32("the row's length answered", w16_answer_to32(&host, &in, 6, &converted), 6);
    host_expect("the row's text back", strcmp(got, "folder") == 0);
    host_expect("nothing past its NUL", got[7] == 'x');

    in.hwnd = 0x00030406;
    in.message = 0x0148;
    regs = stack_at(0x0800);
    host_expect("a combo box's row too",
                w16_message_to16(&host, &in, &converted, &regs) == W16MessageConverted);
    host_expect_u32("CB_GETLBTEXT as Win16's", converted.message.message, 0x0408);

    in.wparam = 1;
    regs = stack_at(0x0800);
    host_expect("no such row",
                w16_message_to16(&host, &in, &converted, &regs) == W16MessageUnbuilt);
    in.wparam = 2;
    row_length = 1024;
    regs = stack_at(0x0800);
    host_expect("a row longer than the room",
                w16_message_to16(&host, &in, &converted, &regs) == W16MessageUnbuilt);
    row_length = 4;
    in.hwnd = 0x00030402;
    in.message = 0x0189;
    regs = stack_at(0x0800);
    host_expect("a row of data",
                w16_message_to16(&host, &in, &converted, &regs) == W16MessageUnbuilt);
}

/*
 * Controls' messages by their windows' classes: Win16's WM_USER+n as each
 * class's Win32 number; a list's text by its flat address, a list of data's
 * item as it is; EM_SETSEL's pair unpacked; a handle of the edit's own heap
 * not built; a program's own WM_USER+n, or one to a window of no control's
 * class, left alone; an icon answered as 16-bit code holds it; selected
 * items copied back as words. Back to a 16-bit procedure: Win16's number,
 * a text below its stack, and WM_COMMAND to a button itself.
 */
static void test_controls(void)
{
    static const char sent[] = "From32";
    W16Converted converted;
    w16_message_t how;
    W16Message message;
    uint32_t text;
    uint32_t items;

    start();
    (void) cpu_write(&vm, stack, 0x0100, "Item", 5);
    text = (uint32_t) stack << 16 | 0x0100;
    message = to32(0x0401, 0x0401, 0, text, &how);
    host_expect_u32("LB_ADDSTRING as Win32's", message.message, 0x0180);
    {
        const char *where = (const char *) flat_pointer(message.lparam);

        host_expect("its text where it lies",
                    how == W16MessageConverted && where != NULL && strcmp(where, "Item") == 0);
    }
    message = to32(0x0402, 0x0401, 0, 0x12345678, &how);
    host_expect_u32("a list of data's item as it is", message.lparam, 0x12345678);
    message = to32(0x0403, 0x0401, 0, 0xFFFF0002, &how);
    host_expect_u32("EM_SETSEL as Win32's", message.message, 0x00B1);
    host_expect_u32("its start", message.wparam, 2);
    host_expect_u32("its end, -1 widened", message.lparam, 0xFFFFFFFF);
    message = to32(0x0403, 0x040D, 0, 0, &how);
    host_expect_u32("EM_GETHANDLE as Win32's", message.message, 0x00BD);
    message = to32(0x0403, 0x0430, 7, 9, &how);
    host_expect_u32("a program's own WM_USER+n", message.message, 0x0430);
    message = to32(0x0286, 0x0401, 0, text, &how);
    host_expect_u32("WM_USER+1 to a window of no control's class", message.message, 0x0401);

    {
        const W16Message in = {0x0404, 0x0401, 0, 0};

        memset(&converted, 0, sizeof(converted));
        host_expect("STM_GETICON converted",
                    w16_message_to32(&host, &in, &converted) == W16MessageConverted);
        host_expect_u32("STM_GETICON as Win32's", converted.message.message, 0x0171);
        host_expect_u32("its icon answered as 16-bit code holds it",
                        w16_answer_to16(&host, &in, 0x00050123, &converted), 0x0123);
    }
    items = (uint32_t) stack << 16 | 0x0200;
    {
        const W16Message in = {0x0401, 0x0412, 3, items};

        memset(&converted, 0, sizeof(converted));
        host_expect("LB_GETSELITEMS converted",
                    w16_message_to32(&host, &in, &converted) == W16MessageConverted &&
                        converted.message.message == 0x0191);
        put_long(converted.buffer, 0, 5);
        put_long(converted.buffer, 4, 7);
        put_long(converted.buffer, 8, 9);
        host_expect_u32("its count answered", w16_answer_to16(&host, &in, 3, &converted), 3);
        host_expect("the items copied back as words",
                    word_at(items, 0) == 5 && word_at(items, 2) == 7 && word_at(items, 4) == 9);
    }

    message = to16(0x00030401, 0x0180, 0, flat_address(NULL, sent), &how);
    host_expect_u32("LB_ADDSTRING to a 16-bit procedure", message.message, 0x0401);
    host_expect("its text below the stack", text_is(message.lparam, "From32"));
    message = to16(0x00030405, 0x0111, 0x00010007, 0x00030406, &how);
    host_expect_u32("WM_COMMAND to a button stays itself", message.message, 0x0111);
    host_expect_u32("and is packed as Win16's", message.lparam, 0x00010406);
}

/* A window of a class of the program's own over EDIT: what it gives EDIT's procedure is EDIT's. */
static void test_over_a_control(void)
{
    const W16Message in = {0x0286, 0x0401, 0, 0x00070004};
    W16Converted converted;

    start();
    memset(&converted, 0, sizeof(converted));
    host_expect("sent to the window it stays",
                w16_message_to32(&host, &in, &converted) == W16MessageConverted &&
                    converted.message.message == 0x0401);
    host_expect("given to EDIT's procedure",
                w16_message_for(&host, EDIT_PROC, &in, &converted) == W16MessageConverted);
    host_expect_u32("it is EM_SETSEL", converted.message.message, 0x00B1);
    host_expect_u32("from", converted.message.wparam, 4);
    host_expect_u32("to", converted.message.lparam, 7);
    host_expect("given to another it stays",
                w16_message_for(&host, EDIT_PROC + 1U, &in, &converted) == W16MessageConverted &&
                    converted.message.message == 0x0401);
}

/* The structures of items and of a dialog's key, handed on by 16-bit code. */
static void test_handed_on(void)
{
    static const uint8_t measure[14] = {3, 0,  7, 0,    0xFF, 0xFF, 40,
                                        0, 13, 0, 0x78, 0x56, 0x34, 0x12};
    static const uint8_t deleted[12] = {2, 0, 6, 0, 1, 0, 0x03, 0x04, 0x78, 0x56, 0x34, 0x12};
    static const uint8_t key[18] = {0x86, 0x02, 0x00, 0x01, 0x0D, 0,    1,    0, 0x1C,
                                    0,    0x44, 0x33, 0x22, 0x11, 0xFE, 0xFF, 9, 0};
    uint32_t far;
    W16Converted converted;

    start();
    far = (uint32_t) stack << 16 | 0x0200U;
    {
        const W16Message in = {0x0286, 0x002C, 7, far};

        (void) cpu_write(&vm, stack, 0x0200, measure, sizeof(measure));
        memset(&converted, 0, sizeof(converted));
        host_expect("WM_MEASUREITEM converted",
                    w16_message_to32(&host, &in, &converted) == W16MessageConverted &&
                        converted.message.lparam == flat_address(NULL, converted.buffer));
        host_expect_u32("its kind", long_at(converted.buffer, 0), 3);
        host_expect_u32("no item is -1", long_at(converted.buffer, 8), 0xFFFFFFFFU);
        host_expect_u32("its height", long_at(converted.buffer, 16), 13);
        host_expect_u32("its data", long_at(converted.buffer, 20), 0x12345678);
        put_long(converted.buffer, 12, 50);
        put_long(converted.buffer, 16, 21);
        (void) w16_answer_to16(&host, &in, 1, &converted);
        host_expect("what was measured goes back",
                    word_at(far, 6) == 50 && word_at(far, 8) == 21 && word_at(far, 2) == 7);
    }
    {
        const W16Message in = {0x0286, 0x002D, 6, far};

        (void) w16_window16(&host, 0x00020403);
        (void) cpu_write(&vm, stack, 0x0200, deleted, sizeof(deleted));
        memset(&converted, 0, sizeof(converted));
        host_expect("WM_DELETEITEM converted",
                    w16_message_to32(&host, &in, &converted) == W16MessageConverted);
        host_expect_u32("its window widened", long_at(converted.buffer, 12), 0x00020403);
        host_expect_u32("its data", long_at(converted.buffer, 16), 0x12345678);
    }
    {
        const W16Message in = {0x0286, 0x0087, 0x0D, far};

        (void) cpu_write(&vm, stack, 0x0200, key, sizeof(key));
        memset(&converted, 0, sizeof(converted));
        host_expect("WM_GETDLGCODE's message converted",
                    w16_message_to32(&host, &in, &converted) == W16MessageConverted);
        host_expect_u32("its number", long_at(converted.buffer, 4), 0x0100);
        host_expect_u32("its lParam", long_at(converted.buffer, 12), 0x001C0001);
        host_expect_u32("its point", long_at(converted.buffer, 20), 0xFFFFFFFEU);
    }
}

/* An index keeps its sign, a length or a flag does not get one. */
static void test_indexes(void)
{
    const W16Message insert = {0x0401, 0x0402, 0xFFFF, 0};
    const W16Message all = {0x0401, 0x0406, 1, 0x0000FFFF};
    const W16Message room = {0x0403, 0x0415, 0xFFFF, 0};
    W16Converted converted;

    start();
    memset(&converted, 0, sizeof(converted));
    host_expect("LB_INSERTSTRING converted",
                w16_message_to32(&host, &insert, &converted) == W16MessageConverted);
    host_expect_u32("at the end", converted.message.wparam, 0xFFFFFFFF);
    host_expect("LB_SETSEL converted",
                w16_message_to32(&host, &all, &converted) == W16MessageConverted);
    host_expect_u32("all of them", converted.message.lparam, 0xFFFFFFFF);
    host_expect("EM_LIMITTEXT converted",
                w16_message_to32(&host, &room, &converted) == W16MessageConverted);
    host_expect_u32("64 KB less one", converted.message.wparam, 0xFFFF);
}

/* What 16-bit code sends reaches a 16-bit procedure as it was sent, whatever it became between. */
static void test_sent_by_16(void)
{
    const W16Message sent16 = {0x0286, 0x0408, 1, 0x012F0040};
    const W16Message sent32 = {0x00030286, 0x0148, 1, 0x00123456};
    const W16Message another = {0x00030286, 0x0148, 1, 0x00123457};
    W16Sending outer = {NULL, sent16, sent32, false};
    W16Sending inner = {&outer, sent16, another, false};
    W16Converted converted;

    start();
    host.sending = &inner;
    memset(&converted, 0, sizeof(converted));
    host_expect("the outer one found",
                w16_message_to16(&host, &sent32, &converted, NULL) == W16MessageConverted);
    host_expect_u32("its number", converted.message.message, 0x0408);
    host_expect_u32("its very pointer", converted.message.lparam, 0x012F0040);
    host_expect("nothing to copy", converted.copy == W16CopyNone);
    host_expect("told which sending it is", converted.sent == &outer);
    host_expect("a message nobody sends",
                w16_message_to16(&host, &sent16, &converted, NULL) == W16MessageConverted &&
                    converted.sent == NULL);
    host.sending = NULL;
}

/* A WH_CALLWNDPROC hook's structure: the four values from the last to the first, and back. */
static void test_sent_to_a_hook(void)
{
    const W16Message message = {0x0286, 0x0405, 0x1234, 0x56789ABC};
    static const uint8_t left[10] = {1, 0, 2, 0, 3, 0, 4, 0, 5, 0};
    W16Message back = message;
    GuestRegs regs = {0};
    uint32_t far = 0;

    start();
    regs.ss = stack;
    regs.esp = 0x0800;
    host_expect("put below the stack", w16_sent_to16(&host, &message, &regs, &far));
    host_expect_u32("ten bytes of it", regs.esp, 0x0800 - 10U);
    host_expect_u32("where it is", far, (uint32_t) stack << 16 | (0x0800U - 10U));
    host_expect_u32("lParam's low word", word_at(far, 0), 0x9ABC);
    host_expect_u32("lParam's high word", word_at(far, 2), 0x5678);
    host_expect_u32("wParam", word_at(far, 4), 0x1234);
    host_expect_u32("the message", word_at(far, 6), 0x0405);
    host_expect_u32("the window", word_at(far, 8), 0x0286);
    (void) cpu_write(&vm, stack, far & 0xFFFFU, left, sizeof(left));
    w16_sent_back(&host, far, &back);
    host_expect_u32("what the hook left as lParam", back.lparam, 0x00020001);
    host_expect("and as the others", back.wparam == 3 && back.message == 4 && back.hwnd == 5);
}

/* A list's chosen items come back as many as it has, past them the program's numbers stay. */
static void test_chosen_items(void)
{
    static const uint8_t before[6] = {0x11, 0x11, 0x22, 0x22, 0x33, 0x33};
    const W16Message in = {0x0286, 0x0412, 3, (uint32_t) stack << 16 | 0x0200U};
    const uint32_t far = in.lparam;
    W16Converted converted;

    start();
    memset(&converted, 0, sizeof(converted));
    converted.copy = W16CopyShorts;
    converted.size = 3;
    converted.far16 = far;
    put_long(converted.buffer, 0, 4);
    put_long(converted.buffer, 4, 6);
    put_long(converted.buffer, 8, 99);
    (void) cpu_write(&vm, stack, 0x0200, before, sizeof(before));
    (void) w16_answer_to16(&host, &in, 2, &converted);
    host_expect("two of three",
                word_at(far, 0) == 4 && word_at(far, 2) == 6 && word_at(far, 4) == 0x3333);
    (void) cpu_write(&vm, stack, 0x0200, before, sizeof(before));
    (void) w16_answer_to16(&host, &in, 0xFFFFFFFFU, &converted);
    host_expect("none for an error", word_at(far, 0) == 0x1111);
}

void test_w16_msg(void)
{
    test_packed();
    test_passed();
    test_lacking();
    test_answers();
    test_create();
    test_placement();
    test_texts();
    test_controls();
    test_row_text();
    test_over_a_control();
    test_handed_on();
    test_indexes();
    test_sent_by_16();
    test_sent_to_a_hook();
    test_chosen_items();
}
