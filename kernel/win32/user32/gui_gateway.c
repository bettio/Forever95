/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_gateway.h"

#include "libk.h"
#include "panic.h"
#include "scheduler.h"
#include "serial.h"
#include "thread.h"

static bool locked;

__attribute__((noreturn)) static void violation(const GuiCall *call, const char *what)
{
    serial_write("GUI: ");
    serial_write(gui_op_name(call->op));
    serial_write(" ");
    serial_write_line(what);
    panic("a GUI operation broke its synchronization class");
}

bool gui_gateway_held(void)
{
    return locked;
}

void gui_gateway_enter(GuiCall *call, gui_op_t op)
{
    Thread *thread = thread_current();

    if (thread == NULL || thread->state != ThreadRunning || thread->process == NULL) {
        panic("a GUI operation was entered with no running thread");
    }

    call->op = op;
    call->context.thread = thread;
    call->context.process = thread->process;
    call->context.tid = thread->tid;
    call->context.pid = process_id(thread->process);
}

void gui_gateway_leave(const GuiCall *call)
{
    if (locked) {
        violation(call, "returned holding the GUI lock");
    }
}

void gui_lock(void)
{
    if (locked) {
        panic("the GUI lock was taken twice");
    }
    locked = true;
}

void gui_unlock(void)
{
    locked = false;
}

void gui_gateway_block(const GuiCall *call)
{
    if (!gui_op_may_block(call->op)) {
        violation(call, "blocked, which only a blocking wait may");
    }
    if (locked) {
        violation(call, "blocked holding the GUI lock");
    }

    scheduler_block();
}

void gui_gateway_sleep(const GuiCall *call, uint32_t ticks)
{
    if (!gui_op_may_block(call->op)) {
        violation(call, "slept, which only a blocking wait may");
    }
    if (locked) {
        violation(call, "slept holding the GUI lock");
    }

    thread_sleep(ticks);
}

bool gui_gateway_call_back(const GuiCall *call, uint32_t procedure, const uint32_t arguments[4],
                           const void *payload, uint32_t payload_size, uint32_t payload_argument,
                           uint32_t *payload_address_out, uint32_t *result_out)
{
    if (!gui_op_may_call_back(call->op)) {
        violation(call, "ran program code, which only a client callback may");
    }
    if (locked) {
        violation(call, "ran program code holding the GUI lock");
    }

    return process_call_user_with(procedure, arguments, 4, payload, payload_size, payload_argument,
                                  payload_address_out, result_out);
}

bool gui_gateway_call_procedure(const GuiCall *call, uint32_t procedure, const uint32_t *arguments,
                                uint32_t count, uint32_t *result_out)
{
    if (!gui_op_may_call_back(call->op)) {
        violation(call, "ran program code, which only a client callback may");
    }
    if (locked) {
        violation(call, "ran program code holding the GUI lock");
    }

    return process_call_user(procedure, arguments, count, result_out);
}

bool gui_gateway_call_procedure_with(const GuiCall *call, uint32_t procedure,
                                     const uint32_t *arguments, uint32_t count, const void *payload,
                                     uint32_t payload_size, uint32_t payload_argument,
                                     uint32_t *result_out)
{
    if (!gui_op_may_call_back(call->op)) {
        violation(call, "ran program code, which only a client callback may");
    }
    if (locked) {
        violation(call, "ran program code holding the GUI lock");
    }

    return process_call_user_with(procedure, arguments, count, payload, payload_size,
                                  payload_argument, NULL, result_out);
}
