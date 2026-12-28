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
 * winsock.early: a program that starts with the machine, before it has an
 * address (ADR-705), on the small network of tools/net_peer.py. A call that may
 * not wait is refused. Five threads that may, each with something else to ask
 * of the network, wait for the address and are served then; and a blocking
 * hook can end that wait as any other. What is sent at once to a machine whose
 * hardware address nobody has asked for yet all comes there. It prints 1 for
 * each that went right: it runs on the runtime kernel, which starts a program
 * as soon as it can.
 */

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

#define INFINITE 0xFFFFFFFFUL

/* In the network's order of bytes: www.test.example, and what the machine is given. */
#define WEB 0x070200C0UL
#define OWN 0x0F00090AUL
/* The second name server, which only this program's last check has to do with. */
#define NEIGHBOUR 0x0200090AUL
#define TOGETHER 8
#define PORT_WEB 0x5000
#define PORT_ECHO 0x0700
/* Nobody is there, which takes a while to be told. */
#define PORT_FAR 0x5500
/* More than a program can have handles. */
#define LOOKUPS 130

typedef struct
{
    const char *name;
    int (*run)(void);
    void *thread;
    int right;
} Early;

static void address_of(SOCKADDR_IN *at, unsigned short port)
{
    app_fill(at, 0, sizeof(*at));
    at->sin_family = AF_INET;
    at->sin_addr = WEB;
    at->sin_port = port;
}

/* The page of its server, with the request for it sent. */
static int gets_page(SOCKET calling)
{
    static const char request[] = "GET / HTTP/1.0\r\n\r\n";
    static const char expected[] = "HTTP/1.0 200 OK";
    char got[512];
    int count = 0;
    int part = 1;

    if (send(calling, request, sizeof(request) - 1, 0) != (int) sizeof(request) - 1) {
        return 0;
    }
    while (part > 0 && count < (int) sizeof(got)) {
        part = recv(calling, got + count, (int) sizeof(got) - count, 0);
        count += part > 0 ? part : 0;
    }

    return part == 0 && count > (int) sizeof(expected) &&
           app_bytes_equal(got, expected, sizeof(expected) - 1);
}

/* One that is found, and many that are not, after which a program can still have sockets. */
static int name(void)
{
    const HOSTENT *host = gethostbyname("www.test.example");
    int right = host != 0 && *(unsigned long *) host->h_addr_list[0] == WEB;

    for (int i = 0; i < LOOKUPS; i++) {
        right = gethostbyname("nobody.test.example") == 0 && right;
    }

    return closesocket(socket(AF_INET, SOCK_DGRAM, 0)) == 0 && right;
}

static int own(void)
{
    const HOSTENT *host = gethostbyname(0);
    int right = host != 0 && *(unsigned long *) host->h_addr_list[0] == OWN &&
                app_text_equal(host->h_name, "forever95.test.example");

    host = gethostbyname("Forever95");

    return host != 0 && *(unsigned long *) host->h_addr_list[0] == OWN && right;
}

/* A refusal comes while a select waits for nothing else, and ends it then, not with its time. */
static int refused(void)
{
    static const TIMEVAL long_time = {10, 0};
    SOCKET calling = socket(AF_INET, SOCK_STREAM, 0);
    unsigned long yes = 1;
    SOCKADDR_IN at;
    fd_set odd;

    address_of(&at, PORT_FAR);
    odd.fd_count = 1;
    odd.fd_array[0] = calling;

    int right = ioctlsocket(calling, FIONBIO, &yes) == 0 &&
                connect(calling, &at, sizeof(at)) == SOCKET_ERROR;
    unsigned long began = GetTickCount();

    right = select(0, 0, 0, &odd, &long_time) == 1 && GetTickCount() - began < 8000UL && right;

    return closesocket(calling) == 0 && right;
}

static int page(void)
{
    SOCKET calling = socket(AF_INET, SOCK_STREAM, 0);
    SOCKADDR_IN at;

    address_of(&at, PORT_WEB);

    int right = connect(calling, &at, sizeof(at)) == 0 && gets_page(calling);

    return closesocket(calling) == 0 && right;
}

/* So many at once, which all come back. */
static int echoes(unsigned long who, int wanted)
{
    SOCKET throwing = socket(AF_INET, SOCK_DGRAM, 0);
    unsigned long limit = 5000;
    SOCKADDR_IN at;
    char got[8];
    int right = setsockopt(throwing, SOL_SOCKET, SO_RCVTIMEO, (const char *) &limit, 4) == 0;

    address_of(&at, PORT_ECHO);
    at.sin_addr = who;
    for (int i = 0; i < wanted; i++) {
        right = sendto(throwing, "early", 5, 0, &at, sizeof(at)) == 5 && right;
    }
    for (int i = 0; i < wanted && right; i++) {
        right = recv(throwing, got, sizeof(got), 0) == 5 && app_bytes_equal(got, "early", 5);
    }

    return closesocket(throwing) == 0 && right;
}

static int datagram(void)
{
    return echoes(WEB, 1);
}

static int __stdcall hook_that_cancels(void)
{
    WSACancelBlockingCall();

    return 0;
}

static int cancelled(void)
{
    SOCKET calling = socket(AF_INET, SOCK_STREAM, 0);
    SOCKADDR_IN at;

    address_of(&at, PORT_WEB);
    WSASetBlockingHook(hook_that_cancels);

    int right = connect(calling, &at, sizeof(at)) == SOCKET_ERROR && WSAGetLastError() == WSAEINTR;

    return closesocket(calling) == 0 && right;
}

/* No address there is yet, which one that may not wait is told. */
static int check_before(void)
{
    SOCKET calling = socket(AF_INET, SOCK_STREAM, 0);
    unsigned long yes = 1;
    SOCKADDR_IN at;

    address_of(&at, PORT_WEB);

    int right = ioctlsocket(calling, FIONBIO, &yes) == 0 &&
                connect(calling, &at, sizeof(at)) == SOCKET_ERROR &&
                WSAGetLastError() == WSAENETUNREACH;

    return closesocket(calling) == 0 && right;
}

static unsigned long __stdcall run_early(void *argument)
{
    Early *early = argument;

    early->right = early->run();

    return 0;
}

void mainCRTStartup(void)
{
    static WSADATA data;
    static Early all[] = {{"a name ", name, 0, 0},
                          {"its own ", own, 0, 0},
                          {"a page ", page, 0, 0},
                          {"a datagram ", datagram, 0, 0},
                          {"cancelled ", cancelled, 0, 0}};
    void *out = GetStdHandle(STD_OUTPUT_HANDLE);
    unsigned long id;

    if (WSAStartup(0x0101, &data) != 0) {
        ExitProcess(1);
    }
    app_report(out, "not to wait ", check_before() ? "1" : "0");
    for (unsigned int i = 0; i < sizeof(all) / sizeof(all[0]); i++) {
        all[i].thread = CreateThread(0, 0, run_early, &all[i], 0, &id);
    }
    for (unsigned int i = 0; i < sizeof(all) / sizeof(all[0]); i++) {
        WaitForSingleObject(all[i].thread, INFINITE);
        CloseHandle(all[i].thread);
        app_report(out, all[i].name, all[i].right ? "1" : "0");
    }
    app_report(out, "a refusal ", refused() ? "1" : "0");
    app_report(out, "together ", echoes(NEIGHBOUR, TOGETHER) ? "1" : "0");
    WSACleanup();
    ExitProcess(0);
}
