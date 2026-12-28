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
 * winsock.thread_ends and winsock.server_ends (ADR-704): four threads wait in
 * recv, send, accept and select. In the first they are ended there, by
 * TerminateThread; in the second, named init, the network process ends under
 * them: each call says that the network is down. Either way the program goes on
 * with new sockets, and leaves nothing behind. Two reads go on beside it all
 * (ADR-716): with the network gone they are over with nothing, and else they
 * share what comes then. A last one is still waiting as the program ends. It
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
__declspec(dllimport) int __stdcall TerminateThread(void *hThread, unsigned long dwExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);

typedef struct
{
    unsigned long Internal;
    unsigned long InternalHigh;
    unsigned long Offset;
    unsigned long OffsetHigh;
    void *hEvent;
} OVERLAPPED;

__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             OVERLAPPED *lpOverlapped);
__declspec(dllimport) int __stdcall GetOverlappedResult(void *hFile, OVERLAPPED *lpOverlapped,
                                                        unsigned long *lpNumberOfBytesTransferred,
                                                        int bWait);

#define ERROR_IO_INCOMPLETE 996UL
#define ERROR_IO_PENDING 997UL
#define INFINITE 0xFFFFFFFFUL
#define WAIT_OBJECT_0 0UL
#define WAIT_TIMEOUT 258UL

/* How long the threads have to come to wait. */
#define A_WHILE 200UL
#define MUCH 100000

/* Init's call, which the suite lets this program make (kernel/win32/user_startup.h). */
#define SYSCALL_INIT_RESTART 0xF015UL

typedef struct
{
    unsigned long(__stdcall *run)(void *);
    void *thread;
    SOCKET socket;
    int answer;
    int error;
} Waiter;

static char much[MUCH];

static SOCKET listening_at(SOCKADDR_IN *at)
{
    SOCKET made = socket(AF_INET, SOCK_STREAM, 0);
    int size = sizeof(*at);

    app_fill(at, 0, sizeof(*at));
    at->sin_family = AF_INET;
    at->sin_addr = LOOPBACK;
    bind(made, at, sizeof(*at));
    getsockname(made, at, &size);
    listen(made, 5);

    return made;
}

/* A connection, over which a few bytes go and come. */
static int talk(SOCKET *one, SOCKET *other)
{
    SOCKADDR_IN at;
    SOCKET listening = listening_at(&at);
    char got[4];

    *one = socket(AF_INET, SOCK_STREAM, 0);

    int right = connect(*one, &at, sizeof(at)) == 0;

    *other = accept(listening, 0, 0);

    return send(*one, "yes", 3, 0) == 3 && recv(*other, got, 4, 0) == 3 &&
           closesocket(listening) == 0 && right;
}

static void done(Waiter *waiter, int answer)
{
    waiter->answer = answer;
    waiter->error = WSAGetLastError();
}

static unsigned long __stdcall receive(void *argument)
{
    Waiter *waiter = argument;
    char got;

    done(waiter, recv(waiter->socket, &got, 1, 0));

    return 0;
}

/* Until there is no more room, for nobody takes it. */
static unsigned long __stdcall send_much(void *argument)
{
    Waiter *waiter = argument;
    int answer = 0;

    while (answer != SOCKET_ERROR) {
        answer = send(waiter->socket, much, MUCH, 0);
    }
    done(waiter, answer);

    return 0;
}

static unsigned long __stdcall take_call(void *argument)
{
    Waiter *waiter = argument;

    done(waiter, (int) accept(waiter->socket, 0, 0));

    return 0;
}

static unsigned long __stdcall choose(void *argument)
{
    Waiter *waiter = argument;
    fd_set set;

    set.fd_count = 1;
    set.fd_array[0] = waiter->socket;
    done(waiter, select(0, &set, 0, 0, 0));

    return 0;
}

static void end_network(void)
{
    const char *name = "tcpip";
    unsigned long id = SYSCALL_INIT_RESTART;
    unsigned long length = app_strlen(name);

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(name), "+d"(length) : : "memory");
}

