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
 * winsock.wait and winsock.wait_restart: threads that wait for sockets, through
 * private call 0xF0E0 (ADR-703), on a machine of its own at 127.0.0.1. A wait
 * ends with what it waits for, among one socket or forty, or with its time;
 * with a close by another thread; for each of the threads that wait for one
 * socket, whatever else each waits for, the first to come first. A program that
 * is ended in a wait leaves nothing. With /restart, named init, the network
 * process ends under a wait and the wait with it. It reports what it found in
 * its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

#include "app_net.h"

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);

#define INFINITE 0xFFFFFFFFUL

/* How long a thread that is to do something lets the others come to wait first. */
#define A_WHILE 50UL
#define MANY 40U
#define THE_ONE 23U

/* What a thread of its own does to a socket after a while. */
typedef struct
{
    void *thread;
    uint32_t op;
    uint32_t socket;
} Later;

/* What a thread of its own waits for, with others of the program, and how it went. */
typedef struct
{
    void *thread;
    NetWaited waited[2];
    uint32_t count;
    uint32_t ready;
    uint32_t error;
} Waiter;

/* What a thread of its own receives, once there is a byte for it. */
typedef struct
{
    void *thread;
    uint32_t socket;
    char byte;
} Receiver;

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

static unsigned long __stdcall do_later(void *argument)
{
    Later *later = argument;
    uint32_t sent;

    Sleep(A_WHILE);
    if (later->op == NET_OP_SEND) {
        net_send(later->socket, "late", 4, &sent);
    } else {
        net_ask(later->op, later->socket, 0);
    }

    return 0;
}

static unsigned long __stdcall wait_too(void *argument)
{
    Waiter *waiter = argument;
    NetWait wait = {.waited = (uint32_t) waiter->waited,
                    .count = waiter->count,
                    .milliseconds = NET_WAIT_FOR_EVER};

    waiter->error = net_call(NET_CALL_WAIT, &wait);
    waiter->ready = wait.ready;

    return 0;
}

static int check_one(void)
{
    uint32_t one;
    uint32_t other;
    uint32_t error;

    if (!net_pair(&one, &other)) {
        return 0;
    }

    Later send = {.op = NET_OP_SEND, .socket = one};
    /* Writable it is from the start, which nobody has to wait for. */
    int right = net_wait(other, NET_STATE_WRITABLE, NET_WAIT_FOR_EVER, &error) != 0 && error == 0;

    send.thread = start(do_later, &send);
    right = net_wait(other, NET_STATE_READABLE, NET_WAIT_FOR_EVER, &error) == NET_STATE_READABLE &&
            right;
    finish(send.thread);
    net_ask(NET_OP_CLOSE, one, 0);
    net_ask(NET_OP_CLOSE, other, 0);

    return right;
}

static int check_time(void)
{
    uint32_t socket = net_open(NET_KIND_DATAGRAM);
    uint32_t error;
    unsigned long before = GetTickCount();
    int right = net_wait(socket, NET_STATE_READABLE, 0, &error) == 0 && error == 0 &&
                GetTickCount() - before < 1000UL;

    before = GetTickCount();
    right = net_wait(socket, NET_STATE_READABLE, 105, &error) == 0 && error == 0 &&
            GetTickCount() - before >= 100UL && GetTickCount() - before < 5000UL && right;
    net_ask(NET_OP_CLOSE, socket, 0);

    return right;
}

/* Forty datagram sockets, one of which something comes to; each says how it is. */
static int check_many(void)
{
    static NetWaited waited[MANY];
    NetWait wait = {
        .waited = (uint32_t) waited, .count = MANY, .milliseconds = NET_WAIT_FOR_EVER};
    uint32_t sender = net_open(NET_KIND_DATAGRAM);
    int right = 1;

    for (uint32_t i = 0; i < MANY; i++) {
        waited[i].socket = net_open(NET_KIND_DATAGRAM);
        waited[i].states = NET_STATE_READABLE;
        waited[i].found = 0xFFFFFFFFU;
        right = net_ask_address(NET_OP_BIND, waited[i].socket, net_address(LOOPBACK, 0)) == 0 &&
                right;
    }
    right = net_ask_address(NET_OP_CONNECT, sender,
                            net_address(LOOPBACK, net_port(waited[THE_ONE].socket))) == 0 &&
            right;

    Later send = {.op = NET_OP_SEND, .socket = sender};

    send.thread = start(do_later, &send);
    right = net_call(NET_CALL_WAIT, &wait) == 0 && wait.ready == 1 && right;
    finish(send.thread);
    for (uint32_t i = 0; i < MANY; i++) {
        uint32_t readable = i == THE_ONE ? NET_STATE_READABLE : 0;

        right = waited[i].found == (NET_STATE_BOUND | NET_STATE_WRITABLE | readable) && right;
        waited[i].states = NET_STATE_WRITABLE;
    }
    /* All of them count, and the time plays no part then. */
    right = net_call(NET_CALL_WAIT, &wait) == 0 && wait.ready == MANY && right;
    for (uint32_t i = 0; i < MANY; i++) {
        net_ask(NET_OP_CLOSE, waited[i].socket, 0);
    }
    net_ask(NET_OP_CLOSE, sender, 0);

    return right;
}

