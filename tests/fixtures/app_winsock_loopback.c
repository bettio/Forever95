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
 * winsock.loopback: a program that talks to itself at 127.0.0.1 through
 * WSOCK32.DLL (ADR-704). What each call answers is held to Windows 95's own
 * traces by w95t.q114*, in the GUI tree; here is what those leave out, or say
 * only of Windows 95: much data at once, large datagrams, more callers than
 * five, how long the calls that wait take, and that every socket comes back. It
 * reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"
#include "app_winsock.h"

__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);

#define INFINITE 0xFFFFFFFFUL

/* How long a thread that is to do something lets the others come to wait first. */
#define A_WHILE 50UL
/* What a call that waits may take beyond its time, on a slow host. */
#define FAR_TOO_LONG 5000UL
#define MUCH 200000U
/* One that comes without more room asked for, and the largest there is. */
#define COMMON_DATAGRAM 32768
#define LARGEST_DATAGRAM 65507
#define WSAEISCONN 10056
#define CALLERS 20U
/* A fifth of a second for each would be far too long. */
#define SINGLE_BYTES 100
/* Enough for a switch between threads to come at the wrong moment in some. */
#define SENT_AND_SEEN 500
/* More than a program can have handles. */
#define SOCKETS_MAX 256U

__declspec(dllimport) int __stdcall shutdown(SOCKET s, int how);

static char much[MUCH];
static char received[MUCH];

static void *start(unsigned long(__stdcall *run)(void *), void *argument)
{
    unsigned long id;

    return CreateThread(0, 0, run, argument, 0, &id);
}

static void finish(void *thread)
{
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
}

/* Whether what began then took so many milliseconds, and not far too many. */
static int took(unsigned long began, unsigned long milliseconds)
{
    unsigned long passed = GetTickCount() - began;

    /* A tick of the clock is 10 of them. */
    return passed + 10UL >= milliseconds && passed < milliseconds + FAR_TOO_LONG;
}

/* No two pieces of it are alike, not even those of 64 KB that one request takes. */
static void fill_much(void)
{
    for (unsigned int i = 0; i < MUCH; i++) {
        much[i] = (char) (i * 7U + (i >> 8) + (i >> 16) * 31U);
    }
}

/* A socket at a port of its own, and where that is. */
static SOCKET bound(int type, SOCKADDR_IN *at)
{
    SOCKET made = socket(AF_INET, type, 0);
    int size = sizeof(*at);

    app_fill(at, 0, sizeof(*at));
    at->sin_family = AF_INET;
    at->sin_addr = LOOPBACK;
    if (bind(made, at, sizeof(*at)) != 0 || getsockname(made, at, &size) != 0) {
        return INVALID_SOCKET;
    }

    return made;
}

/* A connection of two sockets, made with calls that do not have to wait. */
static int pair(SOCKET *one, SOCKET *other)
{
    SOCKADDR_IN at;
    SOCKET listening = bound(SOCK_STREAM, &at);
    int right = listen(listening, 1) == 0;

    *one = socket(AF_INET, SOCK_STREAM, 0);
    right = connect(*one, &at, sizeof(at)) == 0 && right;
    *other = accept(listening, 0, 0);

    return closesocket(listening) == 0 && *other != INVALID_SOCKET && right;
}

static int close_two(SOCKET one, SOCKET other)
{
    int right = closesocket(one) == 0;

    return closesocket(other) == 0 && right;
}

static fd_set *only(fd_set *set, SOCKET one)
{
    set->fd_count = 1;
    set->fd_array[0] = one;

    return set;
}

/* Everything that comes until so many bytes have, or the end. */
static unsigned int drain(SOCKET from, char *to, unsigned int length)
{
    unsigned int count = 0;

    while (count < length) {
        int part = recv(from, to + count, (int) (length - count), 0);

        if (part <= 0) {
            break;
        }
        count += (unsigned int) part;
    }

    return count;
}

/* What a thread of its own does, after a while. */
typedef struct
{
    void *thread;
    SOCKET socket;
    SOCKADDR_IN at;
    int result;
} Job;

