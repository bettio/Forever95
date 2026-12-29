/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The messages of WSAAsyncSelect (ADR-708), one event each, in Windows 95's
 * order (Q114ASE, Q114ASR).
 */

#include "socket_watch.h"

#include "handle_table.h"
#include "process.h"
#include "sockets.h"
#include "user32_internal.h"

/* A message found its window's queue full, and is posted once there is room. */
static bool missed;

/* Some socket's messages wait for its window's thread to look for one. */
static bool held;

/* A window of nobody's any more, or a handle that is closed: what comes later has neither. */
static bool is_heard(const Socket *socket)
{
    const SocketWatch *watch = &socket->watch;
    Win32Process *program = process_find_running(watch->pid);
    const Win32HandleEntry *entry =
        program != NULL ? handle_table_find(process_handles_of(program), watch->handle) : NULL;

    return entry != NULL && entry->type == Win32HandleSocket && entry->object == socket &&
           user32_window(watch->window) != NULL;
}

/*
 * Whether an event is so now. The end comes once everything is received, or at
 * once where the connection was cut; one that could not be made has no end,
 * and there is nothing to be read or written of it. A program that wants
 * nothing more is told of no end.
 */
static bool is_so(const Socket *socket, uint32_t event)
{
    const uint32_t state = socket->known.state;
    const bool over = (state & (NET_STATE_ENDED | NET_STATE_FAILED)) != 0;
    const bool readable = (state & NET_STATE_READABLE) != 0;

    switch (event) {
    case NET_EVENT_READ:
        return readable && (state & NET_STATE_LISTENING) == 0 &&
               (socket->known.waiting != 0 || !over);
    case NET_EVENT_WRITE:
        return (state & NET_STATE_WRITABLE) != 0 && ((state & NET_STATE_CONNECTED) != 0 || !over);
    case NET_EVENT_URGENT:
        return (state & NET_STATE_URGENT) != 0;
    case NET_EVENT_ACCEPT:
        return readable && (state & NET_STATE_LISTENING) != 0;
    case NET_EVENT_CONNECT:
        return socket->called && (over || (state & NET_STATE_CONNECTED) != 0);
    case NET_EVENT_CLOSE:
        return (state & (NET_STATE_ENDED | NET_STATE_DEAF)) == NET_STATE_ENDED &&
               ((state & NET_STATE_FAILED) != 0 || socket->known.waiting == 0);
    default:
        return false;
    }
}

/* What went wrong, for the two events that can say so; one that had been made is not refused. */
static uint32_t error_of(const Socket *socket, uint32_t event)
{
    const uint32_t state = socket->known.state;
    const bool failed = (state & NET_STATE_FAILED) != 0;

    if (event == NET_EVENT_CLOSE) {
        return failed ? socket->known.error : 0;
    }

    return event == NET_EVENT_CONNECT && failed && (state & NET_STATE_ENDED) == 0
               ? socket->known.error
               : 0;
}

/* Post those of some events that are due and so, in the order of their bits. */
static void tell(Socket *socket, uint32_t events)
{
    SocketWatch *watch = &socket->watch;

    if (watch->held_by != 0) {
        return;
    }
    for (uint32_t event = NET_EVENT_READ; event <= NET_EVENT_CLOSE; event <<= 1) {
        if ((watch->events & watch->due & events & event) == 0 || !is_so(socket, event)) {
            continue;
        }
        if (!is_heard(socket)) {
            *watch = (SocketWatch) {0};
            return;
        }
        if (!user32_post_window(watch->window, watch->message, watch->handle,
                                event | error_of(socket, event) << 16)) {
            missed = true;
            return;
        }
        watch->due &= ~event;
    }
}

static void begin(Socket *socket, const SocketWatch *watch)
{
    socket->watch = *watch;
    socket->watch.due = NET_EVENT_ALL;
    socket->watch.pid = process_id(process_current());
    tell(socket, NET_EVENT_ALL);
}

