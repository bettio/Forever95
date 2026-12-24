/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_NET_CALL_H_
#define _FOREVER95_NET_CALL_H_

/*
 * What WSOCK32.DLL asks of the kernel about the network (ADR-702, 703): private
 * call 0xF0E0, with ECX one of the calls below and EDX where its structure is.
 * EAX is 0, or says why not: a NET_ERROR_*, or one of the NET_CALL_* answers,
 * which no network gives.
 */

#include <stdint.h>

#include "forever95/net_protocol.h"

#define NET_CALL 0xF0E0U

/*
 * One request of the network process's, a NetAsk: it is answered at once, as
 * net_protocol.h has it, and what cannot be done yet is
 * NET_ERROR_WOULD_BLOCK here too.
 *
 * A socket is a handle of the program's, and so are a name being looked up and
 * an echo request: NET_OP_OPEN, NET_OP_ACCEPT, NET_OP_LOOK_UP and NET_OP_ECHO
 * answer with a new one in results[0], every other operation is asked of one. A program may copy
 * such a handle, or a child inherit it, and CloseHandle closes it, as NET_OP_CLOSE does for a
 * socket alone.
 */
#define NET_CALL_ASK 0U

/*
 * Wait, a NetWait: until one of some sockets has one of the states wanted of
 * it, or the time is over. A socket whose handle is closed meanwhile ends the
 * wait with NET_ERROR_NOT_SOCKET, whoever closed it. What a state was when the
 * wait ended says nothing of what the next request finds: another thread may
 * have been quicker.
 */
#define NET_CALL_WAIT 1U

/*
 * Change one of the words that are kept with a socket for WSOCK32.DLL, a
 * NetNote. Every handle to the socket has the same ones, in whichever program;
 * they are 0 at first, and each request and each wait brings them along.
 * ReadFile and WriteFile go by those named below, and the kernel knows nothing
 * of the others.
 */
#define NET_CALL_NOTE 2U

/*
 * Have a window told what happens to a socket, a NetWatch (ADR-708): each
 * event is a message posted to it, wParam the socket as it was named here,
 * lParam the NET_EVENT_* and above it the NET_ERROR_* it came with. What is so
 * already is told at once. An event is told once, and again only after the
 * program did what it is about: received or accepted something, sent more than
 * there was room for, or called again.
 *
 * Each watch takes the place of the last; without events it ends. A socket
 * that is watched does not wait (NET_NOTED_NO_WAITING), nor afterwards, and
 * one accepted from it is watched as it is. A window that is none, or an event
 * that is none, is NET_ERROR_INVALID.
 */
#define NET_CALL_WATCH 3U

/* As WSAAsyncSelect has them. */
#define NET_EVENT_READ 0x01U
#define NET_EVENT_WRITE 0x02U
#define NET_EVENT_URGENT 0x04U
#define NET_EVENT_ACCEPT 0x08U
#define NET_EVENT_CONNECT 0x10U
#define NET_EVENT_CLOSE 0x20U
#define NET_EVENT_ALL 0x3FU

#define NET_NOTES 5U
#define NET_NOTE_FLAGS 0U
/* For how many milliseconds a call may wait to receive, or to send, and 1 more: 0 for ever. */
#define NET_NOTE_RECEIVE_TIME 1U
#define NET_NOTE_SEND_TIME 2U

/* Flags. No call on the socket waits. */
#define NET_NOTED_NO_WAITING 0x1U
/* It is watched, and is not to be told to wait. */
#define NET_NOTED_WATCHED 0x2U

/* There is no network process, or not any more. */
#define NET_CALL_NO_NETWORK 1U
/* The structure or the bytes it names are not the program's to read, or to write. */
#define NET_CALL_BAD_POINTER 2U
/* No such call, or an operation that is not for programs. */
#define NET_CALL_REFUSED 3U

typedef struct
{
    /*
     * A NET_OP_* and what it takes. NET_OP_CLOSE with the socket 0 closes all
     * of the program's own, cutting the connections nobody else has, and says
     * in results[0] how many handles that were.
     */
    uint32_t op;
    uint32_t socket;
    uint32_t arguments[NET_ARGUMENT_OWNER];
    /* Asked with, or answered with. */
    NetAddress address;
    /* The bytes that go with the request, or room for those that come back, and how many. */
    uint32_t data;
    uint32_t length;
    /* What came back; results[0] is how many bytes did, where some do. */
    uint32_t results[NET_RESULTS];
    NetReport report;
    /* Those of the socket asked. */
    uint32_t notes[NET_NOTES];
} NetAsk;

typedef struct
{
    /* A handle, or 0 for the network itself, whose state NET_OP_STATUS tells too. */
    uint32_t socket;
    /* Any of these NET_STATE_* ends the wait. */
    uint32_t states;
    /* All of those that hold as it ends, and the error that goes with NET_STATE_FAILED. */
    uint32_t found;
    uint32_t error;
    /* Its word NET_NOTE_FLAGS. */
    uint32_t flags;
} NetWaited;

#define NET_WAIT_FOR_EVER 0xFFFFFFFFU
#define NET_WAITED_MAX 0x10000U

typedef struct
{
    /* Where the program has its NetWaited, and how many, NET_WAITED_MAX at most. */
    uint32_t waited;
    uint32_t count;
    uint32_t milliseconds;
    /* How many have a state that was wanted; 0 when the time was over. */
    uint32_t ready;
} NetWait;

typedef struct
{
    uint32_t socket;
    /* Which word, which of its bits stay, and which are set. */
    uint32_t which;
    uint32_t keep;
    uint32_t set;
} NetNote;

typedef struct
{
    uint32_t socket;
    /* A window of any program's, and the message it is to be posted. */
    uint32_t window;
    uint32_t message;
    /* NET_EVENT_*, or 0 to end it. */
    uint32_t events;
} NetWatch;

#endif /* _FOREVER95_NET_CALL_H_ */
