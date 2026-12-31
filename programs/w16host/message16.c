/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's message loop and its sends and posts (ADR-283), in W16HOST's own
 * Win32 calls. A 16-bit program's queue is its thread's: GetMessage and
 * PeekMessage take a message as MSG and give it as MSG16, and a message
 * Win16 lacks is answered by 32-bit code there and then, never handed out
 * (PROVISIONAL). DispatchMessage gives MSG16 back to USER32 as MSG, which
 * calls the window's procedure: a 16-bit window's through its thunk. A
 * send or post to HWND_BROADCAST goes to USER32's own, wParam widened.
 */

#include "w16_win32.h"

#include "dos_calls.h"

/* MDICREATESTRUCT's hOwner, after its class's and its title's addresses. */
#define MDI_OWNER 8U
/* Win16's one message for the colours of controls (msg16.c). */
#define WM_CTLCOLOR 0x0019U

#define BROADCAST16 0xFFFFU
#define PM_REMOVE16 0x0001U

static W16QueueMessage from_msg(const MSG *msg)
{
    W16QueueMessage message = {
        {(uint32_t) (uintptr_t) msg->hwnd, msg->message, msg->wParam, (uint32_t) msg->lParam},
        msg->time,
        msg->pt.x,
        msg->pt.y};

    return message;
}

static MSG to_msg(const W16QueueMessage *message)
{
    MSG msg;

    msg.hwnd = (HWND) (uintptr_t) message->message.hwnd;
    msg.message = message->message.message;
    msg.wParam = message->message.wparam;
    msg.lParam = (LPARAM) message->message.lparam;
    msg.time = message->time;
    msg.pt.x = message->x;
    msg.pt.y = message->y;

    return msg;
}

static bool write_msg16(W16Host *host, uint32_t far, const MSG *msg)
{
    W16QueueMessage message = from_msg(msg);
    uint8_t msg16[W16_MSG16_BYTES];

    if (!w16_queue_to16(host, &message, msg16)) {
        return false;
    }
    (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, msg16, sizeof(msg16));

    return true;
}

bool w16_read_msg(W16Host *host, uint32_t far, MSG *msg)
{
    uint8_t msg16[W16_MSG16_BYTES];
    W16QueueMessage message;

    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, msg16, sizeof(msg16)) ||
        !w16_queue_to32(host, msg16, &message)) {
        return false;
    }
    *msg = to_msg(&message);

    return true;
}

void w16_dispatches(W16Host *host, const MSG *msg)
{
    host->loop_message = from_msg(msg).message;
    host->dispatching = true;
}

static HWND window_of(W16Host *host, uint16_t low)
{
    return (HWND) (uintptr_t) w16_window32(host, low);
}

/* GetMessage(lpMsg, hWnd, wMsgFilterMin, wMsgFilterMax): FALSE at WM_QUIT, -1 for an error. */
cpu_next_t u16_GetMessage(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 6);
    HWND hwnd = window_of(host, w16_arg16(host, regs, 4));
    UINT first = w16_arg16(host, regs, 2);
    UINT last = w16_arg16(host, regs, 0);
    MSG msg;
    BOOL got;

    for (;;) {
        got = GetMessageA(&msg, hwnd, first, last);
        if (got != -1 && (w16_kept_back(&msg) || w16_late_message(&msg, true))) {
            continue;
        }
        if (got == -1 || write_msg16(host, far, &msg)) {
            break;
        }
        (void) DispatchMessageA(&msg);
    }
    w16_set_ax(regs, (uint16_t) got);

    return CpuGoOn;
}

/*
 * PeekMessage(lpMsg, hWnd, wMsgFilterMin, wMsgFilterMax, wRemoveMsg): a
 * message Win16 lacks that it would remove is answered and the next looked
 * at; one it would leave is handed out as it is, for GetMessage to answer.
 */
cpu_next_t u16_PeekMessage(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 8);
    HWND hwnd = window_of(host, w16_arg16(host, regs, 6));
    UINT first = w16_arg16(host, regs, 4);
    UINT last = w16_arg16(host, regs, 2);
    UINT flags = w16_arg16(host, regs, 0);
    MSG msg;
    BOOL got;

    host->os->lets_run(host->os_context);
    for (;;) {
        got = PeekMessageA(&msg, hwnd, first, last, flags);
        if (got && (w16_kept_back(&msg) || w16_late_message(&msg, (flags & PM_REMOVE16) != 0))) {
            continue;
        }
        if (!got || write_msg16(host, far, &msg)) {
            break;
        }
        if ((flags & PM_REMOVE16) == 0) {
            uint8_t raw[W16_MSG16_BYTES] = {0};

            raw[0] = (uint8_t) w16_window16(host, (uint32_t) (uintptr_t) msg.hwnd);
            raw[1] = (uint8_t) (w16_window16(host, (uint32_t) (uintptr_t) msg.hwnd) >> 8);
            raw[2] = (uint8_t) msg.message;
            raw[3] = (uint8_t) (msg.message >> 8);
            (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, raw,
                             sizeof(raw));
            break;
        }
        (void) DispatchMessageA(&msg);
    }
    w16_set_ax(regs, got ? 1U : 0U);

    return CpuGoOn;
}

