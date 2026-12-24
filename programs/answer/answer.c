/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * ANSWER.EXE: whoever calls is greeted, and what they send comes back to them.
 *
 *   ANSWER [PORT]
 *
 * It takes calls at the port, 2323 unless another is named, any number of
 * callers at the same time, one thread for all of them, until it is ended by
 * Ctrl+C. What they send is shown too.
 */

#include "../nettext/nettext.h"
#include "winsock_api.h"

#define ANSWER_PORT 2323UL
/* As many as a set has room for beside the socket that takes the calls; more wait there. */
#define CALLERS_MAX (FD_SETSIZE - 1U)
#define WAITING_MAX 5
/* A caller who takes nothing for so long is let go, for the others' sake. */
#define SEND_MILLISECONDS 5000UL

typedef struct Caller
{
    SOCKET socket;
    WORD port;
    Shown shown;
} Caller;

static Caller callers[CALLERS_MAX];
static UINT callers_count;

static void say_waiting(DWORD port)
{
    say("waiting for a call on port ");
    say_number(port);
    say("\n");
}

static BOOL send_all(SOCKET to, const char *bytes, int length)
{
    return send(to, bytes, length, 0) == length;
}

static void take_call(SOCKET listening)
{
    static const char greeting[] = "This is Forever95. What you type comes back.\r\n";
    static const DWORD patience = SEND_MILLISECONDS;
    SOCKADDR_IN from;
    int size = sizeof(from);
    SOCKET called = accept(listening, &from, &size);

    if (called == INVALID_SOCKET) {
        return;
    }
    say_address(from.sin_addr);
    say(" calls, from port ");
    say_number(ntohs(from.sin_port));
    say("\n");
    setsockopt(called, SOL_SOCKET, SO_SNDTIMEO, (const char *) &patience, sizeof(patience));
    /* One who has left already is noticed when nothing can be heard of them. */
    send_all(called, greeting, sizeof(greeting) - 1);

    Caller *caller = &callers[callers_count++];

    caller->socket = called;
    caller->port = ntohs(from.sin_port);
    caller->shown.lines = 0;
    caller->shown.width = 0;
}

/* What a caller sent, or that they have left. */
static BOOL hear(Caller *caller)
{
    static char bytes[4096];
    int length = recv(caller->socket, bytes, sizeof(bytes), 0);

    if (length > 0) {
        show(&caller->shown, bytes, (DWORD) length, 0xFFFFFFFFUL);
        if (send_all(caller->socket, bytes, length)) {
            return TRUE;
        }
    }
    show_end(&caller->shown);
    say("the caller from port ");
    say_number(caller->port);
    say(" has left\n");
    closesocket(caller->socket);

    return FALSE;
}

static BOOL is_in(const fd_set *set, SOCKET socket)
{
    for (UINT i = 0; i < set->fd_count; i++) {
        if (set->fd_array[i] == socket) {
            return TRUE;
        }
    }

    return FALSE;
}

/* For as long as Winsock runs. */
static void answer(SOCKET listening, DWORD port)
{
    static fd_set ready;

    say_waiting(port);
    for (;;) {
        ready.fd_count = 0;
        for (UINT i = 0; i < callers_count; i++) {
            ready.fd_array[ready.fd_count++] = callers[i].socket;
        }
        if (callers_count < CALLERS_MAX) {
            ready.fd_array[ready.fd_count++] = listening;
        }
        if (select(0, &ready, 0, 0, 0) == SOCKET_ERROR) {
            return;
        }
        for (UINT i = callers_count; i-- != 0;) {
            if (is_in(&ready, callers[i].socket) && !hear(&callers[i])) {
                callers[i] = callers[--callers_count];
                if (callers_count == 0) {
                    say_waiting(port);
                }
            }
        }
        if (is_in(&ready, listening)) {
            take_call(listening);
        }
    }
}

void mainCRTStartup(void)
{
    static WSADATA winsock;
    const char *given = arguments_of(GetCommandLineA());
    DWORD port = ANSWER_PORT;
    SOCKADDR_IN here;

    if (*given != '\0' && (!read_number(&given, 0xFFFFUL, &port) || *given > ' ')) {
        say("usage: ANSWER [PORT]\n");
        ExitProcess(2);
    }
    if (WSAStartup(0x0101, &winsock) != 0) {
        say("Winsock does not start\n");
        ExitProcess(2);
    }

    SOCKET listening = socket(AF_INET, SOCK_STREAM, 0);

    here.sin_family = AF_INET;
    here.sin_port = htons((WORD) port);
    here.sin_addr = INADDR_ANY;
    if (listening != INVALID_SOCKET && bind(listening, &here, sizeof(here)) == 0 &&
        listen(listening, WAITING_MAX) == 0) {
        answer(listening, port);
    }
    say_error(WSAGetLastError());
    ExitProcess(1);
}
