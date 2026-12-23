/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * WSOCK32.DLL on a machine with TCP/IP: what sockets do that a program can
 * see. Most of it needs this machine alone, at 127.0.0.1; /con, /unr and /nam
 * need the small network of tools/net_peer.py at the other end of the cable:
 * 10.9.0.1 with a closed port 9, a silent port 84, an echo on port 7 and names;
 * nobody at 10.9.0.99; and beyond the router 192.0.2.66, which it says cannot
 * be reached.
 *
 *   - Q114CON (/con): connecting, and every way it fails, timed.
 *   - Q114NBC (/nbc): connecting without waiting, and what select says of it.
 *   - Q114END (/end): how a connection ends, for either side.
 *   - Q114TWO (/two): two threads on one socket, and a close under a wait.
 *   - Q114LST (/lst): how many connections wait at a listener; accept.
 *   - Q114BND (/bnd): addresses and ports.
 *   - Q114DGM (/dgm): datagrams, their sizes and who gets them.
 *   - Q114UNR (/unr): datagrams nobody takes, and broadcasts.
 *   - Q114OPT (/opt): every option, at each level, read and set.
 *   - Q114IOC (/ioc): ioctlsocket.
 *   - Q114SEL (/sel): select, for sockets in every state.
 *   - Q114HOK (/hok): the blocking hook.
 *   - Q114NAM (/nam): names, found and not, and the machine's own.
 *   - Q114NAD (/nad): digits as names, addresses, the file HOSTS, services.
 *   - Q114HND (/hnd): sockets as KERNEL32's handles, and in a child.
 *   - Q114EXT (/ext): what the other side sees of a program that ends.
 *   - Q114SOC (/soc): every kind of socket, and how many there can be.
 *   - /mut, by hand: a name no server answers takes longer than the runner waits.
 */

#include "PROBE.H"

#define Q114_MARK 0x5A5A5A5AUL
#define Q114_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))
#define Q114_NONE ((SOCK) -1)

#define Q114_STREAM 1
#define Q114_DATAGRAM 2
#define Q114_LOCAL 0x0100007FUL
#define Q114_PEER 0x0100090AUL
#define Q114_NOBODY 0x6300090AUL
#define Q114_UNREACHABLE 0x420200C0UL

#define Q114_FIONBIO 0x8004667EUL
#define Q114_FIONREAD 0x4004667FUL
#define Q114_SIOCATMARK 0x40047307UL
#define Q114_SOL_SOCKET 0xFFFF

typedef unsigned int SOCK;

typedef struct Address
{
    short family;
    WORD port;
    DWORD address;
    char zero[8];
} Address;

typedef struct Host
{
    char *name;
    char **aliases;
    short family;
    short length;
    char **addresses;
} Host;

/* Windows 95 packs it: the protocol's name is at 10. */
typedef struct Service
{
    char *name;
    char **aliases;
    BYTE rest[8];
} Service;

typedef struct Protocol
{
    char *name;
    char **aliases;
    short number;
} Protocol;

typedef struct Set
{
    UINT count;
    SOCK sockets[100];
} Set;

typedef struct Time
{
    long seconds;
    long micro;
} Time;

#define Q114_CALLS(X)                                                                              \
    X(int, WSAStartup, (WORD, void *))                                                             \
    X(int, WSACleanup, (void))                                                                     \
    X(int, WSAGetLastError, (void))                                                                \
    X(SOCK, socket, (int, int, int))                                                               \
    X(int, closesocket, (SOCK))                                                                    \
    X(int, connect, (SOCK, const void *, int))                                                     \
    X(int, bind, (SOCK, const void *, int))                                                        \
    X(int, listen, (SOCK, int))                                                                    \
    X(SOCK, accept, (SOCK, void *, int *))                                                         \
    X(int, send, (SOCK, const void *, int, int))                                                   \
    X(int, recv, (SOCK, void *, int, int))                                                         \
    X(int, sendto, (SOCK, const void *, int, int, const void *, int))                              \
    X(int, recvfrom, (SOCK, void *, int, int, void *, int *))                                      \
    X(int, shutdown, (SOCK, int))                                                                  \
    X(int, ioctlsocket, (SOCK, long, void *))                                                      \
    X(int, getsockopt, (SOCK, int, int, void *, int *))                                            \
    X(int, setsockopt, (SOCK, int, int, const void *, int))                                        \
    X(int, getsockname, (SOCK, void *, int *))                                                     \
    X(int, getpeername, (SOCK, void *, int *))                                                     \
    X(int, select, (int, void *, void *, void *, const void *))                                    \
    X(int, __WSAFDIsSet, (SOCK, void *))                                                           \
    X(Host *, gethostbyname, (const char *))                                                       \
    X(Host *, gethostbyaddr, (const void *, int, int))                                             \
    X(int, gethostname, (char *, int))                                                             \
    X(Service *, getservbyname, (const char *, const char *))                                      \
    X(Service *, getservbyport, (int, const char *))                                               \
    X(Protocol *, getprotobyname, (const char *))                                                  \
    X(Protocol *, getprotobynumber, (int))                                                         \
    X(FARPROC, WSASetBlockingHook, (FARPROC))                                                      \
    X(int, WSAUnhookBlockingHook, (void))                                                          \
    X(BOOL, WSAIsBlocking, (void))                                                                 \
    X(int, WSACancelBlockingCall, (void))

/* Called through pointers found while running: a program that names them starts only with the DLL. */
#define Q114_DECLARE(type, name, arguments) static type(WINAPI *q_##name) arguments;
Q114_CALLS(Q114_DECLARE)

typedef struct Call
{
    const char *name;
    void *at;
} Call;

#define Q114_ROW(type, name, arguments) {#name, &q_##name},

static const Call q114_calls[] = {Q114_CALLS(Q114_ROW)};

static DWORD q114_started;
static char q114_room[70000];

/* ---- What every entry uses -------------------------------------------- */

static int load(int told)
{
    static BYTE data[512];
    HMODULE module = LoadLibraryA("WSOCK32.DLL");
    DWORD missing = 0;
    DWORD index;
    int started = -1;

    for (index = 0; index < Q114_COUNT_OF(q114_calls); index++) {
        FARPROC found = module != NULL ? GetProcAddress(module, q114_calls[index].name) : NULL;

        *(FARPROC *) q114_calls[index].at = found;
        missing += found == NULL;
    }
    if (missing == 0) {
        started = q_WSAStartup(0x0101, data);
    }
    if (told) {
        probe_start("dll");
        probe_u32("missing", missing);
        probe_s32("start", started);
        probe_end();
    }

    return started == 0;
}

static void arm(void)
{
    SetLastError(Q114_MARK);
    q114_started = GetTickCount();
}

/* A call's answer, Winsock's error and how long it took, in tenths of a second. */
static void begin_line(const char *tag, const char *name, long answer)
{
    DWORD error = (DWORD) q_WSAGetLastError();
    DWORD took = GetTickCount() - q114_started;

    probe_start(tag);
    probe_str("f", name);
    probe_s32("r", answer);
    if (error == Q114_MARK) {
        probe_str("e", "keep");
    } else {
        probe_u32("e", error);
    }
    probe_u32("ds", (took + 50) / 100);
}

static void line(const char *tag, const char *name, long answer)
{
    begin_line(tag, name, answer);
    probe_end();
}

/* A call that makes a socket: whether it did, not which. */
static void line_socket(const char *tag, const char *name, SOCK answer)
{
    line(tag, name, answer == Q114_NONE ? -1 : 1);
}

static void fill(Address *address, DWORD where, WORD port)
{
    probe_zero(address, sizeof(*address));
    address->family = 2;
    address->port = (WORD) (port << 8 | port >> 8);
    address->address = where;
}

static WORD port_of(const Address *address)
{
    return (WORD) (address->port << 8 | address->port >> 8);
}

static WORD own_port(SOCK socket)
{
    Address address;
    int size = sizeof(address);

    fill(&address, 0, 0);
    q_getsockname(socket, &address, &size);

    return port_of(&address);
}

static SOCK make(int type)
{
    return q_socket(2, type, 0);
}

static int bind_to(SOCK socket, DWORD where, WORD port)
{
    Address address;

    fill(&address, where, port);

    return q_bind(socket, &address, sizeof(address));
}

static int connect_to(SOCK socket, DWORD where, WORD port)
{
    Address address;

    fill(&address, where, port);

    return q_connect(socket, &address, sizeof(address));
}

static SOCK listener(int backlog)
{
    SOCK socket = make(Q114_STREAM);

    bind_to(socket, Q114_LOCAL, 0);
    q_listen(socket, backlog);

    return socket;
}

/* A connection of this machine with itself. */
static int pair(SOCK *one, SOCK *other)
{
    SOCK listening = listener(5);
    long on = 1;

    *one = make(Q114_STREAM);
    connect_to(*one, Q114_LOCAL, own_port(listening));
    *other = q_accept(listening, NULL, NULL);
    q_closesocket(listening);
    q_setsockopt(*one, 6, 1, &on, sizeof(on));
    if (*other == Q114_NONE) {
        line("pair", "failed", -1);
        return 0;
    }
    q_setsockopt(*other, 6, 1, &on, sizeof(on));

    return 1;
}

static void set_waiting(SOCK socket, int waits)
{
    DWORD on = waits ? 0 : 1;

    q_ioctlsocket(socket, (long) Q114_FIONBIO, &on);
}

static void close_two(SOCK one, SOCK other)
{
    q_closesocket(one);
    q_closesocket(other);
}

static void set_of(Set *set, SOCK socket)
{
    set->count = 1;
    set->sockets[0] = socket;
}

/* What select says of a socket within a time: r, w and x for the sets it is in, or nothing. */
static void line_ready(const char *name, SOCK socket, DWORD milliseconds)
{
    Set sets[3];
    Time time;
    int index;
    int answer;

    for (index = 0; index < 3; index++) {
        set_of(&sets[index], socket);
    }
    time.seconds = (long) (milliseconds / 1000);
    time.micro = (long) (milliseconds % 1000 * 1000);
    arm();
    answer = q_select(0, &sets[0], &sets[1], &sets[2], &time);
    begin_line("ready", name, answer);
    probe_u32("rd", sets[0].count);
    probe_u32("wr", sets[1].count);
    probe_u32("ex", sets[2].count);
    probe_end();
}

/* The two sets a program looks at while it connects. */
static void line_two(const char *name, SOCK socket, long seconds)
{
    Set write;
    Set except;
    Time time;
    int answer;

    set_of(&write, socket);
    set_of(&except, socket);
    time.seconds = seconds;
    time.micro = 0;
    arm();
    answer = q_select(0, NULL, &write, &except, &time);
    begin_line("two", name, answer);
    probe_u32("wr", write.count);
    probe_u32("ex", except.count);
    probe_end();
}

/* The error a socket keeps, by the option that takes it. */
static void line_error(const char *name, SOCK socket)
{
    int value = -1;
    int size = sizeof(value);
    int answer;

    arm();
    answer = q_getsockopt(socket, Q114_SOL_SOCKET, 0x1007, &value, &size);
    begin_line("kept", name, answer);
    probe_s32("v", value);
    probe_end();
}

/*
 * A call in a thread of its own, for one that may never come back: its answer,
 * error and time are the thread's, told by the main one when it is over.
 */
typedef struct Job
{
    const char *name;
    int (*run)(struct Job *job);
    SOCK socket;
    DWORD where;
    WORD port;
    DWORD delay;
    char room[16];
    HANDLE thread;
    int answer;
    DWORD error;
    DWORD took;
} Job;