static unsigned long __stdcall call_and_greet(void *argument)
{
    Job *job = argument;

    Sleep(A_WHILE);
    job->socket = socket(AF_INET, SOCK_STREAM, 0);
    job->result = connect(job->socket, &job->at, sizeof(job->at)) == 0;
    Sleep(A_WHILE);
    job->result = send(job->socket, "hello", 5, 0) == 5 && job->result;
    Sleep(A_WHILE);
    job->result = closesocket(job->socket) == 0 && job->result;

    return 0;
}

static unsigned long __stdcall send_byte(void *argument)
{
    Job *job = argument;

    Sleep(A_WHILE);
    job->result = send(job->socket, "x", 1, 0) == 1;

    return 0;
}

static unsigned long __stdcall send_much(void *argument)
{
    Job *job = argument;

    job->result = send(job->socket, much, MUCH, 0);

    return 0;
}

static unsigned long __stdcall receive_all(void *argument)
{
    Job *job = argument;

    Sleep(A_WHILE);
    while (recv(job->socket, received, MUCH, 0) > 0) {
    }

    return 0;
}

static int refuses(int answer, int error);

/* accept waits for a caller, recv for what it says, and then for its end. */
static int check_stream(void)
{
    static Job caller;
    SOCKADDR_IN from;
    int size = sizeof(from);
    char got[8];
    SOCKET listening = bound(SOCK_STREAM, &caller.at);
    int right = listen(listening, 1) == 0;

    caller.thread = start(call_and_greet, &caller);

    SOCKET called = accept(listening, &from, &size);

    right = called != INVALID_SOCKET && size == sizeof(from) && from.sin_family == AF_INET &&
            from.sin_addr == LOOPBACK && right;
    /* Whom it is from is not told, so the room for that may be any. */
    from.sin_addr = 0;
    size = 1;
    right = recvfrom(called, got, sizeof(got), 0, &from, &size) == 5 &&
            app_bytes_equal(got, "hello", 5) && size == 1 && from.sin_addr == 0 && right;
    right = recv(called, got, sizeof(got), 0) == 0 && WSAGetLastError() == 0 && right;
    /* Over on both sides, it is no socket to call with for all that. */
    right = shutdown(called, 1) == 0 &&
            refuses(connect(called, &caller.at, sizeof(caller.at)), WSAEISCONN) && right;
    finish(caller.thread);

    return close_two(called, listening) && caller.result && right;
}

/*
 * Bytes one by one: the next is not sent before the one before is acknowledged,
 * and who receives it may not wait with that for something to send.
 */
static int pass_one_by_one(void)
{
    SOCKET one;
    SOCKET other;
    char got;
    int right = pair(&one, &other);
    unsigned long began = GetTickCount();

    for (int i = 0; i < SINGLE_BYTES; i++) {
        right = send(one, much + i, 1, 0) == 1 && recv(other, &got, 1, 0) == 1 && got == much[i] &&
                right;
    }

    return close_two(one, other) && took(began, 0) && right;
}

/* A byte sent to this machine is there for the very next look, which waits for nothing. */
static int check_seen_at_once(void)
{
    static const TIMEVAL no_time = {0, 0};
    SOCKET one;
    SOCKET other;
    fd_set set;
    char got;
    int seen = 0;
    int right = pair(&one, &other);

    for (int i = 0; i < SENT_AND_SEEN; i++) {
        right = send(one, much, 1, 0) == 1 && right;
        seen += select(0, only(&set, other), 0, 0, &no_time) == 1;
        right = recv(other, &got, 1, 0) == 1 && right;
    }

    return close_two(one, other) && seen == SENT_AND_SEEN && right;
}

/* One send of more than fits anywhere, which comes back once all of it went. */
static int check_much(void)
{
    static Job sender;
    SOCKET other;
    int right = pair(&sender.socket, &other);

    sender.thread = start(send_much, &sender);
    Sleep(A_WHILE);
    app_fill(received, 0, MUCH);
    right = drain(other, received, MUCH) == MUCH && app_bytes_equal(received, much, MUCH) && right;
    finish(sender.thread);

    return close_two(sender.socket, other) && sender.result == (int) MUCH && pass_one_by_one() &&
           right;
}

