/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * WINSOCK.DLL as a 16-bit program sees it, on the tests' small network
 * (tools/net_peer.py): WSADATA, what numbers sockets get, options and sets
 * whose int is a word, a blocking call that lets the program's own messages
 * through, the hook that does it, where the parts of a host, a service and a
 * protocol lie, in WINSOCK's memory and in the program's room, and the
 * messages. Nothing it prints depends on time, on a port or on an address of
 * memory: a pointer is printed by its distance from the structure it is in.
 *
 * Windows 95 gives a 16-bit program no standard output that a file could take,
 * so it writes to the file its command line names when there is one.
 */
#include "kit.h"

#include <winsock.h>

const char w16_name[] = "W16SOCK";

#define FRESH 0xAAAAAAAAUL
#define ROUTER 0x0100090AUL
#define MSG_POSTED (WM_USER + 1)
#define MSG_EVENT (WM_USER + 2)
#define MSG_ANSWER (WM_USER + 3)
#define ALL_EVENTS (FD_READ | FD_WRITE | FD_OOB | FD_ACCEPT | FD_CONNECT | FD_CLOSE)

static HWND window;
static char room[1024];
static fd_set readable;
static fd_set writable;

/* The calls the window's procedure makes while another one blocks. */
typedef enum
{
    InsideSend,
    InsideSocket,
    InsideClose,
    InsideWatch,
    InsideName,
    InsideCleanup,
    InsideCount
} inside_call_t;

/* What it was given while a call blocked, and what Winsock told it there. */
static int posted;
static int ticks;
static int inside_blocking;
static int inside_answers[InsideCount];
static int inside_errors[InsideCount];
static int inside_cancel;
static SOCKET inside_socket;

static int hook_calls;
static int hook_cancels_at;
static int hook_on_stack;

static void inside(inside_call_t which, int answer)
{
    inside_answers[which] = answer;
    inside_errors[which] = WSAGetLastError();
}