static DWORD WINAPI job_thread(LPVOID argument)
{
    Job *job = (Job *) argument;
    DWORD start;

    Sleep(job->delay);
    start = GetTickCount();
    SetLastError(Q114_MARK);
    job->answer = job->run(job);
    job->error = (DWORD) q_WSAGetLastError();
    job->took = GetTickCount() - start;

    return 0;
}

static void job_start(Job *job, const char *name, int (*run)(Job *job), SOCK socket, DWORD delay)
{
    DWORD id;

    job->name = name;
    job->run = run;
    job->socket = socket;
    job->delay = delay;
    job->thread = CreateThread(NULL, 0, job_thread, job, 0, &id);
}

static void job_line(Job *job, DWORD patience)
{
    DWORD waited = WaitForSingleObject(job->thread, patience);

    probe_start("job");
    probe_str("f", job->name);
    if (waited != WAIT_OBJECT_0) {
        probe_str("r", "never");
    } else {
        probe_s32("r", job->answer);
        if (job->error == Q114_MARK) {
            probe_str("e", "keep");
        } else {
            probe_u32("e", job->error);
        }
        probe_u32("ds", (job->took + 50) / 100);
        CloseHandle(job->thread);
    }
    probe_end();
}

static int run_connect(Job *job)
{
    return connect_to(job->socket, job->where, job->port);
}

static int run_recv(Job *job)
{
    return q_recv(job->socket, job->room, sizeof(job->room), 0);
}

static int run_accept(Job *job)
{
    SOCK made = q_accept(job->socket, NULL, NULL);

    if (made != Q114_NONE) {
        q_closesocket(made);
        return 1;
    }

    return -1;
}

static int run_select(Job *job)
{
    Set set;

    set_of(&set, job->socket);

    return q_select(0, &set, NULL, NULL, NULL);
}

static int run_close(Job *job)
{
    return q_closesocket(job->socket);
}

static int run_shutdown(Job *job)
{
    return q_shutdown(job->socket, 0);
}

static int run_cleanup(Job *job)
{
    (void) job;

    return q_WSACleanup();
}

static int run_send_x(Job *job)
{
    return q_send(job->socket, "x", 1, 0);
}

/* Less than no time, in seconds, or in the millionths of one. */
static int run_select_minus(Job *job)
{
    Set set;
    Time time;

    set_of(&set, job->socket);
    time.seconds = job->where == 0 ? -1 : 0;
    time.micro = job->where == 0 ? 0 : -1;

    return q_select(0, &set, NULL, NULL, &time);
}

/* Everything that comes until the end: how much it was. */
static int run_drain(Job *job)
{
    static char room[5000];
    int total = 0;
    int answer = q_recv(job->socket, room, sizeof(room), 0);

    while (answer > 0) {
        total += answer;
        answer = q_recv(job->socket, room, sizeof(room), 0);
    }

    return total;
}

/* ---- /con: connecting ------------------------------------------------- */

static WORD closed_port(void)
{
    SOCK socket = listener(1);
    WORD port = own_port(socket);

    q_closesocket(socket);

    return port;
}

static void try_connect(const char *name, DWORD where, WORD port)
{
    SOCK socket = make(Q114_STREAM);
    int answer;

    arm();
    answer = connect_to(socket, where, port);
    line("con", name, answer);
    line_error(name, socket);
    q_closesocket(socket);
}

static void con_entry(void)
{
    static Job slow[4];
    static const char *const names[4] = {"silent_port", "nobody", "unreachable", "silent_far"};
    static const DWORD places[4] = {Q114_PEER, Q114_NOBODY, Q114_UNREACHABLE, 0x090200C0UL};
    Address address;
    SOCK socket;
    SOCK other;
    DWORD index;
    int answer;

    /* The slow ones side by side, the time of each its own. */
    for (index = 0; index < 4; index++) {
        slow[index].where = places[index];
        slow[index].port = 84;
        job_start(&slow[index], names[index], run_connect, make(Q114_STREAM), 0);
    }
    probe_phase("closed");
    try_connect("local", Q114_LOCAL, closed_port());
    try_connect("peer", Q114_PEER, 9);
    try_connect("peer_open", Q114_PEER, 7);
    probe_phase("odd");
    try_connect("nowhere", 0, 84);
    try_connect("everybody", 0xFFFFFFFFUL, 84);
    try_connect("port_0", Q114_LOCAL, 0);
    socket = make(Q114_STREAM);
    fill(&address, Q114_LOCAL, 84);
    arm();
    answer = q_connect(socket, NULL, sizeof(address));
    line("con", "null", answer);
    arm();
    answer = q_connect(socket, &address, 15);
    line("con", "short", answer);
    address.family = 99;
    arm();
    answer = q_connect(socket, &address, sizeof(address));
    line("con", "family_99", answer);
    address.family = 0;
    arm();
    answer = q_connect(socket, &address, sizeof(address));
    line("con", "family_0", answer);
    q_closesocket(socket);
    probe_phase("again");
    if (pair(&socket, &other)) {
        arm();
        answer = connect_to(socket, Q114_LOCAL, 84);
        line("con", "connected", answer);
        close_two(socket, other);
    }
    socket = listener(1);
    arm();
    answer = connect_to(socket, Q114_LOCAL, 84);
    line("con", "listening", answer);
    q_closesocket(socket);
    socket = make(Q114_STREAM);
    connect_to(socket, Q114_LOCAL, closed_port());
    arm();
    answer = connect_to(socket, Q114_PEER, 7);
    line("con", "after_a_refusal", answer);
    q_closesocket(socket);
    socket = make(Q114_DATAGRAM);
    arm();
    answer = connect_to(socket, Q114_LOCAL, 84);
    line("con", "datagram", answer);
    arm();
    answer = connect_to(socket, Q114_LOCAL, 85);
    line("con", "datagram_again", answer);
    arm();
    answer = connect_to(socket, 0, 0);
    line("con", "datagram_nowhere", answer);
    q_closesocket(socket);
    probe_phase("slow");
    for (index = 0; index < 4; index++) {
        job_line(&slow[index], 180000);
    }
}

/* ---- /nbc: connecting without waiting ---------------------------------- */

static void nbc_entry(void)
{
    SOCK listening = listener(5);
    SOCK socket = make(Q114_STREAM);
    SOCK accepted;
    Address address;
    int size = sizeof(address);
    int answer;

    probe_phase("made");
    set_waiting(socket, 0);
    line_ready("fresh", socket, 0);
    arm();
    answer = connect_to(socket, Q114_LOCAL, own_port(listening));
    line("nbc", "first", answer);
    arm();
    answer = connect_to(socket, Q114_LOCAL, own_port(listening));
    line("nbc", "second_at_once", answer);
    line_ready("connecting", socket, 3000);
    line_error("connected", socket);
    arm();
    answer = connect_to(socket, Q114_LOCAL, own_port(listening));
    line("nbc", "once_connected", answer);
    arm();
    answer = q_getpeername(socket, &address, &size);
    line("nbc", "peer_name", answer);
    accepted = q_accept(listening, NULL, NULL);
    close_two(socket, accepted);

    probe_phase("refused");
    socket = make(Q114_STREAM);
    set_waiting(socket, 0);
    arm();
    answer = connect_to(socket, Q114_LOCAL, closed_port());
    line("nbc", "closed_port", answer);
    line_ready("refused", socket, 10000);
    line_ready("refused_again", socket, 0);
    line_error("refused", socket);
    line_error("refused_again", socket);
    line_ready("after_its_error", socket, 0);
    arm();
    answer = q_recv(socket, q114_room, 1, 0);
    line("nbc", "recv", answer);
    arm();
    answer = q_send(socket, q114_room, 1, 0);
    line("nbc", "send", answer);
    arm();
    answer = connect_to(socket, Q114_LOCAL, own_port(listening));
    line("nbc", "another_place", answer);
    q_closesocket(socket);
    socket = make(Q114_STREAM);
    set_waiting(socket, 0);
    connect_to(socket, Q114_LOCAL, closed_port());
    Sleep(3000);
    line_error("refused_long_ago", socket);
    line_ready("refused_long_ago", socket, 0);
    q_closesocket(socket);
    /* As programs ask: whether it can be written to, or went wrong. */
    socket = make(Q114_STREAM);
    set_waiting(socket, 0);
    connect_to(socket, Q114_LOCAL, closed_port());
    line_two("refused", socket, 5);
    line_error("refused_as_programs_ask", socket);
    arm();
    answer = connect_to(socket, Q114_LOCAL, own_port(listening));
    line("nbc", "tried_again", answer);
    line_two("tried_again", socket, 5);
    q_closesocket(socket);

    probe_phase("not_yet");
    socket = make(Q114_STREAM);
    set_waiting(socket, 0);
    connect_to(socket, Q114_PEER, 84);
    line_two("silent", socket, 1);
    line_two("silent_again", socket, 1);
    line_ready("silent_all_sets", socket, 500);
    arm();
    answer = connect_to(socket, Q114_PEER, 84);
    line("nbc", "second_early", answer);
    arm();
    answer = q_send(socket, q114_room, 1, 0);
    line("nbc", "send_early", answer);
    arm();
    answer = q_recv(socket, q114_room, 1, 0);
    line("nbc", "recv_early", answer);
    size = sizeof(address);
    arm();
    answer = q_getpeername(socket, &address, &size);
    line("nbc", "peer_early", answer);
    line_ready("silent", socket, 500);
    arm();
    answer = q_closesocket(socket);
    line("nbc", "closed_early", answer);
    q_closesocket(listening);
}

/* ---- /end: how a connection ends --------------------------------------- */

static void receive(const char *name, SOCK socket)
{
    int answer;

    arm();
    answer = q_recv(socket, q114_room, 100, 0);
    line("recv", name, answer);
}

static void give(const char *name, SOCK socket, int size)
{
    int answer;

    arm();
    answer = q_send(socket, q114_room, size, 0);
    line("send", name, answer);
}

static void shut(const char *name, SOCK socket, int how)
{
    int answer;

    arm();
    answer = q_shutdown(socket, how);
    line("shut", name, answer);
}

