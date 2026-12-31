/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Messages between widths (w16_msg.h): the parameters packed apart in each
 * width, WM_CTLCOLOR, the handles a message carries, the messages Win16
 * lacks, and each answer's kind. Pure: handles go through the host's
 * tables, the window walk through its OS table.
 */

#include "w16_handlers.h"

#define WM_ACTIVATE 0x0006U
#define WM_SETFOCUS 0x0007U
#define WM_KILLFOCUS 0x0008U
#define WM_PAINT 0x000FU
#define WM_ERASEBKGND 0x0014U
#define WM_CTLCOLOR 0x0019U
#define WM_SETCURSOR 0x0020U
#define WM_MOUSEACTIVATE 0x0021U
#define WM_ICONERASEBKGND 0x0027U
#define WM_NEXTDLGCTL 0x0028U
#define WM_VKEYTOITEM 0x002EU
#define WM_CHARTOITEM 0x002FU
#define WM_GETFONT 0x0031U
#define WM_QUERYDRAGICON 0x0037U
#define WM_COMPAREITEM 0x0039U
#define WM_COPYDATA 0x004AU
#define WM_CANCELJOURNAL 0x004BU
#define WM_NOTIFY 0x004EU
#define WM_INPUTLANGCHANGEREQUEST 0x0050U
#define WM_INPUTLANGCHANGE 0x0051U
#define WM_TCARD 0x0052U
#define WM_HELP 0x0053U
#define WM_USERCHANGED 0x0054U
#define WM_NOTIFYFORMAT 0x0055U
#define WM_CONTEXTMENU 0x007BU
#define WM_STYLECHANGING 0x007CU
#define WM_STYLECHANGED 0x007DU
#define WM_DISPLAYCHANGE 0x007EU
#define WM_GETICON 0x007FU
#define WM_SETICON 0x0080U
#define WM_NCCREATE 0x0081U
#define WM_NCHITTEST 0x0084U
#define WM_NCACTIVATE 0x0086U
#define WM_GETDLGCODE 0x0087U
#define WM_IME_STARTCOMPOSITION 0x010DU
#define WM_IME_KEYLAST 0x010FU
#define WM_INITMENU 0x0116U
#define WM_INITMENUPOPUP 0x0117U
#define WM_COMMAND 0x0111U
#define WM_HSCROLL 0x0114U
#define WM_VSCROLL 0x0115U
#define WM_MENUSELECT 0x011FU
#define WM_MENUCHAR 0x0120U
#define WM_CTLCOLORMSGBOX 0x0132U
#define WM_CTLCOLORSTATIC 0x0138U
/* WM_CTLCOLOR's kinds, the others in the order of Win32's messages too. */
#define CTLCOLOR_EDIT 1U
#define CTLCOLOR_LISTBOX 2U
#define CTLCOLOR_BTN 3U
/* Introduced in Windows NT 4.0; not in Windows 95. */
#define WM_MOUSEWHEEL 0x020AU
#define WM_PARENTNOTIFY 0x0210U
#define WM_SIZING 0x0214U
#define WM_CAPTURECHANGED 0x0215U
#define WM_MOVING 0x0216U
#define WM_POWERBROADCAST 0x0218U
#define WM_DEVICECHANGE 0x0219U
#define WM_IME_SETCONTEXT 0x0281U
#define WM_IME_KEYUP 0x0291U
#define WM_ENTERSIZEMOVE 0x0231U
#define WM_EXITSIZEMOVE 0x0232U
#define WM_PRINT 0x0317U
#define WM_PRINTCLIENT 0x0318U
#define WM_CREATE 0x0001U
#define WM_SETTEXT 0x000CU
#define WM_WININICHANGE 0x001AU
#define WM_DEVMODECHANGE 0x001BU
#define WM_GETMINMAXINFO 0x0024U
#define WM_DRAWITEM 0x002BU
#define WM_MEASUREITEM 0x002CU
#define WM_DELETEITEM 0x002DU
#define WM_WINDOWPOSCHANGING 0x0046U
#define WM_WINDOWPOSCHANGED 0x0047U
#define WM_QUERYENDSESSION 0x0011U
#define WM_QUERYOPEN 0x0013U
#define WM_GETTEXT 0x000DU
#define WM_GETTEXTLENGTH 0x000EU
#define WM_NCCALCSIZE 0x0083U
/* The numbers RegisterWindowMessage gives begin here. */
#define REGISTERED_FIRST 0xC000U
#define WM_MDICREATE 0x0220U
#define WM_MDIDESTROY 0x0221U
#define WM_MDIACTIVATE 0x0222U
#define WM_MDIRESTORE 0x0223U
#define WM_MDINEXT 0x0224U
#define WM_MDIMAXIMIZE 0x0225U
#define WM_MDIGETACTIVE 0x0229U
#define WM_MDISETMENU 0x0230U
#define WM_MDIREFRESHMENU 0x0234U
#define WM_CHANGECBCHAIN 0x030DU

/* WM_PARENTNOTIFY's events that name a child, as against a press's point. */
#define WM_USER 0x0400U
#define EM_GETSEL 0x00B0U
#define EM_GETRECT 0x00B2U
#define EM_SETRECT 0x00B3U
#define EM_SETRECTNP 0x00B4U
#define EM_LINESCROLL 0x00B6U
#define EM_LINEINDEX 0x00BBU
#define EM_SETHANDLE 0x00BCU
#define EM_GETHANDLE 0x00BDU
#define EM_LINELENGTH 0x00C1U
#define EM_SETSEL 0x00B1U
#define EM_REPLACESEL 0x00C2U
#define EM_GETLINE 0x00C4U
#define EM_LINEFROMCHAR 0x00C9U
#define EM_SETTABSTOPS 0x00CBU
#define EM_SETWORDBREAKPROC 0x00D0U
#define EM_GETWORDBREAKPROC 0x00D1U
#define EM_GETPASSWORDCHAR 0x00D2U
#define BM_GETCHECK 0x00F0U
#define BM_SETSTYLE 0x00F4U
#define CB_GETEDITSEL 0x0140U
#define CB_ADDSTRING 0x0143U
#define CB_DELETESTRING 0x0144U
#define CB_DIR 0x0145U
#define CB_GETLBTEXT 0x0148U
#define CB_GETLBTEXTLEN 0x0149U
#define CB_INSERTSTRING 0x014AU
#define CB_FINDSTRING 0x014CU
#define CB_SELECTSTRING 0x014DU
#define CB_SETCURSEL 0x014EU
#define CB_GETDROPPEDCONTROLRECT 0x0152U
#define CB_GETITEMDATA 0x0150U
#define CB_SETITEMDATA 0x0151U
#define CB_SETITEMHEIGHT 0x0153U
#define CB_GETITEMHEIGHT 0x0154U
#define CB_FINDSTRINGEXACT 0x0158U
#define STM_SETICON 0x0170U
#define STM_GETICON 0x0171U
#define LB_ADDSTRING 0x0180U
#define LB_INSERTSTRING 0x0181U
#define LB_DELETESTRING 0x0182U
#define LB_SETSEL 0x0185U
#define LB_SETCURSEL 0x0186U
#define LB_GETSEL 0x0187U
#define LB_GETTEXT 0x0189U
#define LB_GETTEXTLEN 0x018AU
#define LB_SELECTSTRING 0x018CU
#define LB_DIR 0x018DU
#define LB_FINDSTRING 0x018FU
#define LB_GETSELITEMS 0x0191U
#define LB_SETTABSTOPS 0x0192U
#define LB_ADDFILE 0x0196U
#define LB_SETTOPINDEX 0x0197U
#define LB_GETITEMRECT 0x0198U
#define LB_GETITEMDATA 0x0199U
#define LB_SETITEMDATA 0x019AU
#define LB_SETCARETINDEX 0x019EU
#define LB_SETITEMHEIGHT 0x01A0U
#define LB_GETITEMHEIGHT 0x01A1U
#define LB_FINDSTRINGEXACT 0x01A2U

#define PARENT_CREATE WM_CREATE
#define PARENT_DESTROY 0x0002U

#define WORD_MASK 0xFFFFU
#define WS_CHILD 0x40000000U
#define CW_USEDEFAULT32 0x80000000U
#define CW_USEDEFAULT16 0x8000U
/* HWND_TOP and HWND_BOTTOM are words already; HWND_TOPMOST and HWND_NOTOPMOST are -1 and -2. */
#define HWND_LAST_SPECIAL 1U
#define HWND_NOTOPMOST16 0xFFFEU

/* The most of a text copied below the task's stack (PROVISIONAL), and what a copy leaves under it.
 */
#define TEXT_ROOM 1024U
#define STACK_KEEP 512U

/* Each structure's bytes in each width. */
#define CREATE32 48U
#define CREATE16 34U
#define MINMAX32 40U
#define MINMAX16 20U
#define RECT32 16U
#define RECT16 8U
#define CALCSIZE32 52U
#define CALCSIZE16 28U
#define WINDOWPOS32 28U
#define WINDOWPOS16 14U
#define MSG32 28U
#define MSG16 18U
#define CWP16 10U
#define MDICREATE32 36U
#define MDICREATE16 26U