/* Whether a datagram comes whole, and says who sent it. */
static int thrown(SOCKET one, const SOCKADDR_IN *one_at, SOCKET other, const SOCKADDR_IN *other_at,
                  int length)
{
    SOCKADDR_IN from;
    int size = sizeof(from);
    unsigned long waiting = 0;

    app_fill(received, 0, MUCH);
    /* Asking for no bytes takes none of it away. */
    if (sendto(one, much, length, 0, other_at, sizeof(*other_at)) != length ||
        recv(other, received, 0, 0) != 0 || ioctlsocket(other, FIONREAD, &waiting) != 0 ||
        waiting != (unsigned long) length) {
        return 0;
    }

    return recvfrom(other, received, MUCH, 0, &from, &size) == length &&
           app_bytes_equal(received, much, (unsigned long) length) && size == sizeof(from) &&
           from.sin_port == one_at->sin_port && from.sin_addr == LOOPBACK;
}

static int check_datagrams(void)
{
    SOCKADDR_IN one_at;
    SOCKADDR_IN other_at;
    SOCKET one = bound(SOCK_DGRAM, &one_at);
    SOCKET other = bound(SOCK_DGRAM, &other_at);
    unsigned long room = 100000;
    int right = thrown(one, &one_at, other, &other_at, 1) &&
                thrown(one, &one_at, other, &other_at, COMMON_DATAGRAM);

    right = setsockopt(other, SOL_SOCKET, SO_RCVBUF, (const char *) &room, 4) == 0 && right;
    right = thrown(one, &one_at, other, &other_at, LARGEST_DATAGRAM) && right;

    return close_two(one, other) && right;
}

static int refuses(int answer, int error)
{
    return answer == SOCKET_ERROR && WSAGetLastError() == error;
}

/* As much goes at once as there is room for, all of which comes. */
static int sends_some(SOCKET from, SOCKET to)
{
    unsigned long no = 0;
    int sent = send(from, much, MUCH, 0);

    app_fill(received, 0, MUCH);

    return sent > 0 && ioctlsocket(to, FIONBIO, &no) == 0 &&
           drain(to, received, (unsigned int) sent) == (unsigned int) sent &&
           app_bytes_equal(received, much, (unsigned long) sent);
}

/* Nothing waits for a socket that is not to: each call says so, and select says when. */
static int check_no_waiting(void)
{
    SOCKADDR_IN at;
    SOCKET listening = bound(SOCK_STREAM, &at);
    SOCKET calling = socket(AF_INET, SOCK_STREAM, 0);
    unsigned long yes = 1;
    char got[4];
    fd_set set;
    int right = listen(listening, 1) == 0 && ioctlsocket(listening, FIONBIO, &yes) == 0 &&
                ioctlsocket(calling, FIONBIO, &yes) == 0;

    right = refuses((int) accept(listening, 0, 0), WSAEWOULDBLOCK) && right;
    right = refuses(connect(calling, &at, sizeof(at)), WSAEWOULDBLOCK) && right;
    right = select(0, 0, only(&set, calling), 0, 0) == 1 && set.fd_count == 1 && right;
    right = select(0, only(&set, listening), 0, 0, 0) == 1 && right;

    SOCKET called = accept(listening, 0, 0);

    /* It was accepted from one that does not wait, and does not either. */
    right = called != INVALID_SOCKET && refuses(recv(called, got, 4, 0), WSAEWOULDBLOCK) && right;
    right = refuses(recv(calling, got, 4, 0), WSAEWOULDBLOCK) && right;
    right = send(calling, "now", 3, 0) == 3 && right;
    right = select(0, only(&set, called), 0, 0, 0) == 1 && recv(called, got, 4, 0) == 3 && right;
    right = sends_some(calling, called) && right;

    return closesocket(listening) == 0 && close_two(calling, called) && right;
}

/* A connection that is full can be sent to again once the other side has taken something. */
static int select_waits_for_room(const TIMEVAL *long_time)
{
    static Job receiver;
    SOCKET one;
    unsigned long yes = 1;
    fd_set set;
    int right = pair(&one, &receiver.socket) && ioctlsocket(one, FIONBIO, &yes) == 0;

    while (send(one, much, MUCH, 0) > 0) {
    }
    right = WSAGetLastError() == WSAEWOULDBLOCK && right;
    receiver.thread = start(receive_all, &receiver);

    unsigned long began = GetTickCount();

    right = select(0, 0, only(&set, one), 0, long_time) == 1 && took(began, 0) && right;
    right = closesocket(one) == 0 && right;
    finish(receiver.thread);

    return closesocket(receiver.socket) == 0 && right;
}

