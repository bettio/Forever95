/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The keys typed into the window are the console's input. Each WM_KEYDOWN
 * and WM_KEYUP the window retrieves is handed to the kernel, which makes the
 * console's input records of it as Windows 95 did, through a call of its own
 * (ADR-171): the one thing this program asks for that no Windows export
 * gives. The window's system keys stay its own, so that Alt+Space opens its
 * menu.
 *
 * While a DOS program runs in the console, its host takes the keys raw
 * (ADR-308): every press and release, system keys included, goes to it as a
 * whole record, with the scan code the keyboard sent, so that it can make of
 * them the bytes a PC's keyboard gives. Only Alt+Space, Alt+Enter and Print
 * Screen stay the window's, as Windows 95 keeps them from a DOS program; before
 * one of them, and when the window loses the focus, the program is told that
 * every key it holds down was let go.
 *
 * The pointer goes to the DOS host the same way, as MOUSE_EVENT records with
 * the cell under it (ADR-316): a move only when the cell changes, its buttons
 * kept by the window while one is down, and let go when the focus goes.
 */
#include "console_host.h"
#include "held_keys.h"
#include "view.h"

#define SYSCALL_CONSOLE_KEY 0xF00EUL
#define SYSCALL_CONSOLE_RAW_KEY 0xF02FUL

/* The console's input, which names the console to the kernel. */
static HANDLE console_input;

/* The pointer's cell and buttons as the DOS host was last given them. */
static int pointer_column = -1;
static int pointer_row = -1;
static DWORD pointer_buttons;

/* Whether a key has been typed at the window's ended DOS program, which is said once. */
static BOOL ended_told;

static BOOL hand_over(const MSG *message)
{
    unsigned long taken = SYSCALL_CONSOLE_KEY;
    HANDLE handle = console_input;
    const MSG *retrieved = message;

    __asm__ __volatile__("int $0x30"
                         : "+a"(taken), "+c"(handle), "+d"(retrieved)
                         :
                         : "memory");

    return taken != 0;
}

/* What the console's DOS host last told its window of its program, or 0 with no host. */
static DWORD host_word(void)
{
    unsigned long word = SYSCALL_CONSOLE_HOST;
    HANDLE handle = console_input;
    unsigned long none = 0;

    __asm__ __volatile__("int $0x30" : "+a"(word), "+c"(handle), "+d"(none) : : "memory");

    return word;
}

/* The record to the DOS host, or with none, whether one takes keys: whether it took it. */
static BOOL offer(const INPUT_RECORD *record)
{
    unsigned long taken = SYSCALL_CONSOLE_RAW_KEY;
    HANDLE handle = console_input;
    const INPUT_RECORD *given = record;

    __asm__ __volatile__("int $0x30"
                         : "+a"(taken), "+c"(handle), "+d"(given)
                         :
                         : "memory");

    return taken != 0;
}

static BOOL give_pointer(int column, int row, DWORD buttons, DWORD flags)
{
    INPUT_RECORD record;

    record.EventType = MOUSE_EVENT;
    record.Event.MouseEvent.dwMousePosition.X = (SHORT) column;
    record.Event.MouseEvent.dwMousePosition.Y = (SHORT) row;
    record.Event.MouseEvent.dwButtonState = buttons;
    record.Event.MouseEvent.dwControlKeyState = held_keys_state(FALSE);
    record.Event.MouseEvent.dwEventFlags = flags;
    pointer_column = column;
    pointer_row = row;
    pointer_buttons = buttons;

    return offer(&record);
}

/* Every key and button the DOS host holds down, let go. */
void keys_release(void)
{
    held_keys_release(offer);
    if (pointer_buttons != 0) {
        ReleaseCapture();
        (void) give_pointer(pointer_column, pointer_row, 0, 0);
    }
}

/* The cell @p value falls in, from @p origin, cells of @p size, the first or last outside. */
static int cell_of(int value, int origin, int size, int count)
{
    int cell = value < origin ? 0 : (value - origin) / size;

    return cell < count ? cell : count - 1;
}