/* A number that no module has: a window's class is not found by it. */
#define NO_MODULE 0xFFFFFFFFU
#define CBT_CREATE32 8U
#define CBT_CREATE16 6U
#define CBT_ACTIVATE32 8U
#define CBT_ACTIVATE16 4U
#define WS_EX_MDICHILD 0x00000040UL
#define DRAWITEM32 48U
#define DRAWITEM16 26U
#define MEASURE32 24U
#define MEASURE16 14U
#define DELETE32 20U
#define DELETE16 12U
#define COMPARE32 28U
#define COMPARE16 18U

static uint32_t low_word(uint32_t value)
{
    return value & WORD_MASK;
}

static uint32_t high_word(uint32_t value)
{
    return value >> 16;
}

static uint32_t pack(uint32_t low, uint32_t high)
{
    return (low & WORD_MASK) | (high & WORD_MASK) << 16;
}

static void put16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static void put32(uint8_t *at, uint32_t value)
{
    put16(at, value);
    put16(at + 2, value >> 16);
}

static uint32_t get16(const uint8_t *at)
{
    return (uint32_t) at[0] | (uint32_t) at[1] << 8;
}

static uint32_t get32(const uint8_t *at)
{
    return get16(at) | get16(at + 2) << 16;
}

static uint32_t signed16(uint32_t value)
{
    return (uint32_t) (int32_t) (int16_t) (value & WORD_MASK);
}

/* A word that is an index or a place in a text: -1, or as many as 65534 (run.w16_longtext). */
static uint32_t index32(uint32_t value)
{
    return (value & WORD_MASK) == WORD_MASK ? 0xFFFFFFFFU : value & WORD_MASK;
}

static uint32_t coordinate16(uint32_t value)
{
    return value == CW_USEDEFAULT32 ? CW_USEDEFAULT16 : value & WORD_MASK;
}

static uint32_t coordinate32(uint32_t value)
{
    return value == CW_USEDEFAULT16 ? CW_USEDEFAULT32 : signed16(value);
}

/* A WINDOWPOS's hwndInsertAfter: HWND_TOP and HWND_BOTTOM as they are, -1 and -2 as words. */
static uint32_t after16(W16Host *host, uint32_t after)
{
    return after <= HWND_LAST_SPECIAL || after >= 0xFFFFFFFEU ? after & WORD_MASK
                                                              : w16_window16(host, after);
}

static uint32_t after32(W16Host *host, uint32_t after)
{
    return after <= HWND_LAST_SPECIAL || after >= HWND_NOTOPMOST16 ? signed16(after)
                                                                   : w16_window32(host, after);
}

static bool flat_get(W16Host *host, uint32_t address, void *out, uint32_t size)
{
    return address != 0 && host->os->flat_read(host->os_context, address, out, size);
}

static bool flat_put(W16Host *host, uint32_t address, const void *bytes, uint32_t size)
{
    return address != 0 && host->os->flat_write(host->os_context, address, bytes, size);
}

/* @p size bytes copied below @p stack's SP, word-aligned, which it lowers: their far address. */
static bool below_stack(W16Host *host, GuestRegs *stack, const void *bytes, uint32_t size,
                        uint32_t *far_out)
{
    uint32_t sp;
    uint32_t room = (size + 1U) & ~1U;

    if (stack == NULL) {
        return false;
    }
    sp = stack->esp & WORD_MASK;
    if (sp < room + STACK_KEEP || !cpu_write(host->vm, stack->ss, sp - room, bytes, size)) {
        return false;
    }
    sp -= room;
    stack->esp = (stack->esp & ~(uint32_t) WORD_MASK) | sp;
    *far_out = (uint32_t) stack->ss << 16 | sp;

    return true;
}

void w16_give(W16Host *host, W16Given *given, uint32_t flat, uint32_t far)
{
    given->outer = host->given;
    given->flat = flat;
    given->far = far;
    host->given = given;
}

void w16_take_back(W16Host *host, const W16Given *given)
{
    host->given = given->outer;
}

/* The far pointer that 16-bit code gave for @p flat, in a call of its own under way. */
static bool given_as(const W16Host *host, uint32_t flat, uint32_t *far_out)
{
    for (const W16Given *at = host->given; at != NULL; at = at->outer) {
        if (at->flat == flat) {
            *far_out = at->far;
            return true;
        }
    }

    return false;
}

/* A 32-bit text for 16-bit code: as that gave it itself, else at most TEXT_ROOM bytes with its
 * NUL, copied below the stack; NULL stays 0. */
static bool text_below(W16Host *host, GuestRegs *stack, uint32_t flat, uint32_t *far_out)
{
    char text[TEXT_ROOM];
    uint32_t length = 0;

    if (flat == 0) {
        *far_out = 0;
        return true;
    }
    if (given_as(host, flat, far_out)) {
        return true;
    }
    while (length + 1U < TEXT_ROOM && flat_get(host, flat + length, &text[length], 1) &&
           text[length] != '\0') {
        length++;
    }
    text[length] = '\0';

    return below_stack(host, stack, text, length + 1U, far_out);
}

/* A 16-bit text's flat address, for 32-bit code to read where it is; 0 for none. */
static uint32_t flat_text(W16Host *host, uint32_t far)
{
    uint32_t length = 0;
    const char *text =
        far != 0 ? cpu_string_at(host->vm, (uint16_t) (far >> 16), far & WORD_MASK, &length) : NULL;

    return text != NULL ? host->os->flat_address(host->os_context, text) : 0;
}

/* A class's name or its atom, which stays an atom. */
static bool class_below(W16Host *host, GuestRegs *stack, uint32_t flat, uint32_t *far_out)
{
    *far_out = flat;

    return (flat >> 16) == 0 || text_below(host, stack, flat, far_out);
}

static uint32_t creating_instance(const W16Host *host)
{
    return host->creating_instance != 0 ? host->creating_instance : host->task.hinstance;
}

/* MDICREATESTRUCT, which WM_MDICREATE carries and the child's CREATESTRUCT then points at. */
static bool mdi_to16(W16Host *host, uint32_t flat, GuestRegs *stack, uint32_t *far_out)
{
    uint8_t mdi32[MDICREATE32];
    uint8_t mdi16[MDICREATE16];
    uint32_t class_name = 0;
    uint32_t title = 0;

    if (!flat_get(host, flat, mdi32, sizeof(mdi32)) ||
        !text_below(host, stack, get32(mdi32 + 4), &title) ||
        !class_below(host, stack, get32(mdi32 + 0), &class_name)) {
        return false;
    }
    put32(mdi16 + 0, class_name);
    put32(mdi16 + 4, title);
    put16(mdi16 + 8, creating_instance(host));
    for (uint32_t at = 0; at < 4U; at++) {
        put16(mdi16 + 10 + 2 * at, coordinate16(get32(mdi32 + 12 + 4 * at)));
    }
    put32(mdi16 + 18, get32(mdi32 + 28));
    put32(mdi16 + 22, get32(mdi32 + 32));

    return below_stack(host, stack, mdi16, sizeof(mdi16), far_out);
}

static bool mdi_to32(W16Host *host, uint32_t far, W16Converted *out)
{
    uint8_t mdi16[MDICREATE16];
    uint8_t *mdi32 = out->buffer;
    uint32_t module = NO_MODULE;
    uint32_t class_name;

    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & WORD_MASK, mdi16, sizeof(mdi16))) {
        return false;
    }
    class_name = get32(mdi16 + 0);
    put32(mdi32 + 0, (class_name >> 16) == 0 ? class_name : flat_text(host, class_name));
    put32(mdi32 + 4, flat_text(host, get32(mdi16 + 4)));
    (void) w16_module32(host, (uint16_t) get16(mdi16 + 8), &module);
    put32(mdi32 + 8, module);
    for (uint32_t at = 0; at < 4U; at++) {
        put32(mdi32 + 12 + 4 * at, coordinate32(get16(mdi16 + 10 + 2 * at)));
    }
    put32(mdi32 + 28, get32(mdi16 + 18));
    put32(mdi32 + 32, get32(mdi16 + 22));
    out->message.lparam = host->os->flat_address(host->os_context, mdi32);

    return true;
}

/* CREATESTRUCT, its texts copied too; a class atom stays an atom. */
static bool create_to16(W16Host *host, uint32_t flat, GuestRegs *stack, uint32_t *far_out)
{
    uint8_t cs32[CREATE32];
    uint8_t cs16[CREATE16];
    uint32_t name = 0;
    uint32_t class_name = 0;
    uint32_t params;
    uint32_t style;
    uint32_t menu;

    if (!flat_get(host, flat, cs32, sizeof(cs32))) {
        return false;
    }
    params = get32(cs32 + 0);
    style = get32(cs32 + 32);
    menu = get32(cs32 + 8);
    if (!text_below(host, stack, get32(cs32 + 36), &name) ||
        !class_below(host, stack, get32(cs32 + 40), &class_name) ||
        ((get32(cs32 + 44) & WS_EX_MDICHILD) != 0 && params != 0 &&
         !mdi_to16(host, params, stack, &params))) {
        return false;
    }
    put32(cs16 + 0, params);
    put16(cs16 + 4, creating_instance(host));
    put16(cs16 + 6, (style & WS_CHILD) != 0 ? menu : w16_object16(host, W16HandleMenu, menu));
    put16(cs16 + 8, w16_window16(host, get32(cs32 + 12)));
    for (uint32_t at = 0; at < 4U; at++) {
        put16(cs16 + 10 + 2 * at, coordinate16(get32(cs32 + 16 + 4 * at)));
    }
    put32(cs16 + 18, style);
    put32(cs16 + 22, name);
    put32(cs16 + 26, class_name);
    put32(cs16 + 30, get32(cs32 + 44));

    return below_stack(host, stack, cs16, sizeof(cs16), far_out);
}

