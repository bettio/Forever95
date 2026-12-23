/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/* Winsock's byte orders and its addresses as text, which need no network and no WSAStartup. */

#include "winsock.h"

#define ADDRESS_PARTS 4

/*
 * The middle turn goes to the left, since clang knows this swap, as shifts or
 * with every turn to the right, and makes it BSWAP, which a 386 does not have.
 */
static DWORD swap_long(DWORD value)
{
    __asm__("rorw $8, %w0\n\troll $16, %0\n\trorw $8, %w0" : "+r"(value) : : "cc");

    return value;
}

static WORD swap_short(WORD value)
{
    return (WORD) ((value << 8) | (value >> 8));
}

DWORD WINAPI htonl(DWORD hostlong)
{
    return swap_long(hostlong);
}

DWORD WINAPI ntohl(DWORD netlong)
{
    return swap_long(netlong);
}

WORD WINAPI htons(WORD hostshort)
{
    return swap_short(hostshort);
}

WORD WINAPI ntohs(WORD netshort)
{
    return swap_short(netshort);
}

static int digit_of(char character, DWORD base)
{
    if (character >= '0' && character <= '9') {
        return character - '0';
    }
    if (base == 16 && character >= 'a' && character <= 'f') {
        return character - 'a' + 10;
    }
    if (base == 16 && character >= 'A' && character <= 'F') {
        return character - 'A' + 10;
    }

    return -1;
}

static BOOL ends_address(char character)
{
    return character == '\0' || character == ' ' || character == '\t' || character == '\r' ||
           character == '\n';
}

/*
 * One to four numbers with points between them, each decimal, octal after a 0
 * or hexadecimal after 0x: how many there are, or 0 for a text that is no
 * address. A number may have no digits, and an octal one 8s and 9s, as in
 * Windows 95 ("" is 0, Q113WSA; the rest PROVISIONAL).
 */
static int parse_parts(const char *text, DWORD parts[ADDRESS_PARTS])
{
    for (int count = 0; count < ADDRESS_PARTS; text++) {
        DWORD base = 10;
        DWORD value = 0;

        if (*text == '0') {
            base = 8;
            text++;
            if (*text == 'x' || *text == 'X') {
                base = 16;
                text++;
            }
        }
        for (int digit = digit_of(*text, base); digit >= 0; digit = digit_of(*text, base)) {
            value = value * base + (DWORD) digit;
            text++;
        }
        parts[count++] = value;
        if (*text != '.') {
            return ends_address(*text) ? count : 0;
        }
    }

    return 0;
}

/* The last number fills the bytes the ones before it leave. */
DWORD WINAPI inet_addr(const char *cp)
{
    static const DWORD last_max[ADDRESS_PARTS] = {0xFFFFFFFFUL, 0x00FFFFFFUL, 0x0000FFFFUL,
                                                  0x000000FFUL};
    DWORD parts[ADDRESS_PARTS];
    DWORD address = 0;

    if (winsock_thread() == 0) {
        return INADDR_NONE;
    }

    int count = parse_parts(cp, parts);

    if (count == 0 || parts[count - 1] > last_max[count - 1]) {
        return INADDR_NONE;
    }
    for (int index = 0; index < count - 1; index++) {
        if (parts[index] > 0xFFUL) {
            return INADDR_NONE;
        }
        address |= parts[index] << (24 - 8 * index);
    }

    return swap_long(address | parts[count - 1]);
}

/* In the PC's own order, each number a byte whatever its size (PROVISIONAL). */
DWORD WINAPI inet_network(const char *cp)
{
    DWORD parts[ADDRESS_PARTS];
    DWORD network = 0;
    int count = parse_parts(cp, parts);

    if (count == 0) {
        return INADDR_NONE;
    }
    for (int index = 0; index < count; index++) {
        network = (network << 8) | (parts[index] & 0xFFUL);
    }

    return network;
}

/* The text is the thread's own, good until its next call (Q113WTHR). */
char *WINAPI inet_ntoa(DWORD in)
{
    WinsockThread *thread = winsock_thread();

    if (thread == 0) {
        return 0;
    }

    char *text = thread->address_text;

    for (int part = 0; part < ADDRESS_PARTS; part++) {
        DWORD value = (in >> (8 * part)) & 0xFFUL;

        if (part != 0) {
            *text++ = '.';
        }
        if (value >= 100) {
            *text++ = (char) ('0' + value / 100);
        }
        if (value >= 10) {
            *text++ = (char) ('0' + value / 10 % 10);
        }
        *text++ = (char) ('0' + value % 10);
    }
    *text = '\0';

    return thread->address_text;
}
