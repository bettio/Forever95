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
 * WSOCK32.DLL on a machine with TCP/IP: what Q114SOCK and Q114ASYN left open.
 * The machine is on the small network of tools/net_peer.py, as theirs: it has
 * the address 10.9.0.15, and its router at 10.9.0.1 sends a datagram to a group
 * when a datagram to its port 8 asks for one.
 *
 *   - Q114OVR (/ovr): ReadFile and WriteFile with an OVERLAPPED, word by word.
 *   - Q114GRP (/grp): groups of machines: joined, heard and left.
 *   - Q114PTS (/pts): a port that is bound and not listened at, SO_DONTLINGER
 *     taken back, and echoes with too little room.
 *   - Q114ASB (/asb): what is posted for a second watch, for datagrams and at a
 *     shutdown.
 *   - Q114ASV (/asv): where the parts of a service with other names lie, and a
 *     request under way at WSACleanup.
 *   - Q114PER (/per): s_perror's texts and where they go.
 *   - Q114ENU (/enu): EnumProtocolsA with a list, WSARecvEx, getnetbyname.
 *   - Q114OVE (/ove): what ends an overlapped call that waits.
 *   - Q114NUL (/nul): calls without a pointer they need, each in a child, which
 *     a fault ends alone.
 *   - /own, by hand: what a program is told while the machine has an address, and
 *     once WINIPCFG has given it back.
 */

#include "PROBE.H"

#define Q114_MARK 0x5A5A5A5AUL
#define Q114_FRESH 0xAAAAAAAAUL
#define Q114_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))
#define Q114_NONE ((SOCK) -1)
#define Q114_MESSAGE (WM_USER + 20)
#define Q114_ANSWER (WM_USER + 40)

#define Q114_STREAM 1
#define Q114_DATAGRAM 2
#define Q114_LOCAL 0x0100007FUL
#define Q114_OWN 0x0F00090AUL
#define Q114_ROUTER 0x0100090AUL
#define Q114_NOBODY 0x6300090AUL
/* 239.1.2.3, one of those any network may use for itself, and 239.1.3.0. */
#define Q114_GROUP 0x030201EFUL
#define Q114_MANY 0x000301EFUL

#define Q114_FIONBIO 0x8004667EUL
#define Q114_SOL_SOCKET 0xFFFF
#define Q114_REUSE 0x0004
#define Q114_LINGER 0x0080
#define Q114_DONTLINGER (~0x0080)

/* IPPROTO_IP's options for groups. */
#define Q114_CARD 2
#define Q114_STEPS 3
#define Q114_LOOP 4
#define Q114_JOIN 5
#define Q114_LEAVE 6

#define Q114_READ 0x01
#define Q114_WRITE 0x02
#define Q114_CONNECT 0x10
#define Q114_CLOSE 0x20
#define Q114_ALL 0x3F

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
    DWORD **addresses;
} Host;

typedef struct Set
{
    UINT count;
    SOCK sockets[64];
} Set;

typedef struct Time
{
    long seconds;
    long micro;
} Time;

/* ICMP.DLL's answer to an echo. */
typedef struct Echo
{
    DWORD address;
    DWORD status;
    DWORD time;
    WORD size;
    WORD reserved;
    void *data;
    BYTE options[8];
} Echo;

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
    X(int, select, (int, void *, void *, void *, const void *))                                    \
    X(Host *, gethostbyname, (const char *))                                                       \
    X(int, gethostname, (char *, int))                                                             \
    X(int, WSAAsyncSelect, (SOCK, HWND, UINT, long))                                               \
    X(HANDLE, WSAAsyncGetHostByName, (HWND, UINT, const char *, char *, int))                      \
    X(HANDLE, WSAAsyncGetServByName, (HWND, UINT, const char *, const char *, char *, int))        \
    X(HANDLE, WSAAsyncGetServByPort, (HWND, UINT, int, const char *, char *, int))                 \
    X(HANDLE, WSAAsyncGetProtoByName, (HWND, UINT, const char *, char *, int))                     \
    X(int, WSARecvEx, (SOCK, void *, int, int *))                                                  \
    X(const char *, getnetbyname, (const char *))                                                  \
    X(int, EnumProtocolsA, (int *, void *, DWORD *))                                               \
    X(int, EnumProtocolsW, (int *, void *, DWORD *))                                               \
    X(int, s_perror, (const char *, int))

#define Q114_DECLARE(type, name, arguments) static type(WINAPI *q_##name) arguments;
Q114_CALLS(Q114_DECLARE)

typedef struct Call
{
    const char *name;
    void *at;
} Call;

#define Q114_ROW(type, name, arguments) {#name, &q_##name},

static const Call q114_calls[] = {Q114_CALLS(Q114_ROW)};

/* One overlapped call. Each has its own for good, so that an answer too late meets no other's. */
typedef struct Pending
{
    OVERLAPPED overlapped;
    char room[64];
} Pending;

typedef enum
{
    EventNone,
    EventReset,
    EventSet
} EventKind;

static DWORD q114_started;
static DWORD q114_error;
static char q114_room[70000];
static HWND q114_window;
static Pending q114_pending[64];
static DWORD q114_pending_count;
/* The sockets a message may be about, by what a line calls each. */
static SOCK q114_known[3];
static const char *const q114_names[3] = {"listener", "caller", "called"};

/* ---- What every entry uses -------------------------------------------- */

static int start(void)
{
    static BYTE data[512];

    return q_WSAStartup(0x0101, data);
}

static DWORD load(void)
{
    HMODULE module = LoadLibraryA("WSOCK32.DLL");
    DWORD missing = 0;
    DWORD index;

    for (index = 0; index < Q114_COUNT_OF(q114_calls); index++) {
        FARPROC found = module != NULL ? GetProcAddress(module, q114_calls[index].name) : NULL;

        *(FARPROC *) q114_calls[index].at = found;
        missing += found == NULL;
    }

    return missing;
}

static void arm(void)
{
    SetLastError(Q114_MARK);
    q114_started = GetTickCount();
}

/* A call's answer, its error and how long it took, in tenths of a second. */
static void begin_line(const char *tag, const char *name, long answer)
{
    DWORD took;

    q114_error = GetLastError();
    took = GetTickCount() - q114_started;
    probe_start(tag);
    probe_str("f", name);
    probe_s32("r", answer);
    if (q114_error == Q114_MARK) {
        probe_str("e", "keep");
    } else {
        probe_u32("e", q114_error);
    }
    probe_u32("ds", (took + 50) / 100);
}

static void line(const char *tag, const char *name, long answer)
{
    begin_line(tag, name, answer);
    probe_end();
}

static void fill(Address *address, DWORD where, WORD port)
{
    probe_zero(address, sizeof(*address));
    address->family = 2;
    address->port = (WORD) (port << 8 | port >> 8);
    address->address = where;
}