static bool create_to32(W16Host *host, uint32_t far, W16Converted *out)
{
    uint8_t cs16[CREATE16];
    uint8_t *cs32 = out->buffer;
    uint32_t style;
    uint32_t class_name;

    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & WORD_MASK, cs16, sizeof(cs16))) {
        return false;
    }
    style = get32(cs16 + 18);
    class_name = get32(cs16 + 26);
    put32(cs32 + 0, get32(cs16 + 0));
    put32(cs32 + 4, 0);
    put32(cs32 + 8, (style & WS_CHILD) != 0
                        ? get16(cs16 + 6)
                        : w16_object32(host, W16HandleMenu, (uint16_t) get16(cs16 + 6)));
    put32(cs32 + 12, w16_window32(host, (uint16_t) get16(cs16 + 8)));
    for (uint32_t at = 0; at < 4U; at++) {
        put32(cs32 + 16 + 4 * at, coordinate32(get16(cs16 + 10 + 2 * at)));
    }
    put32(cs32 + 32, style);
    put32(cs32 + 36, flat_text(host, get32(cs16 + 22)));
    put32(cs32 + 40, (class_name >> 16) == 0 ? class_name : flat_text(host, class_name));
    put32(cs32 + 44, get32(cs16 + 30));
    out->message.lparam = host->os->flat_address(host->os_context, cs32);

    return true;
}

/* @p count POINTs or RECTs' LONGs as shorts, and back. */
static void longs_to16(const uint8_t *in, uint8_t *out, uint32_t count)
{
    for (uint32_t at = 0; at < count; at++) {
        put16(out + 2 * at, get32(in + 4 * at));
    }
}

static void shorts_to32(const uint8_t *in, uint8_t *out, uint32_t count)
{
    for (uint32_t at = 0; at < count; at++) {
        put32(out + 4 * at, signed16(get16(in + 2 * at)));
    }
}

/* @p count LONGs at @p flat as shorts, copied below the stack. */
static bool longs_below(W16Host *host, GuestRegs *stack, uint32_t flat, uint32_t count,
                        uint32_t *far_out)
{
    uint8_t longs[MINMAX32];
    uint8_t shorts[MINMAX16];

    if (!flat_get(host, flat, longs, 4U * count)) {
        return false;
    }
    longs_to16(longs, shorts, count);

    return below_stack(host, stack, shorts, 2U * count, far_out);
}

/* WINDOWPOS: hwnd, hwndInsertAfter, x, y, cx, cy, flags. */
static void windowpos_to16(W16Host *host, const uint8_t *in, uint8_t *out)
{
    put16(out + 0, w16_window16(host, get32(in + 0)));
    put16(out + 2, after16(host, get32(in + 4)));
    longs_to16(in + 8, out + 4, 4);
    put16(out + 12, get32(in + 24));
}

static void windowpos_to32(W16Host *host, const uint8_t *in, uint8_t *out)
{
    put32(out + 0, w16_window32(host, (uint16_t) get16(in + 0)));
    put32(out + 4, after32(host, get16(in + 2)));
    shorts_to32(in + 4, out + 8, 4);
    put32(out + 24, get16(in + 12));
}

static bool windowpos_below(W16Host *host, GuestRegs *stack, uint32_t flat, uint32_t *far_out)
{
    uint8_t pos32[WINDOWPOS32];
    uint8_t pos16[WINDOWPOS16];

    if (!flat_get(host, flat, pos32, sizeof(pos32))) {
        return false;
    }
    windowpos_to16(host, pos32, pos16);

    return below_stack(host, stack, pos16, sizeof(pos16), far_out);
}

/* NCCALCSIZE_PARAMS: three RECTs and its WINDOWPOS, copied below too. */
static bool calcsize_to16(W16Host *host, uint32_t flat, GuestRegs *stack, uint32_t *far_out)
{
    uint8_t params32[CALCSIZE32];
    uint8_t pos32[WINDOWPOS32];
    uint8_t params16[CALCSIZE16];
    uint8_t pos16[WINDOWPOS16];
    uint32_t pos_far = 0;

    if (!flat_get(host, flat, params32, sizeof(params32))) {
        return false;
    }
    if (get32(params32 + 48) != 0) {
        if (!flat_get(host, get32(params32 + 48), pos32, sizeof(pos32))) {
            return false;
        }
        windowpos_to16(host, pos32, pos16);
        if (!below_stack(host, stack, pos16, sizeof(pos16), &pos_far)) {
            return false;
        }
    }
    longs_to16(params32, params16, 12);
    put32(params16 + 24, pos_far);

    return below_stack(host, stack, params16, sizeof(params16), far_out);
}

/* WM_GETDLGCODE's MSG: hwnd, message, wParam cut, lParam, time, point. */
static bool msg_to16(W16Host *host, uint32_t flat, GuestRegs *stack, uint32_t *far_out)
{
    uint8_t msg32[MSG32];
    uint8_t msg16[MSG16];

    if (flat == 0) {
        *far_out = 0;
        return true;
    }
    if (!flat_get(host, flat, msg32, sizeof(msg32))) {
        return false;
    }
    put16(msg16 + 0, w16_window16(host, get32(msg32 + 0)));
    put16(msg16 + 2, get32(msg32 + 4));
    put16(msg16 + 4, get32(msg32 + 8));
    put32(msg16 + 6, get32(msg32 + 12));
    put32(msg16 + 10, get32(msg32 + 16));
    longs_to16(msg32 + 20, msg16 + 14, 2);

    return below_stack(host, stack, msg16, sizeof(msg16), far_out);
}

/* The owner-draw structures: their kinds, ids and data as words, their window and DC cut. */
static bool owner_to16(W16Host *host, uint32_t message, uint32_t flat, GuestRegs *stack,
                       uint32_t *far_out)
{
    uint8_t in[DRAWITEM32];
    uint8_t out[DRAWITEM16];
    uint32_t size16;

    switch (message) {
    case WM_DRAWITEM:
        if (!flat_get(host, flat, in, DRAWITEM32)) {
            return false;
        }
        for (uint32_t at = 0; at < 5U; at++) {
            put16(out + 2 * at, get32(in + 4 * at));
        }
        put16(out + 10, w16_window16(host, get32(in + 20)));
        put16(out + 12, w16_object16(host, W16HandleDc, get32(in + 24)));
        longs_to16(in + 28, out + 14, 4);
        put32(out + 22, get32(in + 44));
        size16 = DRAWITEM16;
        break;
    case WM_MEASUREITEM:
        if (!flat_get(host, flat, in, MEASURE32)) {
            return false;
        }
        for (uint32_t at = 0; at < 5U; at++) {
            put16(out + 2 * at, get32(in + 4 * at));
        }
        put32(out + 10, get32(in + 20));
        size16 = MEASURE16;
        break;
    case WM_DELETEITEM:
        if (!flat_get(host, flat, in, DELETE32)) {
            return false;
        }
        put16(out + 0, get32(in + 0));
        put16(out + 2, get32(in + 4));
        put16(out + 4, get32(in + 8));
        put16(out + 6, w16_window16(host, get32(in + 12)));
        put32(out + 8, get32(in + 16));
        size16 = DELETE16;
        break;
    default:
        if (!flat_get(host, flat, in, COMPARE32)) {
            return false;
        }
        put16(out + 0, get32(in + 0));
        put16(out + 2, get32(in + 4));
        put16(out + 4, w16_window16(host, get32(in + 8)));
        put16(out + 6, get32(in + 12));
        put32(out + 8, get32(in + 16));
        put16(out + 12, get32(in + 20));
        put32(out + 14, get32(in + 24));
        size16 = COMPARE16;
        break;
    }

    return below_stack(host, stack, out, size16, far_out);
}

/*
 * Win16's control messages are WM_USER+n; Win32 gives each class a range
 * of its own, in the same order (Wine maps them so too). A number past a
 * class's range is the program's own message and passes as it is.
 */
typedef struct
{
    uint32_t first16;
    uint32_t first32;
    uint32_t count;
} ControlRange;

static const ControlRange control_ranges[W16ControlKinds] = {
    [W16ControlButton] = {WM_USER, BM_GETCHECK, 5},
    [W16ControlEdit] = {WM_USER, EM_GETSEL, 0x23},
    [W16ControlListBox] = {WM_USER + 1U, LB_ADDSTRING, 0x23},
    [W16ControlListBoxData] = {WM_USER + 1U, LB_ADDSTRING, 0x23},
    [W16ControlComboBox] = {WM_USER, CB_GETEDITSEL, 0x19},
    [W16ControlComboBoxData] = {WM_USER, CB_GETEDITSEL, 0x19},
    [W16ControlStatic] = {WM_USER, STM_SETICON, 2},
};

/* The longest word array a control message's copy holds. */
#define CONTROL_SHORTS (W16_CONVERTED_BYTES / 4U)
/* The last of Win16's control messages, WM_USER+n: LB_FINDSTRINGEXACT's. */
#define CONTROL_LAST16 0x23U