uint32_t socket_watch_set(Socket *socket, const NetWatch *asked)
{
    uint32_t *flags = &socket->notes[NET_NOTE_FLAGS];

    if (user32_window(asked->window) == NULL || (asked->events & ~NET_EVENT_ALL) != 0) {
        return NET_ERROR_INVALID;
    }
    *flags |= NET_NOTED_NO_WAITING | NET_NOTED_WATCHED;
    if (asked->events == 0) {
        *flags &= ~NET_NOTED_WATCHED;
        socket->watch = (SocketWatch) {0};
        return 0;
    }
    begin(socket, &(SocketWatch) {.window = asked->window,
                                  .message = asked->message,
                                  .events = asked->events,
                                  .handle = asked->socket});

    return 0;
}

void socket_watch_inherit(Socket *accepted, const Socket *listener, uint32_t handle)
{
    SocketWatch watch = listener->watch;

    if (watch.window != 0) {
        watch.handle = handle;
        begin(accepted, &watch);
    }
}

/*
 * A connection is told of before anything else about it: before that it may
 * write, in Q114ASE, where nothing had come yet (PROVISIONAL for bytes that
 * have). A new watch has an order of its own (Q114ASB). Nothing is held back any
 * more once the network brings something (Q114ASR posted_before_it), or another
 * thread makes a request: the window's own may wait for a message by then.
 */
void socket_watch_look(Socket *socket)
{
    if (socket->watch.window != 0) {
        if (socket->watch.held_by != thread_current()->tid) {
            socket->watch.held_by = 0;
        }
        tell(socket, NET_EVENT_CONNECT);
        tell(socket, NET_EVENT_ALL);
    }
}

void socket_watch_asking(Socket *socket, const NetRequest *request)
{
    if (request->op == NET_OP_CONNECT) {
        socket->called = true;
        socket->watch.due |= NET_EVENT_CONNECT;
    }
}

/*
 * What is left after a request of the window's own thread is told of behind the
 * messages which that thread posts itself before it looks for one. As its calls
 * show, Windows 95's TELNET receives a part and then posts itself a message, and
 * it loses text when the next part is told of before that (PROVISIONAL: in which
 * order Windows 95 has the two).
 */
static void hold(Socket *socket)
{
    const GuiWindow *window = user32_window(socket->watch.window);

    if (window != NULL) {
        socket->watch.held_by = window->owner_tid;
        held = true;
    }
}

void socket_watch_asked(Socket *socket, const NetRequest *request, uint32_t error)
{
    uint32_t *due = &socket->watch.due;

    if (socket->watch.window != 0) {
        hold(socket);
    }
    switch (request->op) {
    case NET_OP_CONNECT:
        /* What the program was told by the call itself is no event: a datagram's peer, or why not.
         */
        if (error != NET_ERROR_IN_PROGRESS) {
            *due &= ~NET_EVENT_CONNECT;
        }
        break;
    case NET_OP_RECEIVE:
        *due |= (request->arguments[0] & NET_FLAG_URGENT) != 0 ? NET_EVENT_URGENT : NET_EVENT_READ;
        break;
    case NET_OP_SEND:
        *due |= error == NET_ERROR_WOULD_BLOCK ? NET_EVENT_WRITE : 0;
        break;
    case NET_OP_ACCEPT:
        *due |= NET_EVENT_ACCEPT;
        break;
    default:
        break;
    }
}

void socket_watch_release(void)
{
    const uint32_t tid = thread_current()->tid;
    uint32_t owner = 0;
    Socket *socket;

    if (!held) {
        return;
    }
    held = false;
    while ((socket = sockets_after(owner)) != NULL) {
        owner = socket->owner;
        if (socket->watch.held_by == tid) {
            socket->watch.held_by = 0;
            socket_watch_look(socket);
        }
        held = held || socket->watch.held_by != 0;
    }
}

void socket_watch_room(void)
{
    uint32_t owner = 0;
    Socket *socket;

    if (!missed) {
        return;
    }
    missed = false;
    while ((socket = sockets_after(owner)) != NULL) {
        owner = socket->owner;
        socket_watch_look(socket);
    }
}
