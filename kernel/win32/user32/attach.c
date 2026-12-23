/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Threads that share one input (ADR-666). The desktop has one focus, one
 * active window and one capture, and a thread is told of them only when they
 * are its own windows'. AttachThreadInput makes two threads one for all of
 * them, and for the cursor, until it is undone or one of them ends.
 */

#include "user32.h"

#include "frames.h"
#include "gui_attach.h"
#include "user32_internal.h"

static GuiTable attachments;

void user32_attachments_init(PhysAllocator *allocator)
{
    gui_table_init(&attachments, sizeof(GuiAttachment), frame_table_room, allocator);
}

uint32_t user32_input_of(uint32_t tid)
{
    return gui_attach_input(&attachments, tid);
}

bool user32_same_input(uint32_t tid, uint32_t other)
{
    return tid == other || user32_input_of(tid) == user32_input_of(other);
}

/* A thread that has not used the window system has no input to share. */
static bool has_input(uint32_t tid)
{
    const Thread *thread = thread_find(tid);

    return thread != NULL && thread->state != ThreadTerminated && user32_thread_has_queue(tid);
}

/*
 * Thread 0 can be attached, either way, to no effect; every refusal, a
 * thread to itself among them, leaves the last error alone (Q113ATT).
 * PROVISIONAL: 0 detached is a refusal as any other pair not attached.
 */
BOOL WINAPI u32_AttachThreadInput(DWORD idAttach, DWORD idAttachTo, BOOL fAttach)
{
    GuiCall call;
    bool done;

    gui_gateway_enter(&call, GuiOpAttachInput);

    if (fAttach == FALSE) {
        done = gui_attach_remove(&attachments, idAttach, idAttachTo);
    } else if (idAttach == 0 || idAttachTo == 0) {
        done = true;
    } else {
        done = idAttach != idAttachTo && has_input(idAttach) && has_input(idAttachTo) &&
               gui_attach_add(&attachments, idAttach, idAttachTo);
    }

    gui_gateway_leave(&call);

    return done ? TRUE : FALSE;
}

void user32_attachments_forget(uint32_t tid)
{
    gui_attach_forget(&attachments, tid);
}

uint32_t user32_attachments_live(void)
{
    return attachments.count;
}
