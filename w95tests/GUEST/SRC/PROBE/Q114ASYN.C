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
 * WSOCK32.DLL on a machine with TCP/IP: what it says by messages, what is
 * urgent, and ICMP.DLL. The machine is on the small network of
 * tools/net_peer.py, as Q114SOCK's.
 *
 *   - Q114ASE (/ase): WSAAsyncSelect's messages through a connection's life,
 *     in the order they are posted, and when each comes again.
 *   - Q114ASR (/asr): the same calls wrong, and what they do to a socket.
 *   - Q114OOB (/oob): urgent data, apart and inline.
 *   - Q114ASH (/ash): names and services asked for with a message.
 *   - Q114ICM (/icm): ICMP.DLL's echo.
 *   - Q114EXM (/exm): Microsoft's own calls that programs use.
 */

#include "PROBE.H"

#define Q114_MARK 0x5A5A5A5AUL
#define Q114_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))
#define Q114_NONE ((SOCK) -1)
#define Q114_LOCAL 0x0100007FUL
#define Q114_PEER 0x0100090AUL
#define Q114_MESSAGE (WM_USER + 20)
#define Q114_ANSWER (WM_USER + 40)

#define Q114_READ 0x01
#define Q114_WRITE 0x02
#define Q114_URGENT 0x04
#define Q114_ACCEPT 0x08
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
    char **addresses;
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
    X(int, WSAGetLastError, (void))                                                                \
    X(SOCK, socket, (int, int, int))                                                               \
    X(int, closesocket, (SOCK))                                                                    \
    X(int, connect, (SOCK, const void *, int))                                                     \
    X(int, bind, (SOCK, const void *, int))                                                        \
    X(int, listen, (SOCK, int))                                                                    \
    X(SOCK, accept, (SOCK, void *, int *))                                                         \
    X(int, send, (SOCK, const void *, int, int))                                                   \
    X(int, recv, (SOCK, void *, int, int))                                                         \
    X(int, shutdown, (SOCK, int))                                                                  \
    X(int, ioctlsocket, (SOCK, long, void *))                                                      \
    X(int, setsockopt, (SOCK, int, int, const void *, int))                                        \
    X(int, getsockname, (SOCK, void *, int *))                                                     \
    X(int, select, (int, void *, void *, void *, const void *))                                    \
    X(int, WSAAsyncSelect, (SOCK, HWND, UINT, long))                                               \
    X(HANDLE, WSAAsyncGetHostByName, (HWND, UINT, const char *, char *, int))                      \
    X(HANDLE, WSAAsyncGetHostByAddr, (HWND, UINT, const void *, int, int, char *, int))            \
    X(HANDLE, WSAAsyncGetServByName, (HWND, UINT, const char *, const char *, char *, int))        \
    X(HANDLE, WSAAsyncGetServByPort, (HWND, UINT, int, const char *, char *, int))                 \
    X(HANDLE, WSAAsyncGetProtoByName, (HWND, UINT, const char *, char *, int))                     \
    X(HANDLE, WSAAsyncGetProtoByNumber, (HWND, UINT, int, char *, int))                            \
    X(int, WSACancelAsyncRequest, (HANDLE))                                                        \
    X(int, WSARecvEx, (SOCK, void *, int, int *))                                                  \
    X(DWORD, inet_network, (const char *))                                                         \
    X(void *, getnetbyname, (const char *))                                                        \
    X(int, EnumProtocolsA, (int *, void *, DWORD *))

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
static HWND q114_window;
/* The sockets a message may be about, by what a line calls each. */
static SOCK q114_known[4];
static const char *const q114_names[4] = {"listener", "caller", "called", "other"};

static int load(void)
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
    probe_start("dll");
    probe_u32("missing", missing);
    probe_s32("start", started);
    probe_end();

    return started == 0;
}