/* A handle that is closed under a wait for it alone, and under one for two. */
static int check_closed(void)
{
    uint32_t staying = net_open(NET_KIND_DATAGRAM);
    int right = 1;

    for (uint32_t count = 1; count <= 2U; count++) {
        Waiter waiter = {.waited = {{.socket = net_open(NET_KIND_DATAGRAM),
                                     .states = NET_STATE_READABLE},
                                    {.socket = staying, .states = NET_STATE_READABLE}},
                         .count = count};

        waiter.thread = start(wait_too, &waiter);
        Sleep(A_WHILE);
        right = net_ask(NET_OP_CLOSE, waiter.waited[0].socket, 0) == 0 && right;
        finish(waiter.thread);
        right = waiter.error == NET_ERROR_NOT_SOCKET && right;
    }
    net_ask(NET_OP_CLOSE, staying, 0);

    return right;
}

/* One waits for two sockets, then another for one of them alone: both hear of it. */
static int check_together(void)
{
    uint32_t one;
    uint32_t other;
    uint32_t silent = net_open(NET_KIND_DATAGRAM);
    uint32_t sent;

    if (!net_pair(&one, &other)) {
        return 0;
    }

    Waiter of_two = {.waited = {{.socket = silent, .states = NET_STATE_READABLE},
                                {.socket = other, .states = NET_STATE_READABLE}},
                     .count = 2};
    Waiter of_one = {.waited = {{.socket = other, .states = NET_STATE_READABLE}}, .count = 1};

    of_two.thread = start(wait_too, &of_two);
    Sleep(A_WHILE);
    of_one.thread = start(wait_too, &of_one);
    Sleep(A_WHILE);

    int right = net_send(one, "both", 4, &sent) == 0;

    finish(of_two.thread);
    finish(of_one.thread);
    right = of_two.error == 0 && of_two.ready == 1 && of_two.waited[1].found != 0 &&
            of_one.error == 0 && of_one.ready == 1 && right;
    net_ask(NET_OP_CLOSE, one, 0);
    net_ask(NET_OP_CLOSE, other, 0);
    net_ask(NET_OP_CLOSE, silent, 0);

    return right;
}

static unsigned long __stdcall receive_one(void *argument)
{
    Receiver *receiver = argument;
    uint32_t error;

    for (;;) {
        NetAsk ask = {.op = NET_OP_RECEIVE,
                      .socket = receiver->socket,
                      .data = (uint32_t) &receiver->byte,
                      .length = 1};

        if (net_call(NET_CALL_ASK, &ask) != NET_ERROR_WOULD_BLOCK) {
            return 0;
        }
        net_wait(receiver->socket, NET_STATE_READABLE, NET_WAIT_FOR_EVER, &error);
    }
}

/* Two threads receive from one socket: the first byte is the first one's (Q114TWO). */
static int check_in_turn(void)
{
    uint32_t one;
    uint32_t other;
    uint32_t sent;

    if (!net_pair(&one, &other)) {
        return 0;
    }

    Receiver first = {.socket = other};
    Receiver second = {.socket = other};

    first.thread = start(receive_one, &first);
    Sleep(A_WHILE);
    second.thread = start(receive_one, &second);
    Sleep(A_WHILE);

    int right = net_send(one, "1", 1, &sent) == 0;

    Sleep(A_WHILE);
    right = net_send(one, "2", 1, &sent) == 0 && right;
    finish(first.thread);
    finish(second.thread);
    net_ask(NET_OP_CLOSE, one, 0);
    net_ask(NET_OP_CLOSE, other, 0);

    return right && first.byte == '1' && second.byte == '2';
}

/* A copy of this program, which waits for a socket for good, and is ended there. */
static int check_ended(void)
{
    static char command[] = "APP.EXE /child";
    STARTUPINFOA startup;
    PROCESS_INFORMATION child;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &child)) {
        return 0;
    }
    Sleep(4U * A_WHILE);

    int right = TerminateProcess(child.hProcess, 1);

    WaitForSingleObject(child.hProcess, INFINITE);
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);

    return right;
}

