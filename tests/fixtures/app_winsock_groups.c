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
 * winsock.groups: datagrams from another machine to a group of machines
 * (ADR-715), on the small network of tools/net_peer.py, whose router sends one
 * where it is asked to. The program hears of it only while it is in the group:
 * the card has to take such frames, and the stack to know whose they are. Then
 * two sockets are in it at once, one leaves, and the machine has an address
 * with no way to other networks. It prints 1 for each that went right.
 */

#include "app_support.h"
#include "app_winsock.h"

#include "net_call.h"

__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);

/* In the network's order of bytes. */
#define ROUTER 0x0100090AUL
#define GROUP 0x030281EFUL
#define PORT_ASK 0x0800
#define PORT_GROUP 0xA10F
#define IP_ADD_MEMBERSHIP 5
#define IP_DROP_MEMBERSHIP 6
#define SO_REUSEADDR 0x0004
/* A datagram that is to come is there at once; one that is not is waited for as long. */
#define PATIENCE 400L

typedef struct
{
    unsigned long group;
    unsigned long from;
} Membership;

static SOCKET asker;
static SOCKET first;
static SOCKET second;

static SOCKADDR_IN address_of(unsigned long address, unsigned short port)
{
    SOCKADDR_IN at;

    app_fill(&at, 0, sizeof(at));
    at.sin_family = AF_INET;
    at.sin_addr = address;
    at.sin_port = port;

    return at;
}

static SOCKET listening(void)
{
    SOCKADDR_IN here = address_of(0, PORT_GROUP);
    SOCKET made = socket(AF_INET, SOCK_DGRAM, 0);
    int yes = 1;

    (void) setsockopt(made, SOL_SOCKET, SO_REUSEADDR, (const char *) &yes, sizeof(yes));

    return bind(made, &here, sizeof(here)) == 0 ? made : INVALID_SOCKET;
}

static int change(SOCKET s, int option)
{
    Membership membership = {GROUP, 0};

    return setsockopt(s, 0, option, (const char *) &membership, sizeof(membership)) == 0;
}

/* The router is asked for a datagram to the group: its address, the port and the bytes. */
static int ask(void)
{
    static const char wish[] = "\xEF\x81\x02\x03\x0F\xA1to all of you";
    SOCKADDR_IN router = address_of(ROUTER, PORT_ASK);

    return sendto(asker, wish, sizeof(wish) - 1, 0, &router, sizeof(router)) == sizeof(wish) - 1;
}

/* Whether it came there, from the router and whole. */
static int hears(SOCKET s)
{
    static fd_set reading;
    TIMEVAL patience = {0, PATIENCE * 1000L};
    SOCKADDR_IN from;
    int from_length = sizeof(from);
    char bytes[32];

    reading.fd_count = 1;
    reading.fd_array[0] = s;

    return select(0, &reading, 0, 0, &patience) == 1 &&
           recvfrom(s, bytes, sizeof(bytes), 0, &from, &from_length) == 13 &&
           app_bytes_equal(bytes, "to all of you", 13) && from.sin_addr == ROUTER &&
           from.sin_port == PORT_ASK;
}

static int outside(void)
{
    asker = socket(AF_INET, SOCK_DGRAM, 0);
    first = listening();

    return first != INVALID_SOCKET && ask() && !hears(first);
}

static int inside(void)
{
    return change(first, IP_ADD_MEMBERSHIP) && ask() && hears(first);
}

static int both(void)
{
    second = listening();

    return second != INVALID_SOCKET && change(second, IP_ADD_MEMBERSHIP) && ask() &&
           hears(first) && hears(second);
}

/*
 * The other is in it still. Whether this one hears of it all the same, at the
 * same port, is not asked: here it does, as on BSD (PROVISIONAL).
 */
static int one_leaves(void)
{
    int right = change(first, IP_DROP_MEMBERSHIP) && ask() && hears(second);

    (void) hears(first);

    return right && !change(first, IP_DROP_MEMBERSHIP);
}

/* The last one in it goes with its socket, and the card is told. */
static int nobody_left(void)
{
    return closesocket(second) == 0 && ask() && !hears(first);
}

static int no_way_out(void)
{
    static NetConfiguration typed = {
        .address = {.family = NET_FAMILY_IPV4, .length = 4, .bytes = {10, 9, 0, 77}},
        .prefix = 24};
    static NetAsk configure = {.op = NET_OP_CONFIGURE,
                               .arguments = {NET_FROM_FIXED, 0, 0},
                               .data = (unsigned long) &typed,
                               .length = sizeof(typed)};
    unsigned long answer = NET_CALL;

    __asm__ __volatile__("int $0x30"
                         : "+a"(answer)
                         : "c"(NET_CALL_ASK), "d"(&configure)
                         : "memory", "cc");
    Sleep(1000);

    return answer == 0 && change(first, IP_ADD_MEMBERSHIP) && ask() && hears(first);
}

void mainCRTStartup(void)
{
    static const struct
    {
        const char *name;
        int (*run)(void);
    } checks[] = {
        {"outside", outside},     {"inside", inside},           {"both", both},
        {"one left", one_leaves}, {"nobody left", nobody_left}, {"no way out", no_way_out},
    };
    void *out = GetStdHandle(STD_OUTPUT_HANDLE);
    WSADATA data;
    int right = 1;

    (void) WSAStartup(0x0101, &data);
    for (unsigned long i = 0; i < sizeof(checks) / sizeof(checks[0]); i++) {
        int one = checks[i].run();

        app_write_text(out, checks[i].name);
        app_write_text(out, one ? " 1\r\n" : " 0\r\n");
        right &= one;
    }
    WSACleanup();
    ExitProcess(right ? 0 : 1);
}