static void arm(void)
{
    SetLastError(Q114_MARK);
    q114_started = GetTickCount();
}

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
static void pump_for(const char *when, DWORD patience)
{
    DWORD quiet = GetTickCount();
    DWORD count = 0;
    MSG message;

    while (GetTickCount() - quiet < patience) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == Q114_MESSAGE || message.message == Q114_MESSAGE + 1) {
                DWORD index;

                probe_start("msg");
                for (index = 0; index < 4 && q114_known[index] != (SOCK) message.wParam; index++) {
                }
                probe_str("s", index < 4 ? q114_names[index] : "unknown");
                name_events(LOWORD(message.lParam));
                probe_u32("err", HIWORD(message.lParam));
                probe_u32("m", message.message - Q114_MESSAGE);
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

static void pump(const char *when)
{
    pump_for(when, 400);
}

static void watch(const char *name, DWORD known, long events)
{
    int answer;

    arm();
    answer = q_WSAAsyncSelect(q114_known[known], q114_window, Q114_MESSAGE, events);
    line("watch", name, answer);
}

static WORD own_port(SOCK socket)
{
    Address address;
    int size = sizeof(address);

    probe_zero(&address, sizeof(address));
    q_getsockname(socket, &address, &size);

    return (WORD) (address.port << 8 | address.port >> 8);
}

static int to_place(int binds, SOCK socket, DWORD where, WORD port)
{
    Address address;

    probe_zero(&address, sizeof(address));
    address.family = 2;
    address.port = (WORD) (port << 8 | port >> 8);
    address.address = where;

    return binds ? q_bind(socket, &address, sizeof(address))
                 : q_connect(socket, &address, sizeof(address));
}

static SOCK listener(void)
{
    SOCK socket = q_socket(2, 1, 0);

    to_place(1, socket, Q114_LOCAL, 0);
    q_listen(socket, 5);

    return socket;
}

static void give(const char *name, DWORD known, const char *text, int size, int flags)
{
    int answer;

    arm();
    answer = q_send(q114_known[known], text, size, flags);
    line("send", name, answer);
}

static void take(const char *name, DWORD known, int size, int flags)
{
    int answer;

    probe_zero(q114_room, 32);
    arm();
    answer = q_recv(q114_known[known], q114_room, size, flags);
    begin_line("recv", name, answer);
    if (answer > 0 && answer < 20) {
        q114_room[answer] = '\0';
        probe_str("t", q114_room);
    }
    probe_end();
}

/* The listener, the caller and the called of one connection, none of them watched. */
static void connect_all(void)
{
    q114_known[0] = listener();
    q114_known[1] = q_socket(2, 1, 0);
    to_place(0, q114_known[1], Q114_LOCAL, own_port(q114_known[0]));
    q114_known[2] = q_accept(q114_known[0], NULL, NULL);
}

static void close_all(void)
{
    DWORD index;

    for (index = 0; index < 4; index++) {
        if (q114_known[index] != Q114_NONE) {
            q_closesocket(q114_known[index]);
        }
        q114_known[index] = Q114_NONE;
    }
}

/* ---- /ase: messages in a connection's life ------------------------------- */

static void ase_entry(void)
{
    short linger[2];
    int answer;
    int total;

    probe_phase("connect");
    q114_known[0] = listener();
    q114_known[1] = q_socket(2, 1, 0);
    watch("listener", 0, Q114_ALL);
    watch("caller", 1, Q114_ALL);
    pump("before");
    arm();
    answer = to_place(0, q114_known[1], Q114_LOCAL, own_port(q114_known[0]));
    line("connect", "watched", answer);
    pump("connected");
    q114_known[2] = q_accept(q114_known[0], NULL, NULL);
    pump("accepted");
    give("to_the_unwatched", 1, "abc", 3, 0);
    pump("whether_it_inherits");
    watch("called", 2, Q114_ALL);
    pump("watched");

    probe_phase("read");
    take("three", 2, 10, 0);
    pump("read_all");
    give("ten", 1, "0123456789", 10, 0);
    pump("ten");
    give("five_more", 1, "abcde", 5, 0);
    pump("not_read_yet");
    take("four_of_fifteen", 2, 4, 0);
    pump("some_left");
    take("peek", 2, 4, 2);
    pump("peeked");
    take("the_rest", 2, 100, 0);
    pump("none_left");
    take("nothing", 2, 100, 0);
    give("after_that", 1, "x", 1, 0);
    pump("again");
    take("x", 2, 100, 0);

    probe_phase("write");
    total = 0;
    do {
        answer = q_send(q114_known[2], q114_room, 1000, 0);
        total += answer > 0 ? answer : 0;
    } while (answer > 0 && total < 1000000);
    begin_line("send", "until_full", answer);
    probe_u32("some", total != 0);
    probe_end();
    pump("full");
    while (q_recv(q114_known[1], q114_room, sizeof(q114_room), 0) > 0) {
        Sleep(20);
    }
    pump("emptied");

    probe_phase("urgent");
    give("urgent", 1, "!", 1, 1);
    pump("urgent");
    take("urgent", 2, 10, 1);
    pump("urgent_read");

    probe_phase("close");
    give("last", 1, "last", 4, 0);
    q_closesocket(q114_known[1]);
    q114_known[1] = Q114_NONE;
    pump_for("closed_with_data", 3000);
    take("last", 2, 100, 0);
    pump_for("then_read", 1500);
    take("the_end", 2, 100, 0);
    pump("the_end");
    close_all();
    pump("all_closed");

    probe_phase("cut");
    connect_all();
    watch("called", 2, Q114_ALL);
    linger[0] = 1;
    linger[1] = 0;
    q_setsockopt(q114_known[1], 0xFFFF, 0x0080, linger, sizeof(linger));
    q_closesocket(q114_known[1]);
    q114_known[1] = Q114_NONE;
    pump("cut");
    take("cut", 2, 100, 0);
    pump("after_that");
    close_all();

    probe_phase("shut");
    connect_all();
    watch("caller", 1, Q114_ALL);
    watch("called", 2, Q114_ALL);
    pump("both_watched");
    q_shutdown(q114_known[1], 1);
    pump("shut_by_the_caller");
    give("still", 2, "still", 5, 0);
    pump("still");
    take("still", 1, 100, 0);
    q_closesocket(q114_known[2]);
    q114_known[2] = Q114_NONE;
    pump("closed_by_the_called");
    close_all();

    probe_phase("refused");
    q114_known[0] = listener();
    q114_known[1] = q_socket(2, 1, 0);
    watch("caller", 1, Q114_ALL);
    {
        WORD port = own_port(q114_known[0]);

        q_closesocket(q114_known[0]);
        q114_known[0] = Q114_NONE;
        arm();
        answer = to_place(0, q114_known[1], Q114_LOCAL, port);
        line("connect", "closed_port", answer);
    }
    /* Windows 95 asks four times, half a second apart. */
    pump_for("refused", 4000);
    close_all();
}

/* ---- /asr: what else the call does --------------------------------------- */

static void asr_entry(void)
{
    DWORD value = 0;
    HWND gone;
    int answer;

    connect_all();
    probe_phase("blocking");
    watch("called", 2, Q114_READ);
    take("does_not_wait", 2, 10, 0);
    arm();
    answer = q_ioctlsocket(q114_known[2], (long) 0x8004667EUL, &value);
    line("ioctl", "waits_again_watched", answer);
    watch("nothing", 2, 0);
    take("does_not_wait_either", 2, 10, 0);
    arm();
    answer = q_ioctlsocket(q114_known[2], (long) 0x8004667EUL, &value);
    line("ioctl", "waits_again", answer);

    probe_phase("replaced");
    watch("read_and_close", 2, Q114_READ | Q114_CLOSE);
    watch("write_alone", 2, Q114_WRITE);
    pump("write_alone");
    give("unheard", 1, "unheard", 7, 0);
    pump("not_read");
    watch("read_with_some_there", 2, Q114_READ);
    pump("some_there");
    arm();
    answer = q_WSAAsyncSelect(q114_known[2], q114_window, Q114_MESSAGE + 1, Q114_READ | Q114_WRITE);
    line("watch", "another_message", answer);
    pump("another_message");
    take("all", 2, 100, 0);
    give("cancelled_late", 1, "late", 4, 0);
    Sleep(200);
    watch("cancelled", 2, 0);
    pump("posted_before_it");
    take("late", 2, 100, 0);

    probe_phase("wrong");
    arm();
    answer = q_WSAAsyncSelect(q114_known[2], (HWND) 0x1234, Q114_MESSAGE, Q114_READ);
    line("watch", "no_window", answer);
    arm();
    answer = q_WSAAsyncSelect(q114_known[2], NULL, Q114_MESSAGE, Q114_READ);
    line("watch", "window_0", answer);
    arm();
    answer = q_WSAAsyncSelect(q114_known[2], q114_window, 0, Q114_READ);
    line("watch", "message_0", answer);
    arm();
    answer = q_WSAAsyncSelect(q114_known[2], q114_window, Q114_MESSAGE, 0x1000);
    line("watch", "unknown_event", answer);
    gone = CreateWindowExA(0, "STATIC", "", WS_OVERLAPPED, 0, 0, 10, 10, NULL, NULL,
                           GetModuleHandleA(NULL), NULL);
    arm();
    answer = q_WSAAsyncSelect(q114_known[2], gone, Q114_MESSAGE, Q114_READ);
    line("watch", "window_that_goes", answer);
    DestroyWindow(gone);
    give("to_nobody", 1, "x", 1, 0);
    pump("to_nobody");
    take("to_nobody", 2, 10, 0);
    close_all();
}

/* ---- /oob: urgent data ----------------------------------------------------- */

static void at_mark(const char *name, DWORD known)
{
    DWORD value = Q114_MARK;
    int answer;

    arm();
    answer = q_ioctlsocket(q114_known[known], 0x40047307L, &value);
    begin_line("mark", name, answer);
    probe_hex("v", value);
    probe_end();
}

static void excepted(const char *name, DWORD known)
{
    Set read;
    Set except;
    Time none;
    int answer;

    none.seconds = 0;
    none.micro = 0;
    read.count = 1;
    read.sockets[0] = q114_known[known];
    except.count = 1;
    except.sockets[0] = q114_known[known];
    arm();
    answer = q_select(0, &read, NULL, &except, &none);
    begin_line("ready", name, answer);
    probe_u32("rd", read.count);
    probe_u32("ex", except.count);
    probe_end();
}

static void oob_entry(void)
{
    DWORD on = 1;
    DWORD off = 0;

    connect_all();
    q_setsockopt(q114_known[1], 6, 1, &on, sizeof(on));
    q_ioctlsocket(q114_known[2], (long) 0x8004667EUL, &on);
    probe_phase("apart");
    take("none", 2, 10, 1);
    give("before", 1, "before", 6, 0);
    give("urgent", 1, "UV", 2, 1);
    give("after", 1, "after", 5, 0);
    Sleep(300);
    excepted("there", 2);
    at_mark("at_first", 2);
    take("up_to_it", 2, 100, 0);
    at_mark("at_it", 2);
    excepted("at_it", 2);
    take("urgent", 2, 10, 1);
    take("urgent_again", 2, 10, 1);
    excepted("taken", 2);
    at_mark("taken", 2);
    take("after_it", 2, 100, 0);
    at_mark("past_it", 2);
    probe_phase("late");
    give("urgent", 1, "X", 1, 1);
    give("urgent_again", 1, "Y", 1, 1);
    Sleep(300);
    take("which", 2, 10, 1);
    take("the_other", 2, 10, 1);
    take("among_the_rest", 2, 100, 0);
    probe_phase("inline");
    q_setsockopt(q114_known[2], 0xFFFF, 0x0100, &on, sizeof(on));
    give("before", 1, "ab", 2, 0);
    give("urgent", 1, "Z", 1, 1);
    give("after", 1, "cd", 2, 0);
    Sleep(300);
    excepted("there", 2);
    at_mark("at_first", 2);
    take("as_urgent", 2, 10, 1);
    take("first", 2, 100, 0);
    at_mark("then", 2);
    take("second", 2, 100, 0);
    at_mark("at_last", 2);
    q_setsockopt(q114_known[2], 0xFFFF, 0x0100, &off, sizeof(off));
    close_all();
}

/* ---- /ash: names asked for with a message ---------------------------------- */

/* The message that ends a request, and what is in the room it was given. */
static void await(const char *name, HANDLE request, const char *room)
{
    DWORD start = GetTickCount();
    MSG message;

    begin_line("ask", name, request != NULL);
    probe_end();
    while (request != NULL && GetTickCount() - start < 60000) {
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
            probe_u32("ds", (GetTickCount() - start + 50) / 100);
            if (HIWORD(message.lParam) == 0) {
                const char *text = *(const char *const *) room;

                probe_str("name", text);
                probe_s32("at", text - room);
                probe_s32("aliases", *(const char *const *) (room + 4) - room);
            }
            probe_end();
            return;
        }
        Sleep(10);
    }
    probe_start("told");
    probe_str("f", name);
    probe_str("err", "never");
    probe_end();
}