/* A Win32 number some control's range holds, so asking the window's class is worth it. */
static bool in_control_range(uint32_t message)
{
    for (uint32_t control = W16ControlButton; control < W16ControlKinds; control++) {
        if (message >= control_ranges[control].first32 &&
            message - control_ranges[control].first32 < control_ranges[control].count) {
            return true;
        }
    }

    return false;
}

static w16_control_t control_of(W16Host *host, uint32_t hwnd)
{
    return host->os->control_of != NULL ? host->os->control_of(host->os_context, hwnd)
                                        : W16ControlNone;
}

/* The control that a message from 16-bit code is for: the one whose procedure it calls, else the
 * window it sends to. */
static w16_control_t control_called(W16Host *host, uint32_t hwnd)
{
    w16_control_t control = W16ControlNone;

    if (host->called_proc != 0 && host->os->control_with != NULL) {
        control = host->os->control_with(host->os_context, host->called_proc, hwnd);
    }

    return control != W16ControlNone ? control : control_of(host, hwnd);
}

/* A message whose lParam is a text: for a list of data, its item's data instead. */
static bool takes_text(uint32_t message32, w16_control_t control)
{
    bool data = control == W16ControlListBoxData || control == W16ControlComboBoxData;

    switch (message32) {
    case LB_ADDSTRING:
    case LB_INSERTSTRING:
    case LB_FINDSTRING:
    case LB_FINDSTRINGEXACT:
    case LB_SELECTSTRING:
    case CB_ADDSTRING:
    case CB_INSERTSTRING:
    case CB_FINDSTRING:
    case CB_FINDSTRINGEXACT:
    case CB_SELECTSTRING:
        return !data;
    case LB_DIR:
    case LB_ADDFILE:
    case CB_DIR:
    case EM_REPLACESEL:
        return true;
    default:
        return false;
    }
}

/* A message whose wParam is an index: -1 is the end, none, the edit part or the caret's line
 * (run.w16_minusone). */
static bool takes_index(uint32_t message32)
{
    switch (message32) {
    case LB_INSERTSTRING:
    case LB_DELETESTRING:
    case LB_SETCURSEL:
    case LB_GETSEL:
    case LB_GETTEXT:
    case LB_GETTEXTLEN:
    case LB_SELECTSTRING:
    case LB_FINDSTRING:
    case LB_SETTOPINDEX:
    case LB_GETITEMRECT:
    case LB_GETITEMDATA:
    case LB_SETITEMDATA:
    case LB_SETCARETINDEX:
    case LB_SETITEMHEIGHT:
    case LB_GETITEMHEIGHT:
    case LB_FINDSTRINGEXACT:
    case CB_DELETESTRING:
    case CB_GETLBTEXT:
    case CB_GETLBTEXTLEN:
    case CB_INSERTSTRING:
    case CB_FINDSTRING:
    case CB_SELECTSTRING:
    case CB_SETCURSEL:
    case CB_GETITEMDATA:
    case CB_SETITEMDATA:
    case CB_SETITEMHEIGHT:
    case CB_GETITEMHEIGHT:
    case CB_FINDSTRINGEXACT:
    case EM_LINEINDEX:
    case EM_LINELENGTH:
    case EM_GETLINE:
    case EM_LINEFROMCHAR:
        return true;
    default:
        return false;
    }
}

/* A 16-bit buffer of @p size bytes, for 32-bit code to write where it is; 0 for a bad one. */
static uint32_t flat_buffer(W16Host *host, uint32_t far, uint32_t size)
{
    void *buffer = far != 0 ? cpu_host_at(host->vm, (uint16_t) (far >> 16), far & WORD_MASK,
                                          size != 0 ? size : 1U, true)
                            : NULL;

    return buffer != NULL ? host->os->flat_address(host->os_context, buffer) : 0;
}

/* A control's message from 16-bit code as Win32's: its number, then what its parameters hold. */
static w16_message_t control_to32(W16Host *host, const W16Message *in, w16_control_t control,
                                  W16Converted *out)
{
    const ControlRange *range = &control_ranges[control];
    W16Message *message = &out->message;
    uint32_t number = low_word(in->message);
    uint32_t wparam = low_word(in->wparam);
    uint32_t lparam = in->lparam;
    uint8_t shorts[W16_CONVERTED_BYTES / 2U];

    if (number < range->first16 || number - range->first16 >= range->count) {
        return W16MessageConverted;
    }
    message->message = range->first32 + (number - range->first16);
    if (takes_index(message->message)) {
        message->wparam = index32(wparam);
    }
    if (takes_text(message->message, control)) {
        message->lparam = flat_text(host, lparam);
        return lparam == 0 || message->lparam != 0 ? W16MessageConverted : W16MessageUnbuilt;
    }
    switch (message->message) {
    case LB_GETTEXT:
    case CB_GETLBTEXT:
        /* A list of data's item is a DWORD; a text's room the program knows (LB_GETTEXTLEN). */
        message->lparam = flat_buffer(
            host, lparam,
            control == W16ControlListBoxData || control == W16ControlComboBoxData ? 4U : 1U);
        return message->lparam != 0 ? W16MessageConverted : W16MessageUnbuilt;
    case EM_GETLINE: {
        uint8_t room[2];

        if (!cpu_read(host->vm, (uint16_t) (lparam >> 16), lparam & WORD_MASK, room, 2)) {
            return W16MessageUnbuilt;
        }
        message->lparam = flat_buffer(host, lparam, get16(room) > 2U ? get16(room) : 2U);
        return message->lparam != 0 ? W16MessageConverted : W16MessageUnbuilt;
    }
    case EM_SETSEL:
        message->wparam = index32(low_word(lparam));
        message->lparam = index32(high_word(lparam));
        return W16MessageConverted;
    case EM_LINESCROLL:
        message->wparam = signed16(high_word(lparam));
        message->lparam = signed16(low_word(lparam));
        return W16MessageConverted;
    case LB_SETSEL:
        message->lparam = index32(low_word(lparam));
        return W16MessageConverted;
    case EM_SETRECT:
    case EM_SETRECTNP:
        if (!cpu_read(host->vm, (uint16_t) (lparam >> 16), lparam & WORD_MASK, shorts, RECT16)) {
            return W16MessageUnbuilt;
        }
        shorts_to32(shorts, out->buffer, 4);
        break;
    case EM_GETRECT:
    case LB_GETITEMRECT:
    case CB_GETDROPPEDCONTROLRECT:
        out->far16 = lparam;
        out->copy = W16CopyRect;
        break;
    case LB_SETTABSTOPS:
    case EM_SETTABSTOPS:
        if (wparam > CONTROL_SHORTS ||
            (wparam != 0 && !cpu_read(host->vm, (uint16_t) (lparam >> 16), lparam & WORD_MASK,
                                      shorts, 2U * wparam))) {
            return W16MessageUnbuilt;
        }
        if (wparam == 0) {
            return W16MessageConverted;
        }
        for (uint32_t at = 0; at < wparam; at++) {
            put32(out->buffer + 4U * at, signed16(get16(shorts + 2U * at)));
        }
        break;
    case LB_GETSELITEMS:
        if (wparam > CONTROL_SHORTS) {
            return W16MessageUnbuilt;
        }
        out->far16 = lparam;
        out->size = wparam;
        out->copy = W16CopyShorts;
        break;
    case STM_SETICON:
        message->wparam = w16_object32(host, W16HandleIcon, (uint16_t) wparam);
        return W16MessageConverted;
    case EM_SETWORDBREAKPROC:
    case EM_GETWORDBREAKPROC:
        return W16MessageUnbuilt;
    default:
        return W16MessageConverted;
    }
    message->lparam = host->os->flat_address(host->os_context, out->buffer);

    return W16MessageConverted;
}

/*
 * A row's text that 32-bit code asks a list for (COMDLG32 one of its boxes'
 * lists, which the program put a procedure of its own before): room for it
 * below the stack, as much as the list says that it takes, which the message
 * after this one asks. It goes back with the answer. A row that is data is
 * not built.
 */
static w16_message_t row_text_to16(W16Host *host, const W16Message *in, w16_control_t control,
                                   W16Converted *out, GuestRegs *stack)
{
    static const uint8_t empty[TEXT_ROOM] = {0};
    uint32_t length;

    if (given_as(host, in->lparam, &out->message.lparam)) {
        return W16MessageConverted;
    }
    if (control == W16ControlListBoxData || control == W16ControlComboBoxData) {
        return W16MessageUnbuilt;
    }
    length = host->os->send(host->os_context, in->hwnd, in->message + 1U, in->wparam, 0);
    if (length >= TEXT_ROOM) {
        return W16MessageUnbuilt;
    }
    out->size = length + 1U;
    if (!below_stack(host, stack, empty, out->size, &out->message.lparam)) {
        return W16MessageUnbuilt;
    }
    out->copy = W16CopyText;
    out->far16 = out->message.lparam;

    return W16MessageConverted;
}

/*
 * A control's message from 32-bit code to a 16-bit procedure: Win16's number;
 * a text copied below the stack; anything else that points is not built.
 */
