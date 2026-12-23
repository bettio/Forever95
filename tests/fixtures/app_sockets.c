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
 * winsock.sockets and its twins: sockets as handles of a program's, through
 * private call 0xF0E0 (ADR-703), on a machine of its own at 127.0.0.1. A
 * socket is one until it is closed and nothing else is; streams and datagrams
 * arrive, and a connection nobody waits for is refused; a copy of a handle, in
 * a child too, keeps the socket until it is closed, or its program ends; there
 * can be as many as there are handles; and the program ends with some open.
 *
 * With a toy network process, /toy, a program ends while a socket is being made
 * for it, and sockets are closed while there is no room to ask: each is closed
 * there in the end. With /dies the process ends and takes them all along, one
 * that is being made among them. With /restart, named init, it has the real one
 * started again: what it had is of no use then, and new sockets are. It reports
 * what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

#include "app_net.h"
#include "toynet.h"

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
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) int __stdcall DuplicateHandle(void *hSourceProcessHandle, void *hSourceHandle,
                                                    void *hTargetProcessHandle,
                                                    void **lpTargetHandle,
                                                    unsigned long dwDesiredAccess,
                                                    int bInheritHandle, unsigned long dwOptions);
__declspec(dllimport) void *__stdcall GetCurrentProcess(void);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetFileType(void *hFile);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INFINITE 0xFFFFFFFFUL
#define WAIT_FAILED 0xFFFFFFFFUL
#define ERROR_INVALID_HANDLE 6UL
#define DUPLICATE_SAME_ACCESS 2UL

#define CHILD_SENT 0x600DUL
#define CHILD_LEFT_ONE_ASKING 0x601DUL

/* More than any table of handles has places for. */
#define SOCKETS 200
/* A program has about 120 handles left for them. */
#define SOCKETS_AT_LEAST 100U

static uint32_t sockets[SOCKETS];

static uint32_t copy_of(uint32_t socket, int inheritable)
{
    void *copy = 0;

    DuplicateHandle(GetCurrentProcess(), (void *) socket, GetCurrentProcess(), &copy, 0,
                    inheritable, DUPLICATE_SAME_ACCESS);

    return (uint32_t) copy;
}

/* This program again, with a word and a handle on its command line; its exit code. */
static unsigned long run_child(char word, uint32_t handle)
{
    static const char digits[] = "0123456789ABCDEF";
    char command[] = "APP.EXE /? 00000000";
    STARTUPINFOA startup;
    PROCESS_INFORMATION child;
    unsigned long code = 0;

    command[9] = word;
    for (int i = 0; i < 8; i++) {
        command[11 + i] = digits[handle >> (28 - 4 * i) & 0xFU];
    }
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 1, 0, 0, 0, &startup, &child)) {
        return 0;
    }
    WaitForSingleObject(child.hProcess, INFINITE);
    GetExitCodeProcess(child.hProcess, &code);
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);

    return code;
}

static int check_made(void)
{
    uint32_t stream = net_open(NET_KIND_STREAM);
    uint32_t datagram = net_open(NET_KIND_DATAGRAM);
    NetAsk odd = {.op = NET_OP_OPEN, .arguments = {99, NET_KIND_STREAM, 0}};
    uint32_t error = net_call(NET_CALL_ASK, &odd);

    return stream != 0 && datagram != 0 && stream != datagram && error == NET_ERROR_FAMILY &&
           net_ask(NET_OP_CLOSE, stream, 0) == 0 && net_ask(NET_OP_CLOSE, datagram, 0) == 0;
}

/*
 * Every operation of a socket's on what is none: a number, an event, a socket
 * that was closed. Closing 0 closes all of them.
 */
static int check_not_one(void)
{
    static const uint32_t of_a_socket[] = {
        NET_OP_CLOSE,   NET_OP_BIND,     NET_OP_LISTEN, NET_OP_ACCEPT,     NET_OP_CONNECT,
        NET_OP_SEND,    NET_OP_RECEIVE,  NET_OP_NAME,   NET_OP_SET_OPTION, NET_OP_GET_OPTION,
        NET_OP_SHUTDOWN, NET_OP_STATE};
    void *event = CreateEventA(0, 1, 0, 0);
    uint32_t closed = net_open(NET_KIND_STREAM);
    int right = net_ask(NET_OP_CLOSE, closed, 0) == 0;
    const uint32_t none[] = {0, 0xFFFFFFFFU, 0x1235U, (uint32_t) event, closed};

    for (uint32_t i = 0; i < sizeof(none) / sizeof(none[0]); i++) {
        for (uint32_t j = 0; j < sizeof(of_a_socket) / sizeof(of_a_socket[0]); j++) {
            uint32_t expected = none[i] == 0 && of_a_socket[j] == NET_OP_CLOSE ? 0 : NET_ERROR_NOT_SOCKET;

            right = net_ask(of_a_socket[j], none[i], 0) == expected && right;
        }
    }

    return right && SetEvent(event) && CloseHandle(event);
}

