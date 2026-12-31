/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Messages between widths (ADR-282), as W1 measured Windows 95 converting
 * them (Q101MS16, Q101MS32). A message is four values either way; 16-bit
 * code's keeps words where Win16 has them.
 * - wParam is cut to its low word going to 16-bit code, and zero-extended
 *   coming from it; lParam passes whole.
 * - Where Win16 packs into lParam what Win32 packs into wParam (WM_ACTIVATE,
 *   WM_COMMAND, WM_HSCROLL, WM_VSCROLL, WM_MENUSELECT, WM_MENUCHAR,
 *   WM_PARENTNOTIFY, WM_CHARTOITEM, WM_VKEYTOITEM), the halves move.
 * - Win32's seven WM_CTLCOLOR messages are Win16's one, its type in
 *   lParam's high word.
 * - Windows, DCs and menus in a message's parameters are cut and widened
 *   through the handle tables.
 * - A message Win16 lacks never reaches 16-bit code; one whose conversion
 *   is not built is said so, and the caller decides.
 * - An answer is a LONG, a word, a signed word or a handle, by its message.
 */

#ifndef _W16HOST_W16_MSG_H_
#define _W16HOST_W16_MSG_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    uint32_t hwnd;
    uint32_t message;
    uint32_t wparam;
    uint32_t lparam;
} W16Message;

typedef enum
{
    /* The other width's message is the conversion's. */
    W16MessageConverted,
    /* The other width has no such message. */
    W16MessageLacking,
    /* A message whose conversion is not built. */
    W16MessageUnbuilt
} w16_message_t;

/* A message of a queue, either width: its four values, its time and where the pointer was. */
typedef struct
{
    W16Message message;
    uint32_t time;
    int32_t x;
    int32_t y;
} W16QueueMessage;

/* MSG16: hwnd, message, wParam (words), lParam, time (longs), the point (words). */
#define W16_MSG16_BYTES 18U

/* CLIENTCREATESTRUCT as USER32 reads it: the Window menu, the first child's number. */
#define W16_CLIENT_CREATE_BYTES 8U

/* "USER!MSG_xxxx" and its NUL. */
#define W16_MESSAGE_NAME_SIZE 16U

/* What a message's conversion copies back once it is answered. */
typedef enum
{
    W16CopyNone,
    W16CopyMinMax,
    W16CopyRect,
    W16CopyCalcSize,
    W16CopyWindowPos,
    W16CopyText,
    W16CopyMeasure,
    /* A word array a control wrote: size of them, widened into the copy. */
    W16CopyShorts
} w16_copy_t;

/* A 16-bit structure's 32-bit copy: the largest, NCCALCSIZE_PARAMS and its WINDOWPOS. */
#define W16_CONVERTED_BYTES 96U

typedef struct W16Sending W16Sending;

/* A conversion: the message converted, and what its answer needs. */
typedef struct
{
    W16Message message;
    /* The message 16-bit code is sending, when it is the one that was converted back; or NULL. */
    W16Sending *sent;
    /* What goes back after the call, between the 16-bit copy and the 32-bit one. */
    w16_copy_t copy;
    uint32_t far16;
    uint32_t flat32;
    uint32_t size;
    /* A 16-bit structure's 32-bit copy, which the converted lParam points at. */
    uint8_t buffer[W16_CONVERTED_BYTES];
} W16Converted;

#ifdef __cplusplus
}
#endif

#endif
