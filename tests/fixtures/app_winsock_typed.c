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
 * winsock.typed: a PC whose registry has an address, a gateway, name servers
 * and a name that somebody typed in (ADR-714), on the small network of
 * tools/net_peer.py. Init has the network follow them before this program
 * starts. Then the program does without an address, and asks for a lease,
 * which says who lent it and for how long. It prints 1 for each that went
 * right.
 */

#include "app_support.h"
#include "app_winsock.h"

#include "net_call.h"

/* In the network's order of bytes: www.test.example. */
#define WEB 0x070200C0UL
#define PATIENCE 100
#define LEASE_SECONDS 3600U

__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);

static NetStatus status;

static unsigned long network_call(unsigned long call, void *structure)
{
    unsigned long answer = NET_CALL;

    __asm__ __volatile__("int $0x30" : "+a"(answer) : "c"(call), "d"(structure) : "memory", "cc");

    return answer;
}

static int look(void)
{
    NetAsk ask = {
        .op = NET_OP_STATUS, .data = (unsigned long) &status, .length = sizeof(status)};

    return network_call(NET_CALL_ASK, &ask) == 0;
}

/* Whether the machine's address comes from there within some seconds, and nobody is asked then. */
static int comes_from(unsigned long from)
{
    for (int i = 0; i < PATIENCE; i++) {
        if (look() && status.from == from && status.asking == 0) {
            return 1;
        }
        Sleep(100);
    }

    return 0;
}

/* One of the small network's, 10.9.0.x. */
static int is(const NetAddress *address, unsigned char last)
{
    const unsigned char *bytes = address->bytes;

    return address->family != 0 && bytes[0] == 10 && bytes[1] == 9 && bytes[2] == 0 &&
           bytes[3] == last;
}

static int configure(unsigned long from)
{
    NetAsk ask = {.op = NET_OP_CONFIGURE, .arguments = {from, 0, 0}};

    return network_call(NET_CALL_ASK, &ask) == 0;
}

static int follows_what_was_typed(void)
{
    return comes_from(NET_FROM_FIXED) && is(&status.now.address, 77) &&
           status.now.prefix == 24 && is(&status.now.gateway, 1) &&
           is(&status.now.name_servers[0], 2) &&
           is(&status.now.name_servers[1], 1) && status.lent_left == 0 &&
           status.lender.family == 0;
}

static int has_the_name(void)
{
    char name[64];

    return gethostname(name, sizeof(name)) == 0 && app_text_equal(name, "typed-in.typed.example");
}

static int finds_a_host(void)
{
    HOSTENT *host = gethostbyname("www.test.example");

    return host != 0 && *(unsigned long *) host->h_addr_list[0] == WEB;
}

static int does_without(void)
{
    return configure(NET_FROM_NOWHERE) && comes_from(NET_FROM_NOWHERE) &&
           status.now.address.family == 0;
}

static int has_a_lease(void)
{
    return configure(NET_FROM_LEASE) && comes_from(NET_FROM_LEASE) &&
           is(&status.now.address, 15) &&
           is(&status.lender, 1) && status.lent_for < 10 &&
           status.lent_left < LEASE_SECONDS && status.lent_left > LEASE_SECONDS - 10;
}

void mainCRTStartup(void)
{
    void *out = GetStdHandle(STD_OUTPUT_HANDLE);
    WSADATA data;
    int right = 1;
    static const struct
    {
        const char *name;
        int (*run)(void);
    } checks[] = {
        {"as typed", follows_what_was_typed}, {"its name", has_the_name},
        {"a host", finds_a_host},             {"none", does_without},
        {"a lease", has_a_lease},
    };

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