static w16_message_t control_to16(W16Host *host, const W16Message *in, w16_control_t control,
                                  W16Converted *out, GuestRegs *stack)
{
    const ControlRange *range = &control_ranges[control];
    W16Message *message = &out->message;

    if (in->message < range->first32 || in->message - range->first32 >= range->count) {
        return W16MessageConverted;
    }
    message->message = range->first16 + (in->message - range->first32);
    if (takes_text(in->message, control)) {
        return text_below(host, stack, in->lparam, &message->lparam) ? W16MessageConverted
                                                                     : W16MessageUnbuilt;
    }
    switch (in->message) {
    case EM_SETSEL:
        message->wparam = 0;
        message->lparam = pack(low_word(in->wparam), low_word(in->lparam));
        return W16MessageConverted;
    case EM_LINESCROLL:
        message->wparam = 0;
        message->lparam = pack(low_word(in->lparam), low_word(in->wparam));
        return W16MessageConverted;
    case STM_SETICON:
        message->wparam = w16_object16(host, W16HandleIcon, in->wparam);
        return W16MessageConverted;
    case LB_GETTEXT:
    case CB_GETLBTEXT:
        return row_text_to16(host, in, control, out, stack);
    case EM_GETLINE:
    case EM_GETRECT:
    case EM_SETRECT:
    case EM_SETRECTNP:
    case LB_GETITEMRECT:
    case CB_GETDROPPEDCONTROLRECT:
    case LB_SETTABSTOPS:
    case EM_SETTABSTOPS:
    case LB_GETSELITEMS:
    case EM_SETWORDBREAKPROC:
    case EM_GETWORDBREAKPROC:
        return W16MessageUnbuilt;
    default:
        return W16MessageConverted;
    }
}

/*
 * The messages Windows 95 sends a 32-bit window only (PROVISIONAL: W1's
 * 16-bit creation had none), and the wheel's, whose turn a 16-bit wParam has
 * no room for (PROVISIONAL).
 */
static bool win16_lacks(uint32_t message)
{
    switch (message) {
    case WM_COPYDATA:
    case WM_CANCELJOURNAL:
    case WM_NOTIFY:
    case WM_INPUTLANGCHANGEREQUEST:
    case WM_INPUTLANGCHANGE:
    case WM_TCARD:
    case WM_HELP:
    case WM_USERCHANGED:
    case WM_NOTIFYFORMAT:
    case WM_CONTEXTMENU:
    case WM_STYLECHANGING:
    case WM_STYLECHANGED:
    case WM_DISPLAYCHANGE:
    case WM_GETICON:
    case WM_SETICON:
    case WM_MOUSEWHEEL:
    case WM_SIZING:
    case WM_CAPTURECHANGED:
    case WM_MOVING:
    case WM_POWERBROADCAST:
    case WM_DEVICECHANGE:
    case WM_ENTERSIZEMOVE:
    case WM_EXITSIZEMOVE:
    case WM_PRINT:
    case WM_PRINTCLIENT:
        return true;
    default:
        return (message >= WM_IME_STARTCOMPOSITION && message <= WM_IME_KEYLAST) ||
               (message >= WM_IME_SETCONTEXT && message <= WM_IME_KEYUP);
    }
}

/*
 * WM_CTLCOLOR's kind is the control's class to a 16-bit program: a check box
 * and a group box ask as any button, and an edit box that takes no typing as
 * any other, where a 32-bit program hears both ask as a static; and a combo
 * box asks as a list (run.w16_ctlcolor).
 */
static uint32_t color_kind(W16Host *host, const W16Message *in)
{
    switch (control_of(host, in->lparam)) {
    case W16ControlButton:
        return CTLCOLOR_BTN;
    case W16ControlEdit:
        return CTLCOLOR_EDIT;
    case W16ControlComboBox:
    case W16ControlComboBoxData:
        return CTLCOLOR_LISTBOX;
    default:
        return in->message - WM_CTLCOLORMSGBOX;
    }
}

/*
 * A combo box keeps what its own edit box and list ask it from a 16-bit
 * parent, where USER32's hands it on; what 16-bit code hands on itself
 * arrives (run.w16_ctlcolor).
 */
static bool asked_inside_combo(W16Host *host, const W16Message *in)
{
    return in->lparam != host->color_passed && host->os->combo_hands_on != NULL &&
           host->os->combo_hands_on(host->os_context, in->hwnd, in->lparam);
}

bool w16_message_same(const W16Message *a, const W16Message *b)
{
    return a->message == b->message && a->hwnd == b->hwnd && a->wparam == b->wparam &&
           a->lparam == b->lparam;
}

/* What 16-bit code is sending, when that is @p in (run.w16_subclass); else NULL. */
static W16Sending *sent_by_16(W16Host *host, const W16Message *in)
{
    W16Sending *at = host->sending;

    while (at != NULL && !w16_message_same(&at->message32, in)) {
        at = at->outer;
    }

    return at;
}

w16_message_t w16_message_to16(W16Host *host, const W16Message *in, W16Converted *out,
                               GuestRegs *stack)
{
    W16Message *message = &out->message;
    uint32_t wparam = in->wparam;
    uint32_t lparam = in->lparam;
    bool done = true;

    out->copy = W16CopyNone;
    out->flat32 = lparam;
    out->sent = sent_by_16(host, in);
    if (out->sent != NULL) {
        *message = out->sent->message16;
        return W16MessageConverted;
    }
    message->hwnd = w16_window16(host, in->hwnd);
    message->message = in->message;
    message->wparam = low_word(wparam);
    message->lparam = lparam;
    if (in->message >= WM_CTLCOLORMSGBOX && in->message <= WM_CTLCOLORSTATIC) {
        message->message = WM_CTLCOLOR;
        message->wparam = w16_object16(host, W16HandleDc, wparam);
        message->lparam = pack(w16_window16(host, lparam), color_kind(host, in));
        return asked_inside_combo(host, in) ? W16MessageLacking : W16MessageConverted;
    }
    if (in->message >= REGISTERED_FIRST && host->shown_structure != NULL) {
        message->lparam = host->shown_structure(host, lparam);
        return W16MessageConverted;
    }
    if (win16_lacks(in->message)) {
        return W16MessageLacking;
    }
    if (in_control_range(in->message)) {
        w16_control_t control = control_of(host, in->hwnd);

        if (control != W16ControlNone &&
            in->message - control_ranges[control].first32 < control_ranges[control].count) {
            return control_to16(host, in, control, out, stack);
        }
    }
    switch (in->message) {
    case WM_ACTIVATE:
    case WM_CHARTOITEM:
    case WM_VKEYTOITEM:
    case WM_COMMAND:
        message->lparam = pack(w16_window16(host, lparam), high_word(wparam));
        break;
    case WM_HSCROLL:
    case WM_VSCROLL:
        message->lparam = pack(high_word(wparam), w16_window16(host, lparam));
        break;
    case WM_MENUSELECT:
    case WM_MENUCHAR:
        message->lparam = pack(high_word(wparam), w16_object16(host, W16HandleMenu, lparam));
        break;
    case WM_PARENTNOTIFY:
        if (low_word(wparam) == PARENT_CREATE || low_word(wparam) == PARENT_DESTROY) {
            message->lparam = pack(w16_window16(host, lparam), high_word(wparam));
        }
        break;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_SETCURSOR:
    case WM_MOUSEACTIVATE:
        message->wparam = w16_window16(host, wparam);
        break;
    case WM_NEXTDLGCTL:
        if (low_word(lparam) != 0) {
            message->wparam = w16_window16(host, wparam);
        }
        break;
    /* A window painted into another DC than its own BeginPaint's has that one in WM_PAINT. */
    case WM_PAINT:
    case WM_ERASEBKGND:
    case WM_ICONERASEBKGND:
        message->wparam = w16_object16(host, W16HandleDc, wparam);
        break;
    case WM_INITMENU:
    case WM_INITMENUPOPUP:
        message->wparam = w16_object16(host, W16HandleMenu, wparam);
        break;
    case WM_NCCREATE:
    case WM_CREATE:
        done = create_to16(host, lparam, stack, &message->lparam);
        break;
    case WM_GETMINMAXINFO:
        done = longs_below(host, stack, lparam, 10, &message->lparam);
        out->copy = W16CopyMinMax;
        break;
    case WM_NCCALCSIZE:
        if (wparam != 0) {
            done = calcsize_to16(host, lparam, stack, &message->lparam);
            out->copy = W16CopyCalcSize;
        } else {
            done = longs_below(host, stack, lparam, 4, &message->lparam);
            out->copy = W16CopyRect;
        }
        break;
    case WM_WINDOWPOSCHANGING:
    case WM_WINDOWPOSCHANGED:
        done = windowpos_below(host, stack, lparam, &message->lparam);
        out->copy = in->message == WM_WINDOWPOSCHANGING ? W16CopyWindowPos : W16CopyNone;
        break;
    case WM_MDICREATE:
        done = mdi_to16(host, lparam, stack, &message->lparam);
        break;
    case WM_MDIDESTROY:
    case WM_MDIRESTORE:
    case WM_MDINEXT:
    case WM_MDIMAXIMIZE:
        message->wparam = w16_window16(host, wparam);
        break;
    case WM_MDIACTIVATE:
        if (in->hwnd == wparam || in->hwnd == lparam) {
            /* A child is told whether it is the one, then which comes and which goes. */
            message->wparam = in->hwnd == lparam ? 1U : 0U;
            message->lparam = pack(w16_window16(host, lparam), w16_window16(host, wparam));
        } else {
            message->wparam = w16_window16(host, wparam);
        }
        break;
    case WM_MDIGETACTIVE:
        message->lparam = 0;
        break;
    case WM_MDIREFRESHMENU:
        message->message = WM_MDISETMENU;
        message->wparam = 1;
        message->lparam = 0;
        break;
    case WM_MDISETMENU:
        message->wparam = 0;
        message->lparam = pack(w16_object16(host, W16HandleMenu, wparam),
                               w16_object16(host, W16HandleMenu, lparam));
        break;
    case WM_CHANGECBCHAIN:
        message->wparam = w16_window16(host, wparam);
        message->lparam = w16_window16(host, lparam);
        break;
    case WM_SETTEXT:
    case WM_WININICHANGE:
    case WM_DEVMODECHANGE:
        done = text_below(host, stack, lparam, &message->lparam);
        break;
    case WM_GETTEXT: {
        static const uint8_t empty[TEXT_ROOM] = {0};

        if (given_as(host, lparam, &message->lparam)) {
            break;
        }
        out->size = wparam < TEXT_ROOM ? wparam : TEXT_ROOM;
        message->wparam = out->size;
        done = below_stack(host, stack, empty, out->size, &message->lparam);
        out->copy = W16CopyText;
        break;
    }
    case WM_GETDLGCODE:
        done = msg_to16(host, lparam, stack, &message->lparam);
        break;
    case WM_DRAWITEM:
    case WM_MEASUREITEM:
    case WM_DELETEITEM:
    case WM_COMPAREITEM:
        done = owner_to16(host, in->message, lparam, stack, &message->lparam);
        out->copy = in->message == WM_MEASUREITEM ? W16CopyMeasure : W16CopyNone;
        break;
    default:
        break;
    }
    out->far16 = message->lparam;

    return done ? W16MessageConverted : W16MessageUnbuilt;
}