static void end_entry(void)
{
    Address address;
    SOCK one;
    SOCK other;
    int answer;
    int size;
    short linger[2];

    probe_phase("closed");
    if (pair(&one, &other)) {
        q_send(one, "last", 4, 0);
        q_closesocket(one);
        Sleep(200);
        receive("what_was_sent", other);
        receive("the_end", other);
        receive("the_end_again", other);
        size = sizeof(address);
        arm();
        answer = q_getpeername(other, &address, &size);
        line("name", "peer_after_its_end", answer);
        give("first_after", other, 4);
        Sleep(300);
        give("second_after", other, 4);
        give("third_after", other, 4);
        receive("after_that", other);
        q_closesocket(other);
    }
    probe_phase("unread");
    if (pair(&one, &other)) {
        q_send(other, "never read", 10, 0);
        Sleep(200);
        q_closesocket(one);
        Sleep(200);
        receive("unread", other);
        receive("unread_again", other);
        give("unread", other, 4);
        q_closesocket(other);
    }
    probe_phase("cut");
    if (pair(&one, &other)) {
        q_send(one, "gone", 4, 0);
        linger[0] = 1;
        linger[1] = 0;
        q_setsockopt(one, Q114_SOL_SOCKET, 0x0080, linger, sizeof(linger));
        q_closesocket(one);
        Sleep(200);
        receive("cut", other);
        receive("cut_again", other);
        give("cut", other, 4);
        line_error("cut", other);
        q_closesocket(other);
    }
    probe_phase("shut_send");
    if (pair(&one, &other)) {
        shut("send", one, 1);
        Sleep(200);
        receive("other_side", other);
        give("other_side", other, 4);
        Sleep(200);
        receive("this_side", one);
        give("this_side", one, 4);
        shut("send_again", one, 1);
        shut("odd", one, 3);
        shut("both", one, 2);
        receive("both", one);
        close_two(one, other);
    }
    probe_phase("shut_receive");
    if (pair(&one, &other)) {
        q_send(other, "before", 6, 0);
        Sleep(200);
        shut("receive", one, 0);
        receive("before", one);
        give("other_side", other, 4);
        Sleep(200);
        receive("after", one);
        give("this_side", one, 4);
        receive("other_side", other);
        close_two(one, other);
    }
    probe_phase("nothing");
    one = make(Q114_STREAM);
    receive("unconnected", one);
    give("unconnected", one, 4);
    shut("unconnected", one, 1);
    size = sizeof(address);
    arm();
    answer = q_getpeername(one, &address, &size);
    line("name", "peer_unconnected", answer);
    q_closesocket(one);
    receive("closed", one);
    arm();
    answer = q_closesocket(one);
    line("close", "twice", answer);
    if (pair(&one, &other)) {
        give("no_bytes", one, 0);
        arm();
        answer = q_recv(other, q114_room, 0, 0);
        line("recv", "no_room", answer);
        arm();
        answer = q_recv(other, NULL, 4, 0);
        line("recv", "null", answer);
        arm();
        answer = q_send(one, NULL, 4, 0);
        line("send", "null", answer);
        arm();
        answer = q_send(one, NULL, 0, 0);
        line("send", "null_0", answer);
        arm();
        answer = q_recv(other, q114_room, 4, 8);
        line("recv", "flag_8", answer);
        arm();
        answer = q_send(one, q114_room, 4, 8);
        line("send", "flag_8", answer);
        arm();
        answer = q_send(one, q114_room, 4, 4);
        line("send", "flag_dontroute", answer);
        q_send(one, "peek", 4, 0);
        Sleep(200);
        arm();
        answer = q_recv(other, q114_room, 100, 2);
        line("recv", "peek", answer);
        receive("after_the_peek", other);
        set_waiting(other, 0);
        receive("nothing_there", other);
        close_two(one, other);
    }
    probe_phase("much");
    if (pair(&one, &other)) {
        int sent = 0;

        set_waiting(one, 0);
        arm();
        do {
            answer = q_send(one, q114_room, 1000, 0);
            sent += answer > 0 ? answer : 0;
        } while (answer > 0 && sent < 1000000);
        begin_line("send", "until_full", answer);
        probe_u32("sent", (DWORD) sent);
        probe_end();
        line_ready("full", one, 0);
        arm();
        answer = q_send(one, q114_room, sizeof(q114_room), 0);
        line("send", "full", answer);
        set_waiting(other, 0);
        while (q_recv(other, q114_room, sizeof(q114_room), 0) > 0) {
            Sleep(20);
        }
        line_ready("emptied", one, 1000);
        close_two(one, other);
    }
    if (pair(&one, &other)) {
        set_waiting(one, 0);
        give("no_waiting_20000", one, 20000);
        give("one_more", one, 1);
        close_two(one, other);
    }
    if (pair(&one, &other)) {
        static Job reader;

        job_start(&reader, "all_there_is", run_drain, other, 0);
        give("waiting_60000", one, 60000);
        q_closesocket(one);
        job_line(&reader, 10000);
        q_closesocket(other);
    }
}

/* ---- /two: two threads ------------------------------------------------- */

static void two_entry(void)
{
    static Job jobs[2];
    static Job closing;
    SOCK one;
    SOCK other;
    SOCK socket;

    probe_phase("both_receive");
    if (pair(&one, &other)) {
        job_start(&jobs[0], "receive_first", run_recv, other, 0);
        job_start(&jobs[1], "receive_second", run_recv, other, 100);
        Sleep(300);
        q_send(one, "1", 1, 0);
        Sleep(300);
        probe_start("over");
        probe_u32("first", WaitForSingleObject(jobs[0].thread, 0) == WAIT_OBJECT_0);
        probe_u32("second", WaitForSingleObject(jobs[1].thread, 0) == WAIT_OBJECT_0);
        probe_end();
        q_send(one, "22", 2, 0);
        job_line(&jobs[0], 5000);
        job_line(&jobs[1], 5000);
        close_two(one, other);
    }
    probe_phase("closed_under_recv");
    if (pair(&one, &other)) {
        job_start(&jobs[0], "receive", run_recv, other, 0);
        job_start(&closing, "close", run_close, other, 300);
        job_line(&closing, 5000);
        job_line(&jobs[0], 5000);
        receive("the_other_side", one);
        q_closesocket(one);
    }
    probe_phase("shut_under_recv");
    if (pair(&one, &other)) {
        job_start(&jobs[0], "receive", run_recv, other, 0);
        job_start(&closing, "shutdown", run_shutdown, other, 300);
        job_line(&closing, 5000);
        job_line(&jobs[0], 3000);
        q_send(one, "x", 1, 0);
        job_line(&jobs[0], 3000);
        close_two(one, other);
    }
    probe_phase("closed_under_accept");
    socket = listener(1);
    job_start(&jobs[0], "accept", run_accept, socket, 0);
    job_start(&closing, "close", run_close, socket, 300);
    job_line(&closing, 5000);
    job_line(&jobs[0], 5000);
    probe_phase("closed_under_select");
    if (pair(&one, &other)) {
        job_start(&jobs[0], "select", run_select, other, 0);
        job_start(&closing, "close", run_close, other, 300);
        job_line(&closing, 5000);
        job_line(&jobs[0], 5000);
        q_closesocket(one);
    }
    probe_phase("send_beside_recv");
    if (pair(&one, &other)) {
        job_start(&jobs[0], "receive", run_recv, other, 0);
        Sleep(200);
        give("beside", other, 3);
        receive("beside", one);
        probe_start("blocking");
        probe_u32("r", (DWORD) q_WSAIsBlocking());
        probe_end();
        job_start(&closing, "send", run_send_x, one, 0);
        job_line(&closing, 5000);
        job_line(&jobs[0], 5000);
        close_two(one, other);
    }
    /* Last: Winsock is over for the program after it. */
    probe_phase("cleanup_under_recv");
    if (pair(&one, &other)) {
        job_start(&jobs[0], "receive", run_recv, other, 0);
        job_start(&closing, "cleanup", run_cleanup, 0, 300);
        job_line(&closing, 5000);
        job_line(&jobs[0], 5000);
        receive("after_the_cleanup", one);
        {
            static BYTE data[512];

            probe_start("again");
            probe_s32("start", q_WSAStartup(0x0101, data));
            probe_end();
        }
        receive("an_old_one", one);
    }
}

/* ---- /lst: listening --------------------------------------------------- */

#define Q114_CALLERS 12

/* How many of twelve callers are connected with nobody to accept them, and how many are told no. */
static void count_waiting(int backlog)
{
    SOCK listening = listener(backlog);
    SOCK callers[Q114_CALLERS];
    DWORD connected = 0;
    DWORD refused = 0;
    DWORD accepted = 0;
    DWORD index;
    WORD port = own_port(listening);

    for (index = 0; index < Q114_CALLERS; index++) {
        callers[index] = make(Q114_STREAM);
        set_waiting(callers[index], 0);
        connect_to(callers[index], Q114_LOCAL, port);
        Sleep(20);
    }
    Sleep(3000);
    for (index = 0; index < Q114_CALLERS; index++) {
        Set sets[2];
        Time none;

        none.seconds = 0;
        none.micro = 0;
        set_of(&sets[0], callers[index]);
        set_of(&sets[1], callers[index]);
        q_select(0, NULL, &sets[0], &sets[1], &none);
        connected += sets[0].count != 0 && sets[1].count == 0;
        refused += sets[1].count;
    }
    set_waiting(listening, 0);
    while (accepted < Q114_CALLERS) {
        SOCK made = q_accept(listening, NULL, NULL);

        if (made == Q114_NONE) {
            break;
        }
        q_closesocket(made);
        accepted++;
    }
    probe_start("wait");
    probe_s32("backlog", backlog);
    probe_u32("connected", connected);
    probe_u32("refused", refused);
    probe_u32("accepted", accepted);
    probe_end();
    for (index = 0; index < Q114_CALLERS; index++) {
        q_closesocket(callers[index]);
    }
    q_closesocket(listening);
}

static void lst_entry(void)
{
    static const int backlogs[] = {0, 1, 2, 5, 6, 100, -1};
    Address address;
    SOCK listening;
    SOCK caller;
    SOCK made;
    DWORD on = 1;
    int value = 0;
    int size;
    int answer;
    DWORD index;

    probe_phase("backlog");
    for (index = 0; index < Q114_COUNT_OF(backlogs); index++) {
        count_waiting(backlogs[index]);
    }
    probe_phase("listen");
    listening = make(Q114_STREAM);
    arm();
    answer = q_listen(listening, 5);
    line("listen", "unbound", answer);
    q_closesocket(listening);
    listening = make(Q114_DATAGRAM);
    bind_to(listening, Q114_LOCAL, 0);
    arm();
    answer = q_listen(listening, 5);
    line("listen", "datagram", answer);
    arm();
    made = q_accept(listening, NULL, NULL);
    line_socket("accept", "datagram", made);
    q_closesocket(listening);
    listening = listener(1);
    arm();
    answer = q_listen(listening, 5);
    line("listen", "again", answer);
    if (pair(&caller, &made)) {
        arm();
        answer = q_listen(caller, 5);
        line("listen", "connected", answer);
        arm();
        line_socket("accept", "connected", q_accept(caller, NULL, NULL));
        close_two(caller, made);
    }
    caller = make(Q114_STREAM);
    bind_to(caller, Q114_LOCAL, 0);
    arm();
    line_socket("accept", "not_listening", q_accept(caller, NULL, NULL));
    q_closesocket(caller);
    receive("listening", listening);
    give("listening", listening, 1);

    probe_phase("accept");
    q_setsockopt(listening, Q114_SOL_SOCKET, 0x0008, &on, sizeof(on));
    set_waiting(listening, 0);
    arm();
    line_socket("accept", "nobody", q_accept(listening, NULL, NULL));
    for (index = 0; index < 4; index++) {
        static const char *const names[4] = {"whole", "short", "no_size", "long"};
        static const int sizes[4] = {16, 8, 0, 100};
        static BYTE room[100];

        caller = make(Q114_STREAM);
        connect_to(caller, Q114_LOCAL, own_port(listening));
        Sleep(100);
        fill((Address *) room, 0, 0);
        size = sizes[index];
        arm();
        made = q_accept(listening, room, index == 2 ? NULL : &size);
        begin_line("accept", names[index], made == Q114_NONE ? -1 : 1);
        probe_s32("size", size);
        address = *(Address *) room;
        probe_s32("fam", address.family);
        probe_hex("ip", address.address);
        probe_u32("port", port_of(&address) == own_port(caller));
        probe_end();
        if (made == Q114_NONE) {
            /* It waits still, or it is lost. */
            made = q_accept(listening, NULL, NULL);
            line_socket("accept", "after_that", made);
        }
        if (index == 0 && made != Q114_NONE) {
            /* Whether the new one is as the listening one was set. */
            receive("inherited_no_waiting", made);
            size = sizeof(value);
            q_getsockopt(made, Q114_SOL_SOCKET, 0x0008, &value, &size);
            probe_start("inherit");
            probe_s32("keepalive", value);
            probe_end();
        }
        close_two(caller, made);
    }
    caller = make(Q114_STREAM);
    connect_to(caller, Q114_LOCAL, own_port(listening));
    Sleep(200);
    q_closesocket(listening);
    Sleep(200);
    receive("its_listener_gone", caller);
    q_closesocket(caller);
}