LRESULT FAR PASCAL __export W16SockProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == MSG_POSTED) {
        posted++;
        inside_blocking = WSAIsBlocking();
        if (inside_blocking) {
            inside(InsideSend, send(inside_socket, "x", 1, 0));
            inside(InsideSocket, (int) socket(AF_INET, SOCK_STREAM, 0));
            inside(InsideClose, closesocket(inside_socket));
            inside(InsideWatch, WSAAsyncSelect(inside_socket, hwnd, MSG_EVENT, FD_READ));
            inside(InsideName, gethostbyname("host.test.example") != NULL ? 0 : -1);
            inside(InsideCleanup, WSACleanup());
        }
        return 0;
    }
    if (msg == WM_TIMER) {
        KillTimer(hwnd, wp);
        ticks++;
        if (WSAIsBlocking()) {
            inside_cancel = WSACancelBlockingCall();
        }
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

WORD stack_segment(void);
#pragma aux stack_segment = "mov ax, ss" value[ax];

/*
 * A hook that lets nothing through, and ends the call it waits for at the time it is told. It
 * takes the program's data for itself, since it is to say whose stack it runs on.
 */
BOOL FAR PASCAL __export __loadds W16SockHook(void)
{
    hook_calls++;
    hook_on_stack = stack_segment() == w16_ds();
    if (hook_calls == hook_cancels_at) {
        WSACancelBlockingCall();
    }
    return FALSE;
}

static void redirect(void)
{
    static char name[80];
    LPCSTR tail = (LPCSTR) MAKELP(w16_init[6], w16_init[1]);
    W16Regs block;
    int length = 0;

    while (*tail == ' ') {
        tail++;
    }
    while (*tail > ' ' && length < sizeof(name) - 1) {
        name[length++] = *tail++;
    }
    name[length] = '\0';
    if (length == 0) {
        return;
    }
    block.ax = 0x3C00;
    block.bx = 0;
    block.cx = 0;
    block.dx = (WORD) (void NEAR *) name;
    block.si = 0;
    block.di = 0;
    block.ds = w16_ds();
    block.es = 0;
    block.flags = 0;
    w16_dos(&block, W16_DOS3CALL);
    if ((block.flags & 1) == 0) {
        block.bx = block.ax;
        block.ax = 0x4600;
        block.cx = 1;
        block.ds = w16_ds();
        w16_dos(&block, W16_DOS3CALL);
    }
}

static void make_window(void)
{
    WNDCLASS wc;

    wc.style = 0;
    wc.lpfnWndProc = W16SockProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = (HINSTANCE) w16_init[5];
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = NULL;
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16SOCK";
    RegisterClass(&wc);
    window = CreateWindow("W16SOCK", "Sockets", WS_OVERLAPPED, 0, 0, 100, 50, NULL, NULL,
                          wc.hInstance, NULL);
}

/* A call's answer and the error Winsock keeps then. */
static void told(const char *what, int answer)
{
    int error = WSAGetLastError();

    w16_line("call");
    w16_text("f", what);
    w16_dec("r", answer);
    w16_dec("e", error);
    w16_flush();
}

static void fill(struct sockaddr_in *address, DWORD where, WORD port)
{
    int index;

    address->sin_family = AF_INET;
    address->sin_port = (u_short) (port << 8 | port >> 8);
    address->sin_addr.s_addr = where;
    for (index = 0; index < 8; index++) {
        address->sin_zero[index] = 0;
    }
}

static int reach(SOCKET socket, DWORD where, WORD port)
{
    struct sockaddr_in address;

    fill(&address, where, port);
    return connect(socket, (struct sockaddr *) &address, sizeof(address));
}

static void pause_for(DWORD milliseconds)
{
    DWORD start = GetTickCount();

    while (GetTickCount() - start < milliseconds) {
        Yield();
    }
}

/* ---- WSADATA ------------------------------------------------------------ */

static void ask_version(WORD version)
{
    WSADATA *data = (WSADATA *) room;
    int answer;

    data->wVersion = 0xAAAA;
    data->wHighVersion = 0xAAAA;
    answer = WSAStartup(version, data);
    w16_line("asked");
    w16_hex("version", version, 4);
    w16_dec("r", answer);
    w16_hex("got", data->wVersion, 4);
    w16_hex("high", data->wHighVersion, 4);
    w16_flush();
    if (answer == 0) {
        WSACleanup();
    }
}

static void startup_lines(void)
{
    WSADATA *data = (WSADATA *) room;
    int answer;
    int changed;

    told("socket_too_early", socket(AF_INET, SOCK_STREAM, 0) == INVALID_SOCKET ? -1 : 1);
    told("cleanup_too_early", WSACleanup());
    ask_version(0x0001);
    ask_version(0x0002);
    ask_version(0x0202);
    ask_version(0x0000);
    for (changed = 0; changed < 600; changed++) {
        room[changed] = (char) 0xCC;
    }
    answer = WSAStartup(0x0101, data);
    while (changed > 0 && room[changed - 1] == (char) 0xCC) {
        changed--;
    }
    w16_line("startup");
    w16_dec("r", answer);
    w16_hex("version", data->wVersion, 4);
    w16_hex("high", data->wHighVersion, 4);
    w16_dec("written_to", changed);
    w16_flush();
    w16_line("description");
    w16_text("text", data->szDescription);
    w16_flush();
    w16_line("status");
    w16_text("text", data->szSystemStatus);
    w16_flush();
    w16_line("limits");
    w16_hex("sockets", data->iMaxSockets, 4);
    w16_hex("datagram", data->iMaxUdpDg, 4);
    w16_hex("vendor", (DWORD) data->lpVendorInfo, 8);
    w16_flush();
}

/* ---- Sockets' numbers, and errors --------------------------------------- */

static void number_lines(void)
{
    SOCKET first = socket(AF_INET, SOCK_STREAM, 0);
    SOCKET second = socket(AF_INET, SOCK_DGRAM, 0);
    SOCKET third = socket(AF_INET, SOCK_STREAM, 0);
    SOCKET again;

    closesocket(second);
    again = socket(AF_INET, SOCK_DGRAM, 0);
    w16_line("numbers");
    w16_dec("first", first);
    w16_dec("second", second);
    w16_dec("third", third);
    w16_dec("second_again", again);
    w16_flush();
    closesocket(third);
    closesocket(again);

    WSASetLastError(1234);
    told("last_error_set", 0);
    told("receive_unconnected", recv(first, room, 10, 0));
    told("close", closesocket(first));
    told("close_again", closesocket(first));
    told("receive_closed", recv(first, room, 10, 0));
    told("wrong_number", closesocket(4321));
    told("wrong_family", socket(99, SOCK_STREAM, 0) == INVALID_SOCKET ? -1 : 1);
    told("wrong_type", socket(AF_INET, 9, 0) == INVALID_SOCKET ? -1 : 1);
    told("not_blocking", WSAIsBlocking());
}

/* ---- Options: an int is a word ------------------------------------------ */

static void get_option(SOCKET socket, const char *name, int level, int option, int size)
{
    static DWORD held[2];
    DWORD value;
    int given = size;
    int answer;
    int error;

    held[0] = FRESH;
    held[1] = FRESH;
    answer = getsockopt(socket, level, option, (char *) held, &given);
    error = WSAGetLastError();
    value = held[0];

    w16_line("get");
    w16_text("f", name);
    w16_dec("size", size);
    w16_dec("r", answer);
    w16_dec("e", error);
    w16_dec("n", given);
    w16_hex("v", value, 8);
    w16_flush();
}

static void set_option(SOCKET socket, const char *name, int level, int option, int size,
                       DWORD value)
{
    static DWORD held[2];
    int answer;
    int error;

    held[0] = value;
    held[1] = 0;
    answer = setsockopt(socket, level, option, (const char *) held, size);
    error = WSAGetLastError();
    w16_line("set");
    w16_text("f", name);
    w16_dec("size", size);
    w16_dec("r", answer);
    w16_dec("e", error);
    w16_flush();
}

static void option_lines(void)
{
    static const int sizes[] = {1, 2, 4, 6};
    SOCKET stream = socket(AF_INET, SOCK_STREAM, 0);
    SOCKET datagrams = socket(AF_INET, SOCK_DGRAM, 0);
    int index;

    for (index = 0; index < 4; index++) {
        get_option(stream, "type", SOL_SOCKET, SO_TYPE, sizes[index]);
        get_option(stream, "linger", SOL_SOCKET, SO_LINGER, sizes[index]);
        set_option(stream, "alive", SOL_SOCKET, SO_KEEPALIVE, sizes[index], 1);
        get_option(stream, "alive", SOL_SOCKET, SO_KEEPALIVE, 2);
        set_option(stream, "alive_off", SOL_SOCKET, SO_KEEPALIVE, 2, 0);
        set_option(stream, "linger", SOL_SOCKET, SO_LINGER, sizes[index], 0x00050001UL);
        get_option(stream, "linger", SOL_SOCKET, SO_LINGER, 4);
        set_option(stream, "linger_off", SOL_SOCKET, SO_LINGER, 4, 0);
        set_option(stream, "at_once", IPPROTO_TCP, TCP_NODELAY, sizes[index], 1);
    }
    get_option(stream, "dontlinger", SOL_SOCKET, (int) SO_DONTLINGER, 2);
    get_option(stream, "error", SOL_SOCKET, SO_ERROR, 2);
    get_option(stream, "receive_room", SOL_SOCKET, SO_RCVBUF, 2);
    get_option(stream, "receive_room", SOL_SOCKET, SO_RCVBUF, 4);
    set_option(stream, "receive_room", SOL_SOCKET, SO_RCVBUF, 2, 4096);
    get_option(stream, "receive_room", SOL_SOCKET, SO_RCVBUF, 2);
    set_option(stream, "receive_room", SOL_SOCKET, SO_RCVBUF, 4, 16384);
    get_option(stream, "receive_room", SOL_SOCKET, SO_RCVBUF, 2);
    get_option(stream, "at_once", IPPROTO_TCP, TCP_NODELAY, 2);
    get_option(datagrams, "steps", IPPROTO_IP, IP_MULTICAST_TTL, 2);
    get_option(datagrams, "steps", IPPROTO_IP, IP_MULTICAST_TTL, 4);
    closesocket(stream);
    closesocket(datagrams);
}

/* ---- A conversation with the small network, and select ------------------ */

static void select_line(const char *name, SOCKET socket, long seconds, long micro)
{
    struct timeval time;
    int answer;
    int error;

    readable.fd_count = 1;
    readable.fd_array[0] = socket;
    writable.fd_count = 1;
    writable.fd_array[0] = socket;
    time.tv_sec = seconds;
    time.tv_usec = micro;
    answer = select(0, &readable, &writable, NULL, &time);
    error = WSAGetLastError();
    w16_line("select");
    w16_text("f", name);
    w16_dec("r", answer);
    w16_dec("e", error);
    w16_dec("read", readable.fd_count);
    w16_dec("write", writable.fd_count);
    w16_dec("is_read", __WSAFDIsSet(socket, &readable));
    w16_dec("is_write", __WSAFDIsSet(socket, &writable));
    w16_flush();
}

/* The same for reading alone, which can wait. */
static void select_read_line(const char *name, SOCKET socket, long seconds, long micro)
{
    struct timeval time;
    int answer;
    int error;

    readable.fd_count = 1;
    readable.fd_array[0] = socket;
    time.tv_sec = seconds;
    time.tv_usec = micro;
    answer = select(0, &readable, NULL, NULL, &time);
    error = WSAGetLastError();
    w16_line("select_read");
    w16_text("f", name);
    w16_dec("r", answer);
    w16_dec("e", error);
    w16_dec("read", readable.fd_count);
    w16_dec("same", readable.fd_count == 1 && readable.fd_array[0] == socket);
    w16_flush();
}

static void address_line(const char *name, int answer, const struct sockaddr_in *address, int size,
                         WORD port)
{
    w16_line("address");
    w16_text("f", name);
    w16_dec("r", answer);
    w16_dec("size", size);
    w16_dec("family", address->sin_family);
    w16_text("at", inet_ntoa(address->sin_addr));
    w16_dec("port_so", ntohs(address->sin_port) == port);
    w16_dec("port_set", address->sin_port != 0);
    w16_flush();
}

static void text_line(const char *name, int answer)
{
    int error = WSAGetLastError();

    room[answer > 0 ? answer : 0] = '\0';
    w16_line("text");
    w16_text("f", name);
    w16_dec("r", answer);
    w16_dec("e", error);
    w16_text("t", room);
    w16_flush();
}

static void talk_lines(void)
{
    SOCKET stream = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in address;
    DWORD waiting = FRESH;
    int size = sizeof(address);
    int answer;

    select_line("unconnected", stream, 0, 0);
    told("connect", reach(stream, ROUTER, 7));
    answer = getsockname(stream, (struct sockaddr *) &address, &size);
    address_line("own", answer, &address, size, 7);
    size = sizeof(address);
    answer = getpeername(stream, (struct sockaddr *) &address, &size);
    address_line("peer", answer, &address, size, 7);
    size = sizeof(address);
    select_line("connected", stream, 0, 0);
    select_read_line("nothing_there", stream, 0, 200000L);
    told("send", send(stream, "there and back", 14, 0));
    select_read_line("something_there", stream, 5, 0);
    pause_for(300);
    answer = ioctlsocket(stream, FIONREAD, &waiting);
    w16_line("ioctl");
    w16_dec("r", answer);
    w16_dec("waiting", waiting);
    w16_flush();
    text_line("part", recv(stream, room, 5, 0));
    text_line("peek", recv(stream, room, 100, MSG_PEEK));
    text_line("rest", recv(stream, room, 100, 0));
    waiting = 1;
    told("not_to_wait", ioctlsocket(stream, FIONBIO, &waiting));
    text_line("nothing", recv(stream, room, 100, 0));
    told("shutdown", shutdown(stream, 1));
    told("close", closesocket(stream));

    stream = socket(AF_INET, SOCK_STREAM, 0);
    told("refused", reach(stream, ROUTER, 9));
    closesocket(stream);

    stream = socket(AF_INET, SOCK_DGRAM, 0);
    fill(&address, ROUTER, 7);
    told("send_to",
         sendto(stream, "datagram", 8, 0, (struct sockaddr *) &address, sizeof(address)));
    fill(&address, 0, 0);
    text_line("receive_from", recvfrom(stream, room, 100, 0, (struct sockaddr *) &address, &size));
    address_line("from", 0, &address, size, 7);
    closesocket(stream);
}

/* ---- Blocking calls and their hook --------------------------------------- */

static void blocking_line(const char *name, int answer)
{
    int error = WSAGetLastError();

    w16_line("blocking");
    w16_text("f", name);
    w16_dec("r", answer);
    w16_dec("e", error);
    w16_dec("posted", posted);
    w16_dec("ticks", ticks);
    w16_dec("is", inside_blocking);
    w16_dec("cancel", inside_cancel);
    w16_dec("after", WSAIsBlocking());
    w16_flush();
}

/* A message for the window's procedure, which the call after this one may let through. */
static void block(SOCKET socket)
{
    posted = 0;
    ticks = 0;
    inside_blocking = -1;
    inside_cancel = -2;
    inside_socket = socket;
    PostMessage(window, MSG_POSTED, 0, 0);
}

static void drain_messages(void)
{
    MSG msg;

    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessage(&msg);
    }
}