static WORD own_port(SOCK socket)
{
    Address address;
    int size = sizeof(address);

    fill(&address, 0, 0);
    q_getsockname(socket, &address, &size);

    return (WORD) (address.port << 8 | address.port >> 8);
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

static SOCK listener(void)
{
    SOCK socket = make(Q114_STREAM);

    bind_to(socket, Q114_LOCAL, 0);
    q_listen(socket, 5);

    return socket;
}

/* A connection of this machine with itself, which sends each byte as it is given. */
static int pair(SOCK *caller, SOCK *called)
{
    SOCK listening = listener();
    long on = 1;

    *caller = make(Q114_STREAM);
    connect_to(*caller, Q114_LOCAL, own_port(listening));
    *called = q_accept(listening, NULL, NULL);
    q_closesocket(listening);
    q_setsockopt(*caller, 6, 1, &on, sizeof(on));
    if (*called == Q114_NONE) {
        line("pair", "failed", -1);
        return 0;
    }
    q_setsockopt(*called, 6, 1, &on, sizeof(on));

    return 1;
}

static void close_two(SOCK one, SOCK other)
{
    q_closesocket(one);
    q_closesocket(other);
}

static void set_waiting(SOCK socket, int waits)
{
    DWORD on = waits ? 0 : 1;

    q_ioctlsocket(socket, (long) Q114_FIONBIO, &on);
}

/* What there is to receive, and its text when it is a short one. */
static void receive_so(const char *name, SOCK socket, int size, int flags)
{
    int answer;

    probe_zero(q114_room, 32);
    arm();
    answer = q_recv(socket, q114_room, size, flags);
    begin_line("recv", name, answer);
    if (answer > 0 && answer <= 20) {
        probe_str("t", q114_room);
    }
    probe_end();
}

static void receive(const char *name, SOCK socket)
{
    receive_so(name, socket, 100, 0);
}

static void give(const char *name, SOCK socket, const char *text)
{
    int answer;

    arm();
    answer = q_send(socket, text, lstrlenA(text), 0);
    line("send", name, answer);
}

/* ---- Calls in threads of their own ------------------------------------ */

/*
 * A call that may never come back, or that comes a while later than another:
 * its answer, error and time are the thread's, told when it is over.
 */
typedef struct Job
{
    const char *name;
    int (*run)(struct Job *job);
    SOCK socket;
    DWORD where;
    WORD port;
    const char *text;
    Pending *pending;
    DWORD delay;
    HANDLE thread;
    int answer;
    DWORD count;
    DWORD error;
    DWORD took;
} Job;

static DWORD WINAPI job_thread(LPVOID argument)
{
    Job *job = (Job *) argument;
    DWORD started;

    Sleep(job->delay);
    started = GetTickCount();
    SetLastError(Q114_MARK);
    job->answer = job->run(job);
    job->error = GetLastError();
    job->took = GetTickCount() - started;

    return 0;
}

static void job_start(Job *job, const char *name, int (*run)(Job *job), SOCK socket, DWORD delay)
{
    DWORD id;

    job->name = name;
    job->run = run;
    job->socket = socket;
    job->delay = delay;
    job->count = 77;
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
        if (job->pending != NULL) {
            probe_u32("n", job->count);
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

static int run_listen(Job *job)
{
    return q_listen(job->socket, 5);
}

static int run_send(Job *job)
{
    return q_send(job->socket, job->text, lstrlenA(job->text), 0);
}

static int run_receive(Job *job)
{
    static char room[100];

    return q_recv(job->socket, room, sizeof(room), 0);
}

static int run_close(Job *job)
{
    return q_closesocket(job->socket);
}

static int run_cleanup(Job *job)
{
    (void) job;

    return q_WSACleanup();
}

/* GetOverlappedResult, waiting or not. */
static int run_result(Job *job)
{
    return GetOverlappedResult((HANDLE) job->socket, &job->pending->overlapped, &job->count,
                               job->where != 0);
}

static int run_read(Job *job)
{
    return ReadFile((HANDLE) job->socket, job->pending->room, 20, &job->count,
                    &job->pending->overlapped);
}

static int run_write(Job *job)
{
    return WriteFile((HANDLE) job->socket, job->text, lstrlenA(job->text), &job->count,
                     &job->pending->overlapped);
}

/* Everything that comes, up to so many bytes: how much it was. */
static int run_drain(Job *job)
{
    static char room[5000];
    DWORD total = 0;
    int answer = 1;

    while (answer > 0 && total < job->where) {
        answer = q_recv(job->socket, room, sizeof(room), 0);
        total += answer > 0 ? answer : 0;
    }

    return (int) total;
}

/* ---- Messages ----------------------------------------------------------- */

static void name_events(DWORD events)
{
    static const char *const names[6] = {"read", "write", "oob", "accept", "connect", "close"};
    char text[40];
    DWORD index;

    text[0] = '\0';
    for (index = 0; index < 6; index++) {
        if (events & (1UL << index)) {
            lstrcatA(text, text[0] != '\0' ? "+" : "");
            lstrcatA(text, names[index]);
        }
    }
    probe_str("ev", text);
}

/* Every message there is within a while of the last one, each a line. */
static void pump(const char *when)
{
    DWORD quiet = GetTickCount();
    DWORD count = 0;
    MSG message;

    while (GetTickCount() - quiet < 400) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == Q114_MESSAGE) {
                DWORD index;

                for (index = 0; index < 3 && q114_known[index] != (SOCK) message.wParam; index++) {
                }
                probe_start("msg");
                probe_str("s", index < 3 ? q114_names[index] : "unknown");
                name_events(LOWORD(message.lParam));
                probe_u32("err", HIWORD(message.lParam));
                probe_end();
                count++;
                quiet = GetTickCount();
            }
            DispatchMessageA(&message);
        }
        Sleep(10);
    }
    probe_start("quiet");
    probe_str("f", when);
    probe_u32("n", count);
    probe_end();
}

/* Watch one of the known sockets, and say what is posted for that. */
static void watch(const char *name, DWORD known, long events)
{
    int answer;

    arm();
    answer = q_WSAAsyncSelect(q114_known[known], q114_window, Q114_MESSAGE, events);
    line("watch", name, answer);
    pump(name);
}

/* The listener, the caller and the called of one connection, none of them watched. */
static void connect_all(void)
{
    q114_known[0] = listener();
    q114_known[1] = make(Q114_STREAM);
    connect_to(q114_known[1], Q114_LOCAL, own_port(q114_known[0]));
    q114_known[2] = q_accept(q114_known[0], NULL, NULL);
}