/* All four waited, and are over now, as they are to be. */
static int check_ends(int network_ends)
{
    static Waiter waiters[] = {{receive, 0, 0, 0, 0},
                               {send_much, 0, 0, 0, 0},
                               {take_call, 0, 0, 0, 0},
                               {choose, 0, 0, 0, 0}};
    static const unsigned int count = sizeof(waiters) / sizeof(waiters[0]);
    /* The other sides, which say and take nothing. */
    SOCKET quiet[3];
    SOCKADDR_IN at;
    unsigned long id;
    int right = talk(&waiters[0].socket, &quiet[0]) && talk(&waiters[1].socket, &quiet[1]) &&
                talk(&waiters[3].socket, &quiet[2]);

    waiters[2].socket = listening_at(&at);
    for (unsigned int i = 0; i < count; i++) {
        waiters[i].thread = CreateThread(0, 0, waiters[i].run, &waiters[i], 0, &id);
    }
    Sleep(A_WHILE);
    for (unsigned int i = 0; i < count; i++) {
        right = WaitForSingleObject(waiters[i].thread, 0) == WAIT_TIMEOUT && right;
    }
    if (network_ends) {
        end_network();
    }
    for (unsigned int i = 0; i < count; i++) {
        right = (network_ends || TerminateThread(waiters[i].thread, 1)) && right;
        right = WaitForSingleObject(waiters[i].thread, INFINITE) == WAIT_OBJECT_0 && right;
        CloseHandle(waiters[i].thread);
        right = closesocket(waiters[i].socket) == 0 && right;
        right = (i == 3 || closesocket(quiet[i]) == 0) && right;
    }

    /* A select is told by its set, and the others by their error. */
    for (unsigned int i = 0; network_ends && i < 3U; i++) {
        right = waiters[i].answer == SOCKET_ERROR && waiters[i].error == WSAENETDOWN && right;
    }

    return (!network_ends || waiters[3].answer == 1) && right;
}

/* A read that goes on beside the program. */
typedef struct
{
    OVERLAPPED overlapped;
    char room[20];
} Beside;

static int begin_beside(Beside *read, SOCKET s)
{
    unsigned long count = 77;

    read->overlapped.hEvent = CreateEventA(0, 1, 0, 0);

    return !ReadFile((void *) s, read->room, sizeof(read->room), &count, &read->overlapped) &&
           GetLastError() == ERROR_IO_PENDING && count == 0;
}

/* Over, with so many bytes. */
static int ended_with(Beside *read, SOCKET s, unsigned long bytes)
{
    unsigned long count = 77;

    return WaitForSingleObject(read->overlapped.hEvent, 5000) == WAIT_OBJECT_0 &&
           GetOverlappedResult((void *) s, &read->overlapped, &count, 0) && count == bytes &&
           CloseHandle(read->overlapped.hEvent);
}

static Beside first_read;
static Beside second_read;
static SOCKET reading;
static SOCKET writing;

static int begin_two(void)
{
    unsigned long count = 77;

    return talk(&reading, &writing) && begin_beside(&first_read, reading) &&
           begin_beside(&second_read, reading) &&
           !GetOverlappedResult((void *) reading, &first_read.overlapped, &count, 0) &&
           GetLastError() == ERROR_IO_INCOMPLETE && count == 0;
}

static int end_two(int network_ends)
{
    int right = network_ends || send(writing, "all", 3, 0) == 3;

    right = ended_with(&first_read, reading, network_ends ? 0 : 3) && right;
    right = ended_with(&second_read, reading, 0) && right;
    right = (network_ends || app_bytes_equal(first_read.room, "all", 3)) && right;

    return closesocket(reading) == 0 && closesocket(writing) == 0 && right;
}

/* Nobody closes the socket, and the program ends. */
static int leave_one_waiting(void)
{
    static Beside last_read;
    static WSADATA data;

    return WSAStartup(0x0101, &data) == 0 && talk(&reading, &writing) &&
           begin_beside(&last_read, reading);
}

static int check_goes_on(void)
{
    SOCKET one;
    SOCKET other;
    int right = talk(&one, &other);

    return closesocket(one) == 0 && closesocket(other) == 0 && right;
}

void mainCRTStartup(void)
{
    static WSADATA data;
    const char *line = GetCommandLineA();
    unsigned long before = app_stack_pointer();
    unsigned long checks = 0;

    while (*line != '\0' && *line != '/') {
        line++;
    }
    if (WSAStartup(0x0101, &data) == 0) {
        int beside = begin_two();

        checks |= check_ends(*line == '/') ? APP_WINSOCK_ENDS_WAITING : 0;
        beside = end_two(*line == '/') && beside;
        checks |= check_goes_on() ? APP_WINSOCK_ENDS_GOES_ON : 0;
        WSACleanup();
        checks |= leave_one_waiting() && beside ? APP_WINSOCK_ENDS_BESIDE : 0;
    }
    checks |= app_stack_pointer() == before ? APP_WINSOCK_ENDS_STACK_BALANCE : 0;

    ExitProcess(APP_CHECKS_STATUS(checks));
}
