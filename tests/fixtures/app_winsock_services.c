/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * winsock.services: what files SERVICES and PROTOCOL with odd lines
 * (tests/disks) come to (ADR-707): a remark right behind a name, blanks before
 * one, a line without a number, one with something else in its place, the same
 * name twice, by protocol and by number, and an end without a new line. It
 * prints what it finds.
 */

#include "app_support.h"
#include "app_winsock.h"

/* Windows 95 has no gap in either (Q113WNAM). */
#pragma pack(push, 2)
typedef struct servent
{
    char *s_name;
    char **s_aliases;
    unsigned short s_port;
    char *s_proto;
} SERVENT;

typedef struct protoent
{
    char *p_name;
    char **p_aliases;
    short p_proto;
} PROTOENT;
#pragma pack(pop)

__declspec(dllimport) SERVENT *__stdcall getservbyname(const char *name, const char *proto);
__declspec(dllimport) SERVENT *__stdcall getservbyport(int port, const char *proto);
__declspec(dllimport) PROTOENT *__stdcall getprotobyname(const char *name);
__declspec(dllimport) PROTOENT *__stdcall getprotobynumber(int number);

static void *out;
static char line[200];
static unsigned long length;

static void put(const char *text)
{
    while (*text != '\0' && length < sizeof(line) - 1) {
        line[length++] = *text++;
    }
}

static void put_number(unsigned long value)
{
    char digits[11];

    app_dec(value, digits);
    put(digits);
}

static void put_names(const char *name, char **aliases)
{
    put(" ");
    put(name);
    for (; *aliases != 0; aliases++) {
        put(" ");
        put(*aliases);
    }
}

static void begin(const char *asked)
{
    length = 0;
    put(asked);
    put(": ");
}

static void end(void)
{
    line[length] = '\0';
    app_report(out, line, "");
}

static void tell_service(const char *asked, const SERVENT *service)
{
    begin(asked);
    if (service == 0) {
        put_number((unsigned long) WSAGetLastError());
    } else {
        put_number((unsigned long) (service->s_port >> 8 | (service->s_port & 0xFF) << 8));
        put("/");
        put(service->s_proto);
        put_names(service->s_name, service->s_aliases);
    }
    end();
}

static void tell_protocol(const char *asked, const PROTOENT *protocol)
{
    begin(asked);
    if (protocol == 0) {
        put_number((unsigned long) WSAGetLastError());
    } else {
        put_number((unsigned long) protocol->p_proto);
        put_names(protocol->p_name, protocol->p_aliases);
    }
    end();
}

void mainCRTStartup(void)
{
    static WSADATA data;

    out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (WSAStartup(0x0101, &data) != 0) {
        ExitProcess(1);
    }
    tell_service("first tcp", getservbyname("first", "tcp"));
    tell_service("UNO", getservbyname("UNO", 0));
    tell_service("eins", getservbyname("eins", 0));
    tell_service("second TCP", getservbyname("second", "TCP"));
    tell_service("third", getservbyname("third", 0));
    tell_service("fifth", getservbyname("fifth", 0));
    tell_service("sixth tcp", getservbyname("sixth", "tcp"));
    tell_service("sixth", getservbyname("sixth", 0));
    tell_service("last udp", getservbyname("last", "udp"));
    /* 1005 and 1006, in the network's order of bytes. */
    tell_service("1005", getservbyport(0xED03, "tcp"));
    tell_service("1006", getservbyport(0xEE03, 0));
    tell_protocol("none", getprotobyname("none"));
    tell_protocol("odd2", getprotobyname("odd2"));
    tell_protocol("100", getprotobynumber(100));
    tell_protocol("101", getprotobynumber(101));
    tell_protocol("102", getprotobynumber(102));
    WSACleanup();
    ExitProcess(0);
}