/* ---- /bnd: addresses and ports ----------------------------------------- */

static void line_name(const char *name, SOCK socket)
{
    Address address;
    int size = sizeof(address);
    int answer;

    fill(&address, 0x5A5A5A5AUL, 0);
    arm();
    answer = q_getsockname(socket, &address, &size);
    begin_line("name", name, answer);
    probe_s32("size", size);
    probe_hex("ip", address.address);
    probe_u32("port", port_of(&address) != 0);
    probe_end();
}

static void try_bind(const char *name, SOCK socket, DWORD where, WORD port)
{
    int answer;

    arm();
    answer = bind_to(socket, where, port);
    line("bind", name, answer);
}

static void peer_line(const char *name, SOCK socket)
{
    Address address;
    int size = sizeof(address);
    int answer;

    fill(&address, 0x5A5A5A5AUL, 0);
    arm();
    answer = q_getpeername(socket, &address, &size);
    begin_line("peer", name, answer);
    probe_s32("size", size);
    probe_hex("ip", address.address);
    probe_u32("port", port_of(&address));
    probe_end();
}

static void bnd_entry(void)
{
    SOCK one = make(Q114_STREAM);
    SOCK other = make(Q114_STREAM);
    SOCK third;
    Address address;
    DWORD on = 1;
    WORD port;
    WORD next;
    int answer;

    probe_phase("free");
    line_name("unbound", one);
    try_bind("any_0", one, 0, 0);
    line_name("bound", one);
    port = own_port(one);
    try_bind("next_0", other, Q114_LOCAL, 0);
    next = own_port(other);
    probe_start("ports");
    probe_u32("from_1024", port >= 1024);
    probe_u32("under_5000", port < 5000);
    probe_s32("step", (long) next - (long) port);
    probe_end();
    try_bind("twice", one, 0, 0);
    try_bind("not_ours", make(Q114_STREAM), Q114_PEER, 0);
    try_bind("127_0_0_2", make(Q114_STREAM), 0x0200007FUL, 0);
    try_bind("everybody", make(Q114_STREAM), 0xFFFFFFFFUL, 0);
    third = make(Q114_STREAM);
    fill(&address, Q114_LOCAL, 0);
    arm();
    answer = q_bind(third, &address, 15);
    line("bind", "short", answer);
    arm();
    answer = q_bind(third, NULL, 16);
    line("bind", "null", answer);
    address.family = 99;
    arm();
    answer = q_bind(third, &address, 16);
    line("bind", "family_99", answer);
    address.family = 0;
    arm();
    answer = q_bind(third, &address, 16);
    line("bind", "family_0", answer);
    q_closesocket(third);

    probe_phase("taken");
    third = make(Q114_STREAM);
    try_bind("same", third, 0, port);
    try_bind("same_local", third, Q114_LOCAL, port);
    q_closesocket(third);
    third = make(Q114_STREAM);
    q_setsockopt(third, Q114_SOL_SOCKET, 0x0004, &on, sizeof(on));
    try_bind("reuse_by_second", third, 0, port);
    q_closesocket(third);
    third = make(Q114_DATAGRAM);
    try_bind("same_for_datagrams", third, 0, port);
    q_closesocket(third);
    close_two(one, other);
    one = make(Q114_STREAM);
    other = make(Q114_STREAM);
    q_setsockopt(one, Q114_SOL_SOCKET, 0x0004, &on, sizeof(on));
    q_setsockopt(other, Q114_SOL_SOCKET, 0x0004, &on, sizeof(on));
    try_bind("reuse_first", one, 0, 0);
    try_bind("reuse_both", other, 0, own_port(one));
    third = make(Q114_STREAM);
    try_bind("reuse_by_first", third, 0, own_port(one));
    q_closesocket(third);
    q_listen(one, 1);
    arm();
    answer = q_listen(other, 1);
    line("bind", "both_listen", answer);
    close_two(one, other);
    one = make(Q114_STREAM);
    try_bind("low", one, 0, 83);
    q_closesocket(one);

    /* The side that closes first keeps the port for a while. */
    probe_phase("again");
    one = listener(1);
    port = own_port(one);
    other = make(Q114_STREAM);
    connect_to(other, Q114_LOCAL, port);
    third = q_accept(one, NULL, NULL);
    q_closesocket(third);
    Sleep(200);
    close_two(one, other);
    one = make(Q114_STREAM);
    try_bind("after_a_connection", one, Q114_LOCAL, port);
    q_setsockopt(one, Q114_SOL_SOCKET, 0x0004, &on, sizeof(on));
    try_bind("after_it_with_reuse", one, Q114_LOCAL, port);
    q_closesocket(one);

    probe_phase("connected");
    one = make(Q114_STREAM);
    other = listener(1);
    connect_to(one, Q114_LOCAL, own_port(other));
    line_name("by_connect", one);
    close_two(one, other);
    one = make(Q114_DATAGRAM);
    line_name("datagram_unbound", one);
    connect_to(one, Q114_LOCAL, 84);
    line_name("datagram_by_connect", one);
    q_closesocket(one);
    one = make(Q114_DATAGRAM);
    fill(&address, Q114_LOCAL, 84);
    q_sendto(one, "x", 1, 0, &address, sizeof(address));
    line_name("datagram_by_sendto", one);
    peer_line("datagram_unconnected", one);
    connect_to(one, Q114_LOCAL, 84);
    peer_line("datagram_connected", one);
    connect_to(one, 0, 0);
    peer_line("datagram_let_go", one);
    q_closesocket(one);
}

/* ---- /dgm: datagrams ---------------------------------------------------- */

static int throw_at(SOCK from, DWORD where, WORD port, int size, int flags)
{
    Address address;

    fill(&address, where, port);

    return q_sendto(from, q114_room, size, flags, &address, sizeof(address));
}

static void catch_line(const char *name, SOCK socket, int size, int flags)
{
    Address address;
    int length = sizeof(address);
    int answer;

    fill(&address, 0, 0);
    arm();
    answer = q_recvfrom(socket, q114_room, size, flags, &address, &length);
    begin_line("catch", name, answer);
    probe_s32("len", length);
    probe_hex("ip", address.address);
    probe_end();
}

static void dgm_entry(void)
{
    static Job later;
    static const int sizes[] = {0,    1,     1472,  1473,  8192, 32768,
                                65467, 65468, 65507, 65508, 66000};
    SOCK from = make(Q114_DATAGRAM);
    SOCK to = make(Q114_DATAGRAM);
    SOCK other;
    SOCK one;
    Address address;
    WORD port;
    DWORD waiting;
    DWORD on = 1;
    DWORD index;
    int length;
    int answer;

    bind_to(to, Q114_LOCAL, 0);
    bind_to(from, Q114_LOCAL, 0);
    port = own_port(to);
    set_waiting(to, 0);
    probe_phase("sizes");
    for (index = 0; index < Q114_COUNT_OF(sizes); index++) {
        arm();
        answer = throw_at(from, Q114_LOCAL, port, sizes[index], 0);
        begin_line("throw", "size", answer);
        probe_s32("n", sizes[index]);
        probe_end();
        Sleep(200);
        if (index == 0) {
            line_ready("no_bytes", to, 0);
        }
        catch_line("size", to, sizeof(q114_room), 0);
    }
    probe_phase("unbound");
    other = make(Q114_DATAGRAM);
    job_start(&later, "recv", run_recv, other, 0);
    job_line(&later, 1000);
    q_closesocket(other);
    other = make(Q114_DATAGRAM);
    set_waiting(other, 0);
    receive("no_waiting", other);
    catch_line("no_waiting", other, 100, 0);
    q_closesocket(other);
    probe_phase("stream");
    if (pair(&one, &other)) {
        fill(&address, Q114_LOCAL, 84);
        arm();
        answer = q_sendto(one, q114_room, 4, 0, &address, sizeof(address));
        line("throw", "with_an_address", answer);
        Sleep(200);
        catch_line("with_an_address", other, 100, 0);
        q_send(one, "x", 1, 0);
        Sleep(200);
        catch_line("of_a_send", other, 100, 0);
        close_two(one, other);
    }
    one = make(Q114_STREAM);
    arm();
    answer = q_sendto(one, q114_room, 4, 0, &address, sizeof(address));
    line("throw", "unconnected_stream", answer);
    q_closesocket(one);
    probe_phase("room");
    throw_at(from, Q114_LOCAL, port, 10, 0);
    throw_at(from, Q114_LOCAL, port, 3, 0);
    Sleep(200);
    waiting = Q114_MARK;
    arm();
    answer = q_ioctlsocket(to, (long) Q114_FIONREAD, &waiting);
    begin_line("ioctl", "two_waiting", answer);
    probe_u32("v", waiting);
    probe_end();
    catch_line("peek", to, 100, 2);
    catch_line("too_small", to, 4, 0);
    catch_line("the_next", to, 100, 0);
    catch_line("none", to, 100, 0);
    throw_at(from, Q114_LOCAL, port, 10, 0);
    Sleep(200);
    catch_line("peek_too_small", to, 4, 2);
    catch_line("whole_after_it", to, 100, 0);
    throw_at(from, Q114_LOCAL, port, 5, 0);
    Sleep(200);
    arm();
    answer = q_recv(to, q114_room, 100, 0);
    line("catch", "by_recv", answer);
    throw_at(from, Q114_LOCAL, port, 5, 0);
    throw_at(from, Q114_LOCAL, port, 6, 0);
    Sleep(200);
    length = 8;
    arm();
    answer = q_recvfrom(to, q114_room, 100, 0, &address, &length);
    begin_line("catch", "short_address", answer);
    probe_s32("len", length);
    probe_end();
    arm();
    answer = q_recvfrom(to, q114_room, 100, 0, NULL, NULL);
    line("catch", "no_address", answer);

    probe_phase("where");
    arm();
    answer = q_send(from, q114_room, 4, 0);
    line("throw", "send_unconnected", answer);
    arm();
    answer = q_sendto(from, q114_room, 4, 0, NULL, 0);
    line("throw", "null", answer);
    fill(&address, Q114_LOCAL, port);
    arm();
    answer = q_sendto(from, q114_room, 4, 0, &address, 8);
    line("throw", "short_address", answer);
    address.family = 99;
    arm();
    answer = q_sendto(from, q114_room, 4, 0, &address, sizeof(address));
    line("throw", "family_99", answer);
    arm();
    answer = throw_at(from, Q114_LOCAL, 0, 4, 0);
    line("throw", "port_0", answer);
    arm();
    answer = throw_at(from, 0, port, 4, 0);
    line("throw", "nowhere", answer);
    probe_phase("connected");
    other = make(Q114_DATAGRAM);
    bind_to(other, Q114_LOCAL, 0);
    connect_to(to, Q114_LOCAL, own_port(from));
    throw_at(other, Q114_LOCAL, port, 7, 0);
    Sleep(200);
    catch_line("from_another", to, 100, 0);
    throw_at(from, Q114_LOCAL, port, 6, 0);
    Sleep(200);
    catch_line("from_its_peer", to, 100, 0);
    connect_to(from, Q114_LOCAL, port);
    arm();
    answer = q_send(from, q114_room, 9, 0);
    line("throw", "send_connected", answer);
    arm();
    answer = throw_at(from, Q114_LOCAL, own_port(other), 9, 0);
    line("throw", "sendto_connected", answer);
    Sleep(200);
    catch_line("by_send", to, 100, 0);
    set_waiting(other, 0);
    catch_line("by_sendto", other, 100, 0);
    shut("datagram", to, 0);
    receive("shut", to);
    close_two(from, to);
    q_closesocket(other);

    /* Two at one port, and one that nothing was read from for long. */
    probe_phase("shared");
    from = make(Q114_DATAGRAM);
    to = make(Q114_DATAGRAM);
    other = make(Q114_DATAGRAM);
    q_setsockopt(to, Q114_SOL_SOCKET, 0x0004, &on, sizeof(on));
    q_setsockopt(other, Q114_SOL_SOCKET, 0x0004, &on, sizeof(on));
    bind_to(to, Q114_LOCAL, 0);
    port = own_port(to);
    try_bind("shared", other, Q114_LOCAL, port);
    set_waiting(to, 0);
    set_waiting(other, 0);
    throw_at(from, Q114_LOCAL, port, 5, 0);
    Sleep(200);
    catch_line("first", to, 100, 0);
    catch_line("second", other, 100, 0);
    q_closesocket(other);
    for (index = 0; index < 100; index++) {
        throw_at(from, Q114_LOCAL, port, 1000, 0);
    }
    Sleep(500);
    for (index = 0; q_recv(to, q114_room, 2000, 0) > 0; index++) {
    }
    probe_start("kept");
    probe_u32("of_100", index);
    probe_end();
    probe_phase("large");
    for (index = 0; index < 5; index++) {
        static const int large[] = {8193, 32768, 60000, 65467, 65507};
        DWORD room = 65535;

        if (index == 0) {
            q_setsockopt(to, Q114_SOL_SOCKET, 0x1002, &room, sizeof(room));
            q_setsockopt(from, Q114_SOL_SOCKET, 0x1001, &room, sizeof(room));
        }
        arm();
        answer = throw_at(from, Q114_LOCAL, port, large[index], 0);
        begin_line("throw", "large", answer);
        probe_s32("n", large[index]);
        probe_end();
        Sleep(200);
        catch_line("large", to, sizeof(q114_room), 0);
    }
    close_two(from, to);
}