/* Closes them, and takes what is posted for that, so that the next ones begin with nothing. */
static void close_all(void)
{
    DWORD index;
    MSG message;

    for (index = 0; index < Q114_COUNT_OF(q114_known); index++) {
        if (q114_known[index] != Q114_NONE) {
            q_closesocket(q114_known[index]);
        }
        q114_known[index] = Q114_NONE;
    }
    Sleep(200);
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

/* ---- Overlapped calls --------------------------------------------------- */

static Pending *prepare(EventKind event)
{
    Pending *pending = &q114_pending[q114_pending_count % Q114_COUNT_OF(q114_pending)];

    q114_pending_count++;
    probe_zero(pending, sizeof(*pending));
    pending->overlapped.Internal = Q114_FRESH;
    pending->overlapped.InternalHigh = Q114_FRESH;
    if (event != EventNone) {
        pending->overlapped.hEvent = CreateEventA(NULL, TRUE, event == EventSet, NULL);
    }

    return pending;
}

/*
 * One of the structure's first two words. Windows 95 keeps an address of its own in the first,
 * and in the second too while a datagram is waited for: another one each time.
 */
static void put_word(const char *key, DWORD value)
{
    if (value == Q114_FRESH) {
        probe_str(key, "fresh");
    } else if (value >= 0x80000000UL) {
        probe_str(key, "own");
    } else {
        probe_u32(key, value);
    }
}

/* What a program sees of an overlapped call: its answer, the count, the structure's first two
 * words and whether its event is set. */
static void over_line(const char *tag, const char *name, BOOL answer, DWORD count,
                      const Pending *pending)
{
    DWORD took;
    DWORD first = pending->overlapped.Internal;
    DWORD second = pending->overlapped.InternalHigh;
    HANDLE event = pending->overlapped.hEvent;

    q114_error = GetLastError();
    took = GetTickCount() - q114_started;
    probe_start(tag);
    probe_str("f", name);
    probe_u32("r", (DWORD) answer);
    if (q114_error == Q114_MARK) {
        probe_str("e", "keep");
    } else {
        probe_u32("e", q114_error);
    }
    probe_u32("n", count);
    put_word("i", first);
    put_word("h", second);
    if (event != NULL) {
        probe_u32("ev", WaitForSingleObject(event, 0) == WAIT_OBJECT_0);
    }
    probe_u32("ds", (took + 50) / 100);
    probe_end();
}

static void start_read(const char *name, SOCK socket, Pending *pending, DWORD size)
{
    DWORD count = 77;
    BOOL answer;

    arm();
    answer = ReadFile((HANDLE) socket, pending->room, size, &count, &pending->overlapped);
    over_line("read", name, answer, count, pending);
}

static void start_write(const char *name, SOCK socket, Pending *pending, const char *text,
                        DWORD size)
{
    DWORD count = 77;
    BOOL answer;

    arm();
    answer = WriteFile((HANDLE) socket, text, size, &count, &pending->overlapped);
    over_line("write", name, answer, count, pending);
}

/* What GetOverlappedResult says now, and the text that came; whether the call is over. */
static BOOL result_line(const char *name, SOCK socket, Pending *pending)
{
    DWORD count = 77;
    BOOL answer;

    arm();
    answer = GetOverlappedResult((HANDLE) socket, &pending->overlapped, &count, FALSE);
    over_line("result", name, answer, count, pending);
    if (pending->room[0] != '\0') {
        probe_start("text");
        probe_str("f", name);
        probe_str("t", pending->room);
        probe_end();
    }

    return answer;
}

/* The structure once its event is set, or after two seconds, and then what the call came to. */
static BOOL await(const char *name, SOCK socket, Pending *pending)
{
    BOOL came;

    arm();
    came = WaitForSingleObject(pending->overlapped.hEvent, 2000) == WAIT_OBJECT_0;
    over_line("await", name, came, 0, pending);

    return result_line(name, socket, pending);
}

/* ---- /ovr: overlapped calls, word by word ------------------------------- */

static void ovr_waits(SOCK caller, SOCK called)
{
    Pending *one = prepare(EventReset);

    probe_phase("waits");
    start_read("nothing_there", called, one, 20);
    result_line("too_early", called, one);
    Sleep(300);
    result_line("still", called, one);
    q_send(caller, "hello", 5, 0);
    await("came", called, one);
    result_line("again", called, one);

    probe_phase("at_once");
    q_send(caller, "there", 5, 0);
    Sleep(200);
    one = prepare(EventReset);
    start_read("there_already", called, one, 20);
    await("there_already", called, one);
    q_send(caller, "0123456789", 10, 0);
    Sleep(200);
    one = prepare(EventReset);
    start_read("four_of_ten", called, one, 4);
    await("four_of_ten", called, one);
    receive("the_rest", called);
    one = prepare(EventReset);
    start_read("no_bytes", called, one, 0);
    q_send(caller, "x", 1, 0);
    await("no_bytes", called, one);
    set_waiting(called, 0);
    receive("after_no_bytes", called);
    set_waiting(called, 1);
    one = prepare(EventReset);
    start_write("four_bytes", caller, one, "over", 4);
    if (await("four_bytes", caller, one)) {
        receive("written", called);
    }

    probe_phase("events");
    one = prepare(EventSet);
    start_read("set_before", called, one, 20);
    result_line("set_before_early", called, one);
    q_send(caller, "set", 3, 0);
    Sleep(200);
    result_line("set_before", called, one);
    ResetEvent(one->overlapped.hEvent);
    result_line("reset_since", called, one);
}

/* The structure's words with no call asked of it. */
static void words_line(const char *name, const Pending *pending)
{
    arm();
    over_line("words", name, 0, 0, pending);
}

/* Calls whose structure has no event, which may wait for ever: each in a thread. */
static void ovr_eventless(SOCK caller, SOCK called)
{
    static Job reading;
    static Job writing;
    static Job asking;
    static Job later;
    Pending *one = prepare(EventNone);

    probe_phase("no_event");
    q_send(caller, "there", 5, 0);
    Sleep(200);
    reading.pending = one;
    job_start(&reading, "read_there", run_read, called, 0);
    job_line(&reading, 2000);
    words_line("read_there", one);
    asking.pending = one;
    asking.where = 0;
    job_start(&asking, "result_there", run_result, called, 0);
    job_line(&asking, 2000);
    one = prepare(EventNone);
    reading.pending = one;
    job_start(&reading, "read_waits", run_read, called, 0);
    Sleep(500);
    words_line("read_waits", one);
    q_send(caller, "later", 5, 0);
    job_line(&reading, 2000);
    words_line("read_came", one);
    one = prepare(EventNone);
    writing.pending = one;
    writing.text = "over";
    job_start(&writing, "write", run_write, caller, 0);
    job_line(&writing, 2000);
    words_line("written", one);
    if (writing.answer) {
        receive("written", called);
    }

    probe_phase("asked_to_wait");
    one = prepare(EventReset);
    start_read("asked_to_wait", called, one, 20);
    later.text = "later";
    job_start(&later, "send", run_send, caller, 500);
    asking.pending = one;
    asking.where = 1;
    job_start(&asking, "result_waits", run_result, called, 0);
    job_line(&asking, 3000);
    job_line(&later, 3000);
    words_line("asked_to_wait", one);
}

/* Two reads that wait at once on one socket, what each has once a text came, and what is left. */
static void two_reads(const char *first, const char *second, SOCK caller, SOCK called, DWORD room,
                      const char *text)
{
    Pending *one = prepare(EventReset);
    Pending *two = prepare(EventReset);

    start_read("first", called, one, room);
    start_read("second", called, two, room);
    q_send(caller, text, lstrlenA(text), 0);
    Sleep(300);
    result_line(first, called, one);
    result_line(second, called, two);
    set_waiting(called, 0);
    receive("left", called);
    set_waiting(called, 1);
}

static void ovr_two(SOCK caller, SOCK called)
{
    probe_phase("two");
    two_reads("first_of_three", "second_of_three", caller, called, 3, "abc");
    two_reads("first_of_six", "second_of_six", caller, called, 3, "ghijkl");
    two_reads("first_with_room", "second_with_room", caller, called, 20, "mnopqr");
}

/* A call that waits, and others on the same socket meanwhile. */
static void ovr_beside(SOCK caller, SOCK called)
{
    static Job receiving;
    Pending *one = prepare(EventReset);

    probe_phase("beside");
    set_waiting(called, 0);
    start_read("no_waiting", called, one, 20);
    receive("before_it_comes", called);
    q_send(caller, "mine", 4, 0);
    Sleep(200);
    receive("after_it_came", called);
    await("no_waiting", called, one);
    set_waiting(called, 1);
    one = prepare(EventReset);
    start_read("then_a_receive", called, one, 20);
    job_start(&receiving, "receive", run_receive, called, 0);
    Sleep(200);
    q_send(caller, "one", 3, 0);
    Sleep(300);
    result_line("after_one_send", called, one);
    q_send(caller, "second", 6, 0);
    job_line(&receiving, 2000);
    await("then_a_receive", called, one);

    probe_phase("watched");
    q114_known[2] = called;
    watch("watched", 2, Q114_READ | Q114_CLOSE);
    one = prepare(EventReset);
    start_read("watched", called, one, 20);
    q_send(caller, "seen", 4, 0);
    pump("came");
    result_line("watched", called, one);
    receive("watched", called);
    q_WSAAsyncSelect(called, q114_window, 0, 0);
    set_waiting(called, 1);
    q114_known[2] = Q114_NONE;
}

static void ovr_large(SOCK caller, SOCK called)
{
    static Job drain;
    Pending *one = prepare(EventReset);

    probe_phase("large");
    start_write("sixty_thousand", caller, one, q114_room, 60000);
    Sleep(500);
    result_line("nobody_reads", caller, one);
    drain.where = 60000;
    job_start(&drain, "drain", run_drain, called, 0);
    await("sixty_thousand", caller, one);
    job_line(&drain, 5000);
}

static void ovr_datagrams(void)
{
    SOCK called = make(Q114_DATAGRAM);
    SOCK caller = make(Q114_DATAGRAM);
    SOCK unbound = make(Q114_DATAGRAM);
    Pending *one = prepare(EventReset);

    probe_phase("datagrams");
    start_read("unbound", unbound, one, 20);
    q_closesocket(unbound);
    bind_to(called, Q114_LOCAL, 0);
    connect_to(caller, Q114_LOCAL, own_port(called));
    one = prepare(EventReset);
    start_read("cut", called, one, 4);
    q_send(caller, "0123456789", 10, 0);
    await("cut", called, one);
    q_send(caller, "0123456789", 10, 0);
    Sleep(200);
    one = prepare(EventReset);
    start_read("cut_at_once", called, one, 4);
    await("cut_at_once", called, one);
    one = prepare(EventReset);
    start_read("empty", called, one, 20);
    q_send(caller, "", 0, 0);
    await("empty", called, one);
    q_send(caller, "first", 5, 0);
    q_send(caller, "next", 4, 0);
    Sleep(200);
    one = prepare(EventReset);
    start_read("one_of_two", called, one, 20);
    await("one_of_two", called, one);
    receive("the_other", called);
    one = prepare(EventReset);
    start_write("datagram", caller, one, "sent", 4);
    if (await("datagram", caller, one)) {
        receive("sent", called);
    }
    one = prepare(EventReset);
    start_write("to_nobody", called, one, "sent", 4);
    close_two(caller, called);
}

static void ovr_entry(void)
{
    Pending *one;
    SOCK caller;
    SOCK called;

    if (!pair(&caller, &called)) {
        return;
    }
    ovr_waits(caller, called);
    ovr_eventless(caller, called);
    ovr_two(caller, called);
    ovr_beside(caller, called);
    ovr_large(caller, called);
    close_two(caller, called);
    ovr_datagrams();

    probe_phase("wrong");
    caller = make(Q114_STREAM);
    one = prepare(EventReset);
    start_read("unconnected", caller, one, 20);
    result_line("unconnected", caller, one);
    one = prepare(EventReset);
    start_write("unconnected", caller, one, "over", 4);
    /* Before the close: a handle made after it would have the socket's number. */
    one = prepare(EventReset);
    q_closesocket(caller);
    start_read("closed", caller, one, 20);

    probe_phase("the_end");
    if (pair(&caller, &called)) {
        q_send(caller, "last", 4, 0);
        q_closesocket(caller);
        Sleep(200);
        one = prepare(EventReset);
        start_read("last", called, one, 20);
        await("last", called, one);
        one = prepare(EventReset);
        start_read("the_end", called, one, 20);
        await("the_end", called, one);
        one = prepare(EventReset);
        start_write("after_it", called, one, "over", 4);
        await("after_it", called, one);
        Sleep(300);
        one = prepare(EventReset);
        start_write("after_that", called, one, "over", 4);
        one = prepare(EventReset);
        start_read("after_that", called, one, 20);
        q_closesocket(called);
    }
}

/* ---- /ove: what ends a call that waits ---------------------------------- */

static void cut_at_close(SOCK socket)
{
    DWORD linger = 1;

    q_setsockopt(socket, Q114_SOL_SOCKET, Q114_LINGER, &linger, sizeof(linger));
}

static void ove_own_end(void)
{
    static Job closing;
    Pending *one;
    SOCK caller;
    SOCK called;
    BOOL answer;

    probe_phase("closed");
    if (pair(&caller, &called)) {
        one = prepare(EventReset);
        start_read("closed", called, one, 20);
        job_start(&closing, "close", run_close, called, 0);
        job_line(&closing, 5000);
        await("closed", called, one);
        set_waiting(caller, 0);
        receive("the_other_side", caller);
        q_closesocket(caller);
    }
    if (pair(&caller, &called)) {
        one = prepare(EventReset);
        start_read("handle_closed", called, one, 20);
        arm();
        answer = CloseHandle((HANDLE) called);
        line("close", "handle", answer);
        await("handle_closed", called, one);
        q_closesocket(caller);
    }
    if (pair(&caller, &called)) {
        one = prepare(EventReset);
        start_read("shut", called, one, 20);
        arm();
        line("shut", "receiving", q_shutdown(called, 0));
        await("shut", called, one);
        give("after_the_shutdown", caller, "late");
        Sleep(300);
        result_line("shut_and_sent", called, one);
        close_two(caller, called);
        await("shut_and_closed", called, one);
    }
    if (pair(&caller, &called)) {
        one = prepare(EventReset);
        start_write("write_closed", caller, one, q114_room, 60000);
        job_start(&closing, "close", run_close, caller, 0);
        job_line(&closing, 5000);
        await("write_closed", caller, one);
        closing.where = 70000;
        job_start(&closing, "drain", run_drain, called, 0);
        job_line(&closing, 5000);
        result_line("write_drained", caller, one);
        q_closesocket(called);
    }
}

static void ove_other_end(void)
{
    Pending *one;
    SOCK caller;
    SOCK called;

    probe_phase("other_side");
    if (pair(&caller, &called)) {
        one = prepare(EventReset);
        start_read("it_ends", called, one, 20);
        q_closesocket(caller);
        await("it_ends", called, one);
        q_closesocket(called);
    }
    if (pair(&caller, &called)) {
        one = prepare(EventReset);
        start_read("it_cuts", called, one, 20);
        cut_at_close(caller);
        q_closesocket(caller);
        await("it_cuts", called, one);
        one = prepare(EventReset);
        start_read("after_the_cut", called, one, 20);
        receive("after_the_cut", called);
        q_closesocket(called);
    }
    if (pair(&caller, &called)) {
        one = prepare(EventReset);
        start_write("write_cut", caller, one, q114_room, 60000);
        cut_at_close(called);
        q_closesocket(called);
        await("write_cut", caller, one);
        q_closesocket(caller);
    }
}

static void ove_threads(void)
{
    static Job reading;
    static Job cleaning;
    Pending *one;
    SOCK caller;
    SOCK called;

    probe_phase("thread");
    if (pair(&caller, &called)) {
        one = prepare(EventReset);
        reading.pending = one;
        job_start(&reading, "read", run_read, called, 0);
        job_line(&reading, 3000);
        Sleep(300);
        result_line("thread_gone", called, one);
        give("after_the_thread", caller, "after");
        await("thread_gone", called, one);
        close_two(caller, called);
    }
    probe_phase("cleanup");
    if (pair(&caller, &called)) {
        one = prepare(EventReset);
        start_read("cleanup", called, one, 20);
        job_start(&cleaning, "cleanup", run_cleanup, called, 0);
        job_line(&cleaning, 5000);
        await("cleanup", called, one);
        arm();
        line("start", "again", start());
        one = prepare(EventReset);
        start_read("an_old_one", called, one, 20);
    }
}

/* Start a child that begins a read and ends, and wait until it has. */
static int run_kid(const char *name, DWORD value, DWORD how)
{
    PROCESS_INFORMATION child;
    char arguments[60];
    DWORD length;
    DWORD code = 0;

    lstrcpyA(arguments, "/kidread ");
    length = probe_format_hex(arguments, (DWORD) lstrlenA(arguments), value);
    arguments[length] = '\0';
    lstrcatA(arguments, " /how ");
    probe_format_hex(arguments, (DWORD) lstrlenA(arguments), how);
    if (!probe_spawn_self(arguments, &child)) {
        return 0;
    }
    WaitForSingleObject(child.hProcess, 10000);
    GetExitCodeProcess(child.hProcess, &code);
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    probe_start("child");
    probe_str("f", name);
    probe_u32("code", code);
    probe_end();

    return 1;
}

/* The child: with a connection of its own, or its parent's, a read that waits when it ends. */
static void kid_reads(void)
{
    DWORD value = probe_argument_hex("/kidread");
    Pending *one = prepare(EventReset);
    SOCK socket = (SOCK) value;
    DWORD count = 77;
    DWORD error;
    BOOL answer;

    probe_no_fault_box();
    probe_begin("Q114OVE");
    if (load() != 0 || start() != 0) {
        ExitProcess(1);
    }
    if (probe_argument_hex("/how") == 0) {
        socket = make(Q114_STREAM);
        connect_to(socket, Q114_LOCAL, (WORD) value);
    }
    start_read("in_the_child", socket, one, 20);
    error = q114_error;
    if (probe_argument_hex("/how") != 0) {
        arm();
        answer = ReadFile((HANDLE) socket, q114_room, 20, &count, NULL);
        over_line("read", "without_a_structure", answer, count, one);
        count = 77;
        arm();
        answer = WriteFile((HANDLE) socket, "kid", 3, &count, NULL);
        over_line("write", "without_a_structure", answer, count, one);
    }
    ExitProcess(error == Q114_MARK ? 0 : error);
}

static void ove_children(void)
{
    SOCK caller;
    SOCK called;
    HANDLE copy = NULL;

    probe_phase("child");
    caller = listener();
    if (run_kid("its_own", own_port(caller), 0)) {
        called = q_accept(caller, NULL, NULL);
        set_waiting(called, 0);
        Sleep(300);
        receive("the_child_gone", called);
        q_closesocket(called);
    }
    q_closesocket(caller);
    if (!pair(&caller, &called)) {
        return;
    }
    DuplicateHandle(GetCurrentProcess(), (HANDLE) called, GetCurrentProcess(), &copy, 0, TRUE,
                    DUPLICATE_SAME_ACCESS);
    q_send(caller, "early", 5, 0);
    Sleep(200);
    if (run_kid("its_parents", (DWORD) copy, 1)) {
        set_waiting(called, 0);
        set_waiting(caller, 0);
        receive("from_the_child", caller);
        give("after_the_child", caller, "after");
        Sleep(300);
        receive("after_the_child", called);
        give("once_more", caller, "more");
        Sleep(300);
        receive("once_more", called);
    }
    CloseHandle(copy);
    close_two(caller, called);
}

static void ove_entry(void)
{
    ove_other_end();
    ove_own_end();
    ove_threads();
    ove_children();
}

/* ---- /grp: groups ------------------------------------------------------- */

static const char *const q114_options[] = {"", "", "card", "steps", "loop", "join", "leave"};

/* What each size of an option's value comes to: 0, or the error. */
static void set_sizes(const char *who, SOCK socket, int option)
{
    static const int sizes[] = {1, 2, 3, 4, 7, 8};
    static const char *const keys[] = {"1", "2", "3", "4", "7", "8"};
    DWORD value[2];
    DWORD index;

    value[0] = option == Q114_CARD ? Q114_OWN : option >= Q114_JOIN ? Q114_GROUP : 1;
    value[1] = 0;
    probe_start("set");
    probe_str("s", who);
    probe_str("o", q114_options[option]);
    for (index = 0; index < Q114_COUNT_OF(sizes); index++) {
        SetLastError(Q114_MARK);
        probe_u32(keys[index], q_setsockopt(socket, 0, option, value, sizes[index]) == 0
                                   ? 0
                                   : (DWORD) q_WSAGetLastError());
    }
    probe_end();
}

/* The same for reading it, and what four bytes and eight hold then. */
static void get_sizes(const char *who, SOCK socket, int option)
{
    static const int sizes[] = {1, 2, 4, 8};
    static const char *const keys[] = {"1", "2", "4", "8"};
    DWORD value[2];
    DWORD index;
    int size = 0;

    probe_start("get");
    probe_str("s", who);
    probe_str("o", q114_options[option]);
    for (index = 0; index < Q114_COUNT_OF(sizes); index++) {
        value[0] = Q114_FRESH;
        value[1] = Q114_FRESH;
        size = sizes[index];
        SetLastError(Q114_MARK);
        probe_u32(keys[index], q_getsockopt(socket, 0, option, value, &size) == 0
                                   ? 0
                                   : (DWORD) q_WSAGetLastError());
    }
    probe_s32("n", size);
    probe_hex("v", value[0]);
    probe_hex("w", value[1]);
    probe_end();
}

/* One value set, and what is read then. */
static void set_line(const char *name, SOCK socket, int option, DWORD value)
{
    DWORD now = Q114_FRESH;
    int size = sizeof(now);
    int answer;

    arm();
    answer = q_setsockopt(socket, 0, option, &value, sizeof(value));
    begin_line(q114_options[option], name, answer);
    q_getsockopt(socket, 0, option, &now, &size);
    probe_hex("now", now);
    probe_end();
}

static void group_line(const char *name, SOCK socket, int option, DWORD group, DWORD card)
{
    DWORD wish[2];
    int answer;

    wish[0] = group;
    wish[1] = card;
    arm();
    answer = q_setsockopt(socket, 0, option, wish, sizeof(wish));
    line(q114_options[option], name, answer);
}

/* A datagram socket at a port that others may have too, or at one nobody has. */
static SOCK group_socket(DWORD where, WORD port)
{
    SOCK socket = make(Q114_DATAGRAM);
    DWORD on = 1;

    q_setsockopt(socket, Q114_SOL_SOCKET, Q114_REUSE, &on, sizeof(on));
    if (bind_to(socket, where, port) != 0) {
        arm();
        line("bind", "shared", -1);
    }

    return socket;
}

static void throw_to(const char *name, SOCK socket, DWORD where, WORD port)
{
    Address address;
    int answer;

    fill(&address, where, port);
    arm();
    answer = q_sendto(socket, name, lstrlenA(name), 0, &address, sizeof(address));
    line("throw", name, answer);
}

/* What a socket hears within half a second, and from whom. */
static void heard(const char *name, SOCK socket)
{
    Address from;
    int size = sizeof(from);
    int answer = 0;
    Set set;
    Time time;

    set.count = 1;
    set.sockets[0] = socket;
    time.seconds = 0;
    time.micro = 500000;
    fill(&from, 0, 0);
    probe_zero(q114_room, 32);
    if (q_select(0, &set, NULL, NULL, &time) == 1) {
        answer = q_recvfrom(socket, q114_room, 100, 0, &from, &size);
    }
    probe_start("heard");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_str("t", q114_room);
    probe_str("by", from.address == Q114_OWN      ? "own"
                    : from.address == Q114_LOCAL  ? "local"
                    : from.address == Q114_ROUTER ? "router"
                    : from.address == 0           ? "nobody"
                                                  : "other");
    probe_end();
}

/* Have the router send a text to the group, and wait until it can be there. */
static void ask_router(SOCK socket, const char *text, WORD port)
{
    static char wish[40];
    Address address;

    fill(&address, Q114_ROUTER, 8);
    *(DWORD *) wish = Q114_GROUP;
    wish[4] = (char) (port >> 8);
    wish[5] = (char) port;
    lstrcpyA(wish + 6, text);
    q_sendto(socket, wish, 6 + lstrlenA(text), 0, &address, sizeof(address));
    Sleep(200);
}

static void grp_options(void)
{
    SOCK sockets[3];
    static const char *const names[] = {"stream", "unbound", "bound"};
    DWORD index;
    int option;

    sockets[0] = make(Q114_STREAM);
    sockets[1] = make(Q114_DATAGRAM);
    sockets[2] = group_socket(0, 0);
    probe_phase("sizes");
    for (index = 0; index < 3; index++) {
        for (option = Q114_CARD; option <= Q114_LEAVE; option++) {
            get_sizes(names[index], sockets[index], option);
        }
        for (option = Q114_CARD; option <= Q114_LEAVE; option++) {
            set_sizes(names[index], sockets[index], option);
        }
    }
    probe_phase("values");
    set_line("any", sockets[2], Q114_CARD, 0);
    set_line("own", sockets[2], Q114_CARD, Q114_OWN);
    set_line("local", sockets[2], Q114_CARD, Q114_LOCAL);
    set_line("not_ours", sockets[2], Q114_CARD, Q114_NOBODY);
    set_line("everybody", sockets[2], Q114_CARD, 0xFFFFFFFFUL);
    set_line("any_again", sockets[2], Q114_CARD, 0);
    set_line("0", sockets[2], Q114_STEPS, 0);
    set_line("2", sockets[2], Q114_STEPS, 2);
    set_line("255", sockets[2], Q114_STEPS, 255);
    set_line("256", sockets[2], Q114_STEPS, 256);
    set_line("minus_1", sockets[2], Q114_STEPS, 0xFFFFFFFFUL);
    set_line("0", sockets[2], Q114_LOOP, 0);
    set_line("1", sockets[2], Q114_LOOP, 1);
    for (index = 0; index < 3; index++) {
        q_closesocket(sockets[index]);
    }
}

static void grp_members(void)
{
    SOCK socket = group_socket(0, 0);
    SOCK other = group_socket(0, 0);
    DWORD count;
    int answer = 0;

    probe_phase("members");
    group_line("never_joined", socket, Q114_LEAVE, Q114_GROUP, 0);
    group_line("any_card", socket, Q114_JOIN, Q114_GROUP, 0);
    group_line("twice", socket, Q114_JOIN, Q114_GROUP, 0);
    group_line("twice_own_card", socket, Q114_JOIN, Q114_GROUP, Q114_OWN);
    group_line("another_socket", other, Q114_JOIN, Q114_GROUP, Q114_OWN);
    group_line("joined_by_another", other, Q114_LEAVE, Q114_GROUP, 0);
    group_line("any_card", socket, Q114_LEAVE, Q114_GROUP, 0);
    group_line("left_already", socket, Q114_LEAVE, Q114_GROUP, 0);
    group_line("own_card", socket, Q114_JOIN, Q114_GROUP, Q114_OWN);
    group_line("own_card", socket, Q114_LEAVE, Q114_GROUP, Q114_OWN);
    group_line("local_card", socket, Q114_JOIN, Q114_GROUP, Q114_LOCAL);
    group_line("local_card", socket, Q114_LEAVE, Q114_GROUP, Q114_LOCAL);
    group_line("not_our_card", socket, Q114_JOIN, Q114_GROUP, Q114_NOBODY);
    group_line("no_group", socket, Q114_JOIN, Q114_ROUTER, 0);
    group_line("nowhere", socket, Q114_JOIN, 0, 0);
    group_line("all_machines", socket, Q114_JOIN, 0x010000E0UL, 0);
    group_line("all_machines", socket, Q114_LEAVE, 0x010000E0UL, 0);
    arm();
    for (count = 0; count < 200 && answer == 0; count++) {
        DWORD wish[2];

        wish[0] = Q114_MANY | (count + 1) << 24;
        wish[1] = 0;
        answer = q_setsockopt(socket, 0, Q114_JOIN, wish, sizeof(wish));
    }
    begin_line("many", "one_socket", answer);
    probe_u32("n", answer == 0 ? count : count - 1);
    probe_end();
    group_line("beside_many", other, Q114_JOIN, Q114_MANY | 200UL << 24, 0);
    close_two(socket, other);
}

static void grp_heard(void)
{
    SOCK member = group_socket(0, 0);
    WORD port = own_port(member);
    SOCK second = group_socket(0, port);
    SOCK stranger = group_socket(0, port);
    SOCK sender = make(Q114_DATAGRAM);
    SOCK here;

    probe_phase("heard");
    throw_to("nobody_joined", sender, Q114_GROUP, port);
    heard("member_not_yet", member);
    group_line("member", member, Q114_JOIN, Q114_GROUP, 0);
    group_line("second", second, Q114_JOIN, Q114_GROUP, 0);
    throw_to("to_members", sender, Q114_GROUP, port);
    heard("member", member);
    heard("member_twice", member);
    heard("second", second);
    heard("stranger", stranger);
    throw_to("to_itself", member, Q114_GROUP, port);
    heard("itself", member);
    heard("second", second);
    throw_to("other_group", sender, Q114_MANY | 7UL << 24, port);
    heard("other_group", member);
    group_line("second", second, Q114_LEAVE, Q114_GROUP, 0);
    throw_to("one_has_left", sender, Q114_GROUP, port);
    heard("member", member);
    heard("second_has_left", second);

    probe_phase("from_the_router");
    ask_router(sender, "far", port);
    heard("member", member);
    heard("member_twice", member);
    heard("second_has_left", second);
    heard("stranger", stranger);
    group_line("member", member, Q114_LEAVE, Q114_GROUP, 0);
    ask_router(sender, "far", port);
    heard("member_has_left", member);
    throw_to("all_have_left", sender, Q114_GROUP, port);
    heard("member_has_left", member);

    /* The number of steps and the card a datagram takes show on the cable alone. */
    probe_phase("sent");
    group_line("member", member, Q114_JOIN, Q114_GROUP, 0);
    set_line("0", member, Q114_STEPS, 0);
    throw_to("no_steps", member, Q114_GROUP, port);
    heard("no_steps", member);
    set_line("5", member, Q114_STEPS, 5);
    throw_to("five_steps", member, Q114_GROUP, port);
    heard("five_steps", member);
    set_line("own", member, Q114_CARD, Q114_OWN);
    throw_to("own_card", member, Q114_GROUP, port);
    heard("own_card", member);
    set_line("local", member, Q114_CARD, Q114_LOCAL);
    throw_to("local_card", member, Q114_GROUP, port);
    heard("local_card", member);
    close_two(second, stranger);
    close_two(member, sender);

    probe_phase("places");
    sender = make(Q114_DATAGRAM);
    here = group_socket(Q114_OWN, 0);
    port = own_port(here);
    group_line("at_its_address", here, Q114_JOIN, Q114_GROUP, 0);
    throw_to("to_an_address", sender, Q114_GROUP, port);
    heard("at_its_address", here);
    ask_router(sender, "far", port);
    heard("far_at_its_address", here);
    q_closesocket(here);
    here = group_socket(Q114_LOCAL, 0);
    port = own_port(here);
    group_line("at_127", here, Q114_JOIN, Q114_GROUP, 0);
    throw_to("to_127", sender, Q114_GROUP, port);
    heard("at_127", here);
    q_closesocket(here);
    here = make(Q114_DATAGRAM);
    arm();
    line("bind", "to_the_group", bind_to(here, Q114_GROUP, 0));
    close_two(here, sender);
}

static void grp_entry(void)
{
    grp_options();
    grp_members();
    grp_heard();
}

/* ---- /pts: a port nobody listens at, lingering, echoes -------------------- */

/* How a socket lingers, by both options that say it. */
static void linger_line(const char *name, SOCK socket, int option, DWORD value)
{
    DWORD linger = Q114_FRESH;
    DWORD plain = Q114_FRESH;
    int size = sizeof(linger);
    int answer = 0;

    arm();
    if (option != 0) {
        answer = q_setsockopt(socket, Q114_SOL_SOCKET, option, &value, sizeof(value));
    }
    begin_line("linger", name, answer);
    q_getsockopt(socket, Q114_SOL_SOCKET, Q114_LINGER, &linger, &size);
    size = sizeof(plain);
    q_getsockopt(socket, Q114_SOL_SOCKET, Q114_DONTLINGER, &plain, &size);
    probe_hex("linger", linger);
    probe_hex("dont", plain);
    probe_end();
}

typedef HANDLE(WINAPI *IcmpCreate)(void);
typedef BOOL(WINAPI *IcmpClose)(HANDLE);
typedef DWORD(WINAPI *IcmpEcho)(HANDLE, DWORD, void *, WORD, void *, void *, DWORD, DWORD);

static IcmpEcho q114_echo;

static void echo_line(const char *name, HANDLE handle, WORD size, const BYTE *options, DWORD room)
{
    const Echo *answer = (const Echo *) q114_room;
    static BYTE given[8];
    DWORD count;

    probe_zero(q114_room, 256);
    probe_zero(given, sizeof(given));
    if (options != NULL) {
        given[0] = *options;
    }
    arm();
    count = q114_echo(handle, Q114_ROUTER, "echo of some bytes, fifty of them, as they are cut",
                      size, options != NULL ? given : NULL, q114_room, room, 1000);
    begin_line("echo", name, (long) count);
    probe_u32("status", answer->status);
    if (count != 0) {
        probe_u32("size", answer->size);
        probe_s32("at", (const char *) answer->data - q114_room);
        probe_str("t", q114_room + 28);
    }
    probe_end();
}

static void pts_echoes(void)
{
    static const DWORD rooms[] = {27, 28, 36, 59, 60, 68};
    static const char *const names[] = {"27", "28", "36", "59", "60", "68"};
    static const BYTE none = 0;
    HMODULE module = LoadLibraryA("ICMP.DLL");
    IcmpCreate create = (IcmpCreate) GetProcAddress(module, "IcmpCreateFile");
    IcmpClose close = (IcmpClose) GetProcAddress(module, "IcmpCloseHandle");
    HANDLE handle;
    DWORD index;

    q114_echo = (IcmpEcho) GetProcAddress(module, "IcmpSendEcho");
    if (create == NULL || close == NULL || q114_echo == NULL) {
        return;
    }
    probe_phase("echoes");
    handle = create();
    for (index = 0; index < Q114_COUNT_OF(rooms); index++) {
        echo_line(names[index], handle, 32, NULL, rooms[index]);
    }
    /* Told apart by their sizes on the cable, where the steps they may go are seen. */
    echo_line("no_options", handle, 33, NULL, 256);
    echo_line("no_steps", handle, 34, &none, 256);
    close(handle);
}

static void pts_entry(void)
{
    static Job slow[4];
    static const char *const names[4] = {"bound", "bound_everywhere", "connected", "listens_later"};
    static Job listening;
    SOCK held[4];
    SOCK called;
    SOCK socket;
    DWORD index;

    /* Each may take as long as a port that never answers, so all are asked at once. */
    held[0] = make(Q114_STREAM);
    bind_to(held[0], Q114_LOCAL, 0);
    held[1] = make(Q114_STREAM);
    bind_to(held[1], 0, 0);
    pair(&held[2], &called);
    held[3] = make(Q114_STREAM);
    bind_to(held[3], Q114_LOCAL, 0);
    for (index = 0; index < 4; index++) {
        slow[index].where = index == 1 ? Q114_OWN : Q114_LOCAL;
        slow[index].port = own_port(held[index]);
        job_start(&slow[index], names[index], run_connect, make(Q114_STREAM), 0);
    }
    job_start(&listening, "listen", run_listen, held[3], 700);

    probe_phase("lingering");
    socket = make(Q114_STREAM);
    linger_line("fresh", socket, 0, 0);
    linger_line("on_5", socket, Q114_LINGER, 0x00050001UL);
    linger_line("dont_0", socket, Q114_DONTLINGER, 0);
    linger_line("dont_1", socket, Q114_DONTLINGER, 1);
    linger_line("dont_0_again", socket, Q114_DONTLINGER, 0);
    linger_line("off", socket, Q114_LINGER, 0);
    linger_line("dont_0_when_off", socket, Q114_DONTLINGER, 0);
    q_closesocket(socket);
    pts_echoes();

    probe_phase("ports");
    job_line(&listening, 3000);
    for (index = 0; index < 4; index++) {
        job_line(&slow[index], 52000);
    }
}

/* ---- /asb: messages for a second watch, datagrams and shutdowns ----------- */

static void asb_shutdown(const char *name, int how)
{
    int answer;

    probe_phase(name);
    connect_all();
    watch("caller", 1, Q114_ALL);
    watch("called", 2, Q114_ALL);
    arm();
    answer = q_shutdown(q114_known[1], how);
    line("shut", name, answer);
    pump("shut");
    give("to_it", q114_known[2], "late");
    pump("sent_to_it");
    receive("shut", q114_known[1]);
    give("from_it", q114_known[1], "back");
    pump("sent_from_it");
    arm();
    answer = q_closesocket(q114_known[1]);
    line("close", "caller", answer);
    pump("closed");
    q114_known[1] = Q114_NONE;
    close_all();
}

static void asb_entry(void)
{
    int answer;

    probe_phase("caller");
    connect_all();
    watch("first", 1, Q114_ALL);
    watch("second", 1, Q114_ALL);
    watch("without_connect", 1, Q114_READ | Q114_WRITE | Q114_CLOSE);
    watch("connect_alone", 1, Q114_CONNECT);
    give("to_the_caller", q114_known[2], "x");
    pump("connect_alone");
    watch("something_there", 1, Q114_ALL);
    receive("caller", q114_known[1]);
    pump("taken");
    probe_phase("called");
    watch("first", 2, Q114_ALL);
    watch("second", 2, Q114_ALL);
    close_all();

    probe_phase("before_it_connects");
    q114_known[0] = listener();
    q114_known[1] = make(Q114_STREAM);
    watch("unconnected", 1, Q114_ALL);
    arm();
    answer = connect_to(q114_known[1], Q114_LOCAL, own_port(q114_known[0]));
    line("connect", "watched", answer);
    pump("connected");
    watch("second", 1, Q114_ALL);
    close_all();

    probe_phase("datagrams");
    q114_known[1] = make(Q114_DATAGRAM);
    watch("unbound", 1, Q114_ALL);
    arm();
    answer = bind_to(q114_known[1], Q114_LOCAL, 0);
    line("bind", "datagram", answer);
    pump("bound");
    q114_known[2] = make(Q114_DATAGRAM);
    bind_to(q114_known[2], Q114_LOCAL, 0);
    connect_to(q114_known[2], Q114_LOCAL, own_port(q114_known[1]));
    give("one", q114_known[2], "one");
    pump("one_came");
    give("two", q114_known[2], "two");
    pump("two_came");
    receive("one", q114_known[1]);
    pump("one_taken");
    receive("two", q114_known[1]);
    pump("two_taken");
    receive("none", q114_known[1]);
    arm();
    answer = connect_to(q114_known[1], Q114_LOCAL, own_port(q114_known[2]));
    line("connect", "datagram", answer);
    pump("connected");
    give("back", q114_known[1], "back");
    pump("sent");
    watch("second", 1, Q114_ALL);
    close_all();

    asb_shutdown("receiving", 0);
    asb_shutdown("sending", 1);
    asb_shutdown("both", 2);
}

/* ---- /asv: where a service's parts lie, and a request after WSACleanup ----- */

/* An answer's parts, by their places in the room: the name, the list, its names, the protocol. */
static void parts_line(const char *name, const char *room, int is_service)
{
    static const char *const keys[] = {"a0", "a1", "a2"};
    const char *const *words = (const char *const *) room;
    const char *const *list = (const char *const *) words[1];
    DWORD index;

    probe_start("parts");
    probe_str("f", name);
    probe_str("name", words[0]);
    probe_s32("at", words[0] - room);
    probe_s32("list", (const char *) list - room);
    for (index = 0; index < 3 && list[index] != NULL; index++) {
        probe_str(keys[index], list[index]);
        probe_s32("at", list[index] - room);
    }
    probe_u32("num", *(const WORD *) (room + 8));
    if (is_service) {
        const char *protocol = *(const char *const *) (room + 10);

        probe_str("p", protocol);
        probe_s32("at", protocol - room);
    }
    probe_end();
}

/* The message that ends a request, or none within a time. */
static int await_answer(const char *name, HANDLE request, DWORD patience)
{
    DWORD started = GetTickCount();
    MSG message;

    line("ask", name, request != NULL);
    while (request != NULL && GetTickCount() - started < patience) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
            if (message.message != Q114_ANSWER) {
                continue;
            }
            probe_start("told");
            probe_str("f", name);
            probe_u32("same", (HANDLE) message.wParam == request);
            probe_u32("err", HIWORD(message.lParam));
            probe_u32("len", LOWORD(message.lParam));
            probe_u32("ds", (GetTickCount() - started + 50) / 100);
            probe_end();
            return HIWORD(message.lParam) == 0;
        }
        Sleep(10);
    }
    probe_start("told");
    probe_str("f", name);
    probe_str("err", "never");
    probe_end();

    return 0;
}