static void inside_lines(void)
{
    static const char *const names[InsideCount] = {"send",  "socket", "close",
                                                   "watch", "name",   "cleanup"};
    int index;

    for (index = 0; index < InsideCount; index++) {
        w16_line("inside");
        w16_text("f", names[index]);
        w16_dec("r", inside_answers[index]);
        w16_dec("e", inside_errors[index]);
        w16_flush();
    }
}

/* A call that nothing answers, which the hook ends when it has been called ten times. */
static void hooked_line(const char *name, int answer)
{
    int error = WSAGetLastError();

    w16_line("hooked");
    w16_text("f", name);
    w16_dec("r", answer);
    w16_dec("e", error);
    w16_dec("calls", hook_calls);
    w16_dec("on_stack", hook_on_stack);
    w16_dec("posted", posted);
    w16_flush();
    hook_calls = 0;
    hook_on_stack = -1;
}

static void default_hook_lines(SOCKET stream)
{
    block(stream);
    SetTimer(window, 1, 400, NULL);
    blocking_line("cancelled", recv(stream, room, 100, 0));
    inside_lines();
    select_read_line("after_a_cancel", stream, 0, 200000L);
    send(stream, "echo", 4, 0);
    pause_for(300);
    block(stream);
    blocking_line("something_there", recv(stream, room, 100, 0));
    drain_messages();
    block(stream);
    SetTimer(window, 1, 400, NULL);
    select_read_line("timed", stream, 1, 0);
    blocking_line("select", 0);
    drain_messages();
    KillTimer(window, 1);
    /* With nothing to cancel: what it answers, and what it does to the next call that waits. */
    told("cancel_nothing", WSACancelBlockingCall());
    select_read_line("cancelled_before", stream, 0, 200000L);
    select_read_line("and_the_next", stream, 0, 200000L);
}