/* ---- /unr: datagrams nobody takes ---------------------------------------- */

static void unr_entry(void)
{
    static const DWORD places[] = {Q114_LOCAL, Q114_PEER, Q114_NOBODY, Q114_UNREACHABLE};
    static const char *const names[] = {"local", "peer", "nobody", "unreachable"};
    SOCK socket;
    DWORD index;
    DWORD on = 1;
    int answer;

    for (index = 0; index < Q114_COUNT_OF(places); index++) {
        probe_phase(names[index]);
        socket = make(Q114_DATAGRAM);
        bind_to(socket, 0, 0);
        set_waiting(socket, 0);
        arm();
        answer = throw_at(socket, places[index], 9, 4, 0);
        line("throw", "first", answer);
        Sleep(1500);
        line_ready("after", socket, 0);
        catch_line("after", socket, 100, 0);
        arm();
        answer = throw_at(socket, places[index], 9, 4, 0);
        line("throw", "second", answer);
        q_closesocket(socket);
        socket = make(Q114_DATAGRAM);
        set_waiting(socket, 0);
        connect_to(socket, places[index], 9);
        give("connected", socket, 4);
        Sleep(1500);
        receive("connected", socket);
        give("connected_again", socket, 4);
        line_error("connected", socket);
        q_closesocket(socket);
    }
    probe_phase("everybody");
    socket = make(Q114_DATAGRAM);
    bind_to(socket, 0, 0);
    set_waiting(socket, 0);
    arm();
    answer = throw_at(socket, 0xFFFFFFFFUL, own_port(socket), 4, 0);
    line("throw", "without_leave", answer);
    q_setsockopt(socket, Q114_SOL_SOCKET, 0x0020, &on, sizeof(on));
    arm();
    answer = throw_at(socket, 0xFFFFFFFFUL, own_port(socket), 4, 0);
    line("throw", "with_leave", answer);
    Sleep(300);
    catch_line("its_own", socket, 100, 0);
    arm();
    answer = throw_at(socket, 0xFF00090AUL, own_port(socket), 4, 0);
    line("throw", "the_network's", answer);
    Sleep(300);
    catch_line("its_own", socket, 100, 0);
    q_closesocket(socket);

    probe_phase("group");
    socket = make(Q114_DATAGRAM);
    bind_to(socket, 0, 0);
    set_waiting(socket, 0);
    for (index = 0; index < 4; index++) {
        static const char *const what[] = {"interface", "steps", "loop", "join"};
        static const int options[] = {2, 3, 4, 5};
        DWORD value[2];
        int size;

        /* The interface to send on is the machine's own address; a group has one with it. */
        value[0] = index == 0 ? 0x0F00090AUL : index == 3 ? 0x050505E0UL : 1;
        value[1] = index == 3 ? 0x0F00090AUL : 0;
        for (size = 1; size <= 8; size *= 2) {
            arm();
            answer = q_setsockopt(socket, 0, options[index], value, size);
            begin_line("group", what[index], answer);
            probe_s32("size", size);
            probe_end();
        }
    }
    arm();
    answer = throw_at(socket, 0x050505E0UL, own_port(socket), 4, 0);
    line("throw", "group", answer);
    Sleep(300);
    catch_line("group", socket, 100, 0);
    q_closesocket(socket);
}

/* ---- /opt: options -------------------------------------------------------- */

typedef struct Option
{
    const char *name;
    int level;
    int number;
} Option;

static const Option q114_options[] = {
    {"debug", 0xFFFF, 0x0001},      {"acceptconn", 0xFFFF, 0x0002},
    {"reuseaddr", 0xFFFF, 0x0004},  {"keepalive", 0xFFFF, 0x0008},
    {"dontroute", 0xFFFF, 0x0010},  {"broadcast", 0xFFFF, 0x0020},
    {"useloopback", 0xFFFF, 0x0040}, {"linger", 0xFFFF, 0x0080},
    {"dontlinger", 0xFFFF, 0xFF7F}, {"oobinline", 0xFFFF, 0x0100},
    {"sndbuf", 0xFFFF, 0x1001},     {"rcvbuf", 0xFFFF, 0x1002},
    {"sndlowat", 0xFFFF, 0x1003},   {"rcvlowat", 0xFFFF, 0x1004},
    {"sndtimeo", 0xFFFF, 0x1005},   {"rcvtimeo", 0xFFFF, 0x1006},
    {"error", 0xFFFF, 0x1007},      {"type", 0xFFFF, 0x1008},
    {"group_id", 0xFFFF, 0x2001},   {"max_msg_size", 0xFFFF, 0x2003},
    {"protocol_info", 0xFFFF, 0x2004}, {"opentype", 0xFFFF, 0x7008},
    {"maxdg", 0xFFFF, 0x7009},      {"unknown", 0xFFFF, 0x4321},
    {"tcp_nodelay", 6, 0x0001},     {"tcp_bsdurgent", 6, 0x7000},
    {"tcp_unknown", 6, 0x0002},     {"ip_options", 0, 1},
    {"ip_multicast_if", 0, 2},      {"ip_multicast_ttl", 0, 3},
    {"ip_multicast_loop", 0, 4},    {"ip_ttl", 0, 7},
    {"ip_tos", 0, 8},               {"ip_dontfragment", 0, 9},
    {"ip_unknown", 0, 55},          {"level_1", 1, 1},
    {"level_17", 17, 1},
};

/* Read with four bytes of room, or as many as asked, what came and how long it is. */
static void read_option(const char *tag, SOCK socket, const Option *option, int room)
{
    DWORD value[2];
    int size = room;
    int answer;

    value[0] = Q114_MARK;
    value[1] = Q114_MARK;
    arm();
    answer = q_getsockopt(socket, option->level, option->number, value, &size);
    begin_line(tag, option->name, answer);
    probe_s32("size", size);
    probe_hex("v", value[0]);
    if (value[1] != Q114_MARK) {
        probe_hex("w", value[1]);
    }
    probe_end();
}

static void write_option(const char *tag, SOCK socket, const Option *option, DWORD value, int size)
{
    int answer;

    arm();
    answer = q_setsockopt(socket, option->level, option->number, &value, size);
    line(tag, option->name, answer);
}

static void options_of(SOCK socket)
{
    DWORD index;

    for (index = 0; index < Q114_COUNT_OF(q114_options); index++) {
        const Option *option = &q114_options[index];

        read_option("get", socket, option, 8);
        write_option("set1", socket, option, 1, 4);
        read_option("now", socket, option, 4);
        write_option("set0", socket, option, 0, 4);
    }
}

static void opt_entry(void)
{
    static const Option rcvbuf = {"rcvbuf", 0xFFFF, 0x1002};
    static const Option sndbuf = {"sndbuf", 0xFFFF, 0x1001};
    static const Option rcvtimeo = {"rcvtimeo", 0xFFFF, 0x1006};
    static const Option sndtimeo = {"sndtimeo", 0xFFFF, 0x1005};
    static const Option linger = {"linger", 0xFFFF, 0x0080};
    static const Option dontlinger = {"dontlinger", 0xFFFF, 0xFF7F};
    static const Option keepalive = {"keepalive", 0xFFFF, 0x0008};
    static const DWORD sizes[] = {0, 1, 100, 1024, 8192, 32768, 65535, 100000};
    static Job later;
    SOCK stream = make(Q114_STREAM);
    SOCK datagram = make(Q114_DATAGRAM);
    SOCK one;
    SOCK other;
    DWORD index;
    int answer;

    probe_phase("stream");
    options_of(stream);
    probe_phase("datagram");
    options_of(datagram);
    probe_phase("sizes");
    read_option("get", stream, &keepalive, 2);
    read_option("get", stream, &keepalive, 1);
    read_option("get", stream, &keepalive, 0);
    write_option("set2", stream, &keepalive, 1, 2);
    write_option("set0", stream, &keepalive, 1, 0);
    arm();
    answer = q_getsockopt(stream, 0xFFFF, 8, NULL, NULL);
    line("get", "null", answer);
    arm();
    answer = q_setsockopt(stream, 0xFFFF, 8, NULL, 4);
    line("set", "null", answer);
    write_option("set", stream, &keepalive, 7, 4);
    read_option("now", stream, &keepalive, 4);
    write_option("set", stream, &linger, 0x00050001UL, 4);
    read_option("now", stream, &linger, 4);
    read_option("now", stream, &dontlinger, 4);
    write_option("set", stream, &dontlinger, 1, 4);
    read_option("now", stream, &linger, 4);
    for (index = 0; index < Q114_COUNT_OF(sizes); index++) {
        write_option("size", stream, &rcvbuf, sizes[index], 4);
        read_option("now", stream, &rcvbuf, 4);
        write_option("size", datagram, &sndbuf, sizes[index], 4);
        read_option("now", datagram, &sndbuf, 4);
    }
    close_two(stream, datagram);

    probe_phase("time");
    if (pair(&one, &other)) {
        write_option("set", other, &rcvtimeo, 500, 4);
        read_option("now", other, &rcvtimeo, 4);
        receive("in_time", other);
        q_send(one, "late", 4, 0);
        Sleep(200);
        receive("after_the_time", other);
        write_option("set", other, &rcvtimeo, 0, 4);
        job_start(&later, "no_time_at_all", run_recv, other, 0);
        job_line(&later, 1500);
        q_send(one, "x", 1, 0);
        job_line(&later, 1500);
        write_option("set", one, &sndtimeo, 500, 4);
        do {
            arm();
            answer = q_send(one, q114_room, 8192, 0);
        } while (answer == 8192);
        line("send", "in_time", answer);
        give("after_the_time", one, 4);
        close_two(one, other);
    }
}