static void ash_entry(void)
{
    static char room[1024];
    DWORD address = Q114_PEER;
    HANDLE request;
    int answer;

    probe_phase("hosts");
    arm();
    request = q_WSAAsyncGetHostByName(q114_window, Q114_ANSWER, "host.test.example", room, 1024);
    await("two_addresses", request, room);
    arm();
    request = q_WSAAsyncGetHostByName(q114_window, Q114_ANSWER, "www.test.example", room, 1024);
    await("alias", request, room);
    arm();
    request = q_WSAAsyncGetHostByName(q114_window, Q114_ANSWER, "nobody.test.example", room, 1024);
    await("unknown", request, room);
    arm();
    request = q_WSAAsyncGetHostByName(q114_window, Q114_ANSWER, "10.9.0.1", room, 1024);
    await("digits", request, room);
    arm();
    request = q_WSAAsyncGetHostByName(q114_window, Q114_ANSWER, "host.test.example", room, 8);
    await("small_room", request, room);
    arm();
    request = q_WSAAsyncGetHostByAddr(q114_window, Q114_ANSWER, &address, 4, 2, room, 1024);
    await("by_address", request, room);
    probe_phase("others");
    arm();
    request = q_WSAAsyncGetServByName(q114_window, Q114_ANSWER, "ftp", "tcp", room, 1024);
    await("service", request, room);
    arm();
    request = q_WSAAsyncGetServByPort(q114_window, Q114_ANSWER, 21 << 8, "tcp", room, 1024);
    await("service_by_port", request, room);
    arm();
    request = q_WSAAsyncGetProtoByName(q114_window, Q114_ANSWER, "tcp", room, 1024);
    await("protocol", request, room);
    arm();
    request = q_WSAAsyncGetProtoByNumber(q114_window, Q114_ANSWER, 17, room, 1024);
    await("protocol_by_number", request, room);
    probe_phase("cancelled");
    request = q_WSAAsyncGetHostByName(q114_window, Q114_ANSWER, "mute.test.example", room, 1024);
    Sleep(200);
    arm();
    answer = q_WSACancelAsyncRequest(request);
    line("cancel", "under_way", answer);
    arm();
    answer = q_WSACancelAsyncRequest(request);
    line("cancel", "twice", answer);
    pump("cancelled");
}