/*
 * Which other calls let the messages through with the default hook. Each of these ends by itself in
 * some seconds, whatever happens: the call is refused, and the second name server answers late.
 */
static void other_calls_lines(void)
{
    static fd_set excepted;
    SOCKET stream = socket(AF_INET, SOCK_STREAM, 0);
    DWORD on = 1;
    int found;

    block(stream);
    SetTimer(window, 1, 400, NULL);
    blocking_line("connect", reach(stream, ROUTER, 9));
    KillTimer(window, 1);
    drain_messages();
    closesocket(stream);

    block(stream);
    SetTimer(window, 1, 400, NULL);
    found = gethostbyname("silent.test.example") != NULL;
    if (found) {
        /* Windows 95 leaves the first server's error behind, though the second knew the name. */
        WSASetLastError(0);
    }
    blocking_line("name", found ? 0 : -1);
    KillTimer(window, 1);
    drain_messages();

    stream = socket(AF_INET, SOCK_STREAM, 0);
    ioctlsocket(stream, FIONBIO, &on);
    reach(stream, ROUTER, 9);
    excepted.fd_count = 1;
    excepted.fd_array[0] = stream;
    block(stream);
    SetTimer(window, 1, 400, NULL);
    blocking_line("select_for_ever", select(0, NULL, NULL, &excepted, NULL));
    KillTimer(window, 1);
    drain_messages();
    closesocket(stream);
}

