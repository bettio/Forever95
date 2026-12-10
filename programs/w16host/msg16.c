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
#define WM_QUERYENDSESSION 0x0011U
#define WM_QUERYOPEN 0x0013U
#define WM_GETTEXT 0x000DU
#define WM_GETTEXTLENGTH 0x000EU
#define WM_NCCALCSIZE 0x0083U

/* WM_PARENTNOTIFY's events that name a child, as against a press's point. */
#define PARENT_CREATE WM_CREATE
#define PARENT_DESTROY 0x0002U

#define WORD_MASK 0xFFFFU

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

/* The messages Windows 95 sends a 32-bit window only (PROVISIONAL: W1's 16-bit creation had none).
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

w16_message_t w16_message_to16(W16Host *host, const W16Message *in, W16Converted *out)
{
    W16Message *message = &out->message;
    uint32_t wparam = in->wparam;
    uint32_t lparam = in->lparam;

    message->hwnd = w16_window16(host, in->hwnd);
    message->message = in->message;
    message->wparam = low_word(wparam);
    message->lparam = lparam;
    if (in->message >= WM_CTLCOLORMSGBOX && in->message <= WM_CTLCOLORSTATIC) {
        message->message = WM_CTLCOLOR;
        message->wparam = w16_object16(host, W16HandleDc, wparam);
        message->lparam = pack(w16_window16(host, lparam), in->message - WM_CTLCOLORMSGBOX);
        return W16MessageConverted;
    }
    if (win16_lacks(in->message)) {
        return W16MessageLacking;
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
    case WM_ERASEBKGND:
    case WM_ICONERASEBKGND:
        message->wparam = w16_object16(host, W16HandleDc, wparam);
        break;
    case WM_INITMENU:
    case WM_INITMENUPOPUP:
        message->wparam = w16_object16(host, W16HandleMenu, wparam);
        break;
    default:
        break;
    }

    return W16MessageConverted;
}

w16_message_t w16_message_to32(W16Host *host, const W16Message *in, W16Converted *out)
{
    W16Message *message = &out->message;
    uint32_t wparam = low_word(in->wparam);
    uint32_t lparam = in->lparam;

    message->hwnd = w16_window32(host, (uint16_t) in->hwnd);
    message->message = low_word(in->message);
    message->wparam = wparam;
    message->lparam = lparam;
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
    case WM_ERASEBKGND:
    case WM_ICONERASEBKGND:
        message->wparam = w16_object32(host, W16HandleDc, (uint16_t) wparam);
        break;
    case WM_INITMENU:
    case WM_INITMENUPOPUP:
        message->wparam = w16_object32(host, W16HandleMenu, (uint16_t) wparam);
        break;
    default:
        break;
    }

    return W16MessageConverted;
}

typedef enum
{
    AnswerLong,
    AnswerWord,
    AnswerSigned,
    AnswerBrush,
    AnswerIcon
} answer_t;

/* What a message's answer is: Win16 answers most in AX alone. */
static answer_t answer_of(uint32_t message)
{
    if (message >= WM_CTLCOLORMSGBOX && message <= WM_CTLCOLORSTATIC) {
        return AnswerBrush;
    }
    switch (message) {
    case WM_CTLCOLOR:
    case WM_GETFONT:
        return AnswerBrush;
    case WM_QUERYDRAGICON:
        return AnswerIcon;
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

uint32_t w16_answer_to32(W16Host *host, const W16Message *message32, uint32_t answer16)
{
    switch (answer_of(message32->message)) {
    case AnswerWord:
    case AnswerBrush:
        return low_word(answer16);
    case AnswerSigned:
        return (uint32_t) (int32_t) (int16_t) low_word(answer16);
    case AnswerIcon:
        return w16_object32(host, W16HandleIcon, (uint16_t) answer16);
    case AnswerLong:
    default:
        return answer16;
    }
}

uint32_t w16_answer_to16(W16Host *host, const W16Message *message16, uint32_t answer32)
{
    switch (answer_of(message16->message)) {
    case AnswerIcon:
        return w16_object16(host, W16HandleIcon, answer32);
    case AnswerWord:
    case AnswerBrush:
        return answer32 & WORD_MASK;
    case AnswerLong:
    case AnswerSigned:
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
