/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_INPUT_H_
#define _GUI_INPUT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "input_event.h"
#include "user32_abi.h"

/*
 * SPI_SETMOUSE's setting, in the three words Windows 95 keeps it in: a move
 * of more counts than the first threshold goes twice as far, and at speed 2
 * one of more than the second as well goes four times as far. At speed 0
 * every move goes as far as its counts (Q112MOVE, Q112CNTS).
 */
typedef struct GuiPointerSpeed
{
    uint16_t thresholds[2];
    uint16_t speed;
} GuiPointerSpeed;

/* Windows 95's own setting, with none in its registry (Q31DLGX spi, Q112SETM start). */
#define GUI_POINTER_THRESHOLD 2U
#define GUI_POINTER_SPEED 1U

/* How many lines a notch of the wheel scrolls, with nothing kept (Windows NT 4.0's). */
#define GUI_WHEEL_LINES 3U

/*
 * The pointer as the window system follows it (ADR-083). Devices report
 * motion; the pointer is where that motion has taken it, from the middle of
 * the screen, kept on the screen, further for a quick move than its counts
 * say (ADR-630). Each of the three buttons makes its own messages (Q26RBTN).
 */
typedef struct GuiPointer
{
    int32_t x;
    int32_t y;
    GuiPointerSpeed speed;
    /* The MK_* bits of the buttons held down. */
    uint32_t keys;
    /* The MK_* bit of the button that last went down or up. */
    uint32_t button;
    /* Whether a move or a button has come, which is when the cursor appears. */
    bool seen;
} GuiPointer;

typedef enum
{
    GuiPointerNothing,
    GuiPointerMoved,
    GuiPointerPressed,
    GuiPointerReleased,
    GuiPointerTurned,
} gui_pointer_change_t;

/*
 * The system's queue of input (ADR-083, ADR-088). Each record is a move or a
 * button change where the pointer was when it happened, or a key; which window
 * it is for is decided only when a thread takes it, as Windows 95 decides it
 * at the head of its system queue, so a capture taken by one message holds for
 * the next (Q11CLICK, press_out), and a key goes where the focus is by then. A
 * move after a move replaces it, and a key pressed again while its press still
 * waits only counts one more repeat in it, keeping its first lParam otherwise
 * (Q13KEYS, repeat). A turn of the wheel after another replaces it too, both
 * turns added up, as in Windows NT 4.0 (PROVISIONAL). When the queue is full
 * the newest is lost and counted. Like the ring, it holds a test's whole
 * script.
 */
#define GUI_INPUT_QUEUE_CAPACITY 256U

typedef struct GuiInputRecord
{
    /* WM_MOUSEMOVE, WM_xBUTTONDOWN, WM_xBUTTONUP, WM_MOUSEWHEEL, or a key's message. */
    uint32_t message;
    int32_t x;
    int32_t y;
    /* The MK_* bits held after it. */
    uint32_t keys;
    uint32_t time;
    /* A key's virtual key and lParam. */
    uint32_t vk;
    uint32_t lparam;
    /* How far the wheel turned, in the 16 bits its message has for it. */
    int32_t turn;
} GuiInputRecord;

typedef struct GuiInputQueue
{
    GuiInputRecord records[GUI_INPUT_QUEUE_CAPACITY];
    uint32_t head;
    uint32_t count;
    uint32_t dropped;
} GuiInputQueue;

/**
 * @brief Empty the queue
 */
void gui_input_queue_init(GuiInputQueue *queue);

/**
 * @brief Add a record behind the others, in place of a move at the back, as
 *        one more repeat of the same key's press there, or with the turn of
 *        the wheel there added to its own
 *
 * @return false when the queue was full and the record is lost
 */
bool gui_input_queue_push(GuiInputQueue *queue, const GuiInputRecord *record);

/**
 * @brief The record at the front, or NULL
 */
const GuiInputRecord *gui_input_queue_peek(const GuiInputQueue *queue);

/**
 * @brief The record @p index places behind the front, or NULL
 */
const GuiInputRecord *gui_input_queue_at(const GuiInputQueue *queue, uint32_t index);

/**
 * @brief Take out the record @p index places behind the front, keeping the
 *        others in their order
 *
 * A modal loop takes the pointer's records past keys it leaves for later, and
 * a filtered look what is behind the records it refuses.
 */