static int check_talk(void)
{
    uint32_t one;
    uint32_t other;
    char got[16];
    uint32_t sent;
    int right = net_pair(&one, &other) && net_passes(one, other, "there") &&
                net_passes(other, one, "and back") &&
                net_ask(NET_OP_SHUTDOWN, one, NET_SHUTDOWN_SEND) == 0 && net_ended(other) &&
                net_passes(other, one, "still");

    net_ask(NET_OP_CLOSE, one, 0);
    net_ask(NET_OP_CLOSE, other, 0);

    uint32_t sender = net_open(NET_KIND_DATAGRAM);
    uint32_t receiver = net_open(NET_KIND_DATAGRAM);

    right = net_ask_address(NET_OP_BIND, sender, net_address(LOOPBACK, 0)) == 0 &&
            net_ask_address(NET_OP_BIND, receiver, net_address(LOOPBACK, 0)) == 0 && right;

    NetAsk send = {.op = NET_OP_SEND,
                   .socket = sender,
                   .address = net_address(LOOPBACK, net_port(receiver)),
                   .data = (uint32_t) "a datagram",
                   .length = 10};
    NetAsk receive = {.op = NET_OP_RECEIVE,
                      .socket = receiver,
                      .data = (uint32_t) got,
                      .length = sizeof(got)};

    sent = net_call(NET_CALL_ASK, &send);
    right = sent == 0 && send.results[0] == 10 && net_until(&receive) == 0 &&
            receive.results[0] == 10 && app_bytes_equal(got, "a datagram", 10) &&
            receive.address.port == net_port(sender) && receive.address.length == 4 && right;
    net_ask(NET_OP_CLOSE, sender, 0);
    net_ask(NET_OP_CLOSE, receiver, 0);

    return right;
}

/* A port that was somebody's a moment ago, and is nobody's now. */
static int check_refused(void)
{
    uint16_t port;
    uint32_t listening = net_listen(1, &port);
    uint32_t caller = net_open(NET_KIND_STREAM);
    NetAsk why = {.op = NET_OP_GET_OPTION, .socket = caller, .arguments = {NetOptionError}};

    net_ask(NET_OP_CLOSE, listening, 0);

    uint32_t error = net_ask_address(NET_OP_CONNECT, caller, net_address(LOOPBACK, port));
    int right = error == NET_ERROR_IN_PROGRESS || error == NET_ERROR_REFUSED;

    if (error == NET_ERROR_IN_PROGRESS) {
        right = (net_state(caller, NET_STATE_FAILED) & NET_STATE_FAILED) != 0 &&
                net_call(NET_CALL_ASK, &why) == 0 && why.results[0] == NET_ERROR_REFUSED;
    }

    return net_ask(NET_OP_CLOSE, caller, 0) == 0 && right;
}

/* What KERNEL32 makes of one, as on Windows 95 (Q113WSOK ksock). */
static int check_kernel(void)
{
    void *socket = (void *) net_open(NET_KIND_STREAM);
    int right = GetFileType(socket) == 0;

    SetLastError(0);
    right = WaitForSingleObject(socket, 0) == WAIT_FAILED && GetLastError() == ERROR_INVALID_HANDLE &&
            right;
    right = CloseHandle(socket) && right;
    SetLastError(0);

    return !CloseHandle(socket) && GetLastError() == ERROR_INVALID_HANDLE && right;
}

static int check_copies(void)
{
    uint32_t one;
    uint32_t other;

    if (!net_pair(&one, &other)) {
        return 0;
    }

    uint32_t copy = copy_of(one, 0);
    int right = copy != 0 && copy != one && net_ask(NET_OP_CLOSE, one, 0) == 0 &&
                net_passes(copy, other, "by the copy") && net_passes(other, copy, "to it") &&
                CloseHandle((void *) copy) && net_ended(other);

    return net_ask(NET_OP_CLOSE, other, 0) == 0 && right;
}