static void own_hook_lines(SOCKET stream)
{
    SOCKET other = socket(AF_INET, SOCK_STREAM, 0);
    SOCKET listening = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in address;
    struct timeval time;

    fill(&address, 0x0100007FUL, 0);
    bind(listening, (struct sockaddr *) &address, sizeof(address));
    listen(listening, 1);
    time.tv_sec = 1;
    time.tv_usec = 0;
    readable.fd_count = 1;
    readable.fd_array[0] = stream;
    hook_calls = 0;
    hook_on_stack = -1;
    hook_cancels_at = 10;
    block(stream);
    hooked_line("receive", recv(stream, room, 100, 0));
    hooked_line("select", select(0, &readable, NULL, NULL, NULL));
    readable.fd_count = 1;
    readable.fd_array[0] = stream;
    hooked_line("select_a_second", select(0, &readable, NULL, NULL, &time));
    hooked_line("accept", accept(listening, NULL, NULL) == INVALID_SOCKET ? -1 : 1);
    hooked_line("connect", reach(other, ROUTER, 84));
    hooked_line("name", gethostbyname("mute.test.example") != NULL ? 0 : -1);
    drain_messages();
    closesocket(other);
    closesocket(listening);
}

static void hook_lines(void)
{
    SOCKET stream = socket(AF_INET, SOCK_STREAM, 0);
    FARPROC first;
    FARPROC second;
    FARPROC mine = (FARPROC) W16SockHook;
    int answer;

    reach(stream, ROUTER, 7);
    default_hook_lines(stream);
    other_calls_lines();
    first = WSASetBlockingHook(mine);
    second = WSASetBlockingHook(mine);
    w16_line("set_hook");
    w16_dec("first_set", first != NULL);
    w16_dec("second_mine", second == mine);
    w16_flush();
    own_hook_lines(stream);
    answer = WSAUnhookBlockingHook();
    second = WSASetBlockingHook(mine);
    w16_line("unhook");
    w16_dec("r", answer);
    w16_dec("first_again", second == first);
    w16_dec("again", WSAUnhookBlockingHook());
    w16_flush();
    block(stream);
    SetTimer(window, 1, 400, NULL);
    blocking_line("unhooked", recv(stream, room, 100, 0));
    closesocket(stream);
}