static void ask_service(const char *line_name, const char *name, const char *protocol, int size)
{
    static char room[256];
    HANDLE request;

    probe_zero(room, sizeof(room));
    arm();
    request = name != NULL
                  ? q_WSAAsyncGetServByName(q114_window, Q114_ANSWER, name, protocol, room, size)
                  : q_WSAAsyncGetServByPort(q114_window, Q114_ANSWER, 9 << 8, protocol, room, size);
    if (await_answer(line_name, request, 5000)) {
        parts_line(line_name, room, 1);
    }
}

static void ask_protocol(const char *line_name, const char *name, int size)
{
    static char room[256];
    HANDLE request;

    probe_zero(room, sizeof(room));
    arm();
    request = q_WSAAsyncGetProtoByName(q114_window, Q114_ANSWER, name, room, size);
    if (await_answer(line_name, request, 5000)) {
        parts_line(line_name, room, 0);
    }
}

static void asv_entry(void)
{
    static char room[1024];
    HANDLE request;
    int answer;

    probe_phase("services");
    ask_service("by_name", "discard", "tcp", 256);
    ask_service("by_other_name", "sink", "tcp", 256);
    ask_service("by_port", NULL, "tcp", 256);
    ask_service("no_protocol", "discard", NULL, 256);
    ask_service("no_other_names", "ftp", "tcp", 256);
    ask_service("unknown", "no-such-service", "tcp", 256);
    ask_service("small_room", "discard", "tcp", 20);
    ask_service("no_room", "discard", "tcp", 0);
    probe_phase("protocols");
    ask_protocol("tcp", "tcp", 256);
    ask_protocol("icmp", "icmp", 256);
    ask_protocol("by_other_name", "UDP", 256);
    ask_protocol("unknown", "no-such-one", 256);
    ask_protocol("small_room", "tcp", 20);

    /* The second name server alone knows this name, so that the answer takes some seconds. */
    probe_phase("cleanup");
    arm();
    request = q_WSAAsyncGetHostByName(q114_window, Q114_ANSWER, "silent.test.example", room, 1024);
    Sleep(500);
    line("cleanup", "under_way", q_WSACleanup());
    await_answer("after_cleanup", request, 9000);
    arm();
    answer = start();
    line("start", "again", answer);
    arm();
    request = q_WSAAsyncGetHostByName(q114_window, Q114_ANSWER, "silent.test.example", room, 1024);
    await_answer("without_cleanup", request, 9000);
}