/* ---- /icm: ICMP.DLL ----------------------------------------------------------- */

typedef HANDLE(WINAPI *IcmpCreate)(void);
typedef BOOL(WINAPI *IcmpClose)(HANDLE);
typedef DWORD(WINAPI *IcmpEcho)(HANDLE, DWORD, void *, WORD, void *, void *, DWORD, DWORD);

static void icm_entry(void)
{
    static const char *const names[] = {"local", "peer", "nobody", "unreachable", "one_step"};
    static const DWORD places[] = {Q114_LOCAL, Q114_PEER, 0x6300090AUL, 0x420200C0UL,
                                   0x070200C0UL};
    static const char *const exports[] = {"IcmpCreateFile", "IcmpCloseHandle", "IcmpSendEcho",
                                          "IcmpSendEcho2", "IcmpParseReplies",
                                          "do_echo_rep", "do_echo_req", "register_icmp"};
    static BYTE room[256];
    HMODULE module = LoadLibraryA("ICMP.DLL");
    IcmpCreate create;
    IcmpClose close;
    IcmpEcho echo;
    HANDLE handle;
    DWORD index;

    probe_start("icmp");
    probe_u32("dll", module != NULL);
    probe_end();
    if (module == NULL) {
        return;
    }
    for (index = 0; index < Q114_COUNT_OF(exports); index++) {
        probe_start("export");
        probe_str("f", exports[index]);
        probe_u32("r", GetProcAddress(module, exports[index]) != NULL);
        probe_end();
    }
    create = (IcmpCreate) GetProcAddress(module, "IcmpCreateFile");
    close = (IcmpClose) GetProcAddress(module, "IcmpCloseHandle");
    echo = (IcmpEcho) GetProcAddress(module, "IcmpSendEcho");
    if (create == NULL || close == NULL || echo == NULL) {
        return;
    }
    handle = create();
    probe_start("icmp");
    probe_u32("handle", handle != INVALID_HANDLE_VALUE);
    probe_end();
    for (index = 0; index < Q114_COUNT_OF(places); index++) {
        static BYTE options[8];
        const Echo *answer = (const Echo *) room;
        DWORD count;
        DWORD start = GetTickCount();

        probe_zero(room, sizeof(room));
        probe_zero(options, sizeof(options));
        options[0] = (BYTE) (index == 4 ? 1 : 32);
        SetLastError(Q114_MARK);
        count = echo(handle, places[index], "echo of thirty-two bytes, or so.", 32, options, room,
                     sizeof(room), 2000);
        probe_start("echo");
        probe_str("f", names[index]);
        probe_u32("r", count);
        probe_hex("e", GetLastError());
        probe_u32("ds", (GetTickCount() - start + 50) / 100);
        probe_hex("ip", answer->address);
        probe_u32("status", answer->status);
        probe_u32("size", answer->size);
        probe_s32("data", answer->data != NULL ? (const BYTE *) answer->data - room : -1);
        probe_u32("ttl", answer->options[0]);
        probe_end();
    }
    SetLastError(Q114_MARK);
    index = echo(handle, Q114_PEER, "small", 5, NULL, room, 8, 2000);
    probe_start("echo");
    probe_str("f", "small_room");
    probe_u32("r", index);
    probe_hex("e", GetLastError());
    probe_end();
    probe_start("icmp");
    probe_u32("closed", (DWORD) close(handle));
    probe_u32("twice", (DWORD) close(handle));
    probe_end();
}

