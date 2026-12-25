/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_GATEWAY_H_
#define _GUI_GATEWAY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_ops.h"
#include "process.h"
#include "thread_pool.h"

/*
 * Who is asking, as the kernel knows it: the running thread and its process,
 * never anything the request says (documents/13 §14). A future GUI server
 * would receive the same numbers from its transport.
 */
typedef struct GuiCallContext
{
    Win32Process *process;
    Thread *thread;
    uint32_t pid;
    uint32_t tid;
} GuiCallContext;

/* One operation being served, from the export that asked until it returns. */
typedef struct GuiCall
{
    GuiCallContext context;
    gui_op_t op;
} GuiCall;

/** @brief Whether a GUI operation is open now: what may wait must wait for it to close */
bool gui_gateway_held(void);

/**
 * @brief Start serving an operation for the running thread
 *
 * Every USER32 and GDI32 body starts here, and the call it fills is what the
 * GUI code is handed instead of any global notion of "the caller".
 */
void gui_gateway_enter(GuiCall *call, gui_op_t op);

/**
 * @brief Finish serving an operation
 *
 * Panics if the GUI lock is still held: a body that returns to the program
 * holding it would hold it across everything the program does next.
 */
void gui_gateway_leave(const GuiCall *call);

/**
 * @brief Take the coarse GUI lock (documents/02 §14)
 *
 * The kernel's own lock lets one thread at a time change the window system, so
 * this is a claim rather than a mutex: what it buys is the check that nothing blocks, or runs
 * program code, while it is held.
 */
void gui_lock(void);

/**
 * @brief Release the coarse GUI lock
 */
void gui_unlock(void);

/**
 * @brief Block the caller until it is woken
 *
 * Panics unless the operation is a blocking wait and the lock is free.
 */
void gui_gateway_block(const GuiCall *call);

/**
 * @brief Let the caller sleep @p ticks, as a blocking wait
 *
 * Panics unless the operation is a blocking wait and the lock is free.
 */
void gui_gateway_sleep(const GuiCall *call, uint32_t ticks);

/**
 * @brief Run a window procedure, or any __stdcall callback, on the caller's
 * own thread in ring 3
 *
 * Panics unless the operation may call back and the lock is free. When
 * payload is not NULL it is placed on the program's stack for the call and
 * argument payload_argument becomes its address, as a CREATESTRUCTA pointer
 * reaches WM_CREATE. Anything the caller learnt about a window before the
 * call has to be checked again after it: the program may have destroyed it.
 *
 * @param arguments hwnd, message, wParam, lParam
 * @param[out] payload_address_out Where the payload was, for reading back, or NULL
 * @param[out] result_out What the procedure returned
 * @return false when the thread is too deep in such calls, which ends the program
 */
bool gui_gateway_call_back(const GuiCall *call, uint32_t procedure, const uint32_t arguments[4],
                           const void *payload, uint32_t payload_size, uint32_t payload_argument,
                           uint32_t *payload_address_out, uint32_t *result_out);

/**
 * @brief Call a program's __stdcall callback that is not a window procedure
 *
 * The same rules as gui_gateway_call_back, for a procedure of @p count
 * arguments, such as an EnumWindows callback's two.
 *
 * @return false when the thread is too deep in such calls, which ends the program
 */
bool gui_gateway_call_procedure(const GuiCall *call, uint32_t procedure, const uint32_t *arguments,
                                uint32_t count, uint32_t *result_out);

/**
 * @brief gui_gateway_call_procedure, with a structure placed on the
 *        program's stack for the call and argument @p payload_argument its
 *        address, as gui_gateway_call_back places one
 */
bool gui_gateway_call_procedure_with(const GuiCall *call, uint32_t procedure,
                                     const uint32_t *arguments, uint32_t count, const void *payload,
                                     uint32_t payload_size, uint32_t payload_argument,
                                     uint32_t *result_out);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_GATEWAY_H_ */