/* ---- /per: s_perror -------------------------------------------------------- */

static const DWORD q114_standard[2] = {STD_OUTPUT_HANDLE, STD_ERROR_HANDLE};
static char q114_said[2][128];
static DWORD q114_said_size[2];

static HANDLE scratch_file(const char *name)
{
    char path[MAX_PATH];

    GetTempPathA(MAX_PATH - 16, path);
    lstrcatA(path, name);

    return CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, NULL);
}

/* What a file holds, as text in pieces a line can show. */
static void pieces_line(const char *tag, const char *key, const char *text, DWORD size)
{
    static const char *const keys[] = {"a", "b", "c"};
    char piece[25];
    DWORD index;
    DWORD used;

    probe_start(tag);
    probe_str("f", key);
    probe_u32("size", size);
    for (index = 0; index < 3 && index * 24 < size; index++) {
        for (used = 0; used < 24 && index * 24 + used < size; used++) {
            piece[used] = text[index * 24 + used];
        }
        piece[used] = '\0';
        probe_str(keys[index], piece);
    }
    probe_end();
}

/* What s_perror writes, with a file for standard output and one for standard error. */
static void perror_words(HANDLE files[2], const char *text, int number)
{
    HANDLE before[2];
    DWORD index;

    for (index = 0; index < 2; index++) {
        SetFilePointer(files[index], 0, NULL, FILE_BEGIN);
        SetEndOfFile(files[index]);
        before[index] = GetStdHandle(q114_standard[index]);
        SetStdHandle(q114_standard[index], files[index]);
    }
    q_s_perror(text, number);
    for (index = 0; index < 2; index++) {
        SetStdHandle(q114_standard[index], before[index]);
        SetFilePointer(files[index], 0, NULL, FILE_BEGIN);
        q114_said_size[index] = 0;
        ReadFile(files[index], q114_said[index], sizeof(q114_said[index]) - 1,
                 &q114_said_size[index], NULL);
        q114_said[index][q114_said_size[index]] = '\0';
    }
}