/* The child gets a copy at the same value, uses it and ends without closing it. */
static int check_child(void)
{
    uint32_t one;
    uint32_t other;
    char got[8];
    uint32_t received;

    if (!net_pair(&one, &other)) {
        return 0;
    }

    uint32_t copy = copy_of(one, 1);
    int right = run_child('s', copy) == CHILD_SENT && net_receive(other, got, 8, &received) == 0 &&
                received == 5 && app_bytes_equal(got, "child", 5) &&
                net_passes(one, other, "the parent still") && net_ask(NET_OP_CLOSE, copy, 0) == 0 &&
                net_ask(NET_OP_CLOSE, one, 0) == 0 && net_ended(other);

    return net_ask(NET_OP_CLOSE, other, 0) == 0 && right;
}

static int check_many(void)
{
    uint32_t count = 0;
    NetAsk one_more = {.op = NET_OP_OPEN, .arguments = {NET_FAMILY_IPV4, NET_KIND_DATAGRAM, 0}};
    int right = 1;

    while (count < SOCKETS && (sockets[count] = net_open(NET_KIND_DATAGRAM)) != 0) {
        count++;
    }
    right = count >= SOCKETS_AT_LEAST && count < SOCKETS &&
            net_call(NET_CALL_ASK, &one_more) == NET_ERROR_TOO_MANY;
    right = net_ask(NET_OP_CLOSE, sockets[50], 0) == 0 && right;
    sockets[50] = net_open(NET_KIND_STREAM);
    right = sockets[50] != 0 && right;
    for (uint32_t i = 0; i < count; i++) {
        right = net_ask(NET_OP_CLOSE, sockets[i], 0) == 0 && right;
    }

    return right;
}

/* A name being looked up is a handle too, which is no stream. */
static int check_names(void)
{
    static NetFound found;
    NetAsk look_up = {.op = NET_OP_LOOK_UP,
                      .arguments = {NET_FAMILY_IPV4, 0, 0},
                      .data = (uint32_t) "localhost",
                      .length = 9};
    uint32_t received;

    if (net_call(NET_CALL_ASK, &look_up) != 0) {
        return 0;
    }

    uint32_t lookup = look_up.results[0];
    int right = net_receive(lookup, &found, sizeof(found), &received) == 0 &&
                received == sizeof(found) && found.count == 1 &&
                app_bytes_equal(found.addresses[0].bytes, "\x7F\0\0\1", 4) &&
                net_ask(NET_OP_LISTEN, lookup, 1) == NET_ERROR_NOT_SUPPORTED;

    return net_ask(NET_OP_CLOSE, lookup, 0) == 0 && right;
}

/* Left open, for the program's end to close: the suite holds that nothing of them is left. */
static int check_left(void)
{
    uint32_t one;
    uint32_t other;
    uint32_t sent;
    uint16_t port;
    static const char much[4096];

    return net_listen(5, &port) != 0 && net_open(NET_KIND_DATAGRAM) != 0 &&
           net_pair(&one, &other) && net_send(one, much, sizeof(much), &sent) == 0 && sent != 0;
}

static unsigned long __stdcall opening(void *unused)
{
    NetAsk ask = {.op = NET_OP_OPEN, .arguments = {NET_FAMILY_IPV4, TOYNET_KIND_LATE, 0}};

    (void) unused;
    net_call(NET_CALL_ASK, &ask);

    return 0;
}

static unsigned long __stdcall late(void *unused)
{
    NetAsk ask = {.op = NET_OP_STATUS, .arguments = {TOYNET_LATE, 0, 0}};

    (void) unused;
    net_call(NET_CALL_ASK, &ask);

    return 0;
}

/* The toy closes the socket it made for a child that had ended by then. */
static int check_left_asking(void)
{
    NetAsk first = {.op = NET_OP_STATUS, .arguments = {TOYNET_ANSWER, 0, 0}};
    /* The region is served once this is answered, or the child would end waiting for that. */
    int right = net_call(NET_CALL_ASK, &first) == 0 &&
                run_child('o', 0) == CHILD_LEFT_ONE_ASKING;

    Sleep(2U * TOYNET_LATE_MS);

    return right;
}

/* Every room taken: what is closed now is asked for once there is one again. */
static int check_no_room(void)
{
    void *threads[NET_SLOTS];
    unsigned long id;
    int right = 1;

    for (uint32_t i = 0; i < 3U; i++) {
        sockets[i] = net_open(NET_KIND_STREAM);
    }
    for (uint32_t i = 0; i < NET_SLOTS; i++) {
        threads[i] = CreateThread(0, 0, late, 0, 0, &id);
    }
    Sleep(50);
    for (uint32_t i = 0; i < 3U; i++) {
        right = net_ask(NET_OP_CLOSE, sockets[i], 0) == 0 && right;
    }
    for (uint32_t i = 0; i < NET_SLOTS; i++) {
        WaitForSingleObject(threads[i], INFINITE);
        CloseHandle(threads[i]);
    }

    return right;
}