/* ---- Where the parts of an answer lie ------------------------------------ */

/*
 * A pointer in an answer: in the program's room by its distance from the start, in WINSOCK's own
 * memory by whether it is in the structure's segment.
 */
static void put_place(const char *key, const void FAR *base, const void FAR *at)
{
    if (at == NULL) {
        w16_text(key, "null");
    } else if (SELECTOROF(at) != SELECTOROF(base)) {
        w16_text(key, "other");
    } else if (base == (const void FAR *) room) {
        w16_dec(key, (int) (OFFSETOF(at) - OFFSETOF(base)));
    } else {
        w16_text(key, "beside");
    }
}

static void put_list(const char *name, const void FAR *base, char FAR *FAR *list, int texts)
{
    static const char *const keys[] = {"at0", "at1", "at2"};
    int index;

    w16_line("list");
    w16_text("f", name);
    put_place("at", base, list);
    for (index = 0; index < 3 && list != NULL && list[index] != NULL; index++) {
        put_place(keys[index], base, list[index]);
        if (texts) {
            w16_text("t", list[index]);
        } else {
            w16_hex("v", *(const DWORD FAR *) list[index], 8);
        }
    }
    w16_flush();
}

static void host_lines(const char *name, const struct hostent FAR *host)
{
    if (host == NULL) {
        told(name, -1);
        return;
    }
    w16_line("host");
    w16_text("f", name);
    w16_text("name", host->h_name);
    put_place("at", host, host->h_name);
    w16_dec("type", host->h_addrtype);
    w16_dec("length", host->h_length);
    w16_flush();
    put_list("aliases", host, host->h_aliases, 1);
    put_list("addresses", host, host->h_addr_list, 0);
}