static void perror_lines(const char *name)
{
    static const char *const tags[2] = {"out", "err"};
    DWORD index;

    for (index = 0; index < 2; index++) {
        if (q114_said_size[index] != 0) {
            pieces_line(tags[index], name, q114_said[index], q114_said_size[index]);
        }
    }
}

/* Every number from one to another: those it has no words for as one line a row of them. */
static void perror_range(HANDLE files[2], DWORD from, DWORD to)
{
    static char unknown[128];
    char name[16];
    DWORD number;
    DWORD first = from;

    perror_words(files, "x", -1);
    lstrcpyA(unknown, q114_said[1]);
    for (number = from; number <= to + 1; number++) {
        int known = number > to;

        if (!known) {
            perror_words(files, "x", (int) number);
            known = lstrcmpA(q114_said[1], unknown) != 0;
        }
        if (known && first < number) {
            probe_start("unknown");
            probe_u32("from", first);
            probe_u32("to", number - 1);
            probe_end();
        }
        if (known) {
            first = number + 1;
        }
        if (known && number <= to) {
            wsprintfA(name, "%lu", number);
            perror_lines(name);
        }
    }
}

static void per_entry(void)
{
    HANDLE files[2];

    files[0] = scratch_file("Q114OUT.TMP");
    files[1] = scratch_file("Q114ERR.TMP");
    probe_phase("numbers");
    perror_words(files, "x", -1);
    perror_lines("minus_1");
    perror_range(files, 0, 60);
    perror_range(files, 9999, 10120);
    perror_range(files, 10999, 11020);
    probe_phase("others");
    perror_words(files, "x", 10035);
    probe_start("bytes");
    probe_hex("last", *(const DWORD *) (q114_said[1] + q114_said_size[1] - 4));
    probe_end();
    SetLastError(10035);
    perror_words(files, "x", 10054);
    perror_lines("last_error");
    perror_words(files, "", 10054);
    perror_lines("empty_text");
    perror_words(files, "a text of some length for it", 10054);
    perror_lines("long_text");
    perror_words(files, "50%s", 10054);
    perror_lines("percent");
    CloseHandle(files[0]);
    CloseHandle(files[1]);
}

