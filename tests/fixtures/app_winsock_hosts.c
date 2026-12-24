/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * winsock.hosts: what a file HOSTS with odd lines (tests/disks) comes to
 * (ADR-705): tabs, blanks before the address, a remark right behind a name, a
 * line without a name, one without an address, a name on two lines, an address
 * on two lines, and an end without a new line. It prints what it finds.
 */

#include "app_support.h"
#include "app_winsock.h"

static void *out;
static char line[200];
static unsigned long length;

static void put(const char *text)
{
    while (*text != '\0' && length < sizeof(line) - 1) {
        line[length++] = *text++;
    }
}

/* The host with all its names and its last number, or the error. */
static void tell(const char *asked, const HOSTENT *host)
{
    char digits[11];

    length = 0;
    put(asked);
    put(": ");
    if (host == 0) {
        app_dec((unsigned long) WSAGetLastError(), digits);
        put(digits);
    } else {
        app_dec(*(const unsigned long *) host->h_addr_list[0] >> 24, digits);
        put(digits);
        put(" ");
        put(host->h_name);
        for (char **alias = host->h_aliases; *alias != 0; alias++) {
            put(" ");
            put(*alias);
        }
    }
    line[length] = '\0';
    app_report(out, line, "");
}

void mainCRTStartup(void)
{
    static const char *const names[] = {"listed",  "LISTED2", "listed3", "listed4", "liste",
                                        "indented", "badline", "nobody",  "first",   "second",
                                        "last"};
    static const unsigned long addresses[] = {0x0302010AUL, 0x0502010AUL, 0x0802010AUL,
                                              0xFFFFFFFFUL};
    static const char *const labels[] = {"10.1.2.3", "10.1.2.5", "10.1.2.8", "255.255.255.255"};
    static WSADATA data;

    out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (WSAStartup(0x0101, &data) != 0) {
        ExitProcess(1);
    }
    for (unsigned int i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        tell(names[i], gethostbyname(names[i]));
    }
    for (unsigned int i = 0; i < sizeof(addresses) / sizeof(addresses[0]); i++) {
        tell(labels[i], gethostbyaddr((const char *) &addresses[i], 4, AF_INET));
    }
    WSACleanup();
    ExitProcess(0);
}