/* ---- /exm: Microsoft's own calls ------------------------------------------------ */

static void exm_entry(void)
{
    static BYTE room[4096];
    DWORD size = 0;
    int flags = 0;
    int answer;
    DWORD index;

    probe_phase("protocols");
    arm();
    answer = q_EnumProtocolsA(NULL, room, &size);
    begin_line("enum", "size", answer);
    probe_u32("size", size);
    probe_end();
    size = sizeof(room);
    arm();
    answer = q_EnumProtocolsA(NULL, room, &size);
    line("enum", "all", answer);
    for (index = 0; answer > 0 && index < (DWORD) answer; index++) {
        const DWORD *info = (const DWORD *) (room + index * 32);

        probe_start("proto");
        probe_hex("flags", info[0]);
        probe_s32("family", (long) info[1]);
        probe_s32("max", (long) info[2]);
        probe_s32("min", (long) info[3]);
        probe_s32("type", (long) info[4]);
        probe_s32("protocol", (long) info[5]);
        probe_hex("message", info[6]);
        probe_str("name", (const char *) info[7]);
        probe_end();
    }
    probe_phase("receive");
    q114_known[2] = q_socket(2, 2, 0);
    to_place(1, q114_known[2], Q114_LOCAL, 0);
    q114_known[1] = q_socket(2, 2, 0);
    to_place(0, q114_known[1], Q114_LOCAL, own_port(q114_known[2]));
    give("ten", 1, "0123456789", 10, 0);
    Sleep(200);
    arm();
    answer = q_WSARecvEx(q114_known[2], q114_room, 4, &flags);
    begin_line("recvex", "four_of_ten", answer);
    probe_hex("flags", (DWORD) flags);
    probe_end();
    close_all();
    probe_phase("nets");
    probe_start("net");
    probe_hex("full", q_inet_network("10.9.0.1"));
    probe_hex("short", q_inet_network("10.9"));
    probe_u32("loopback", q_getnetbyname("loopback") != NULL);
    probe_u32("nobody", q_getnetbyname("nobody") != NULL);
    probe_end();
}

typedef struct Entry
{
    const char *argument;
    const char *id;
    void (*run)(void);
} Entry;

static const Entry q114_entries[] = {
    {"/ase", "Q114ASE", ase_entry}, {"/asr", "Q114ASR", asr_entry}, {"/oob", "Q114OOB", oob_entry},
    {"/ash", "Q114ASH", ash_entry}, {"/icm", "Q114ICM", icm_entry}, {"/exm", "Q114EXM", exm_entry},
};

void w95t_entry(void)
{
    DWORD index;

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
    if (load()) {
        DWORD known;

        for (known = 0; known < 4; known++) {
            q114_known[known] = Q114_NONE;
        }
        q114_window = CreateWindowExA(0, "STATIC", "", WS_OVERLAPPED, 0, 0, 10, 10, NULL, NULL,
                                      GetModuleHandleA(NULL), NULL);
        q114_entries[index].run();
    }
    probe_finish();
}
