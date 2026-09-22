/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _USER32_INTERNAL_H_
#define _USER32_INTERNAL_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_class.h"
#include "gui_gateway.h"
#include "gui_window.h"

/*
 * What USER32's bodies share: the one desktop's windows and classes, and how
 * a message is sent to a window.
 */
typedef struct User32Desktop
{
    GuiClassTable classes;
    GuiWindows windows;
    /* The foreground window and the one with the keyboard focus, or 0. */
    uint32_t active;
    uint32_t focus;
    /* How many windows CW_USEDEFAULT has placed. */
    uint32_t default_placed;
} User32Desktop;

/**
 * @brief The desktop, set up the first time it is asked for
 */
User32Desktop *user32_desktop(void);

/**
 * @brief The caller's window, or NULL
 *
 * NULL for an HWND that names nothing now, which after a call into the
 * program is always a possibility.
 */
GuiWindow *user32_window(uint32_t hwnd);

/**
 * @brief Send a message to a window and wait for its procedure's answer
 *
 * Sent only to a window of the calling thread, whose procedure runs on it
 * now; a window of another thread would need the cross-thread send, which is
 * not here yet, and is not sent to (documents/02 §11.2).
 *
 * @return false when nothing was called: no such window, or another thread's
 */
bool user32_send(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                 uint32_t lparam, uint32_t *result_out);

/**
 * @brief Send a message whose lParam points at a structure
 *
 * The structure is placed on the program's stack for the call, and lParam is
 * its address there. If payload_address_out is not NULL it receives that
 * address, so an answer written into the structure can be read back.
 */
bool user32_send_with(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                      const void *payload, uint32_t payload_size, uint32_t *payload_address_out,
                      uint32_t *result_out);

/**
 * @brief Wake the thread if it waits in GetMessageA, so it looks again
 */
void user32_queue_changed(uint32_t tid);

/**
 * @brief Stop every timer a window has, which dies with it
 */
void user32_kill_window_timers(const GuiWindow *window);

/**
 * @brief Forget the message queues of a process's threads
 */
void user32_release_queues(uint32_t pid);

/**
 * @brief How many message queues exist
 */
uint32_t user32_live_queues(void);

/**
 * @brief Destroy a window as DestroyWindow does, sending what it sends
 *
 * @return false when the caller may not: no such window, one of another
 * thread, or one already being destroyed
 */
bool user32_destroy_window(const GuiCall *call, uint32_t hwnd);

#ifdef __cplusplus
}
#endif

#endif /* _USER32_INTERNAL_H_ */