/* A word of an item's number: FFFFh, no item, is -1. */
static uint32_t item_to32(uint32_t number)
{
    return (uint32_t) (int32_t) (int16_t) number;
}

/*
 * The owner-draw structures that 16-bit code hands on, to the procedure under
 * its own or to the default one, as Win32's in @p out's buffer.
 */
static bool owner_to32(W16Host *host, uint32_t message, uint32_t far, W16Converted *out)
{
    static const uint32_t sizes[] = {DRAWITEM16, MEASURE16, DELETE16};
    uint32_t size = message == WM_COMPAREITEM ? COMPARE16 : sizes[message - WM_DRAWITEM];
    uint8_t in[DRAWITEM16];
    uint8_t *to = out->buffer;

    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & WORD_MASK, in, size)) {
        return false;
    }
    put32(to + 0, get16(in + 0));
    put32(to + 4, get16(in + 2));
    switch (message) {
    case WM_DRAWITEM:
        put32(to + 8, item_to32(get16(in + 4)));
        put32(to + 12, get16(in + 6));
        put32(to + 16, get16(in + 8));
        put32(to + 20, w16_window32(host, (uint16_t) get16(in + 10)));
        put32(to + 24, w16_object32(host, W16HandleDc, (uint16_t) get16(in + 12)));
        shorts_to32(in + 14, to + 28, 4);
        put32(to + 44, get32(in + 22));
        break;
    case WM_MEASUREITEM:
        put32(to + 8, item_to32(get16(in + 4)));
        put32(to + 12, get16(in + 6));
        put32(to + 16, get16(in + 8));
        put32(to + 20, get32(in + 10));
        out->copy = W16CopyMeasure;
        break;
    case WM_DELETEITEM:
        put32(to + 8, item_to32(get16(in + 4)));
        put32(to + 12, w16_window32(host, (uint16_t) get16(in + 6)));
        put32(to + 16, get32(in + 8));
        break;
    default:
        put32(to + 8, w16_window32(host, (uint16_t) get16(in + 4)));
        put32(to + 12, item_to32(get16(in + 6)));
        put32(to + 16, get32(in + 8));
        put32(to + 20, item_to32(get16(in + 12)));
        put32(to + 24, get32(in + 14));
        break;
    }

    return true;
}

/* WM_GETDLGCODE's MSG, handed on by 16-bit code. */
static bool dialog_message_to32(W16Host *host, uint32_t far, W16Converted *out)
{
    uint8_t in[MSG16];

    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & WORD_MASK, in, sizeof(in))) {
        return false;
    }
    put32(out->buffer + 0, w16_window32(host, (uint16_t) get16(in + 0)));
    put32(out->buffer + 4, get16(in + 2));
    put32(out->buffer + 8, get16(in + 4));
    put32(out->buffer + 12, get32(in + 6));
    put32(out->buffer + 16, get32(in + 10));
    shorts_to32(in + 14, out->buffer + 20, 2);

    return true;
}

w16_message_t w16_message_for(W16Host *host, uint32_t proc32, const W16Message *in,
                              W16Converted *out)
{
    w16_message_t how;

    host->called_proc = proc32;
    how = w16_message_to32(host, in, out);
    host->called_proc = 0;

    return how;
}

w16_message_t w16_message_to32(W16Host *host, const W16Message *in, W16Converted *out)
{
    W16Message *message = &out->message;
    uint32_t wparam = low_word(in->wparam);
    uint32_t lparam = in->lparam;
    uint8_t shorts[CALCSIZE16];
    bool done = true;
    bool buffered = false;

    out->copy = W16CopyNone;
    out->far16 = lparam;
    message->hwnd = w16_window32(host, (uint16_t) in->hwnd);
    message->message = low_word(in->message);
    message->wparam = wparam;
    message->lparam = lparam;
    out->size = 0;
    if (message->message >= WM_USER && message->message <= WM_USER + CONTROL_LAST16) {
        w16_control_t control = control_called(host, message->hwnd);

        if (control != W16ControlNone) {
            return control_to32(host, in, control, out);
        }
    }
    switch (message->message) {
    case WM_CTLCOLOR:
        if (high_word(lparam) > WM_CTLCOLORSTATIC - WM_CTLCOLORMSGBOX) {
            return W16MessageUnbuilt;
        }
        message->message = WM_CTLCOLORMSGBOX + high_word(lparam);
        message->wparam = w16_object32(host, W16HandleDc, (uint16_t) wparam);
        message->lparam = w16_window32(host, (uint16_t) lparam);
        break;
    case WM_ACTIVATE:
    case WM_CHARTOITEM:
    case WM_VKEYTOITEM:
    case WM_COMMAND:
        message->wparam = pack(wparam, high_word(lparam));
        message->lparam = w16_window32(host, (uint16_t) lparam);
        break;
    case WM_HSCROLL:
    case WM_VSCROLL:
        message->wparam = pack(wparam, low_word(lparam));
        message->lparam = w16_window32(host, (uint16_t) high_word(lparam));
        break;
    case WM_MENUSELECT:
    case WM_MENUCHAR:
        message->wparam = pack(wparam, low_word(lparam));
        message->lparam = w16_object32(host, W16HandleMenu, (uint16_t) high_word(lparam));
        break;
    case WM_PARENTNOTIFY:
        if (wparam == PARENT_CREATE || wparam == PARENT_DESTROY) {
            message->wparam = pack(wparam, high_word(lparam));
            message->lparam = w16_window32(host, (uint16_t) lparam);
        }
        break;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_SETCURSOR:
    case WM_MOUSEACTIVATE:
        message->wparam = w16_window32(host, (uint16_t) wparam);
        break;
    case WM_NEXTDLGCTL:
        if (low_word(lparam) != 0) {
            message->wparam = w16_window32(host, (uint16_t) wparam);
        }
        break;
    case WM_PAINT:
    case WM_ERASEBKGND:
    case WM_ICONERASEBKGND:
        message->wparam = w16_object32(host, W16HandleDc, (uint16_t) wparam);
        break;
    case WM_INITMENU:
    case WM_INITMENUPOPUP:
        message->wparam = w16_object32(host, W16HandleMenu, (uint16_t) wparam);
        break;
    case WM_NCCREATE:
    case WM_CREATE:
        done = create_to32(host, lparam, out);
        break;
    case WM_GETMINMAXINFO:
        done = cpu_read(host->vm, (uint16_t) (lparam >> 16), lparam & WORD_MASK, shorts, MINMAX16);
        shorts_to32(shorts, out->buffer, 10);
        out->copy = W16CopyMinMax;
        break;
    case WM_NCCALCSIZE:
        if (wparam != 0) {
            uint8_t pos16[WINDOWPOS16];
            uint32_t pos_far;

            done = cpu_read(host->vm, (uint16_t) (lparam >> 16), lparam & WORD_MASK, shorts,
                            CALCSIZE16);
            shorts_to32(shorts, out->buffer, 12);
            pos_far = get32(shorts + 24);
            put32(out->buffer + 48, 0);
            if (done && pos_far != 0 &&
                cpu_read(host->vm, (uint16_t) (pos_far >> 16), pos_far & WORD_MASK, pos16,
                         sizeof(pos16))) {
                windowpos_to32(host, pos16, out->buffer + CALCSIZE32);
                put32(out->buffer + 48,
                      host->os->flat_address(host->os_context, out->buffer + CALCSIZE32));
            }
            out->copy = W16CopyCalcSize;
        } else {
            done =
                cpu_read(host->vm, (uint16_t) (lparam >> 16), lparam & WORD_MASK, shorts, RECT16);
            shorts_to32(shorts, out->buffer, 4);
            out->copy = W16CopyRect;
        }
        break;
    case WM_WINDOWPOSCHANGING:
    case WM_WINDOWPOSCHANGED:
        done =
            cpu_read(host->vm, (uint16_t) (lparam >> 16), lparam & WORD_MASK, shorts, WINDOWPOS16);
        windowpos_to32(host, shorts, out->buffer);
        out->copy = message->message == WM_WINDOWPOSCHANGING ? W16CopyWindowPos : W16CopyNone;
        break;
    case WM_MDICREATE:
        done = mdi_to32(host, lparam, out);
        break;
    case WM_MDIDESTROY:
    case WM_MDIRESTORE:
    case WM_MDINEXT:
    case WM_MDIMAXIMIZE:
        message->wparam = w16_window32(host, (uint16_t) wparam);
        break;
    case WM_MDIACTIVATE:
        if (lparam != 0) {
            message->wparam = w16_window32(host, (uint16_t) high_word(lparam));
            message->lparam = w16_window32(host, (uint16_t) lparam);
        } else {
            message->wparam = w16_window32(host, (uint16_t) wparam);
        }
        break;
    case WM_MDIGETACTIVE:
        put32(out->buffer, 0);
        message->lparam = host->os->flat_address(host->os_context, out->buffer);
        break;
    case WM_MDISETMENU:
        message->message = wparam != 0 ? WM_MDIREFRESHMENU : WM_MDISETMENU;
        message->wparam = w16_object32(host, W16HandleMenu, (uint16_t) lparam);
        message->lparam = w16_object32(host, W16HandleMenu, (uint16_t) high_word(lparam));
        break;
    case WM_CHANGECBCHAIN:
        message->wparam = w16_window32(host, (uint16_t) wparam);
        message->lparam = w16_window32(host, (uint16_t) lparam);
        break;
    case WM_SETTEXT:
    case WM_WININICHANGE:
    case WM_DEVMODECHANGE:
        message->lparam = flat_text(host, lparam);
        return lparam == 0 || message->lparam != 0 ? W16MessageConverted : W16MessageUnbuilt;
    case WM_GETTEXT: {
        void *buffer = lparam != 0 ? cpu_host_at(host->vm, (uint16_t) (lparam >> 16),
                                                 lparam & WORD_MASK, wparam, true)
                                   : NULL;

        message->lparam = buffer != NULL ? host->os->flat_address(host->os_context, buffer) : 0;
        return message->lparam != 0 || wparam == 0 ? W16MessageConverted : W16MessageUnbuilt;
    }
    case WM_DRAWITEM:
    case WM_MEASUREITEM:
    case WM_DELETEITEM:
    case WM_COMPAREITEM:
        done = owner_to32(host, message->message, lparam, out);
        buffered = true;
        break;
    case WM_GETDLGCODE:
        buffered = lparam != 0;
        done = !buffered || dialog_message_to32(host, lparam, out);
        break;
    default:
        return W16MessageConverted;
    }
    if (!done) {
        return W16MessageUnbuilt;
    }
    if (buffered || out->copy != W16CopyNone || message->message == WM_WINDOWPOSCHANGED ||
        message->message == WM_NCCREATE || message->message == WM_CREATE) {
        message->lparam = host->os->flat_address(host->os_context, out->buffer);
    }

    return W16MessageConverted;
}