/* A time that passes, none at all, and something that comes before the time is over. */
static int check_select_times(void)
{
    static const TIMEVAL fifth = {0, 200000};
    static const TIMEVAL none = {0, 0};
    static const TIMEVAL long_time = {60, 0};
    static Job sender;
    SOCKET other;
    int right = pair(&sender.socket, &other);
    fd_set set;
    unsigned long began = GetTickCount();

    right = select(0, only(&set, other), 0, 0, &fifth) == 0 && set.fd_count == 0 &&
            took(began, 200) && right;
    began = GetTickCount();
    right = select(0, only(&set, other), 0, 0, &none) == 0 && took(began, 0) && right;
    sender.thread = start(send_byte, &sender);
    began = GetTickCount();
    right = select(0, only(&set, other), 0, 0, &long_time) == 1 && set.fd_count == 1 &&
            took(began, 0) && right;
    finish(sender.thread);
    /* With no socket there is nothing to wait for. */
    began = GetTickCount();
    right = select(0, 0, 0, 0, &long_time) == 0 && took(began, 0) && right;

    return close_two(sender.socket, other) && sender.result &&
           select_waits_for_room(&long_time) && right;
}

/* SO_RCVTIMEO: so long a recv waits, and no longer; the next waits again. */
static int check_time_limit(void)
{
    unsigned long limit = 200;
    unsigned long yes = 1;
    unsigned long no = 0;
    SOCKET one;
    SOCKET other;
    char got;
    int right = pair(&one, &other) &&
                setsockopt(other, SOL_SOCKET, SO_RCVTIMEO, (const char *) &limit, 4) == 0;

    /* It waits again once it has been told to, after it was not to. */
    right = ioctlsocket(other, FIONBIO, &yes) == 0 && ioctlsocket(other, FIONBIO, &no) == 0 && right;

    for (int i = 0; i < 2; i++) {
        unsigned long began = GetTickCount();

        right = refuses(recv(other, &got, 1, 0), WSAETIMEDOUT) && took(began, limit) && right;
    }

    return close_two(one, other) && right;
}

/* How many of twenty are connected before anybody accepts one. */
static unsigned int connected_at(int backlog)
{
    static const TIMEVAL a_while = {0, 100000};
    SOCKADDR_IN at;
    SOCKET callers[CALLERS];
    SOCKET listening = bound(SOCK_STREAM, &at);
    unsigned long yes = 1;
    unsigned int connected = 0;
    fd_set set;

    listen(listening, backlog);
    for (unsigned int i = 0; i < CALLERS; i++) {
        callers[i] = socket(AF_INET, SOCK_STREAM, 0);
        ioctlsocket(callers[i], FIONBIO, &yes);
        connect(callers[i], &at, sizeof(at));
        connected += (unsigned int) (select(0, 0, only(&set, callers[i]), 0, &a_while) == 1);
    }
    for (unsigned int i = 0; i < CALLERS; i++) {
        closesocket(callers[i]);
    }
    closesocket(listening);

    return connected;
}

/* As many wait as the program asked for, one at least, and one more, which is there on its way. */
static int check_callers(void)
{
    return connected_at(0) == 2 && connected_at(-1) == 2 && connected_at(1) == 2 &&
           connected_at(8) == 9 && connected_at(100) == CALLERS;
}

static unsigned int hooked;

static int __stdcall hook_that_counts(void)
{
    hooked++;

    return 0;
}

static int __stdcall hook_that_cancels(void)
{
    if (++hooked == 3) {
        WSACancelBlockingCall();
    }

    return 0;
}

/* A thread's hook runs while its calls wait, and may end them. */
static int check_hook(void)
{
    static const TIMEVAL none = {0, 0};
    static Job sender;
    SOCKET other;
    char got;
    fd_set set;
    int right = pair(&sender.socket, &other);

    hooked = 0;
    WSASetBlockingHook(hook_that_counts);
    sender.thread = start(send_byte, &sender);
    right = recv(other, &got, 1, 0) == 1 && hooked != 0 && right;
    finish(sender.thread);
    hooked = 0;
    WSASetBlockingHook(hook_that_cancels);
    right = refuses(recv(other, &got, 1, 0), WSAEINTR) && hooked == 3 && right;
    right = WSAUnhookBlockingHook() == 0 && right;
    /* With none to cancel it is the next that waits, and no call that does not. */
    right = WSACancelBlockingCall() == 0 && right;
    right = select(0, only(&set, other), 0, 0, &none) == 0 && right;
    right = refuses(recv(other, &got, 1, 0), WSAEINTR) && right;

    return close_two(sender.socket, other) && right;
}