/* ---- /enu: protocols, WSARecvEx, networks ----------------------------------- */

static void enum_line(const char *name, int *list, DWORD room)
{
    static const char *const keys[3][2] = {{"p0", "at0"}, {"p1", "at1"}, {"p2", "at2"}};
    DWORD size = room;
    int answer;
    int index;

    probe_zero(q114_room, 256);
    arm();
    answer = q_EnumProtocolsA(list, q114_room, &size);
    begin_line("enum", name, answer);
    probe_u32("size", size);
    for (index = 0; index < answer && index < 3; index++) {
        const DWORD *info = (const DWORD *) (q114_room + index * 32);

        probe_u32(keys[index][0], info[5]);
        probe_s32(keys[index][1], (const char *) info[7] - q114_room);
    }
    probe_end();
}

static void recvex_line(const char *name, SOCK socket, int size, int flags)
{
    int answer;

    probe_zero(q114_room, 32);
    arm();
    answer = q_WSARecvEx(socket, q114_room, size, &flags);
    begin_line("recvex", name, answer);
    probe_hex("flags", (DWORD) flags);
    probe_str("t", q114_room);
    probe_end();
}

/* A network's whole entry, wherever its parts are. */
static void net_line(const char *name, const char *wanted)
{
    const char *entry;
    const char *const *list;

    arm();
    entry = q_getnetbyname(wanted);
    begin_line("net", name, entry != NULL);
    if (entry != NULL) {
        list = *(const char *const *const *) (entry + 4);
        probe_str("n", *(const char *const *) entry);
        probe_str("a0", list == NULL ? "no list" : list[0] == NULL ? "none" : list[0]);
        probe_str("a1", list == NULL || list[0] == NULL || list[1] == NULL ? "none" : list[1]);
        probe_u32("at8", *(const WORD *) (entry + 8));
        probe_hex("at10", *(const DWORD *) (entry + 10));
        probe_hex("at12", *(const DWORD *) (entry + 12));
    }
    probe_end();
}

/* The file NETWORKS as it is with a line more, and as it was again. */
static void networks_file(int with_line)
{
    static const char line_more[] =
        "\r\nprobenet 10.9.8 onename Twoname # a network of the probe\r\n";
    static char kept[2048];
    static DWORD kept_size;
    char path[MAX_PATH];
    HANDLE file;
    DWORD done;

    GetWindowsDirectoryA(path, MAX_PATH - 16);
    lstrcatA(path, "\\NETWORKS");
    if (with_line) {
        kept_size = 0;
        file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            ReadFile(file, kept, sizeof(kept), &kept_size, NULL);
            CloseHandle(file);
        }
    }
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    WriteFile(file, kept, kept_size, &done, NULL);
    if (with_line) {
        WriteFile(file, line_more, sizeof(line_more) - 1, &done, NULL);
    }
    CloseHandle(file);
    if (kept_size == 0 && !with_line) {
        DeleteFileA(path);
    }
}