BOOL keys_pointer(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    const ViewFace *face = fonts_face();
    int x = (SHORT) LOWORD(lparam);
    int y = (SHORT) HIWORD(lparam);
    int top = view_edge_top() + VIEW_EDGE;
    BOOL inside = x >= VIEW_TEXT_LEFT && x < VIEW_TEXT_LEFT + view_text_width() && y >= top &&
                  y < top + view_text_height();
    DWORD buttons = ((wparam & MK_LBUTTON) != 0 ? FROM_LEFT_1ST_BUTTON_PRESSED : 0) |
                    ((wparam & MK_RBUTTON) != 0 ? RIGHTMOST_BUTTON_PRESSED : 0);
    int column = cell_of(x, VIEW_TEXT_LEFT, face->width, render_columns());
    int row = cell_of(y, top, face->height, render_rows());

    if ((!inside && pointer_buttons == 0 && buttons == 0) || !offer(0)) {
        return FALSE;
    }
    if (message == WM_MOUSEMOVE && column == pointer_column && row == pointer_row &&
        buttons == pointer_buttons) {
        return TRUE;
    }
    if (buttons != 0 && pointer_buttons == 0) {
        SetCapture(window);
    } else if (buttons == 0 && pointer_buttons != 0) {
        ReleaseCapture();
    }
    (void) give_pointer(column, row, buttons, message == WM_MOUSEMOVE ? MOUSE_MOVED : 0);

    return TRUE;
}

/* The keys Windows 95 keeps for the window while a DOS program runs. */
static BOOL reserved(const MSG *message)
{
    BOOL alt = (message->lParam & (1L << 29)) != 0;

    return message->wParam == VK_SNAPSHOT ||
           (alt && (message->wParam == VK_SPACE || message->wParam == VK_RETURN));
}

typedef enum
{
    /* No DOS host takes keys: the console's own rules. */
    KeyNotRaw,
    /* The DOS host's, given or dropped. */
    KeyRawTaken,
    /* Kept for the window while a DOS host takes the rest. */
    KeyRawWindows
} raw_key_t;

static raw_key_t raw_key(const MSG *message)
{
    if (!offer(0)) {
        return KeyNotRaw;
    }
    if (reserved(message)) {
        keys_release();
        return KeyRawWindows;
    }
    held_keys_give(message, offer);

    return KeyRawTaken;
}

void keys_start(HANDLE input)
{
    console_input = input;
}

BOOL keys_take(const MSG *message)
{
    BOOL system = message->message == WM_SYSKEYDOWN || message->message == WM_SYSKEYUP;

    if (message->message != WM_KEYDOWN && message->message != WM_KEYUP && !system) {
        return FALSE;
    }
    switch (raw_key(message)) {
    case KeyRawTaken:
        return TRUE;
    case KeyRawWindows:
        return FALSE;
    case KeyNotRaw:
    default:
        break;
    }
    if (system) {
        return FALSE;
    }
    /*
     * A key typed at a DOS program that has ended is nobody's. Windows 95
     * says so at the window's first, whichever key it is, and never again
     * (D2: a letter, the space bar, Down and Esc each brought the box; a
     * click did not).
     */
    if (host_word() == CONSOLE_HOST_FINISHED) {
        if (message->message == WM_KEYDOWN && !ended_told) {
            ended_told = TRUE;
            boxes_tell_ended(message->hwnd);
        }
        return TRUE;
    }

    return hand_over(message);
}

/*
 * The window's close goes to the console's programs the same way, as the
 * control event of a close, which only those with a handler hear: the rest
 * run on, and the window with them, as Windows 95's did (Q65RISK). A DOS
 * program that takes no close command is asked about first, as Windows 95
 * asks, and the close goes on only at a Yes: its host then ends it (D2).
 */
BOOL keys_console_gone(void)
{
    return host_word() == CONSOLE_HOST_GONE;
}

void keys_close(HWND window)
{
    MSG message = {0};

    if (host_word() == CONSOLE_HOST_RUNNING && !boxes_ask_close(window)) {
        return;
    }
    message.hwnd = window;
    message.message = WM_CLOSE;
    (void) hand_over(&message);
}