/* ---- /ioc: ioctlsocket ------------------------------------------------------ */

static void control(const char *name, SOCK socket, DWORD command, DWORD value)
{
    int answer;

    arm();
    answer = q_ioctlsocket(socket, (long) command, &value);
    begin_line("ioctl", name, answer);
    probe_hex("v", value);
    probe_end();
}

static void ioc_entry(void)
{
    SOCK one;
    SOCK other;
    SOCK socket = make(Q114_STREAM);
    int answer;

    probe_phase("stream");
    control("waiting_unconnected", socket, Q114_FIONREAD, Q114_MARK);
    control("mark_unconnected", socket, Q114_SIOCATMARK, Q114_MARK);
    control("unknown", socket, 0x40047399UL, Q114_MARK);
    control("nothing", socket, 0, Q114_MARK);
    arm();
    answer = q_ioctlsocket(socket, (long) Q114_FIONBIO, NULL);
    line("ioctl", "null", answer);
    control("no_waiting_2", socket, Q114_FIONBIO, 2);
    receive("unconnected", socket);
    q_closesocket(socket);
    if (pair(&one, &other)) {
        control("none", other, Q114_FIONREAD, Q114_MARK);
        q_send(one, "12345", 5, 0);
        Sleep(100);
        q_send(one, "678", 3, 0);
        Sleep(200);
        control("two_sends", other, Q114_FIONREAD, Q114_MARK);
        control("mark", other, Q114_SIOCATMARK, Q114_MARK);
        q_closesocket(one);
        Sleep(200);
        control("the_end_behind", other, Q114_FIONREAD, Q114_MARK);
        q_recv(other, q114_room, 100, 0);
        control("the_end", other, Q114_FIONREAD, Q114_MARK);
        q_closesocket(other);
    }
    socket = listener(1);
    control("listening", socket, Q114_FIONREAD, Q114_MARK);
    q_closesocket(socket);
}

/* ---- /sel: select ------------------------------------------------------------ */

static void timed_select(const char *name, SOCK socket, long seconds, long micro)
{
    Set set;
    Time time;
    int answer;

    set_of(&set, socket);
    time.seconds = seconds;
    time.micro = micro;
    arm();
    answer = q_select(0, &set, NULL, NULL, &time);
    begin_line("sel", name, answer);
    probe_u32("n", set.count);
    probe_end();
}

static void sel_entry(void)
{
    static Set many;
    static Job later;
    static Job minus[2];
    Set set;
    Set odd;
    Time time;
    SOCK one;
    SOCK other;
    SOCK socket;
    SOCK caller;
    DWORD index;
    DWORD on = 1;
    int answer;

    probe_phase("states");
    socket = make(Q114_STREAM);
    line_ready("stream", socket, 0);
    q_closesocket(socket);
    socket = make(Q114_DATAGRAM);
    line_ready("datagram", socket, 0);
    q_closesocket(socket);
    socket = listener(5);
    line_ready("listening", socket, 0);
    caller = make(Q114_STREAM);
    connect_to(caller, Q114_LOCAL, own_port(socket));
    Sleep(200);
    line_ready("somebody_waits", socket, 0);
    close_two(socket, caller);
    if (pair(&one, &other)) {
        line_ready("connected", other, 0);
        q_send(one, "x", 1, 0);
        line_ready("something_there", other, 1000);
        q_closesocket(one);
        Sleep(200);
        line_ready("and_the_end", other, 0);
        q_recv(other, q114_room, 1, 0);
        line_ready("the_end", other, 0);
        q_closesocket(other);
    }
    if (pair(&one, &other)) {
        q_send(other, "x", 1, 0);
        Sleep(200);
        q_closesocket(one);
        Sleep(200);
        line_ready("cut", other, 0);
        q_closesocket(other);
    }
    if (pair(&one, &other)) {
        q_shutdown(other, 1);
        line_ready("shut_send", other, 0);
        q_shutdown(other, 0);
        line_ready("shut_both", other, 0);
        close_two(one, other);
    }
    if (pair(&one, &other)) {
        q_send(one, "u", 1, 1);
        Sleep(200);
        line_ready("urgent", other, 0);
        q_setsockopt(other, Q114_SOL_SOCKET, 0x0100, &on, sizeof(on));
        line_ready("urgent_inline", other, 0);
        close_two(one, other);
    }

    probe_phase("time");
    socket = make(Q114_DATAGRAM);
    bind_to(socket, Q114_LOCAL, 0);
    timed_select("tenth", socket, 0, 100000);
    timed_select("second", socket, 1, 0);
    timed_select("micro_1", socket, 0, 1);
    timed_select("micro_2000000", socket, 0, 2000000);
    for (index = 0; index < 2; index++) {
        minus[index].where = index;
        job_start(&minus[index], index == 0 ? "minus" : "micro_minus", run_select_minus, socket, 0);
        job_line(&minus[index], 2000);
    }
    probe_phase("nothing");
    set.count = 0;
    time.seconds = 0;
    time.micro = 500000;
    arm();
    answer = q_select(0, NULL, NULL, NULL, &time);
    line("sel", "no_sets", answer);
    arm();
    answer = q_select(0, &set, &set, &set, &time);
    line("sel", "empty_sets", answer);

    probe_phase("sets");
    many.count = 0;
    for (index = 0; index < 70; index++) {
        many.sockets[many.count++] = make(Q114_DATAGRAM);
    }
    time.micro = 0;
    arm();
    answer = q_select(0, NULL, &many, NULL, &time);
    begin_line("sel", "seventy", answer);
    probe_u32("n", many.count);
    probe_u32("last", many.sockets[69] != Q114_NONE);
    probe_end();
    set.count = 3;
    set.sockets[0] = many.sockets[5];
    set.sockets[1] = many.sockets[5];
    set.sockets[2] = many.sockets[2];
    arm();
    answer = q_select(0, NULL, &set, NULL, &time);
    begin_line("sel", "one_twice", answer);
    probe_u32("n", set.count);
    probe_u32("order", set.sockets[0] == many.sockets[5]);
    probe_u32("has", (DWORD) q___WSAFDIsSet(many.sockets[2], &set));
    probe_end();
    set_of(&set, many.sockets[0]);
    set_of(&odd, many.sockets[1]);
    odd.count = 2;
    odd.sockets[1] = 0x1235;
    arm();
    answer = q_select(0, &odd, &set, NULL, &time);
    begin_line("sel", "one_is_none", answer);
    probe_u32("n", odd.count);
    probe_u32("w", set.count);
    probe_end();
    for (index = 0; index < 70; index++) {
        q_closesocket(many.sockets[index]);
    }
    probe_phase("for_ever");
    if (pair(&one, &other)) {
        job_start(&later, "send", run_send_x, one, 700);
        set_of(&set, other);
        arm();
        answer = q_select(0, &set, NULL, NULL, NULL);
        line("sel", "until_it_comes", answer);
        job_line(&later, 3000);
        close_two(one, other);
    }
    q_closesocket(socket);
}

/* ---- /hok: the blocking hook --------------------------------------------------- */

static SOCK q114_blocked;
static DWORD q114_hooked;
static DWORD q114_yes;
static DWORD q114_cancel_at;
static int q114_ask_inside;

/* What Winsock answers inside a blocking call, told once. */
static void ask_inside(void)
{
    static const char *const names[] = {"is_blocking", "socket", "send", "closesocket",
                                        "select", "ioctl", "hostname", "cleanup"};
    DWORD on = 1;
    char room[64];
    Time none;
    int answers[8];
    int errors[8];
    int index;

    none.seconds = 0;
    none.micro = 0;
    for (index = 0; index < 8; index++) {
        SetLastError(0);
        switch (index) {
        case 0:
            answers[index] = q_WSAIsBlocking();
            break;
        case 1:
            answers[index] = make(Q114_DATAGRAM) == Q114_NONE ? -1 : 1;
            break;
        case 2:
            answers[index] = q_send(q114_blocked, "x", 1, 0);
            break;
        case 3:
            answers[index] = q_closesocket(q114_blocked);
            break;
        case 4:
            answers[index] = q_select(0, NULL, NULL, NULL, &none);
            break;
        case 5:
            answers[index] = q_ioctlsocket(q114_blocked, (long) Q114_FIONBIO, &on);
            break;
        case 6:
            answers[index] = q_gethostname(room, sizeof(room));
            break;
        default:
            answers[index] = q_WSACleanup();
            break;
        }
        errors[index] = q_WSAGetLastError();
    }
    for (index = 0; index < 8; index++) {
        probe_start("inside");
        probe_str("f", names[index]);
        probe_s32("r", answers[index]);
        probe_u32("e", (DWORD) errors[index]);
        probe_end();
    }
}

static int CALLBACK hook(void)
{
    q114_hooked++;
    if (q114_ask_inside) {
        q114_ask_inside = 0;
        ask_inside();
    }
    if (q114_cancel_at != 0 && q114_hooked == q114_cancel_at) {
        int answer = q_WSACancelBlockingCall();

        probe_start("cancel");
        probe_s32("r", answer);
        probe_end();
    }
    if (q114_yes != 0) {
        q114_yes--;
        return 1;
    }

    return 0;
}

static int run_select_second(Job *job)
{
    Set set;
    Time time;

    set_of(&set, job->socket);
    time.seconds = 1;
    time.micro = 0;

    return q_select(0, &set, NULL, NULL, &time);
}

static DWORD q114_seen;