/*
 * 0 is no socket, though the kernel's private call takes it for the network
 * itself; and nobody is told an address there is no room for.
 */
static int check_odd(void)
{
    unsigned long yes = 1;
    unsigned long no = 0;
    /* On, for five seconds. */
    unsigned long linger = 0x00050001UL;
    int four = 4;
    SOCKADDR_IN at;
    int size = sizeof(at) - 1;
    SOCKET one = bound(SOCK_STREAM, &at);
    int right = refuses(getsockname(one, &at, &size), WSAEFAULT);

    /* What is said not to be wanted, is not what was asked for before. */
    right = setsockopt(one, SOL_SOCKET, SO_LINGER, (const char *) &linger, 4) == 0 &&
            setsockopt(one, SOL_SOCKET, SO_DONTLINGER, (const char *) &no, 4) == 0 && right;
    linger = 0;
    right = getsockopt(one, SOL_SOCKET, SO_LINGER, (char *) &linger, &four) == 0 &&
            linger == 0x00050001UL && closesocket(one) == 0 && right;

    return refuses(closesocket(0), WSAENOTSOCK) && refuses(send(0, "x", 1, 0), WSAENOTSOCK) &&
           refuses(ioctlsocket(0, FIONBIO, &yes), WSAENOTSOCK) && right;
}

/* As many as a program can have, more than once: each time the same number. */
static int check_many(void)
{
    static SOCKET sockets[SOCKETS_MAX];
    unsigned int first = 0;
    int right = 1;

    for (int turn = 0; turn < 3; turn++) {
        unsigned int count = 0;

        while (count < SOCKETS_MAX &&
               (sockets[count] = socket(AF_INET, SOCK_DGRAM, 0)) != INVALID_SOCKET) {
            count++;
        }
        right = WSAGetLastError() == WSAEMFILE && count >= 100U && right;
        for (unsigned int i = 0; i < count; i++) {
            right = closesocket(sockets[i]) == 0 && right;
        }
        first = turn == 0 ? count : first;
        right = count == first && right;
    }

    return right;
}

/* A select that waits says of a refusal that the socket is in every set, each time it calls. */
static int select_says_refused(const SOCKADDR_IN *nobody)
{
    static const TIMEVAL long_time = {5, 0};
    SOCKET calling = socket(AF_INET, SOCK_STREAM, 0);
    unsigned long yes = 1;
    int right = ioctlsocket(calling, FIONBIO, &yes) == 0;

    for (int i = 0; i < 2; i++) {
        fd_set to_write;
        fd_set odd;

        right = refuses(connect(calling, nobody, sizeof(*nobody)), WSAEWOULDBLOCK) && right;
        right = select(0, 0, only(&to_write, calling), only(&odd, calling), &long_time) == 2 && right;
        /* Once told, it is no socket until it calls again. */
        right = refuses(select(0, 0, only(&to_write, calling), 0, &long_time), WSAENOTSOCK) && right;
    }

    return closesocket(calling) == 0 && right;
}

/* A port nobody has refuses at once; the same socket may call again when somebody has it. */
static int check_refused(void)
{
    SOCKADDR_IN at;
    int right = closesocket(bound(SOCK_STREAM, &at)) == 0;
    SOCKET calling = socket(AF_INET, SOCK_STREAM, 0);
    SOCKET listening = socket(AF_INET, SOCK_STREAM, 0);
    unsigned long began = GetTickCount();

    right = refuses(connect(calling, &at, sizeof(at)), WSAECONNREFUSED) && took(began, 0) && right;
    right = select_says_refused(&at) && right;
    right = bind(listening, &at, sizeof(at)) == 0 && listen(listening, 1) == 0 &&
            connect(calling, &at, sizeof(at)) == 0 && right;

    return close_two(calling, listening) && right;
}