void gui_input_queue_remove(GuiInputQueue *queue, uint32_t index);

/**
 * @brief Put the pointer in the middle of the screen, nothing held, at
 *        Windows 95's own speed
 */
void gui_pointer_init(GuiPointer *pointer, RECT screen);

/**
 * @brief Follow one device event
 *
 * A relative move goes as far as the pointer's speed makes of its counts,
 * each axis on its own. One that ends where the pointer already was changes nothing,
 * and neither does a key or a button that is already as it says. A place given
 * absolutely is the pixel its fraction of the screen falls in, and is a
 * move even when the pointer is there already, as Windows 95 makes one.
 *
 * @return What happened that a window should hear about
 */
gui_pointer_change_t gui_pointer_apply(GuiPointer *pointer, const InputEvent *event, RECT screen);

/**
 * @brief The message a change becomes: WM_MOUSEMOVE, WM_MOUSEWHEEL, or the
 *        down or up message of the button @p button (an MK_* bit) names, or 0
 *        for nothing
 */
uint32_t gui_pointer_message(gui_pointer_change_t change, uint32_t button);

/**
 * @brief Whether a mouse message is a button's press: WM_xBUTTONDOWN
 */
bool gui_pointer_is_press(uint32_t message);

/**
 * @brief Whether a mouse message is a button's press, release or double click
 */
bool gui_pointer_is_button(uint32_t message);

/**
 * @brief How many notches a turn of the wheel makes, with what the turns
 *        before it left over
 *
 * @param left What is short of a notch, kept here from one turn to the next
 * @param turn The turn, as WM_MOUSEWHEEL has it
 * @return The notches, the way a scroll bar counts: below 0 away from the hand
 */
int32_t gui_wheel_notches(int32_t *left, int32_t turn);

/**
 * @brief How many steps a control scrolls for @p notches, as Windows NT 4.0's
 *        do (PROVISIONAL)
 *
 * For each one, as many lines as SPI_SETWHEELSCROLLLINES set, but one line
 * of the page stays in sight, and a page of a line or two still moves by one.
 *
 * @param lines The setting: 0 for none, 0xFFFFFFFF for a page
 * @param page How many steps the control shows
 */
int32_t gui_wheel_steps(uint32_t lines, int32_t page, int32_t notches);

/* What GetDoubleClickTime answers on Windows 95 until a program sets another (Q23SCROL). */
#define GUI_DOUBLE_CLICK_MS 500U

/* The double-click time in force: GUI_DOUBLE_CLICK_MS, or what SPI_SETDOUBLECLICKTIME set. */
uint32_t gui_double_click_time(void);

void gui_set_double_click_time(uint32_t milliseconds);

/* The press the next one is held against, to be the second of a double click. */
typedef struct GuiDoubleClick
{
    /* The window it landed on, or 0 when no press is waiting for a second. */
    uint32_t hwnd;
    /* Its message: only the same button's press can be the second (Q26RBTN). */
    uint32_t message;
    /* Where on the window: its hit-test code. */
    uint32_t hit;
    uint32_t time;
    int32_t x;
    int32_t y;
} GuiDoubleClick;

/**
 * @brief Whether a press is the second of a double click
 *
 * It is when it is the same button's press (@p message), lands on the same
 * window and part as the press before it, within gui_double_click_time(), and in
 * a box of @p width by @p height around
 * that press (SM_CXDOUBLECLK and SM_CYDOUBLECLK), whose right and bottom
 * edges are outside it as in a RECT. Any other press is the one the next is
 * held against; a second starts over, so a third is a press again.
 */
bool gui_double_click(GuiDoubleClick *last, uint32_t message, uint32_t hwnd, uint32_t hit,
                      uint32_t time, int32_t x, int32_t y, int32_t width, int32_t height);

/**
 * @brief Whether gui_double_click would say so of a press that is only looked
 *        at: the next one is still held against the same press
 */
bool gui_double_click_ahead(const GuiDoubleClick *last, uint32_t message, uint32_t hwnd,
                            uint32_t hit, uint32_t time, int32_t x, int32_t y, int32_t width,
                            int32_t height);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_INPUT_H_ */