cpu_next_t u16_TranslateMessage(W16Host *host, GuestRegs *regs)
{
    MSG msg;

    w16_set_ax(regs, w16_read_msg(host, w16_arg32(host, regs, 0), &msg) && TranslateMessage(&msg)
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

/* DispatchMessage(lpMsg): the window's procedure's answer, through USER32's own dispatch. */
cpu_next_t u16_DispatchMessage(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t msg16[W16_MSG16_BYTES];
    W16Message message16;
    MSG msg;

    w16_set_dx_ax(regs, 0);
    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, msg16, sizeof(msg16)) ||
        !w16_read_msg(host, far, &msg)) {
        return CpuGoOn;
    }
    message16.hwnd = (uint32_t) msg16[0] | (uint32_t) msg16[1] << 8;
    message16.message = (uint32_t) msg16[2] | (uint32_t) msg16[3] << 8;
    message16.wparam = 0;
    message16.lparam = 0;
    w16_dispatches(host, &msg);
    w16_set_dx_ax(regs, w16_answer_to16(host, &message16, (uint32_t) DispatchMessageA(&msg), NULL));
    host->dispatching = false;

    return CpuGoOn;
}

/* An unconvertible message 16-bit code sent ends its task, naming it. */
cpu_next_t w16_unconvertible(W16Host *host, uint32_t message16)
{
    char name[W16_MESSAGE_NAME_SIZE];

    w16_message_name(message16, name, sizeof(name));
    host->os->stub(host->os_context, name);

    return w16_end(host, W16_EXIT_UNBUILT);
}

/* The instance that WM_MDICREATE's structure at @p far makes a window for. */
static uint16_t child_owner(W16Host *host, uint32_t far)
{
    uint16_t owner = 0;

    (void) cpu_read16(host->vm, (uint16_t) (far >> 16), (far & DOS_OFFSET_MASK) + MDI_OWNER,
                      &owner);

    return owner;
}

/* Whether the message points at its structure's copy, which ends with @p converted. */
static bool points_at_copy(const W16Converted *converted)
{
    return converted->message.lparam - (uint32_t) (uintptr_t) converted->buffer <
           sizeof(converted->buffer);
}

/*
 * SendMessage and PostMessage (hWnd, msg, wParam, lParam): the message
 * converted, and to a window its answer back; to HWND_BROADCAST USER32's
 * broadcast, whose answer is its own. A broadcast is converted as a message
 * to no window, so that no class's numbers apply. A post's parameters must
 * not point: what a pointer names would be gone.
 */
cpu_next_t w16_send(W16Host *host, GuestRegs *regs, const W16Message *message, bool post)
{
    const W16Message message16 = *message;
    bool broadcast = message16.hwnd == BROADCAST16;
    W16Message unaddressed = message16;
    W16Converted converted;

    if (broadcast) {
        unaddressed.hwnd = 0;
    }
    if (w16_message_to32(host, &unaddressed, &converted) != W16MessageConverted ||
        (post && (converted.copy != W16CopyNone || points_at_copy(&converted)))) {
        return w16_unconvertible(host, message16.message);
    }
    if (broadcast) {
        const W16Message *b = &converted.message;

        w16_set_dx_ax(regs, post ? (uint32_t) PostMessageA(HWND_BROADCAST, b->message, b->wparam,
                                                           (LPARAM) b->lparam)
                                 : (uint32_t) SendMessageA(HWND_BROADCAST, b->message, b->wparam,
                                                           (LPARAM) b->lparam));
        return CpuGoOn;
    }

    const W16Message *m = &converted.message;
    HWND hwnd = (HWND) (uintptr_t) m->hwnd;

    if (post) {
        w16_set_dx_ax(regs,
                      PostMessageA(hwnd, m->message, m->wparam, (LPARAM) m->lparam) ? 1U : 0U);
    } else {
        uint32_t own = (uint32_t) GetWindowLongA(hwnd, GWL_WNDPROC);
        uint16_t outer = host->creating_instance;
        uint32_t answer = 0;
        uint32_t color_outer = host->color_passed;
        W16Sending sending = {host->sending, message16, *m, false};

        if (message16.message == WM_MDICREATE) {
            host->creating_instance = child_owner(host, message16.lparam);
        }
        host->color_passed = message16.message == WM_CTLCOLOR ? m->lparam : 0;
        host->sending = &sending;
        if (host->os->control_with(host->os_context, own, m->hwnd) != W16ControlEdit ||
            !w16_edit_handle(host, hwnd, m->message, m->wparam, &answer)) {
            answer = (uint32_t) SendMessageA(hwnd, m->message, m->wparam, (LPARAM) m->lparam);
        }
        if (message16.message == WM_MDICREATE) {
            w16_window_made(host, (HWND) (uintptr_t) answer, host->creating_instance);
        }
        host->sending = sending.outer;
        if (sending.taken) {
            converted.copy = W16CopyNone;
        }
        w16_set_dx_ax(regs, w16_answer_to16(host, &message16, answer, &converted));
        host->creating_instance = outer;
        host->color_passed = color_outer;
    }

    return CpuGoOn;
}