typedef enum
{
    AnswerLong,
    AnswerWord,
    AnswerSigned,
    /* A place in a text, -1 for none. */
    AnswerIndex,
    AnswerBrush,
    AnswerIcon,
    AnswerWindow,
    AnswerMenu,
    /* A window in the low word, whether it is maximized in the high one. */
    AnswerActive
} answer_t;

/* What a message's answer is: Win16 answers most in AX alone. */
static answer_t answer_of(uint32_t message)
{
    if (message >= WM_CTLCOLORMSGBOX && message <= WM_CTLCOLORSTATIC) {
        return AnswerBrush;
    }
    if (message == STM_SETICON || message == STM_GETICON) {
        return AnswerIcon;
    }
    /* An item's data is the program's, a far pointer more often than not. */
    if (message == LB_GETITEMDATA || message == CB_GETITEMDATA) {
        return AnswerLong;
    }
    if (message == EM_LINEINDEX) {
        return AnswerIndex;
    }
    /* A control's answers are ints, -1 for an error, but for the two selections' packed pair. */
    if ((message > EM_GETSEL && message <= EM_GETPASSWORDCHAR) ||
        (message >= BM_GETCHECK && message <= BM_SETSTYLE) ||
        (message > CB_GETEDITSEL && message <= CB_FINDSTRINGEXACT) ||
        (message >= LB_ADDSTRING && message <= LB_FINDSTRINGEXACT)) {
        return AnswerSigned;
    }
    switch (message) {
    case WM_CTLCOLOR:
    case WM_GETFONT:
        return AnswerBrush;
    case WM_QUERYDRAGICON:
        return AnswerIcon;
    case WM_MDICREATE:
        return AnswerWindow;
    case WM_MDISETMENU:
    case WM_MDIREFRESHMENU:
        return AnswerMenu;
    case WM_MDIGETACTIVE:
        return AnswerActive;
    case WM_CREATE:
    case WM_NCHITTEST:
    case WM_VKEYTOITEM:
    case WM_CHARTOITEM:
    case WM_COMPAREITEM:
        return AnswerSigned;
    case WM_NCCREATE:
    case WM_QUERYENDSESSION:
    case WM_QUERYOPEN:
    case WM_ERASEBKGND:
    case WM_ICONERASEBKGND:
    case WM_SETCURSOR:
    case WM_MOUSEACTIVATE:
    case WM_NCACTIVATE:
    case WM_GETDLGCODE:
    case WM_GETTEXT:
    case WM_GETTEXTLENGTH:
    case WM_NCCALCSIZE:
        return AnswerWord;
    default:
        return AnswerLong;
    }
}

/* What 16-bit code wrote into a copy, back where 32-bit code looks for it. */
static void copy_to32(W16Host *host, const W16Converted *converted, uint32_t answer16)
{
    uint32_t far = converted->far16;
    uint16_t selector = (uint16_t) (far >> 16);
    uint8_t shorts[CALCSIZE16];
    uint8_t longs[CALCSIZE32];
    uint32_t count = 0;

    switch (converted->copy) {
    case W16CopyMinMax:
        count = 10;
        break;
    case W16CopyRect:
        count = 4;
        break;
    case W16CopyCalcSize:
        count = 12;
        break;
    case W16CopyWindowPos:
        if (cpu_read(host->vm, selector, far & WORD_MASK, shorts, WINDOWPOS16)) {
            windowpos_to32(host, shorts, longs);
            (void) flat_put(host, converted->flat32, longs, WINDOWPOS32);
        }
        return;
    case W16CopyMeasure:
        if (cpu_read(host->vm, selector, (far + 6U) & WORD_MASK, shorts, 4)) {
            shorts_to32(shorts, longs, 2);
            (void) flat_put(host, converted->flat32 + 12U, longs, 8);
        }
        return;
    case W16CopyText: {
        char text[TEXT_ROOM];
        uint32_t length = low_word(answer16);

        if (converted->size == 0) {
            return;
        }
        if (length >= converted->size) {
            length = converted->size - 1U;
        }

        if (cpu_read(host->vm, selector, far & WORD_MASK, text, length)) {
            text[length] = '\0';
            (void) flat_put(host, converted->flat32, text, length + 1U);
        }
        return;
    }
    case W16CopyNone:
    default:
        return;
    }
    if (cpu_read(host->vm, selector, far & WORD_MASK, shorts, 2U * count)) {
        shorts_to32(shorts, longs, count);
        (void) flat_put(host, converted->flat32, longs, 4U * count);
    }
}

/* What 32-bit code wrote into a 16-bit structure's copy, back into the structure. */
static void copy_to16(W16Host *host, const W16Converted *converted, uint32_t answer32)
{
    uint32_t far = converted->far16;
    uint8_t shorts[W16_CONVERTED_BYTES / 2U];
    uint32_t count = 0;

    switch (converted->copy) {
    case W16CopyMinMax:
        count = 10;
        break;
    case W16CopyRect:
        count = 4;
        break;
    case W16CopyCalcSize:
        count = 12;
        break;
    case W16CopyWindowPos:
        windowpos_to16(host, converted->buffer, shorts);
        (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & WORD_MASK, shorts, WINDOWPOS16);
        return;
    case W16CopyShorts:
        /* As many as were answered: none for LB_ERR. */
        count = answer32 <= converted->size ? answer32 : 0;
        break;
    case W16CopyMeasure:
        /* The width and the height alone, after the item's kind, id and number. */
        longs_to16(converted->buffer + 12, shorts, 2);
        (void) cpu_write(host->vm, (uint16_t) (far >> 16), (far & WORD_MASK) + 6U, shorts, 4);
        return;
    default:
        return;
    }
    longs_to16(converted->buffer, shorts, count);
    (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & WORD_MASK, shorts, 2U * count);
}