static int check_dies(void)
{
    uint32_t socket = net_open(NET_KIND_STREAM);
    uint32_t copy = copy_of(socket, 0);
    NetAsk die = {.op = NET_OP_STATUS, .arguments = {TOYNET_DIE, 0, 0}};
    unsigned long id;

    CloseHandle(CreateThread(0, 0, opening, 0, 0, &id));
    Sleep(50);

    return socket != 0 && net_call(NET_CALL_ASK, &die) == NET_CALL_NO_NETWORK &&
           net_ask(NET_OP_STATE, socket, 0) == NET_ERROR_DOWN &&
           net_ask(NET_OP_LISTEN, copy, 1) == NET_ERROR_DOWN &&
           net_ask(NET_OP_CLOSE, socket, 0) == 0 && CloseHandle((void *) copy) &&
           net_ask(NET_OP_STATE, socket, 0) == NET_ERROR_NOT_SOCKET &&
           net_open(NET_KIND_STREAM) == 0;
}

/* Init's call, which the suite lets this program make (kernel/win32/user_startup.h). */
#define SYSCALL_INIT_RESTART 0xF015UL

static int check_restart(void)
{
    const char *name = "tcpip";
    unsigned long id = SYSCALL_INIT_RESTART;
    unsigned long length = app_strlen(name);
    uint32_t one;
    uint32_t other;
    uint32_t stale;
    int right = net_pair(&one, &other);

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(name), "+d"(length) : : "memory");
    right = id == 0 && net_ask(NET_OP_STATE, one, 0) == NET_ERROR_DOWN &&
            net_ask(NET_OP_LISTEN, other, 1) == NET_ERROR_DOWN && right;
    stale = one;

    right = net_pair(&one, &other) && net_passes(one, other, "anew") && right;

    return net_ask(NET_OP_STATE, stale, 0) == NET_ERROR_DOWN &&
           net_ask(NET_OP_CLOSE, stale, 0) == 0 && net_passes(other, one, "still there") && right;
}

static uint32_t handle_in(const char *text)
{
    uint32_t handle = 0;

    for (; *text != '\0'; text++) {
        handle = handle << 4 | (uint32_t) (*text <= '9' ? *text - '0' : *text - 'A' + 10);
    }

    return handle;
}

/* The copies this program starts of itself. */
static void be_child(char word, const char *handle)
{
    unsigned long id;
    uint32_t sent;

    if (word == 's') {
        ExitProcess(net_send(handle_in(handle), "child", 5, &sent) == 0 && sent == 5 ? CHILD_SENT
                                                                                    : 1);
    }
    if (word == 'o') {
        CreateThread(0, 0, opening, 0, 0, &id);
        Sleep(50);
        ExitProcess(CHILD_LEFT_ONE_ASKING);
    }
}

void mainCRTStartup(void)
{
    const char *line = GetCommandLineA();
    unsigned long checks = 0;

    while (*line != '\0' && *line != '/') {
        line++;
    }

    switch (*line == '/' ? line[1] : '\0') {
    case 's':
    case 'o':
        be_child(line[1], line + 3);
        break;
    case 't':
        checks |= check_left_asking() ? APP_SOCKETS_LEFT_ASKING : 0;
        checks |= check_no_room() ? APP_SOCKETS_NO_ROOM : 0;
        /* The toy would do as it is asked with whatever the kernel took for a socket. */
        checks |= check_not_one() ? APP_SOCKETS_NOT_ONE : 0;
        break;
    case 'd':
        checks |= check_dies() ? APP_SOCKETS_DIES : 0;
        break;
    case 'r':
        checks |= check_restart() ? APP_SOCKETS_RESTART : 0;
        break;
    default:
        checks |= check_made() ? APP_SOCKETS_MADE : 0;
        checks |= check_not_one() ? APP_SOCKETS_NOT_ONE : 0;
        checks |= check_talk() ? APP_SOCKETS_TALK : 0;
        checks |= check_refused() ? APP_SOCKETS_REFUSED : 0;
        checks |= check_kernel() ? APP_SOCKETS_KERNEL : 0;
        checks |= check_copies() ? APP_SOCKETS_COPIES : 0;
        checks |= check_child() ? APP_SOCKETS_CHILD : 0;
        checks |= check_many() ? APP_SOCKETS_MANY : 0;
        checks |= check_names() ? APP_SOCKETS_NAMES : 0;
        checks |= check_left() ? APP_SOCKETS_LEFT : 0;
        break;
    }
    checks |= net_stack_balanced ? APP_SOCKETS_STACK_BALANCE : 0;

    ExitProcess(APP_CHECKS_STATUS(checks));
}
