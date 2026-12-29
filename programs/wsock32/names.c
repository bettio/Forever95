/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * Names of hosts (ADR-705): this machine's own, then what the file HOSTS has,
 * then what the network's name servers say, in Windows 95's order
 * (PROVISIONAL). On a PC without a network there are none but its own
 * (Q113WNAM).
 */

#include "../netcall/settings.h"
#include "names.h"
#include "network.h"

#define ERROR_FILE_NOT_FOUND 2UL
#define LOCAL_ADDRESS 0x0100007FUL
/* The longest name there can be, and the end of it. */
#define NAME_SIZE 256U

__declspec(dllimport) BOOL WINAPI GetComputerNameA(char *lpBuffer, DWORD *nSize);

/* What a network's names allow stays, in lower case; anything else is a '-' (PROVISIONAL). */
static char name_character(char character)
{
    if (character >= 'A' && character <= 'Z') {
        return (char) (character + ('a' - 'A'));
    }
    if ((character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') ||
        character == '.') {
        return character;
    }

    return '-';
}

/* How this machine is on its network, or all 0 when it is on none. */
static void look_at_network(NetStatus *status)
{
    NetAsk ask = {.op = NET_OP_STATUS, .data = (DWORD) status, .length = sizeof(*status)};

    if (network_ask(&ask) != 0) {
        memset(status, 0, sizeof(*status));
    }
}

/* The computer's name, or the one the registry has for its network (Q114NAM); and the network's
 * domain behind it when it has one. */
typedef struct OwnName
{
    char text[NETWORK_HOST_SIZE + NET_NAME_SIZE];
    UINT length;
    /* Without the domain. */
    UINT short_length;
} OwnName;

static void make_own_name(OwnName *own, const NetStatus *status)
{
    char computer[NETWORK_HOST_SIZE];
    DWORD size = sizeof(computer);
    const char *domain = status->now.domain;

    if (!network_host_name(computer) && !GetComputerNameA(computer, &size)) {
        computer[0] = '\0';
    }
    own->length = 0;
    for (const char *at = computer; *at != '\0'; at++) {
        own->text[own->length++] = name_character(*at);
    }
    own->short_length = own->length;
    if (*domain != '\0') {
        own->text[own->length++] = '.';
        while (*domain != '\0') {
            own->text[own->length++] = *domain++;
        }
    }
    own->text[own->length] = '\0';
}

/*
 * Without a domain it succeeds with the error Windows 95 leaves when it finds
 * none to put behind the name. Room for the name without its end is too little
 * (PROVISIONAL).
 */
int WINAPI gethostname(char *name, int namelen)
{
    NetStatus status;
    OwnName own;

    if (winsock_enter() == 0) {
        return SOCKET_ERROR;
    }
    look_at_network(&status);
    make_own_name(&own, &status);
    if (namelen <= (int) own.length) {
        SetLastError(WSAEFAULT);
        return SOCKET_ERROR;
    }
    for (UINT i = 0; i <= own.length; i++) {
        name[i] = own.text[i];
    }
    SetLastError(own.length != own.short_length ? 0 : ERROR_FILE_NOT_FOUND);

    return 0;
}

/* Ask the name servers, and wait for what they say. */
static DWORD ask_servers(WinsockThread *thread, NetAsk *ask, NetFound *found)
{
    NetWaited one = {.socket = 0};
    NetAsk take = {.op = NET_OP_RECEIVE, .data = (DWORD) found, .length = sizeof(*found)};
    DWORD error = network_await_address(thread);

    if (error == 0) {
        error = network_ask(ask);
    }
    if (error != 0) {
        return error;
    }
    one.socket = ask->results[0];
    error = socket_wait(thread, &one, NET_STATE_READABLE | NET_STATE_FAILED, NET_WAIT_FOR_EVER);
    if (error == 0) {
        take.socket = one.socket;
        error = network_ask(&take);
    }
    (void) network_ask_of(one.socket, NET_OP_CLOSE, 0);

    return error;
}

/* In small letters, as Windows 95 asks for it, for servers that take them for others. */
static DWORD find_by_servers(WinsockThread *thread, const char *name, HostAnswer *answer)
{
    char small[NAME_SIZE];
    UINT length = text_length(name);
    NetFound found;

    if (length >= sizeof(small)) {
        return WSANO_DATA;
    }
    for (UINT i = 0; i < length; i++) {
        small[i] = name[i] >= 'A' && name[i] <= 'Z' ? (char) (name[i] + ('a' - 'A')) : name[i];
    }

    NetAsk ask = {.op = NET_OP_LOOK_UP,
                  .arguments = {NET_FAMILY_IPV4, 0, 0},
                  .data = (DWORD) small,
                  .length = length};

    /* Whatever is wrong with a name, a call cancelled too, is this one error (Q114NAM, Q114HOK). */
    if (ask_servers(thread, &ask, &found) != 0) {
        return WSATRY_AGAIN;
    }
    answer_begin(answer, sizeof(DWORD));
    for (DWORD i = 0; i < found.count; i++) {
        answer_add_address(answer, *(const DWORD *) found.addresses[i].bytes);
    }
    answer_add_name(answer, found.name, text_length(found.name));
    if (found.alias[0] != '\0') {
        answer_add_name(answer, found.alias, text_length(found.alias));
    }

    return 0;
}

static BOOL is_name(const char *name, const char *other, UINT length)
{
    return text_length(name) == length && same_letters(name, other, length);
}

/* "localhost" and "loopback", only so written, are this machine to itself, under its own name. */
static BOOL is_this_machine(const char *name)
{
    static const char *const names[] = {"localhost", "loopback"};

    for (UINT i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        UINT at = 0;

        while (name[at] != '\0' && name[at] == names[i][at]) {
            at++;
        }
        if (name[at] == names[i][at]) {
            return TRUE;
        }
    }

    return FALSE;
}

/* The one answer, which each call writes over; no memory for it is an error like any other. */
static HostAnswer *answer_of(WinsockThread *thread)
{
    if (thread->host == 0) {
        thread->host = HeapAlloc(GetProcessHeap(), 0, sizeof(*thread->host));
    }

    return thread->host;
}

static DWORD find_name(WinsockThread *thread, const char *name, HostAnswer *answer)
{
    NetStatus status;
    OwnName own;

    look_at_network(&status);
    make_own_name(&own, &status);
    if (name != 0 && is_this_machine(name)) {
        answer_begin(answer, sizeof(DWORD));
        answer_add_address(answer, LOCAL_ADDRESS);
        answer_add_name(answer, own.text, own.length);
        return 0;
    }
    if (name == 0 || is_name(name, own.text, own.length) ||
        is_name(name, own.text, own.short_length)) {
        /* The address there is once the first has come, and what the name is with it. */
        if (network_await_address(thread) != 0) {
            return WSATRY_AGAIN;
        }
        look_at_network(&status);
        make_own_name(&own, &status);
        answer_begin(answer, sizeof(DWORD));
        /* On no network it is there for itself alone (PROVISIONAL). */
        answer_add_address(answer, status.now.address.family != 0
                                       ? *(const DWORD *) status.now.address.bytes
                                       : LOCAL_ADDRESS);
        answer_add_name(answer, name != 0 ? name : own.text,
                        name != 0 ? text_length(name) : own.length);
        return 0;
    }

    return hosts_find(name, 0, answer) ? 0 : find_by_servers(thread, name, answer);
}

DWORD host_by_name(WinsockThread *thread, const char *name, HostAnswer *answer)
{
    /* Without a network no name has an address, not even "localhost", one in digits or none. */
    return network_there() ? find_name(thread, name, answer) : WSANO_DATA;
}

/* The length is not looked at, and told as it came (Q114NAD); for what HOSTS has it is 4, and
 * nobody asked for that with another (PROVISIONAL). */
DWORD host_by_address(WinsockThread *thread, const char *address, int length, int type,
                      HostAnswer *answer)
{
    NetAsk ask = {.op = NET_OP_LOOK_UP,
                  .arguments = {NET_FAMILY_IPV4, 0, 0},
                  .address = {.family = NET_FAMILY_IPV4, .length = sizeof(DWORD)}};
    NetFound found;

    if (address == 0 || type != AF_INET) {
        return address != 0 ? WSANO_RECOVERY : WSANO_DATA;
    }
    if (hosts_find(0, *(const DWORD *) address, answer)) {
        return 0;
    }
    *(DWORD *) ask.address.bytes = *(const DWORD *) address;
    if (ask_servers(thread, &ask, &found) != 0) {
        return WSANO_DATA;
    }
    answer_begin(answer, length);
    answer_add_address(answer, *(const DWORD *) address);
    answer_add_name(answer, found.name, text_length(found.name));

    return 0;
}

/* The thread's one answer, or NULL with the last error. */
static void *tell(const WinsockThread *thread, DWORD error)
{
    SetLastError(error);

    return error == 0 ? &thread->host->host : 0;
}

void *WINAPI gethostbyname(const char *name)
{
    WinsockThread *thread = winsock_enter();

    if (thread == 0) {
        return 0;
    }

    return tell(thread, answer_of(thread) != 0 ? host_by_name(thread, name, thread->host)
                                               : WSAENOBUFS);
}

void *WINAPI gethostbyaddr(const char *addr, int len, int type)
{
    WinsockThread *thread = winsock_enter();

    if (thread == 0) {
        return 0;
    }

    return tell(thread, answer_of(thread) != 0
                            ? host_by_address(thread, addr, len, type, thread->host)
                            : WSAENOBUFS);
}