static void service_lines(const char *name, const struct servent FAR *service)
{
    if (service == NULL) {
        told(name, -1);
        return;
    }
    w16_line("service");
    w16_text("f", name);
    w16_text("name", service->s_name);
    put_place("at", service, service->s_name);
    w16_hex("port", (WORD) service->s_port, 4);
    w16_text("protocol", service->s_proto);
    put_place("at", service, service->s_proto);
    w16_flush();
    put_list("aliases", service, service->s_aliases, 1);
}

static void protocol_lines(const char *name, const struct protoent FAR *protocol)
{
    if (protocol == NULL) {
        told(name, -1);
        return;
    }
    w16_line("protocol");
    w16_text("f", name);
    w16_text("name", protocol->p_name);
    put_place("at", protocol, protocol->p_name);
    w16_dec("number", protocol->p_proto);
    w16_flush();
    put_list("aliases", protocol, protocol->p_aliases, 1);
}

static void name_lines(void)
{
    DWORD address = ROUTER;
    struct in_addr in;
    int answer;

    host_lines("by_name", gethostbyname("www.test.example"));
    host_lines("by_address", gethostbyaddr((const char *) &address, 4, AF_INET));
    host_lines("unknown", gethostbyname("nobody.test.example"));
    service_lines("by_name", getservbyname("discard", "tcp"));
    service_lines("by_port", getservbyport(21 << 8, NULL));
    service_lines("unknown", getservbyname("no-such-service", NULL));
    protocol_lines("by_name", getprotobyname("tcp"));
    protocol_lines("by_number", getprotobynumber(17));
    protocol_lines("unknown", getprotobynumber(250));
    answer = gethostname(room, sizeof(room));
    w16_line("host_name");
    w16_dec("r", answer);
    w16_text("text", room);
    w16_flush();
    told("host_name_no_room", gethostname(room, 2));
    in.s_addr = ROUTER;
    w16_line("digits");
    w16_text("text", inet_ntoa(in));
    w16_hex("address", inet_addr("10.9.0.1"), 8);
    w16_hex("junk", inet_addr("junk"), 8);
    w16_hex("htons", htons(0x1234), 4);
    w16_hex("htonl", htonl(0x12345678UL), 8);
    w16_flush();
}

/* ---- Messages ------------------------------------------------------------ */

/* The next message of that number to the window, within some seconds; the others go their way. */
static int next_message(UINT wanted, DWORD patience, MSG *msg)
{
    DWORD start = GetTickCount();

    while (GetTickCount() - start < patience) {
        while (PeekMessage(msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg->hwnd == window && msg->message == wanted) {
                return 1;
            }
            DispatchMessage(msg);
        }
    }
    return 0;
}

/* The message that ends a request, and whether there is an answer in the room. */
static int answered(const char *name, HANDLE request)
{
    MSG msg;
    int came = request != 0 && next_message(MSG_ANSWER, 10000, &msg);

    w16_line("answer");
    w16_text("f", name);
    w16_dec("number", request != 0);
    if (!came) {
        w16_dec("came", 0);
        w16_flush();
        return 0;
    }
    w16_dec("same", (HANDLE) msg.wParam == request);
    w16_dec("error", WSAGETASYNCERROR(msg.lParam));
    /* With any other error the length is whatever was there. */
    if (WSAGETASYNCERROR(msg.lParam) == 0 || WSAGETASYNCERROR(msg.lParam) == WSAENOBUFS) {
        w16_dec("length", WSAGETASYNCBUFLEN(msg.lParam));
    }
    w16_flush();
    return WSAGETASYNCERROR(msg.lParam) == 0;
}