static void enu_entry(void)
{
    static int tcp[] = {6, 0};
    static int both[] = {17, 6, 0};
    static int unknown[] = {99, 0};
    static int mixed[] = {99, 17, 0};
    static int none[] = {0};
    static const char ten[] = "0123456789";
    SOCK caller;
    SOCK called;
    DWORD size;
    int answer;

    probe_phase("protocols");
    enum_line("not_started", NULL, 256);
    arm();
    answer = start();
    line("start", "first", answer);
    enum_line("all", NULL, 256);
    enum_line("all_exact", NULL, 78);
    enum_line("all_one_less", NULL, 77);
    enum_line("tcp", tcp, 256);
    enum_line("tcp_no_room", tcp, 0);
    enum_line("udp_tcp", both, 256);
    enum_line("unknown", unknown, 256);
    enum_line("unknown_udp", mixed, 256);
    enum_line("empty_list", none, 256);
    size = 256;
    arm();
    answer = q_EnumProtocolsW(NULL, q114_room, &size);
    begin_line("enumw", "all", answer);
    probe_u32("size", size);
    probe_end();

    probe_phase("recvex");
    if (pair(&caller, &called)) {
        q_send(caller, ten, 10, 0);
        Sleep(200);
        recvex_line("stream_peek", called, 4, 2);
        recvex_line("stream", called, 4, 0);
        recvex_line("stream_rest", called, 20, 0);
        q_send(caller, ten, 10, 0);
        Sleep(200);
        recvex_line("stream_partial", called, 20, 0x8000);
        close_two(caller, called);
    }
    called = make(Q114_DATAGRAM);
    bind_to(called, Q114_LOCAL, 0);
    caller = make(Q114_DATAGRAM);
    connect_to(caller, Q114_LOCAL, own_port(called));
    q_send(caller, ten, 10, 0);
    Sleep(200);
    recvex_line("datagram_peek", called, 20, 2);
    recvex_line("datagram_peek_cut", called, 4, 2);
    recvex_line("datagram_partial", called, 20, 0x8000);
    close_two(caller, called);

    probe_phase("networks");
    net_line("loopback", "loopback");
    net_line("capitals", "LOOPBACK");
    networks_file(1);
    net_line("with_others", "probenet");
    net_line("by_another", "onename");
    net_line("by_the_last", "twoname");
    networks_file(0);
    net_line("gone_again", "probenet");
}

/* ---- /nul: without a pointer ------------------------------------------------- */

/* What the next call finds on the stack where it sets nothing itself. */
static void fill_stack(DWORD value)
{
    volatile DWORD words[200];
    DWORD index;

    for (index = 0; index < Q114_COUNT_OF(words); index++) {
        words[index] = value;
    }
}

/* The child: one call, whose answer and error are its exit code. */
static void kid_null(void)
{
    DWORD which = probe_argument_hex("/kidnull");
    Pending *one = prepare(EventReset);
    SOCK caller = Q114_NONE;
    SOCK called = Q114_NONE;
    HANDLE files[2];
    int answer = 0;

    probe_no_fault_box();
    probe_begin("Q114NUL");
    if (load() != 0 || start() != 0 || !pair(&caller, &called)) {
        ExitProcess(1);
    }
    q_send(caller, "0123456789", 10, 0);
    Sleep(200);
    if (which == 1) {
        files[0] = scratch_file("Q114OUT.TMP");
        files[1] = scratch_file("Q114ERR.TMP");
        perror_words(files, NULL, 10054);
        perror_lines("no_text");
    }
    SetLastError(0);
    if (which == 0 || which == 4) {
        fill_stack(which == 0 ? 0 : 0x8000);
        answer = q_WSARecvEx(called, q114_room, 4, NULL);
    } else if (which == 2) {
        answer = ReadFile((HANDLE) called, one->room, 20, NULL, &one->overlapped);
    } else if (which == 3) {
        answer = ReadFile((HANDLE) called, one->room, 20, NULL, NULL);
    }
    ExitProcess(0x60000000UL | ((DWORD) answer & 0xFF) << 16 | (GetLastError() & 0xFFFF));
}

static void nul_entry(void)
{
    static const char *const names[] = {"recvex_no_flags", "perror_no_text", "overlapped_no_count",
                                        "read_no_count", "recvex_other_stack"};
    PROCESS_INFORMATION child;
    char arguments[40];
    DWORD which;
    DWORD code;

    for (which = 0; which < Q114_COUNT_OF(names); which++) {
        code = Q114_MARK;
        lstrcpyA(arguments, "/kidnull ");
        probe_format_hex(arguments, (DWORD) lstrlenA(arguments), which);
        if (probe_spawn_self(arguments, &child)) {
            WaitForSingleObject(child.hProcess, 10000);
            GetExitCodeProcess(child.hProcess, &code);
            CloseHandle(child.hThread);
            CloseHandle(child.hProcess);
        }
        probe_start("child");
        probe_str("f", names[which]);
        probe_hex("code", code);
        probe_end();
    }
}

/* ---- /own, by hand: with an address and without one ----------------------- */

/* A name's addresses, or its error. */
static void name_line(const char *name, const char *wanted)
{
    static const char *const keys[3] = {"a0", "a1", "a2"};
    const Host *host;
    DWORD index;

    arm();
    host = q_gethostbyname(wanted);
    begin_line("name", name, host != NULL);
    if (host != NULL) {
        probe_str("n", host->name);
        for (index = 0; index < 3 && host->addresses[index] != NULL; index++) {
            probe_hex(keys[index], *host->addresses[index]);
        }
    }
    probe_end();
}

static void own_entry(void)
{
    static Job calling;
    static char name[64];
    HMODULE module = LoadLibraryA("ICMP.DLL");
    IcmpCreate create = (IcmpCreate) GetProcAddress(module, "IcmpCreateFile");
    Address address;
    int size = sizeof(address);
    DWORD on = 1;
    SOCK socket = make(Q114_DATAGRAM);
    SOCK caller;
    SOCK called;
    int answer;

    calling.where = Q114_ROUTER;
    calling.port = 7;
    job_start(&calling, "connect", run_connect, make(Q114_STREAM), 0);
    arm();
    answer = q_gethostname(name, sizeof(name));
    begin_line("own", "name", answer);
    probe_str("n", name);
    probe_end();
    name_line("own", name);
    name_line("another", "host.test.example");
    throw_to("to_router", socket, Q114_ROUTER, 7);
    heard("from_router", socket);
    q_setsockopt(socket, Q114_SOL_SOCKET, 0x0020, &on, sizeof(on));
    throw_to("to_everybody", socket, 0xFFFFFFFFUL, 7);
    throw_to("to_a_group", socket, Q114_GROUP, 7);
    group_line("any_card", socket, Q114_JOIN, Q114_GROUP, 0);
    fill(&address, 0, 0);
    arm();
    answer = connect_to(socket, Q114_ROUTER, 7);
    begin_line("connect", "datagram", answer);
    q_getsockname(socket, &address, &size);
    probe_hex("own", address.address);
    probe_end();
    q_closesocket(socket);
    if (pair(&caller, &called)) {
        give("to_itself", caller, "here");
        receive("from_itself", called);
        close_two(caller, called);
    }
    q114_echo = (IcmpEcho) GetProcAddress(module, "IcmpSendEcho");
    if (create != NULL && q114_echo != NULL) {
        echo_line("router", create(), 32, NULL, 256);
    }
    job_line(&calling, 110000);
}

typedef struct Entry
{
    const char *argument;
    const char *id;
    void (*run)(void);
} Entry;

static const Entry q114_entries[] = {
    {"/ovr", "Q114OVR", ovr_entry}, {"/grp", "Q114GRP", grp_entry}, {"/pts", "Q114PTS", pts_entry},
    {"/asb", "Q114ASB", asb_entry}, {"/asv", "Q114ASV", asv_entry}, {"/per", "Q114PER", per_entry},
    {"/enu", "Q114ENU", enu_entry}, {"/ove", "Q114OVE", ove_entry}, {"/nul", "Q114NUL", nul_entry},
    {"/own", "Q114OWN", own_entry},
};

void w95t_entry(void)
{
    DWORD index;
    DWORD missing;

    if (probe_has_argument("/kidread")) {
        kid_reads();
    }
    if (probe_has_argument("/kidnull")) {
        kid_null();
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
    missing = load();
    probe_start("dll");
    probe_u32("missing", missing);
    probe_end();
    if (missing == 0 && (q114_entries[index].run == enu_entry || start() == 0)) {
        q114_known[0] = q114_known[1] = q114_known[2] = Q114_NONE;
        q114_window = CreateWindowExA(0, "STATIC", "", WS_OVERLAPPED, 0, 0, 10, 10, NULL, NULL,
                                      GetModuleHandleA(NULL), NULL);
        q114_entries[index].run();
    }
    probe_finish();
}