static void be_child(void)
{
    uint32_t error;
    Waiter other = {.waited = {{.socket = net_open(NET_KIND_DATAGRAM),
                                .states = NET_STATE_READABLE},
                               {.socket = net_open(NET_KIND_DATAGRAM),
                                .states = NET_STATE_READABLE}},
                    .count = 2};

    start(wait_too, &other);
    net_wait(net_open(NET_KIND_DATAGRAM), NET_STATE_READABLE, NET_WAIT_FOR_EVER, &error);
    ExitProcess(2);
}

/* A machine with no card is on no network, and does not come to be on one. */
static int check_network(void)
{
    uint32_t error;

    return net_wait(0, NET_STATE_CONNECTED, 50, &error) == 0 && error == 0;
}

static int check_refused(void)
{
    static const NetWaited constant = {.socket = 0, .states = 0};
    NetWait nowhere = {.waited = 0, .count = 1};
    NetWait in_constants = {.waited = (uint32_t) &constant, .count = 1};
    NetWait far_too_many = {.waited = (uint32_t) &constant, .count = NET_WAITED_MAX + 1U};
    NetWait none = {.waited = 0, .count = 0, .milliseconds = 20, .ready = 7};
    uint32_t error;

    net_wait(0x1235U, NET_STATE_READABLE, NET_WAIT_FOR_EVER, &error);

    return error == NET_ERROR_NOT_SOCKET &&
           net_call(NET_CALL_WAIT, 0) == NET_CALL_BAD_POINTER &&
           net_call(NET_CALL_WAIT, &nowhere) == NET_CALL_BAD_POINTER &&
           net_call(NET_CALL_WAIT, &in_constants) == NET_CALL_BAD_POINTER &&
           net_call(NET_CALL_WAIT, &far_too_many) == NET_CALL_REFUSED &&
           net_call(NET_CALL_WAIT, &none) == 0 && none.ready == 0;
}

/* Init's call, which the suite lets this program make (kernel/win32/user_startup.h). */
#define SYSCALL_INIT_RESTART 0xF015UL

/* The network process ends under a wait for a socket, for two, and for the network. */
static int check_restart(void)
{
    const char *name = "tcpip";
    unsigned long id = SYSCALL_INIT_RESTART;
    unsigned long length = app_strlen(name);
    uint32_t socket = net_open(NET_KIND_DATAGRAM);
    uint32_t error;
    static Waiter waiters[3];

    waiters[0].waited[0].socket = socket;
    waiters[0].waited[0].states = NET_STATE_READABLE;
    waiters[0].count = 1;
    waiters[1].waited[0].socket = socket;
    waiters[1].waited[0].states = NET_STATE_CONNECTED;
    waiters[1].waited[1].socket = net_open(NET_KIND_DATAGRAM);
    waiters[1].waited[1].states = NET_STATE_URGENT;
    waiters[1].count = 2;
    waiters[2].waited[0].states = NET_STATE_CONNECTED;
    waiters[2].count = 1;
    for (uint32_t i = 0; i < 3U; i++) {
        waiters[i].thread = start(wait_too, &waiters[i]);
    }
    Sleep(A_WHILE);
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(name), "+d"(length) : : "memory");
    for (uint32_t i = 0; i < 2U; i++) {
        finish(waiters[i].thread);
    }

    /* The last may wait on, for the new process's network, once it is back that quickly. */
    return id == 0 && waiters[0].error == 0 && waiters[0].ready == 1 &&
           (waiters[0].waited[0].found & NET_STATE_FAILED) != 0 && waiters[1].error == 0 &&
           waiters[1].ready == 2 &&
           net_wait(socket, NET_STATE_CONNECTED, NET_WAIT_FOR_EVER, &error) == 0 && error == 0;
}

void mainCRTStartup(void)
{
    const char *line = GetCommandLineA();
    unsigned long checks = 0;

    while (*line != '\0' && *line != '/') {
        line++;
    }

    switch (*line == '/' ? line[1] : '\0') {
    case 'c':
        be_child();
        break;
    case 'r':
        checks |= check_restart() ? APP_NET_WAIT_RESTART : 0;
        break;
    default:
        checks |= check_one() ? APP_NET_WAIT_ONE : 0;
        checks |= check_time() ? APP_NET_WAIT_TIME : 0;
        checks |= check_many() ? APP_NET_WAIT_MANY : 0;
        checks |= check_closed() ? APP_NET_WAIT_CLOSED : 0;
        checks |= check_together() ? APP_NET_WAIT_TOGETHER : 0;
        checks |= check_in_turn() ? APP_NET_WAIT_IN_TURN : 0;
        checks |= check_ended() ? APP_NET_WAIT_ENDED : 0;
        checks |= check_network() ? APP_NET_WAIT_NETWORK : 0;
        checks |= check_refused() ? APP_NET_WAIT_REFUSED : 0;
        break;
    }
    checks |= net_stack_balanced ? APP_NET_WAIT_STACK_BALANCE : 0;

    ExitProcess(APP_CHECKS_STATUS(checks));
}