static void request_lines(void)
{
    HANDLE request;
    MSG msg;

    if (answered("host", WSAAsyncGetHostByName(window, MSG_ANSWER, "www.test.example", room,
                                               sizeof(room)))) {
        host_lines("in_the_room", (const struct hostent FAR *) room);
    }
    answered("unknown_host",
             WSAAsyncGetHostByName(window, MSG_ANSWER, "nobody.test.example", room, sizeof(room)));
    answered("small_room", WSAAsyncGetHostByName(window, MSG_ANSWER, "www.test.example", room, 10));
    if (answered("service",
                 WSAAsyncGetServByName(window, MSG_ANSWER, "discard", "tcp", room, sizeof(room)))) {
        service_lines("in_the_room", (const struct servent FAR *) room);
    }
    if (answered("protocol",
                 WSAAsyncGetProtoByName(window, MSG_ANSWER, "tcp", room, sizeof(room)))) {
        protocol_lines("in_the_room", (const struct protoent FAR *) room);
    }
    request = WSAAsyncGetHostByName(window, MSG_ANSWER, "mute.test.example", room, sizeof(room));
    pause_for(200);
    told("cancel_request", WSACancelAsyncRequest(request));
    told("cancel_again", WSACancelAsyncRequest(request));
    if (next_message(MSG_ANSWER, 1000, &msg)) {
        w16_line("cancelled");
        w16_dec("same", (HANDLE) msg.wParam == request);
        w16_dec("error", WSAGETASYNCERROR(msg.lParam));
        w16_flush();
    }
    told("cancel_nobodys", WSACancelAsyncRequest((HANDLE) 4321));
}

/* Every event there is about a socket until none has come for half a second. */
static void event_lines(const char *when, SOCKET socket)
{
    MSG msg;
    int count = 0;

    while (next_message(MSG_EVENT, 500, &msg)) {
        w16_line("event");
        w16_dec("same", (SOCKET) msg.wParam == socket);
        w16_hex("event", WSAGETSELECTEVENT(msg.lParam), 4);
        w16_dec("error", WSAGETSELECTERROR(msg.lParam));
        w16_flush();
        count++;
    }
    w16_line("events");
    w16_text("f", when);
    w16_dec("n", count);
    w16_flush();
}

static void watch_lines(void)
{
    SOCKET stream = socket(AF_INET, SOCK_STREAM, 0);

    told("watch", WSAAsyncSelect(stream, window, MSG_EVENT, ALL_EVENTS));
    event_lines("watched", stream);
    told("connect", reach(stream, ROUTER, 7));
    event_lines("connected", stream);
    told("send", send(stream, "again", 5, 0));
    event_lines("sent", stream);
    text_line("received", recv(stream, room, 100, 0));
    event_lines("received", stream);
    told("shutdown", shutdown(stream, 1));
    event_lines("shut", stream);
    told("watch_no_more", WSAAsyncSelect(stream, window, 0, 0));
    told("close", closesocket(stream));
    told("watch_closed", WSAAsyncSelect(stream, window, MSG_EVENT, ALL_EVENTS));
}

/* ---- This machine with itself, and the end -------------------------------- */

static void own_lines(void)
{
    SOCKET listening = socket(AF_INET, SOCK_STREAM, 0);
    SOCKET caller = socket(AF_INET, SOCK_STREAM, 0);
    SOCKET called;
    struct sockaddr_in address;
    int size = sizeof(address);

    fill(&address, 0x0100007FUL, 0);
    told("bind", bind(listening, (struct sockaddr *) &address, sizeof(address)));
    told("listen", listen(listening, 1));
    getsockname(listening, (struct sockaddr *) &address, &size);
    told("connect_here", connect(caller, (struct sockaddr *) &address, sizeof(address)));
    called = accept(listening, (struct sockaddr *) &address, &size);
    told("accept", called == INVALID_SOCKET ? -1 : 1);
    address_line("accepted", 0, &address, size, 0);
    send(caller, "own", 3, 0);
    text_line("own", recv(called, room, 100, 0));
    closesocket(listening);
    told("close_caller", closesocket(caller));
    text_line("the_end", recv(called, room, 100, 0));

    told("startup_again", WSAStartup(0x0101, (WSADATA *) room));
    told("cleanup_once", WSACleanup());
    told("still_there", send(called, "x", 1, 0));
    told("cleanup", WSACleanup());
    told("receive_after", recv(called, room, 100, 0));
    told("socket_after", socket(AF_INET, SOCK_STREAM, 0) == INVALID_SOCKET ? -1 : 1);
    told("cleanup_after", WSACleanup());
}

int w16_main(void)
{
    redirect();
    make_window();
    startup_lines();
    number_lines();
    option_lines();
    talk_lines();
    hook_lines();
    name_lines();
    request_lines();
    watch_lines();
    own_lines();
    w16_line("over");
    w16_flush();
    return 0;
}