static LRESULT CALLBACK hok_window(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_USER) {
        q114_seen++;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static void hok_entry(void)
{
    static Job later;
    WNDCLASSA class;
    HWND window;
    MSG message;
    SOCK one;
    SOCK other;
    SOCK third;
    FARPROC first;
    int answer;

    if (!pair(&one, &other)) {
        return;
    }
    probe_phase("default");
    first = q_WSASetBlockingHook((FARPROC) hook);
    probe_start("first");
    probe_u32("some", first != NULL);
    probe_s32("r", first != NULL ? (long) first() : -1);
    probe_end();

    probe_phase("called");
    job_start(&later, "send", run_send_x, one, 1000);
    q114_hooked = 0;
    receive("hooked", other);
    probe_start("hooked");
    /* About how often in a second. */
    probe_u32("some", q114_hooked != 0);
    probe_u32("over_10", q114_hooked > 10);
    probe_u32("over_100", q114_hooked > 100);
    probe_u32("over_1000", q114_hooked > 1000);
    probe_u32("times", q114_hooked);
    probe_end();
    job_line(&later, 3000);
    q114_hooked = 0;
    q_send(one, "there", 5, 0);
    Sleep(200);
    receive("there_already", other);
    probe_start("hooked");
    probe_u32("some", q114_hooked != 0);
    probe_end();
    q114_hooked = 0;
    later.socket = other;
    arm();
    answer = run_select_second(&later);
    line("sel", "hooked", answer);
    probe_start("hooked");
    probe_u32("some", q114_hooked != 0);
    probe_end();

    probe_phase("inside");
    q114_blocked = other;
    q114_ask_inside = 1;
    job_start(&later, "send", run_send_x, one, 500);
    receive("asked_inside", other);
    job_line(&later, 3000);

    probe_phase("cancelled");
    q114_hooked = 0;
    q114_cancel_at = 5;
    receive("cancelled", other);
    probe_start("hooked");
    probe_u32("times", q114_hooked);
    probe_end();
    q114_cancel_at = 0;
    q_send(one, "on", 2, 0);
    receive("after_it", other);
    arm();
    answer = q_WSACancelBlockingCall();
    line("cancel", "outside", answer);
    q_send(one, "there", 5, 0);
    Sleep(200);
    receive("there_after_that", other);
    q114_hooked = 0;
    job_start(&later, "send", run_send_x, one, 500);
    receive("waiting_after_that", other);
    probe_start("hooked");
    probe_u32("times", q114_hooked);
    probe_end();
    job_line(&later, 3000);
    set_waiting(other, 0);
    receive("what_came_since", other);
    set_waiting(other, 1);

    /* A hook that says it has done something is called again at once, before anything else. */
    probe_phase("busy");
    q_send(one, "busy", 4, 0);
    Sleep(200);
    q114_hooked = 0;
    q114_yes = 20;
    receive("nothing_to_wait_for", other);
    job_start(&later, "send", run_send_x, one, 100);
    receive("busy", other);
    probe_start("hooked");
    probe_u32("over_20", q114_hooked > 20);
    probe_u32("left", q114_yes);
    probe_end();
    job_line(&later, 3000);
    q_WSAUnhookBlockingHook();

    probe_phase("other_waits");
    q_WSASetBlockingHook((FARPROC) hook);
    q114_hooked = 0;
    q114_cancel_at = 5;
    third = make(Q114_STREAM);
    arm();
    answer = connect_to(third, Q114_PEER, 84);
    line("con", "cancelled", answer);
    arm();
    answer = connect_to(third, Q114_LOCAL, 0);
    line("con", "after_it", answer);
    q_closesocket(third);
    q114_hooked = 0;
    arm();
    answer = q_gethostbyname("mute.test.example") != NULL;
    line("name", "cancelled", answer);
    probe_start("hooked");
    probe_u32("times", q114_hooked);
    probe_end();
    q114_cancel_at = 0;
    q_WSAUnhookBlockingHook();

    /* Whether a thread that waits still has its window's messages. */
    probe_phase("messages");
    probe_zero(&class, sizeof(class));
    class.lpfnWndProc = hok_window;
    class.hInstance = GetModuleHandleA(NULL);
    class.lpszClassName = "Q114HOK";
    RegisterClassA(&class);
    window = CreateWindowExA(0, "Q114HOK", "", WS_OVERLAPPED, 0, 0, 10, 10, NULL, NULL,
                             class.hInstance, NULL);
    PostMessageA(window, WM_USER, 0, 0);
    job_start(&later, "send", run_send_x, one, 500);
    receive("with_a_window", other);
    probe_start("seen");
    probe_u32("meanwhile", q114_seen);
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
    probe_u32("after", q114_seen);
    probe_end();
    job_line(&later, 3000);
    DestroyWindow(window);
    close_two(one, other);
}

/* ---- /nam: names ------------------------------------------------------------------ */

static void line_host(const char *name, const Host *host)
{
    DWORD aliases = 0;
    DWORD addresses = 0;

    begin_line("host", name, host != NULL);
    if (host != NULL) {
        while (host->aliases[aliases] != NULL) {
            aliases++;
        }
        while (host->addresses[addresses] != NULL) {
            addresses++;
        }
        probe_str("name", host->name);
        probe_u32("a", aliases);
        probe_str("a0", aliases != 0 ? host->aliases[0] : "");
        probe_end();
        probe_start("where");
        probe_str("f", name);
        probe_u32("fam", (DWORD) host->family);
        probe_u32("len", (DWORD) host->length);
        probe_u32("n", addresses);
        probe_hex("ip0", addresses != 0 ? *(const DWORD *) host->addresses[0] : 0);
        probe_hex("ip1", addresses > 1 ? *(const DWORD *) host->addresses[1] : 0);
    }
    probe_end();
}

static void by_name(const char *label, const char *name)
{
    arm();
    line_host(label, q_gethostbyname(name));
}

static void by_address(const char *label, DWORD address, int length, int family)
{
    arm();
    line_host(label, q_gethostbyaddr(&address, length, family));
}

static void line_service(const char *name, const char *protocol)
{
    const Service *service;

    arm();
    service = q_getservbyname(name, protocol);
    begin_line("serv", name, service != NULL);
    if (service != NULL) {
        probe_u32("port", (DWORD) (service->rest[0] << 8 | service->rest[1]));
        probe_str("name", service->name);
        probe_str("proto", *(char *const *) &service->rest[2]);
        probe_str("a0", service->aliases[0] != NULL ? service->aliases[0] : "");
    }
    probe_end();
}

static void line_protocol(const char *name, const Protocol *protocol)
{
    begin_line("prot", name, protocol != NULL);
    if (protocol != NULL) {
        probe_str("name", protocol->name);
        probe_s32("n", protocol->number);
        probe_str("a0", protocol->aliases[0] != NULL ? protocol->aliases[0] : "");
    }
    probe_end();
}

/* A file in C:\WINDOWS that is not there yet; whether it was made. */
static int put_file(const char *name, const char *text)
{
    char path[MAX_PATH];
    HANDLE file;
    DWORD written;

    GetWindowsDirectoryA(path, MAX_PATH - 16);
    lstrcatA(path, "\\");
    lstrcatA(path, name);
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    WriteFile(file, text, (DWORD) lstrlenA(text), &written, NULL);
    CloseHandle(file);

    return 1;
}

static void remove_file(const char *name)
{
    char path[MAX_PATH];

    GetWindowsDirectoryA(path, MAX_PATH - 16);
    lstrcatA(path, "\\");
    lstrcatA(path, name);
    DeleteFileA(path);
}

static void nam_entry(void)
{
    static char long_name[300];
    char own[256];
    DWORD index;
    int answer;

    probe_phase("found");
    by_name("one_address", "printer.test.example");
    by_name("two_addresses", "host.test.example");
    by_name("alias", "www.test.example");
    by_name("in_capitals", "PRINTER.Test.Example");
    by_name("short", "printer");
    by_name("dot_at_the_end", "printer.test.example.");
    by_name("second_server", "silent.test.example");
    by_name("after_a_failure", "broken.test.example");
    probe_phase("not_found");
    by_name("unknown", "nobody.test.example");
    by_name("unknown_for_sure", "gone.test.example");
    by_name("short_unknown", "nobody");
    by_name("no_address", "mail.test.example");
    by_name("empty", "");
    by_name("null", NULL);
    by_name("blank", "printer test");
    for (index = 0; index < sizeof(long_name) - 1; index++) {
        long_name[index] = 'a';
    }
    by_name("long", long_name);
    probe_phase("own");
    by_name("localhost", "localhost");
    by_name("LOCALHOST", "LOCALHOST");
    arm();
    answer = q_gethostname(own, sizeof(own));
    begin_line("mine", "name", answer);
    probe_str("name", answer == 0 ? own : "");
    probe_end();
    by_name("mine", own);
    by_name("mine_short", "user95");
    arm();
    answer = q_gethostname(own, 3);
    line("mine", "size_3", answer);
    arm();
    answer = q_gethostname(own, 19);
    line("mine", "size_without_the_end", answer);
}

/* ---- /nad: digits, addresses, files ------------------------------------------------ */

static void nad_entry(void)
{
    const Host *first;
    const Host *second;

    probe_phase("digits");
    by_name("peer", "10.9.0.1");
    by_name("local", "127.0.0.1");
    by_name("odd", "1.2.3");
    by_name("one", "7");
    by_name("too_many", "1.2.3.4.5");
    probe_phase("addresses");
    by_address("router", Q114_PEER, 4, 2);
    by_address("unknown", Q114_NOBODY, 4, 2);
    by_address("loopback", Q114_LOCAL, 4, 2);
    by_address("own", 0x0F00090AUL, 4, 2);
    by_address("length_3", Q114_PEER, 3, 2);
    by_address("family_6", Q114_PEER, 4, 6);
    probe_phase("memory");
    first = q_gethostbyname("printer.test.example");
    second = q_gethostbyname("host.test.example");
    probe_start("same");
    probe_u32("r", first == second);
    if (second != NULL) {
        probe_s32("name", second->name - (const char *) second);
        probe_s32("aliases", (const char *) second->aliases - (const char *) second);
        probe_s32("list", (const char *) second->addresses - (const char *) second);
        probe_s32("ip0", second->addresses[0] - (const char *) second);
    }
    probe_end();
    probe_phase("hosts");
    if (put_file("HOSTS", "10.1.2.3 listed listed2 # one\r\n10.1.2.4 www.test.example\r\n")) {
        by_name("listed", "listed");
        by_name("listed_alias", "LISTED2");
        by_name("listed_and_served", "www.test.example");
        by_address("listed", 0x0302010AUL, 4, 2);
        by_name("localhost", "localhost");
        remove_file("HOSTS");
    }
    probe_phase("services");
    line_service("http", "tcp");
    line_service("www", "tcp");
    line_service("ftp", "tcp");
    line_service("FTP", "tcp");
    line_service("telnet", NULL);
    line_service("smtp", "udp");
    line_service("domain", "udp");
    line_service("pop3", "tcp");
    line_service("nobody", "tcp");
    arm();
    line("serv", "port_21", q_getservbyport(21 << 8, "tcp") != NULL);
    arm();
    line("serv", "port_9999", q_getservbyport(0x0F27, "tcp") != NULL);
    arm();
    line_protocol("tcp", q_getprotobyname("tcp"));
    arm();
    line_protocol("udp", q_getprotobyname("UDP"));
    arm();
    line_protocol("icmp", q_getprotobyname("icmp"));
    arm();
    line_protocol("seventeen", q_getprotobynumber(17));
    arm();
    line_protocol("two_hundred", q_getprotobynumber(200));
}

static void mut_entry(void)
{
    by_name("no_server_answers", "mute.test.example");
}

/* ---- /soc: kinds of sockets, and how many -------------------------------------------- */

static void soc_entry(void)
{
    static const int asked[][3] = {
        {2, 1, 0},   {2, 1, 6},  {2, 1, 17}, {2, 1, 1},  {2, 1, 99}, {2, 2, 0},  {2, 2, 17},
        {2, 2, 6},   {2, 3, 0},  {2, 3, 1},  {2, 3, 6},  {2, 3, 255}, {2, 4, 0}, {2, 5, 0},
        {2, 0, 0},   {2, 0, 6},  {2, 0, 17}, {2, 99, 0}, {2, -1, 0}, {0, 0, 0},  {0, 1, 0},
        {0, 2, 0},   {0, 1, 6},  {0, 2, 17}, {0, 3, 1},  {6, 1, 0},  {6, 2, 0},  {17, 1, 0},
        {23, 1, 0},  {99, 1, 0}, {-1, 1, 0}, {1, 1, 0},
    };
    static SOCK all[1000];
    SOCK listening;
    DWORD index;
    DWORD count;

    probe_phase("kinds");
    for (index = 0; index < Q114_COUNT_OF(asked); index++) {
        SOCK socket;

        arm();
        socket = q_socket(asked[index][0], asked[index][1], asked[index][2]);
        begin_line("sock", "of", socket == Q114_NONE ? -1 : 1);
        probe_s32("af", asked[index][0]);
        probe_s32("type", asked[index][1]);
        probe_s32("proto", asked[index][2]);
        probe_end();
        if (socket != Q114_NONE) {
            q_closesocket(socket);
        }
    }
    all[0] = make(Q114_STREAM);
    all[1] = make(Q114_STREAM);
    probe_start("number");
    probe_u32("even", (all[0] & 1) == 0);
    probe_u32("by_4", (all[0] & 3) == 0);
    probe_u32("16_bits", all[0] < 0x10000);
    probe_s32("step", (long) (all[1] - all[0]));
    probe_end();
    close_two(all[0], all[1]);
    probe_phase("many");
    for (count = 0; count < Q114_COUNT_OF(all); count++) {
        arm();
        all[count] = make(Q114_STREAM);
        if (all[count] == Q114_NONE) {
            break;
        }
    }
    begin_line("many", "made", (long) count);
    probe_end();
    for (index = 0; index < count; index++) {
        q_closesocket(all[index]);
    }
    /* Twice as many are at the two ends of their connections. */
    listening = listener(5);
    for (count = 0; count + 1 < Q114_COUNT_OF(all); count += 2) {
        int answer;

        all[count] = make(Q114_STREAM);
        all[count + 1] = Q114_NONE;
        arm();
        answer = connect_to(all[count], Q114_LOCAL, own_port(listening));
        if (answer != 0) {
            line("many", "connect", answer);
            q_closesocket(all[count]);
            break;
        }
        arm();
        all[count + 1] = q_accept(listening, NULL, NULL);
        if (all[count + 1] == Q114_NONE) {
            line("many", "accept", -1);
            q_closesocket(all[count]);
            break;
        }
    }
    probe_start("many");
    probe_str("f", "at_the_ends");
    probe_u32("r", count);
    probe_end();
    for (index = 0; index < count; index++) {
        q_closesocket(all[index]);
    }
    q_closesocket(listening);
}

/* ---- /hnd: handles ------------------------------------------------------------------ */

static void kernel_line(const char *name, DWORD answer, DWORD count)
{
    DWORD error = GetLastError();
    DWORD took = GetTickCount() - q114_started;

    probe_start("k32");
    probe_str("f", name);
    probe_hex("r", answer);
    if (error == Q114_MARK) {
        probe_str("e", "keep");
    } else {
        probe_u32("e", error);
    }
    probe_u32("n", count);
    probe_u32("ds", (took + 50) / 100);
    probe_end();
}

static void read_line(const char *name, SOCK socket)
{
    DWORD count = 77;
    BOOL answer;

    arm();
    answer = ReadFile((HANDLE) socket, q114_room, 100, &count, NULL);
    kernel_line(name, (DWORD) answer, count);
}

static void write_line(const char *name, SOCK socket)
{
    DWORD count = 77;
    BOOL answer;

    arm();
    answer = WriteFile((HANDLE) socket, "written", 7, &count, NULL);
    kernel_line(name, (DWORD) answer, count);
}

static void overlapped_line(const char *name, SOCK socket, int writes)
{
    static OVERLAPPED overlapped;
    DWORD count = 77;
    BOOL answer;

    probe_zero(&overlapped, sizeof(overlapped));
    overlapped.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    arm();
    answer = writes ? WriteFile((HANDLE) socket, "over", 4, &count, &overlapped)
                    : ReadFile((HANDLE) socket, q114_room, 100, &count, &overlapped);
    kernel_line(name, (DWORD) answer, count);
    if (answer || GetLastError() == ERROR_IO_PENDING) {
        DWORD waited = WaitForSingleObject(overlapped.hEvent, 2000);

        count = 77;
        arm();
        answer = GetOverlappedResult((HANDLE) socket, &overlapped, &count, FALSE);
        kernel_line(waited == WAIT_OBJECT_0 ? "came" : "never_came", (DWORD) answer, count);
    }
    CloseHandle(overlapped.hEvent);
}

static void hnd_entry(void)
{
    static Job later;
    PROCESS_INFORMATION child;
    char arguments[40];
    HANDLE copy = NULL;
    SOCK one;
    SOCK other;
    DWORD flags = Q114_MARK;
    DWORD value;
    BOOL answer;

    if (!pair(&one, &other)) {
        return;
    }
    probe_phase("kinds");
    arm();
    value = GetFileType((HANDLE) one);
    kernel_line("type", value, 0);
    arm();
    value = SetFilePointer((HANDLE) one, 0, NULL, FILE_BEGIN);
    kernel_line("seek", value, 0);
    arm();
    value = GetFileSize((HANDLE) one, NULL);
    kernel_line("size", value, 0);
    arm();
    answer = FlushFileBuffers((HANDLE) one);
    kernel_line("flush", (DWORD) answer, 0);
    arm();
    value = WaitForSingleObject((HANDLE) one, 0);
    kernel_line("wait", value, 0);
    arm();
    answer = GetHandleInformation((HANDLE) one, &flags);
    kernel_line("information", (DWORD) answer, flags);

    probe_phase("files");
    write_line("write", one);
    Sleep(200);
    read_line("read", other);
    job_start(&later, "send", run_send_x, one, 500);
    read_line("read_waits", other);
    job_line(&later, 3000);
    set_waiting(other, 0);
    read_line("read_no_waiting", other);
    set_waiting(other, 1);
    probe_phase("overlapped");
    q_send(one, "there", 5, 0);
    Sleep(200);
    overlapped_line("read_there", other, 0);
    job_start(&later, "send", run_send_x, one, 500);
    overlapped_line("read_waits", other, 0);
    job_line(&later, 3000);
    overlapped_line("write", one, 1);
    receive("written_so", other);

    probe_phase("copies");
    arm();
    answer = DuplicateHandle(GetCurrentProcess(), (HANDLE) one, GetCurrentProcess(), &copy, 0, TRUE,
                             DUPLICATE_SAME_ACCESS);
    kernel_line("duplicate", (DWORD) answer, 0);
    give("by_the_copy", (SOCK) copy, 4);
    receive("by_the_copy", other);
    arm();
    line("close", "the_first", q_closesocket(one));
    give("by_the_copy_alone", (SOCK) copy, 4);
    set_waiting(other, 0);
    Sleep(200);
    receive("from_the_copy_alone", other);
    receive("no_end_yet", other);
    write_line("write_to_the_copy", (SOCK) copy);

    /* A child that was given the handle, or its parent's at least. */
    probe_phase("child");
    probe_start("inherited");
    probe_u32("spawn", 1);
    probe_end();
    lstrcpyA(arguments, "/kidsock ");
    probe_format_hex(arguments, (DWORD) lstrlenA(arguments), (DWORD) copy);
    if (probe_spawn_self(arguments, &child)) {
        WaitForSingleObject(child.hProcess, 10000);
        GetExitCodeProcess(child.hProcess, &value);
        CloseHandle(child.hThread);
        CloseHandle(child.hProcess);
        probe_start("child");
        probe_hex("code", value);
        probe_end();
    }
    Sleep(200);
    receive("from_the_child", other);
    receive("no_end_with_it", other);
    arm();
    answer = CloseHandle(copy);
    kernel_line("close", (DWORD) answer, 0);
    Sleep(200);
    receive("the_end", other);
    arm();
    answer = CloseHandle((HANDLE) other);
    kernel_line("close_a_socket", (DWORD) answer, 0);
    receive("closed_so", other);
    probe_phase("unconnected");
    one = make(Q114_STREAM);
    read_line("read", one);
    write_line("write", one);
    q_closesocket(one);
    probe_phase("the_end");
    if (pair(&one, &other)) {
        q_send(one, "last", 4, 0);
        q_closesocket(one);
        Sleep(200);
        read_line("last", other);
        read_line("the_end", other);
        read_line("the_end_again", other);
        write_line("after_it", other);
        Sleep(300);
        write_line("after_that", other);
        read_line("after_that", other);
        arm();
        answer = CloseHandle((HANDLE) other);
        kernel_line("close", (DWORD) answer, 0);
        arm();
        answer = CloseHandle((HANDLE) other);
        kernel_line("close_again", (DWORD) answer, 0);
    }
}

/* The child: sends on the handle its parent named, and says by its exit code how that went. */
static void kid_socket(void)
{
    SOCK socket = (SOCK) probe_argument_hex("/kidsock");
    int answer;

    if (!load(0)) {
        ExitProcess(1);
    }
    SetLastError(0);
    answer = q_send(socket, "kid", 3, 0);
    ExitProcess(answer == 3 ? 0x600D : (UINT) q_WSAGetLastError());
}

/* ---- /ext: a program that ends --------------------------------------------------------- */

static void kid_ends(void)
{
    WORD port = (WORD) probe_argument_hex("/kidend");
    int how = (int) probe_argument_hex("/how");
    SOCK socket;

    if (!load(0)) {
        ExitProcess(1);
    }
    socket = make(Q114_STREAM);
    connect_to(socket, Q114_LOCAL, port);
    q_send(socket, "alive", 5, 0);
    if (how == 1) {
        q_WSACleanup();
        Sleep(1500);
    }
    if (how == 2 || how == 4) {
        /* What it sent is there by then; the first of the two has something it never reads. */
        Sleep(1000);
    }
    if (how == 3) {
        TerminateProcess(GetCurrentProcess(), 3);
    }
    ExitProcess(0);
}

static void ext_entry(void)
{
    static const char *const names[] = {"exit", "cleanup", "exit_unread", "terminated",
                                        "exit_later"};
    PROCESS_INFORMATION child;
    char arguments[60];
    DWORD how;

    for (how = 0; how < 5; how++) {
        SOCK listening = listener(1);
        SOCK made;
        DWORD length;

        probe_phase(names[how]);
        lstrcpyA(arguments, "/kidend ");
        length = probe_format_hex(arguments, (DWORD) lstrlenA(arguments), own_port(listening));
        arguments[length] = '\0';
        lstrcatA(arguments, " /how ");
        probe_format_hex(arguments, (DWORD) lstrlenA(arguments), how);
        if (!probe_spawn_self(arguments, &child)) {
            continue;
        }
        made = q_accept(listening, NULL, NULL);
        receive("alive", made);
        if (how == 2) {
            q_send(made, "unread", 6, 0);
        }
        receive("the_end", made);
        give("after_it", made, 4);
        WaitForSingleObject(child.hProcess, 5000);
        CloseHandle(child.hThread);
        CloseHandle(child.hProcess);
        close_two(made, listening);
    }
}

typedef struct Entry
{
    const char *argument;
    const char *id;
    void (*run)(void);
} Entry;

static const Entry q114_entries[] = {
    {"/con", "Q114CON", con_entry}, {"/nbc", "Q114NBC", nbc_entry}, {"/end", "Q114END", end_entry},
    {"/two", "Q114TWO", two_entry}, {"/lst", "Q114LST", lst_entry}, {"/bnd", "Q114BND", bnd_entry},
    {"/dgm", "Q114DGM", dgm_entry}, {"/unr", "Q114UNR", unr_entry}, {"/opt", "Q114OPT", opt_entry},
    {"/ioc", "Q114IOC", ioc_entry}, {"/sel", "Q114SEL", sel_entry}, {"/hok", "Q114HOK", hok_entry},
    {"/nam", "Q114NAM", nam_entry}, {"/nad", "Q114NAD", nad_entry}, {"/hnd", "Q114HND", hnd_entry},
    {"/ext", "Q114EXT", ext_entry}, {"/soc", "Q114SOC", soc_entry}, {"/mut", "Q114MUT", mut_entry},
};

void w95t_entry(void)
{
    DWORD index;

    if (probe_has_argument("/kidsock")) {
        kid_socket();
    }
    if (probe_has_argument("/kidend")) {
        kid_ends();
    }
    for (index = 0; index < Q114_COUNT_OF(q114_entries); index++) {
        if (probe_has_argument(q114_entries[index].argument)) {
            break;
        }
    }
    if (index == Q114_COUNT_OF(q114_entries)) {
        index = 0;
    }
    probe_begin(q114_entries[index].id);
    probe_no_fault_box();
    if (load(1)) {
        q114_entries[index].run();
    }
    probe_finish();
}