uint32_t w16_answer_to32(W16Host *host, const W16Message *message32, uint32_t answer16,
                         const W16Converted *converted)
{
    if (converted != NULL) {
        copy_to32(host, converted, answer16);
    }
    switch (answer_of(message32->message)) {
    case AnswerWord:
    case AnswerBrush:
        return low_word(answer16);
    case AnswerSigned:
        return (uint32_t) (int32_t) (int16_t) low_word(answer16);
    case AnswerIndex:
        return index32(answer16);
    case AnswerIcon:
        return w16_object32(host, W16HandleIcon, (uint16_t) answer16);
    case AnswerWindow:
        return w16_window32(host, (uint16_t) answer16);
    case AnswerMenu:
        return w16_object32(host, W16HandleMenu, (uint16_t) answer16);
    case AnswerActive: {
        uint8_t maximized[4];

        put32(maximized, high_word(answer16) != 0 ? 1U : 0U);
        (void) flat_put(host, message32->lparam, maximized, sizeof(maximized));
        return w16_window32(host, (uint16_t) answer16);
    }
    case AnswerLong:
    default:
        return answer16;
    }
}

uint32_t w16_answer_to16(W16Host *host, const W16Message *message16, uint32_t answer32,
                         const W16Converted *converted)
{
    if (converted != NULL) {
        copy_to16(host, converted, answer32);
    }
    switch (answer_of(converted != NULL ? converted->message.message : message16->message)) {
    case AnswerIcon:
        return w16_object16(host, W16HandleIcon, answer32);
    case AnswerWindow:
        return w16_window16(host, answer32);
    case AnswerMenu:
        return w16_object16(host, W16HandleMenu, answer32);
    case AnswerActive:
        return pack(w16_window16(host, answer32),
                    converted != NULL && get32(converted->buffer) != 0 ? 1U : 0U);
    case AnswerWord:
    case AnswerBrush:
        return answer32 & WORD_MASK;
    case AnswerLong:
    case AnswerSigned:
    case AnswerIndex:
    default:
        return answer32;
    }
}

void w16_message_name(uint32_t message16, char *out, uint32_t size)
{
    static const char digits[] = "0123456789ABCDEF";
    static const char prefix[] = "USER!MSG_";
    uint32_t at = 0;

    for (uint32_t i = 0; prefix[i] != '\0' && at + 1U < size; i++) {
        out[at++] = prefix[i];
    }
    for (int32_t shift = 12; shift >= 0 && at + 1U < size; shift -= 4) {
        out[at++] = digits[(message16 >> (uint32_t) shift) & 0xFU];
    }
    if (size != 0) {
        out[at] = '\0';
    }
}

bool w16_client_to32(W16Host *host, uint32_t far, uint8_t *out)
{
    uint8_t client16[W16_CLIENT_CREATE_BYTES / 2U];

    if (far == 0 ||
        !cpu_read(host->vm, (uint16_t) (far >> 16), far & WORD_MASK, client16, sizeof(client16))) {
        return false;
    }
    put32(out + 0, w16_object32(host, W16HandleMenu, (uint16_t) get16(client16 + 0)));
    put32(out + 4, get16(client16 + 2));

    return true;
}

#define WM_TIMER 0x0113U

bool w16_queue_to16(W16Host *host, const W16QueueMessage *in, uint8_t *out)
{
    W16Converted converted;
    w16_message_t how = w16_message_to16(host, &in->message, &converted, NULL);
    W16Message message = converted.message;

    if (how == W16MessageLacking) {
        return false;
    }
    if (how == W16MessageUnbuilt) {
        message = in->message;
        message.hwnd = w16_window16(host, in->message.hwnd);
    }
    if (in->message.message == WM_TIMER && in->message.lparam != 0) {
        message.lparam = w16_proc16(host, in->message.lparam);
    }
    put16(out + 0, message.hwnd);
    put16(out + 2, message.message);
    put16(out + 4, message.wparam);
    put32(out + 6, message.lparam);
    put32(out + 10, in->time);
    put16(out + 14, (uint32_t) in->x);
    put16(out + 16, (uint32_t) in->y);

    return true;
}

bool w16_queue_to32(W16Host *host, const uint8_t *in, W16QueueMessage *out)
{
    const W16Message message16 = {get16(in + 0), get16(in + 2), get16(in + 4), get32(in + 6)};
    W16Converted converted;

    if (w16_message_to32(host, &message16, &converted) != W16MessageConverted) {
        return false;
    }
    out->message = converted.message;
    if (message16.message == WM_TIMER && message16.lparam != 0) {
        out->message.lparam = w16_proc32(host, message16.lparam, W16ProcTimer);
    }
    out->time = get32(in + 10);
    out->x = (int32_t) signed16(get16(in + 14));
    out->y = (int32_t) signed16(get16(in + 16));

    return true;
}

bool w16_filtered_to16(W16Host *host, uint32_t flat, GuestRegs *stack, uint32_t *far_out)
{
    uint8_t msg32[MSG32];
    uint8_t msg16[MSG16];
    W16QueueMessage queued;

    if (!flat_get(host, flat, msg32, sizeof(msg32))) {
        return false;
    }
    queued.message.hwnd = get32(msg32 + 0);
    queued.message.message = get32(msg32 + 4);
    queued.message.wparam = get32(msg32 + 8);
    queued.message.lparam = get32(msg32 + 12);
    queued.time = get32(msg32 + 16);
    queued.x = (int32_t) get32(msg32 + 20);
    queued.y = (int32_t) get32(msg32 + 24);

    return w16_queue_to16(host, &queued, msg16) &&
           below_stack(host, stack, msg16, sizeof(msg16), far_out);
}

bool w16_filtered_back(W16Host *host, uint32_t far, uint32_t flat)
{
    uint8_t msg16[MSG16];
    uint8_t msg32[MSG32];
    W16QueueMessage changed;

    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & WORD_MASK, msg16, sizeof(msg16)) ||
        !w16_queue_to32(host, msg16, &changed)) {
        return false;
    }
    put32(msg32 + 0, changed.message.hwnd);
    put32(msg32 + 4, changed.message.message);
    put32(msg32 + 8, changed.message.wparam);
    put32(msg32 + 12, changed.message.lparam);
    put32(msg32 + 16, changed.time);
    put32(msg32 + 20, (uint32_t) changed.x);
    put32(msg32 + 24, (uint32_t) changed.y);

    return flat_put(host, flat, msg32, sizeof(msg32));
}

bool w16_sent_to16(W16Host *host, const W16Message *message16, GuestRegs *stack, uint32_t *far_out)
{
    uint8_t sent[CWP16];

    put32(sent + 0, message16->lparam);
    put16(sent + 4, message16->wparam);
    put16(sent + 6, message16->message);
    put16(sent + 8, message16->hwnd);

    return below_stack(host, stack, sent, sizeof(sent), far_out);
}

void w16_sent_back(W16Host *host, uint32_t far, W16Message *message16)
{
    uint8_t sent[CWP16];

    if (cpu_read(host->vm, (uint16_t) (far >> 16), far & WORD_MASK, sent, sizeof(sent))) {
        message16->lparam = get32(sent + 0);
        message16->wparam = get16(sent + 4);
        message16->message = get16(sent + 6);
        message16->hwnd = get16(sent + 8);
    }
}

/* A CBT hook's codes, by what their parameters carry. */
#define HCBT_MOVESIZE 0U
#define HCBT_MINMAX 1U
#define HCBT_CREATEWND 3U
#define HCBT_DESTROYWND 4U
#define HCBT_ACTIVATE 5U
#define HCBT_CLICKSKIPPED 6U
#define HCBT_SETFOCUS 9U

bool w16_training_to16(W16Host *host, uint32_t code, uint32_t wparam, uint32_t lparam,
                       GuestRegs *stack, uint16_t *wparam_out, uint32_t *lparam_out)
{
    uint8_t in[CBT_CREATE32];
    uint8_t out[CBT_CREATE16];
    uint32_t create = 0;

    *wparam_out = (uint16_t) wparam;
    *lparam_out = lparam;
    switch (code) {
    case HCBT_MOVESIZE:
        *wparam_out = w16_window16(host, wparam);
        return longs_below(host, stack, lparam, 4, lparam_out);
    case HCBT_MINMAX:
    case HCBT_DESTROYWND:
        *wparam_out = w16_window16(host, wparam);
        return true;
    case HCBT_CREATEWND:
        *wparam_out = w16_window16(host, wparam);
        if (!flat_get(host, lparam, in, CBT_CREATE32) ||
            !create_to16(host, get32(in + 0), stack, &create)) {
            return false;
        }
        put32(out + 0, create);
        put16(out + 4, after16(host, get32(in + 4)));
        return below_stack(host, stack, out, CBT_CREATE16, lparam_out);
    case HCBT_ACTIVATE:
        *wparam_out = w16_window16(host, wparam);
        if (!flat_get(host, lparam, in, CBT_ACTIVATE32)) {
            return false;
        }
        put16(out + 0, get32(in + 0));
        put16(out + 2, w16_window16(host, get32(in + 4)));
        return below_stack(host, stack, out, CBT_ACTIVATE16, lparam_out);
    case HCBT_SETFOCUS:
        *wparam_out = w16_window16(host, wparam);
        *lparam_out = w16_window16(host, lparam);
        return true;
    case HCBT_CLICKSKIPPED:
        /* USER32 tells of no click yet (STAND-IN): its MOUSEHOOKSTRUCT has no copy here. */
        return false;
    default:
        return true;
    }
}