static cpu_next_t send_or_post(W16Host *host, GuestRegs *regs, bool post)
{
    const W16Message message16 = {w16_arg16(host, regs, 8), w16_arg16(host, regs, 6),
                                  w16_arg16(host, regs, 4), w16_arg32(host, regs, 0)};

    return w16_send(host, regs, &message16, post);
}

cpu_next_t u16_SendMessage(W16Host *host, GuestRegs *regs)
{
    return send_or_post(host, regs, false);
}

cpu_next_t u16_PostMessage(W16Host *host, GuestRegs *regs)
{
    return send_or_post(host, regs, true);
}

cpu_next_t u16_PostQuitMessage(W16Host *host, GuestRegs *regs)
{
    PostQuitMessage((int16_t) w16_arg16(host, regs, 0));

    return CpuGoOn;
}

cpu_next_t u16_InSendMessage(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_ax(regs, InSendMessage() ? 1U : 0U);

    return CpuGoOn;
}

/*
 * SetTimer(hWnd, nIDEvent, uElapse, lpTimerFunc): a TIMERPROC is given to
 * USER32 as its thunk, so DispatchMessageA calls it as it calls any, and
 * GetMessage hands its WM_TIMER out with the procedure 16-bit code gave.
 */
cpu_next_t u16_SetTimer(W16Host *host, GuestRegs *regs)
{
    uint32_t proc16 = w16_arg32(host, regs, 0);
    uint32_t proc32 = w16_proc32(host, proc16, W16ProcTimer);

    if (proc16 != 0 && proc32 == 0) {
        w16_set_ax(regs, 0);
        return CpuGoOn;
    }
    w16_set_ax(regs, (uint16_t) SetTimer(window_of(host, w16_arg16(host, regs, 8)),
                                         w16_arg16(host, regs, 6), w16_arg16(host, regs, 4),
                                         (void *) (uintptr_t) proc32));

    return CpuGoOn;
}

cpu_next_t u16_KillTimer(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, KillTimer(window_of(host, w16_arg16(host, regs, 2)), w16_arg16(host, regs, 0))
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

cpu_next_t u16_GetMessagePos(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_dx_ax(regs, GetMessagePos());

    return CpuGoOn;
}

cpu_next_t u16_GetMessageTime(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_dx_ax(regs, (uint32_t) GetMessageTime());

    return CpuGoOn;
}

/* A task of another process's, and the thread of its that has a window. */
typedef struct
{
    uint16_t task;
    DWORD thread;
} TaskSearch;

static BOOL WINAPI is_of_task(HWND hwnd, LPARAM data)
{
    TaskSearch *search = (TaskSearch *) data;
    DWORD process = 0;
    DWORD thread = GetWindowThreadProcessId(hwnd, &process);

    if ((uint16_t) process == search->task) {
        search->thread = thread;
    }

    return search->thread == 0;
}

DWORD w16_thread_of(const W16Host *host, uint16_t task)
{
    TaskSearch search = {task, 0};

    if (task == host->task.htask) {
        return GetCurrentThreadId();
    }
    (void) EnumWindows(is_of_task, (LPARAM) &search);

    return search.thread;
}

/* PostAppMessage(hTask, uMsg, wParam, lParam): to the task's queue, for no window. */
cpu_next_t u16_PostAppMessage(W16Host *host, GuestRegs *regs)
{
    uint16_t task = w16_arg16(host, regs, 8);
    const W16Message message16 = {0, w16_arg16(host, regs, 6), w16_arg16(host, regs, 4),
                                  w16_arg32(host, regs, 0)};
    W16Converted converted;

    if (w16_message_to32(host, &message16, &converted) != W16MessageConverted ||
        converted.copy != W16CopyNone || points_at_copy(&converted)) {
        w16_set_ax(regs, 0);
        return CpuGoOn;
    }
    w16_set_ax(regs, PostThreadMessageA(w16_thread_of(host, task), converted.message.message,
                                        converted.message.wparam, (LPARAM) converted.message.lparam)
                         ? 1U
                         : 0U);

    return CpuGoOn;
}