static int only_address(const HOSTENT *host, unsigned long address)
{
    return host != 0 && host->h_length == 4 && *(unsigned long *) host->h_addr_list[0] == address &&
           host->h_addr_list[1] == 0 && host->h_aliases[0] == 0;
}

/* This machine's own names, which it has on no network too: 127.0.0.1 is there for it alone. */
static int check_names(void)
{
    char own[64];
    int right = gethostname(own, sizeof(own)) == 0 && app_text_equal(own, "forever95");
    const HOSTENT *host = gethostbyname(own);

    right = only_address(host, LOOPBACK) && app_text_equal(host->h_name, "forever95") && right;
    right = only_address(gethostbyname("Forever95"), LOOPBACK) && right;
    host = gethostbyname("loopback");

    right = only_address(host, LOOPBACK) && app_text_equal(host->h_name, "forever95") && right;

    return gethostbyname("localhostess") == 0 && WSAGetLastError() == WSATRY_AGAIN &&
           only_address(gethostbyname("localhost"), LOOPBACK) &&
           only_address(gethostbyname(0), LOOPBACK) && right;
}

/* There is no way out, and none is to come: who asks for one is told so at once. */
static int check_outside(void)
{
    SOCKADDR_IN at;
    SOCKET calling = socket(AF_INET, SOCK_STREAM, 0);
    SOCKET throwing = socket(AF_INET, SOCK_DGRAM, 0);
    unsigned long began = GetTickCount();
    int right = gethostbyname("www.test.example") == 0 && WSAGetLastError() == WSATRY_AGAIN;

    app_fill(&at, 0, sizeof(at));
    at.sin_family = AF_INET;
    at.sin_addr = 0x070200C0UL;
    at.sin_port = 0x5000;
    right = refuses(connect(calling, &at, sizeof(at)), WSAENETUNREACH) && right;
    right = refuses(sendto(throwing, "x", 1, 0, &at, sizeof(at)), WSAENETUNREACH) &&
            took(began, 0) && right;

    return close_two(calling, throwing) && right;
}

/* WSACleanup closes what the program left open; Winsock starts again after it. */
static int check_cleanup(WSADATA *data)
{
    SOCKET one;
    SOCKET other;
    char got;
    int right = pair(&one, &other) && WSACleanup() == 0 && WSAStartup(0x0101, data) == 0;

    right = refuses(recv(one, &got, 1, 0), WSAENOTSOCK) && right;

    return pair(&one, &other) && WSACleanup() == 0 && right;
}

void mainCRTStartup(void)
{
    static WSADATA data;
    unsigned long before = app_stack_pointer();
    unsigned long checks = 0;

    fill_much();
    if (WSAStartup(0x0101, &data) == 0) {
        checks |= check_stream() ? APP_LOOPBACK_STREAM : 0;
        checks |= check_seen_at_once() ? APP_LOOPBACK_SEEN_AT_ONCE : 0;
        checks |= check_much() ? APP_LOOPBACK_MUCH : 0;
        checks |= check_datagrams() ? APP_LOOPBACK_DATAGRAMS : 0;
        checks |= check_no_waiting() ? APP_LOOPBACK_NO_WAITING : 0;
        checks |= check_select_times() ? APP_LOOPBACK_SELECT_TIMES : 0;
        checks |= check_time_limit() ? APP_LOOPBACK_TIME_LIMIT : 0;
        checks |= check_callers() ? APP_LOOPBACK_CALLERS : 0;
        checks |= check_hook() ? APP_LOOPBACK_HOOK : 0;
        checks |= check_odd() ? APP_LOOPBACK_ODD : 0;
        checks |= check_many() ? APP_LOOPBACK_MANY : 0;
        checks |= check_refused() ? APP_LOOPBACK_REFUSED : 0;
        checks |= check_names() ? APP_LOOPBACK_NAMES : 0;
        checks |= check_outside() ? APP_LOOPBACK_OUTSIDE : 0;
        checks |= check_cleanup(&data) ? APP_LOOPBACK_CLEANUP : 0;
    }
    checks |= app_stack_pointer() == before ? APP_LOOPBACK_STACK_BALANCE : 0;

    ExitProcess(APP_CHECKS_STATUS(checks));
}
