/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * WINSOCK, Windows 95's 16-bit Winsock 1.1, for 16-bit programs (ADR-717): our
 * WSOCK32.DLL's calls, in W16HOST's own process, loaded when a program first
 * asks, with their words, structures and pointers in 16 bits. What a program
 * sees is W16SOCK's, measured on Windows 95.
 *
 * Sockets have numbers of this module's, 1, 2, 3 and so on, as handles are
 * wider than a word. A call that waits lets the program's own messages through
 * by a blocking hook, this module's or the program's; this module's lets none
 * through while a name is looked up, or in a select with a limit. WSOCK32's
 * messages, of sockets and of names asked for, go to a window of this module's,
 * which the program's own loop serves: it turns each into one of 16 bits and
 * posts that on.
 */

#include "w16_handlers.h"

#include <stddef.h>

#include "w16_global.h"
#include "win32.h"
#include "winsock_api.h"

void *memset(void *to, int value, unsigned int length);
void *memcpy(void *to, const void *from, unsigned int length);

#define WSAEINPROGRESS 10036U
#define WSAEFAULT 10014U
#define WSAEINVAL 10022U
#define WSAENOTSOCK 10038U
#define WSAENOBUFS 10055U
#define WSAVERNOTSUPPORTED 10092U
#define WSANOTINITIALISED 10093U
#define SO_LINGER 0x0080
#define IPPROTO_IP 0
#define IP_MULTICAST_TTL 3
/* What a room for an answer about a host may take: MAXGETHOSTSTRUCT. */
#define ANSWER_SIZE 1024U
#define NAME_SIZE 256U
#define ADDRESS_SIZE 16U
#define FAR_SIZE 4U
#define SET16_MAX 64U
/* WSADATA in 16 bits: its two versions, texts and numbers, and a pointer nobody fills in. */
#define DATA_DESCRIPTION 4U
#define DATA_DESCRIPTION_SIZE 257U
#define DATA_STATUS (DATA_DESCRIPTION + DATA_DESCRIPTION_SIZE)
#define DATA_STATUS_SIZE 129U
#define DATA_SOCKETS (DATA_STATUS + DATA_STATUS_SIZE)
#define DATA_WRITTEN 394U
/* How many sockets it says there are, which is no limit here. */
#define SOCKETS_SAID 256U
#define VERSION_1_1 0x0101U
#define WM_USER 0x0400U
#define WM_SOCKET (WM_USER + 1U)
#define WM_NAME (WM_USER + 2U)

#define WINDOW_CLASS "W16HOST Winsock"

#pragma pack(push, 2)
typedef struct
{
    char *name;
    char **aliases;
    WORD port;
    char *protocol;
} Service32;

typedef struct
{
    char *name;
    char **aliases;
    short number;
} Protocol32;
#pragma pack(pop)

typedef BOOL(WINAPI *Hook32)(void);

/* clang-format off: one call to a line. */
#define CALLS(X)                                                                                   \
    X(accept, SOCKET, (SOCKET, void *, int *))                                                     \
    X(bind, int, (SOCKET, const void *, int))                                                      \
    X(closesocket, int, (SOCKET))                                                                  \
    X(connect, int, (SOCKET, const void *, int))                                                   \
    X(getpeername, int, (SOCKET, void *, int *))                                                   \
    X(getsockname, int, (SOCKET, void *, int *))                                                   \
    X(getsockopt, int, (SOCKET, int, int, void *, int *))                                          \
    X(htonl, DWORD, (DWORD))                                                                       \
    X(inet_addr, DWORD, (const char *))                                                            \
    X(inet_ntoa, char *, (DWORD))                                                                  \
    X(ioctlsocket, int, (SOCKET, DWORD, DWORD *))                                                  \
    X(listen, int, (SOCKET, int))                                                                  \
    X(recv, int, (SOCKET, void *, int, int))                                                       \
    X(recvfrom, int, (SOCKET, void *, int, int, void *, int *))                                    \
    X(select, int, (int, fd_set *, fd_set *, fd_set *, const TIMEVAL *))                           \
    X(send, int, (SOCKET, const void *, int, int))                                                 \
    X(sendto, int, (SOCKET, const void *, int, int, const void *, int))                            \
    X(setsockopt, int, (SOCKET, int, int, const void *, int))                                      \
    X(shutdown, int, (SOCKET, int))                                                                \
    X(socket, SOCKET, (int, int, int))                                                             \
    X(gethostbyaddr, const HOSTENT *, (const void *, int, int))                                    \
    X(gethostbyname, const HOSTENT *, (const char *))                                              \
    X(getprotobyname, const Protocol32 *, (const char *))                                          \
    X(getprotobynumber, const Protocol32 *, (int))                                                 \
    X(getservbyname, const Service32 *, (const char *, const char *))                              \
    X(getservbyport, const Service32 *, (int, const char *))                                       \
    X(gethostname, int, (char *, int))                                                             \
    X(WSAAsyncSelect, int, (SOCKET, HWND, UINT, LONG))                                             \
    X(WSAAsyncGetHostByAddr, HANDLE, (HWND, UINT, const void *, int, int, char *, int))            \
    X(WSAAsyncGetHostByName, HANDLE, (HWND, UINT, const char *, char *, int))                      \
    X(WSAAsyncGetProtoByName, HANDLE, (HWND, UINT, const char *, char *, int))                     \
    X(WSAAsyncGetProtoByNumber, HANDLE, (HWND, UINT, int, char *, int))                            \
    X(WSAAsyncGetServByName, HANDLE, (HWND, UINT, const char *, const char *, char *, int))        \
    X(WSAAsyncGetServByPort, HANDLE, (HWND, UINT, int, const char *, char *, int))                 \
    X(WSACancelAsyncRequest, int, (HANDLE))                                                        \
    X(WSACancelBlockingCall, int, (void))                                                          \
    X(WSACleanup, int, (void))                                                                     \
    X(WSAGetLastError, int, (void))                                                                \
    X(WSAIsBlocking, BOOL, (void))                                                                 \
    X(WSASetBlockingHook, Hook32, (Hook32))                                                        \
    X(WSAStartup, int, (WORD, WSADATA *))
/* clang-format on */

#define DECLARE_CALL(name, type, arguments) type(WINAPI *name) arguments;
#define NAME_CALL(name, type, arguments) #name,

typedef struct
{
    CALLS(DECLARE_CALL)
} Calls;

/* A socket the program has a number for, and whom its messages go to. */
typedef struct
{
    SOCKET handle;
    HWND window;
    UINT message;
} Numbered;

typedef enum
{
    AnswerHost,
    AnswerService,
    AnswerProtocol
} answer_t;

/* A name asked for with a message. */
typedef struct Request
{
    struct Request *next;
    HANDLE number;
    answer_t kind;
    HWND window;
    UINT message;
    /* Where the program wants the answer, and how much of it there may be. */
    uint32_t far;
    uint32_t size;
    bool over;
    char room[ANSWER_SIZE];
} Request;

/* One task a process (ADR-276), so one of everything. */
static struct
{
    bool tried;
    Calls calls;
    W16Host *host;
    uint32_t starts;
    uint16_t error;
    Numbered *numbered;
    uint32_t count;
    Request *requests;
    HWND window;
    /* WINSOCK's own segment, where a blocking call's answer lies. */
    uint16_t segment;
    /* The program's blocking hook, 0 for this module's own. */
    uint32_t hook;
    /* The registers of the call that waits, and whether messages come through meanwhile. */
    GuestRegs *waiting;
    bool pumps;
    /* Somebody called off a call when none waited: the next one that does is. */
    bool call_off;
} winsock;

/* An answer being laid out for 16-bit code, at the far address its bytes will have. */
typedef struct
{
    uint8_t bytes[2U * ANSWER_SIZE];
    uint32_t used;
    uint32_t far;
} Laid;

static uint16_t selector_of(uint32_t far)
{
    return (uint16_t) (far >> 16);
}

static uint32_t offset_of(uint32_t far)
{
    return far & 0xFFFFU;
}

static bool load(void)
{
    static const char *const names[] = {CALLS(NAME_CALL)};
    HINSTANCE module;
    void **at = (void **) &winsock.calls;

    if (winsock.tried) {
        return winsock.calls.WSAStartup != NULL;
    }
    winsock.tried = true;
    module = LoadLibraryExA("WSOCK32.DLL", 0, 0);
    for (uint32_t i = 0; module != 0 && i < sizeof(names) / sizeof(names[0]); i++) {
        at[i] = (void *) GetProcAddress(module, names[i]);
    }

    return winsock.calls.WSAStartup != NULL;
}

static cpu_next_t answer(GuestRegs *regs, uint16_t value)
{
    w16_set_ax(regs, value);

    return CpuGoOn;
}

static cpu_next_t fail(GuestRegs *regs, uint32_t error)
{
    winsock.error = (uint16_t) error;

    return answer(regs, 0xFFFFU);
}

/* A call's own answer; the last error is only written by one that failed (W16SOCK). */
static cpu_next_t pass(GuestRegs *regs, int value)
{
    if (value == SOCKET_ERROR) {
        return fail(regs, (uint32_t) winsock.calls.WSAGetLastError());
    }

    return answer(regs, (uint16_t) value);
}

static bool is_started(void)
{
    return winsock.starts != 0;
}

static Numbered *find(uint16_t number)
{
    Numbered *socket =
        number != 0 && number <= winsock.count ? &winsock.numbered[number - 1U] : NULL;

    return socket != NULL && socket->handle != INVALID_SOCKET ? socket : NULL;
}

static uint16_t number_of(SOCKET handle)
{
    for (uint32_t i = 0; i < winsock.count; i++) {
        if (winsock.numbered[i].handle == handle) {
            return (uint16_t) (i + 1U);
        }
    }

    return 0;
}

/*
 * The next number, never one that a closed socket had. One accepted from @p like
 * is watched as that is, as in 32 bits (PROVISIONAL: W16SOCK accepted from none
 * that was watched).
 */
static uint16_t number(SOCKET handle, const Numbered *like)
{
    uint32_t size = (winsock.count + 1U) * sizeof(Numbered);
    Numbered *grown = winsock.numbered == NULL
                          ? HeapAlloc(GetProcessHeap(), 0, size)
                          : HeapReAlloc(GetProcessHeap(), 0, winsock.numbered, size);

    if (grown == NULL || winsock.count == 0xFFFEU) {
        winsock.calls.closesocket(handle);
        return 0;
    }
    winsock.numbered = grown;
    grown[winsock.count] = (Numbered) {.handle = handle};
    if (like != NULL) {
        grown[winsock.count].window = like->window;
        grown[winsock.count].message = like->message;
    }

    return (uint16_t) ++winsock.count;
}

/* The program's bytes, or NULL where it has none; an address of 0 is none too. */
static void *bytes_at(uint32_t far, uint32_t size, bool write)
{
    static uint8_t nothing[1];

    if (size == 0) {
        return nothing;
    }

    return far == 0 ? NULL
                    : cpu_host_at(winsock.host->vm, selector_of(far), offset_of(far), size, write);
}

static const char *text_at(uint32_t far)
{
    uint32_t length;

    return far == 0 ? NULL
                    : cpu_string_at(winsock.host->vm, selector_of(far), offset_of(far), &length);
}

/*
 * WSOCK32 runs it again and again while a call waits. This module's own lets
 * one message through each time, where the call is one that does.
 */
static BOOL WINAPI hook32(void)
{
    MSG message;

    if (winsock.call_off) {
        winsock.call_off = false;
        winsock.calls.WSACancelBlockingCall();
        return FALSE;
    }
    if (winsock.waiting == NULL) {
        return FALSE;
    }
    if (winsock.hook != 0) {
        GuestRegs regs = *winsock.waiting;
        cpu_run_t run = w16_call_far(winsock.host, &regs, selector_of(winsock.hook),
                                     (uint16_t) winsock.hook, NULL, 0);

        return run == CpuRunReturned && (regs.eax & 0xFFFFU) != 0;
    }
    if (!winsock.pumps || !PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        return FALSE;
    }
    if (message.message == WM_QUIT) {
        PostQuitMessage((int) message.wParam);
        winsock.calls.WSACancelBlockingCall();
        return FALSE;
    }
    TranslateMessage(&message);
    DispatchMessageA(&message);

    return TRUE;
}

typedef struct
{
    GuestRegs *waiting;
    bool pumps;
} Before;

/* From here on a call may wait. */
static Before begin(GuestRegs *regs, bool pumps)
{
    Before before = {winsock.waiting, winsock.pumps};

    winsock.waiting = regs;
    winsock.pumps = pumps;

    return before;
}

static void end(Before before)
{
    winsock.waiting = before.waiting;
    winsock.pumps = before.pumps;
}

static uint32_t lay(Laid *laid, const void *bytes, uint32_t size)
{
    uint32_t far = laid->far + laid->used;

    if (laid->used + size <= sizeof(laid->bytes)) {
        memcpy(laid->bytes + laid->used, bytes, size);
        laid->used += size;
    }

    return far;
}

static uint32_t lay_text(Laid *laid, const char *text)
{
    return lay(laid, text, (uint32_t) lstrlenA(text) + 1U);
}

static void lay_far(Laid *laid, uint32_t at, uint32_t far)
{
    memcpy(laid->bytes + at, &far, sizeof(far));
}

/* Room for a list of far pointers with its end, all 0 yet; where it is. */
static uint32_t lay_list(Laid *laid, char *const *list)
{
    static const uint8_t zeros[64U * FAR_SIZE];
    uint32_t at = laid->used;
    uint32_t count = 1;

    while (list[count - 1U] != NULL && count < 64U) {
        count++;
    }
    (void) lay(laid, zeros, count * FAR_SIZE);

    return at;
}

static void lay_texts(Laid *laid, uint32_t list_at, char *const *list)
{
    for (uint32_t i = 0; list[i] != NULL; i++) {
        lay_far(laid, list_at + i * FAR_SIZE, lay_text(laid, list[i]));
    }
}

static void put_word(Laid *laid, uint32_t at, uint32_t value)
{
    laid->bytes[at] = (uint8_t) value;
    laid->bytes[at + 1U] = (uint8_t) (value >> 8);
}

/* The structure, both lists, the addresses, its name, the other names. */
static void lay_host(Laid *laid, const HOSTENT *host)
{
    static const uint8_t structure[16];

    (void) lay(laid, structure, sizeof(structure));

    uint32_t aliases = lay_list(laid, host->h_aliases);
    uint32_t addresses = lay_list(laid, host->h_addr_list);

    for (uint32_t i = 0; host->h_addr_list[i] != NULL; i++) {
        lay_far(laid, addresses + i * FAR_SIZE,
                lay(laid, host->h_addr_list[i], (uint32_t) host->h_length));
    }
    lay_far(laid, 0, lay_text(laid, host->h_name));
    lay_far(laid, 4, laid->far + aliases);
    put_word(laid, 8, (uint32_t) host->h_addrtype);
    put_word(laid, 10, (uint32_t) host->h_length);
    lay_far(laid, 12, laid->far + addresses);
    lay_texts(laid, aliases, host->h_aliases);
}

/* The structure, the list, its name, the protocol, the other names. */
static void lay_service(Laid *laid, const Service32 *service)
{
    static const uint8_t structure[14];

    (void) lay(laid, structure, sizeof(structure));

    uint32_t aliases = lay_list(laid, service->aliases);

    lay_far(laid, 0, lay_text(laid, service->name));
    lay_far(laid, 4, laid->far + aliases);
    put_word(laid, 8, service->port);
    lay_far(laid, 10, lay_text(laid, service->protocol));
    lay_texts(laid, aliases, service->aliases);
}

static void lay_protocol(Laid *laid, const Protocol32 *protocol)
{
    static const uint8_t structure[10];

    (void) lay(laid, structure, sizeof(structure));

    uint32_t aliases = lay_list(laid, protocol->aliases);

    lay_far(laid, 0, lay_text(laid, protocol->name));
    lay_far(laid, 4, laid->far + aliases);
    put_word(laid, 8, (uint32_t) protocol->number);
    lay_texts(laid, aliases, protocol->aliases);
}

static void lay_answer(Laid *laid, answer_t kind, const void *found)
{
    switch (kind) {
    case AnswerHost:
        lay_host(laid, found);
        break;
    case AnswerService:
        lay_service(laid, found);
        break;
    case AnswerProtocol:
        lay_protocol(laid, found);
        break;
    }
}

/* Of a host that is not found, and of a lookup that was called off, a program hears one thing. */
static uint32_t name_error(answer_t kind, uint32_t error)
{
    return kind == AnswerHost && error != WSAENOBUFS && error != 0 ? (uint32_t) WSANO_DATA : error;
}

/* A blocking lookup's answer, in WINSOCK's own segment. */
static cpu_next_t give(GuestRegs *regs, answer_t kind, const void *found)
{
    static Laid laid;

    if (found == NULL) {
        uint32_t error = (uint32_t) winsock.calls.WSAGetLastError();

        winsock.error = (uint16_t) (error == WSAEINPROGRESS ? error : name_error(kind, error));
        w16_set_dx_ax(regs, 0);
        return CpuGoOn;
    }
    laid.used = 0;
    laid.far = (uint32_t) winsock.segment << 16;
    lay_answer(&laid, kind, found);
    (void) cpu_write(winsock.host->vm, winsock.segment, 0, laid.bytes, laid.used);
    w16_set_dx_ax(regs, laid.far);

    return CpuGoOn;
}

/* A name's answer has come, or an error: laid out where the program wants it, and told. */
static void tell_name(HANDLE request_number, LPARAM lparam)
{
    static Laid laid;
    Request *request = winsock.requests;
    uint32_t error = HIWORD(lparam);

    while (request != NULL && (request->number != request_number || request->over)) {
        request = request->next;
    }
    if (request == NULL) {
        return;
    }
    laid.used = 0;
    laid.far = request->far;
    if (error == 0) {
        lay_answer(&laid, request->kind, request->room);
        if (laid.used > request->size ||
            !cpu_write(winsock.host->vm, selector_of(request->far), offset_of(request->far),
                       laid.bytes, laid.used)) {
            error = WSAENOBUFS;
        }
    }
    request->over = true;
    PostMessageA(request->window, request->message, (WPARAM) request->number,
                 MAKELPARAM(laid.used, name_error(request->kind, error)));
}

static LRESULT WINAPI window_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    const Numbered *socket;

    switch (message) {
    case WM_SOCKET:
        socket = find(number_of((SOCKET) wparam));
        if (socket != NULL) {
            PostMessageA(socket->window, socket->message, number_of((SOCKET) wparam), lparam);
        }
        return 0;
    case WM_NAME:
        tell_name((HANDLE) wparam, lparam);
        return 0;
    default:
        return DefWindowProcA(window, message, wparam, lparam);
    }
}

static HWND own_window(void)
{
    if (winsock.window == 0) {
        WNDCLASSA class = {.lpfnWndProc = window_procedure,
                           .hInstance = GetModuleHandleA(0),
                           .lpszClassName = WINDOW_CLASS};

        (void) RegisterClassA(&class);
        winsock.window =
            CreateWindowExA(0, WINDOW_CLASS, "", 0, 0, 0, 0, 0, 0, 0, class.hInstance, 0);
    }

    return winsock.window;
}

/* Version 1.1 is given to whoever asks for it or a later one (W16SOCK). */
cpu_next_t wsk16_WSAStartup(W16Host *host, GuestRegs *regs)
{
    static const uint16_t sockets = SOCKETS_SAID;
    static WSADATA data;
    uint32_t far = w16_arg32(host, regs, 0);
    uint16_t version = w16_arg16(host, regs, 4);
    uint8_t *to;

    winsock.host = host;
    if (!load()) {
        return answer(regs, WSAVERNOTSUPPORTED);
    }
    if ((version & 0xFFU) == 0 || version == 0x0001U) {
        return answer(regs, WSAVERNOTSUPPORTED);
    }
    to = bytes_at(far, DATA_WRITTEN, true);
    if (to == NULL) {
        return answer(regs, WSAEFAULT);
    }

    int error = winsock.calls.WSAStartup(VERSION_1_1, &data);

    if (error != 0) {
        return answer(regs, (uint16_t) error);
    }
    if (winsock.starts++ == 0) {
        winsock.calls.WSASetBlockingHook(hook32);
        winsock.segment = w16_global_selector(w16_global_alloc(
            host->global, W16_GMEM_ZEROINIT, 2U * ANSWER_SIZE));
    }
    memcpy(to, &data.wVersion, 2);
    memcpy(to + 2, &data.wHighVersion, 2);
    lstrcpyA((char *) to + DATA_DESCRIPTION, data.szDescription);
    lstrcpyA((char *) to + DATA_STATUS, data.szSystemStatus);
    memcpy(to + DATA_SOCKETS, &sockets, 2);
    memcpy(to + DATA_SOCKETS + 2U, &data.iMaxUdpDg, 2);

    return answer(regs, 0);
}

static void forget_all(void)
{
    Request *request = winsock.requests;

    while (request != NULL) {
        Request *next = request->next;

        HeapFree(GetProcessHeap(), 0, request);
        request = next;
    }
    winsock.requests = NULL;
    for (uint32_t i = 0; i < winsock.count; i++) {
        winsock.numbered[i].handle = INVALID_SOCKET;
    }
    winsock.hook = 0;
}

cpu_next_t wsk16_WSACleanup(W16Host *host, GuestRegs *regs)
{
    (void) host;
    if (!is_started()) {
        return fail(regs, WSANOTINITIALISED);
    }
    if (winsock.calls.WSAIsBlocking()) {
        return pass(regs, winsock.calls.WSACleanup());
    }
    if (winsock.starts == 1U) {
        for (Request *request = winsock.requests; request != NULL; request = request->next) {
            if (!request->over) {
                (void) winsock.calls.WSACancelAsyncRequest(request->number);
            }
        }
        forget_all();
    }
    winsock.starts--;

    return pass(regs, winsock.calls.WSACleanup());
}

cpu_next_t wsk16_WSAGetLastError(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, winsock.error);
}

cpu_next_t wsk16_WSASetLastError(W16Host *host, GuestRegs *regs)
{
    winsock.error = w16_arg16(host, regs, 0);

    return CpuGoOn;
}

cpu_next_t wsk16_WSAIsBlocking(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, is_started() && winsock.calls.WSAIsBlocking() ? 1U : 0);
}

cpu_next_t wsk16_WSACancelBlockingCall(W16Host *host, GuestRegs *regs)
{
    (void) host;
    if (!is_started()) {
        return fail(regs, WSANOTINITIALISED);
    }
    if (winsock.calls.WSAIsBlocking()) {
        return pass(regs, winsock.calls.WSACancelBlockingCall());
    }
    winsock.call_off = true;

    return answer(regs, 0);
}

/* The hook before: this module's own has an address too, which is no code of anybody's. */
cpu_next_t wsk16_WSASetBlockingHook(W16Host *host, GuestRegs *regs)
{
    uint32_t hook = w16_arg32(host, regs, 0);
    uint32_t own = (uint32_t) winsock.segment << 16 | (2U * ANSWER_SIZE - 1U);
    uint32_t before = winsock.hook != 0 ? winsock.hook : own;

    if (!is_started()) {
        winsock.error = WSANOTINITIALISED;
        w16_set_dx_ax(regs, 0);
        return CpuGoOn;
    }
    winsock.hook = hook == own ? 0 : hook;
    w16_set_dx_ax(regs, before);

    return CpuGoOn;
}

cpu_next_t wsk16_WSAUnhookBlockingHook(W16Host *host, GuestRegs *regs)
{
    (void) host;
    winsock.hook = 0;

    return answer(regs, 0);
}

cpu_next_t wsk16_socket(W16Host *host, GuestRegs *regs)
{
    int protocol = (int16_t) w16_arg16(host, regs, 0);
    int type = (int16_t) w16_arg16(host, regs, 2);
    int family = (int16_t) w16_arg16(host, regs, 4);

    if (!is_started()) {
        return fail(regs, WSANOTINITIALISED);
    }

    SOCKET made = winsock.calls.socket(family, type, protocol);

    if (made == INVALID_SOCKET) {
        return pass(regs, SOCKET_ERROR);
    }

    uint16_t given = number(made, NULL);

    return given != 0 ? answer(regs, given) : fail(regs, WSAENOBUFS);
}

/* The socket a call names, or NULL with the call's answer in the registers. */
static Numbered *named(GuestRegs *regs, uint16_t given)
{
    Numbered *socket = is_started() ? find(given) : NULL;

    if (socket == NULL) {
        (void) fail(regs, is_started() ? WSAENOTSOCK : WSANOTINITIALISED);
    }

    return socket;
}

cpu_next_t wsk16_closesocket(W16Host *host, GuestRegs *regs)
{
    Numbered *socket = named(regs, w16_arg16(host, regs, 0));
    int closed;

    if (socket == NULL) {
        return CpuGoOn;
    }
    closed = winsock.calls.closesocket(socket->handle);
    if (closed == 0) {
        socket->handle = INVALID_SOCKET;
    }

    return pass(regs, closed);
}

typedef int(WINAPI *NameCall)(SOCKET, const void *, int);

static cpu_next_t call_with_address(W16Host *host, GuestRegs *regs, NameCall call)
{
    int length = (int16_t) w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    const Numbered *socket = named(regs, w16_arg16(host, regs, 6));
    const void *address = length > 0 ? bytes_at(far, (uint32_t) length, false) : NULL;

    if (socket == NULL) {
        return CpuGoOn;
    }
    if (address == NULL) {
        return fail(regs, WSAEFAULT);
    }

    Before before = begin(regs, true);
    int done = call(socket->handle, address, length);

    end(before);

    return pass(regs, done);
}

cpu_next_t wsk16_bind(W16Host *host, GuestRegs *regs)
{
    return call_with_address(host, regs, winsock.calls.bind);
}

cpu_next_t wsk16_connect(W16Host *host, GuestRegs *regs)
{
    return call_with_address(host, regs, winsock.calls.connect);
}

/* Where a program wants an address, if it does: its room, and the word with how much there is. */
typedef struct
{
    uint8_t address[ADDRESS_SIZE];
    int length;
    uint32_t far;
    uint32_t length_far;
} Wish;

static bool read_wish(W16Host *host, Wish *wish, uint32_t far, uint32_t length_far)
{
    uint16_t length = 0;

    wish->far = far;
    wish->length_far = length_far;
    if (far == 0 || length_far == 0) {
        return true;
    }
    if (!cpu_read16(host->vm, selector_of(length_far), offset_of(length_far), &length)) {
        return false;
    }
    wish->length = (int16_t) length;

    return true;
}

static void grant_wish(W16Host *host, const Wish *wish)
{
    if (wish->far == 0 || wish->length_far == 0) {
        return;
    }
    (void) cpu_write(host->vm, selector_of(wish->far), offset_of(wish->far), wish->address,
                     (uint32_t) (wish->length < (int) ADDRESS_SIZE ? wish->length
                                                                    : (int) ADDRESS_SIZE));
    (void) cpu_write16(host->vm, selector_of(wish->length_far), offset_of(wish->length_far),
                       (uint16_t) wish->length);
}

cpu_next_t wsk16_accept(W16Host *host, GuestRegs *regs)
{
    static Wish wish;
    const Numbered *socket = named(regs, w16_arg16(host, regs, 8));
    bool right = read_wish(host, &wish, w16_arg32(host, regs, 4), w16_arg32(host, regs, 0));
    bool wants = wish.far != 0 && wish.length_far != 0;
    Numbered listener;

    if (socket == NULL) {
        return CpuGoOn;
    }
    if (!right) {
        return fail(regs, WSAEFAULT);
    }
    listener = *socket;

    Before before = begin(regs, true);
    SOCKET made = winsock.calls.accept(listener.handle, wants ? wish.address : NULL,
                                       wants ? &wish.length : NULL);

    end(before);
    if (made == INVALID_SOCKET) {
        return pass(regs, SOCKET_ERROR);
    }
    grant_wish(host, &wish);

    uint16_t given = number(made, &listener);

    return given != 0 ? answer(regs, given) : fail(regs, WSAENOBUFS);
}

typedef int(WINAPI *AskCall)(SOCKET, void *, int *);

static cpu_next_t ask_address(W16Host *host, GuestRegs *regs, AskCall call)
{
    static Wish wish;
    const Numbered *socket = named(regs, w16_arg16(host, regs, 8));
    int done;

    if (socket == NULL) {
        return CpuGoOn;
    }
    if (!read_wish(host, &wish, w16_arg32(host, regs, 4), w16_arg32(host, regs, 0)) ||
        wish.far == 0 || wish.length_far == 0) {
        return fail(regs, WSAEFAULT);
    }
    done = call(socket->handle, wish.address, &wish.length);
    if (done == 0) {
        grant_wish(host, &wish);
    }

    return pass(regs, done);
}

cpu_next_t wsk16_getpeername(W16Host *host, GuestRegs *regs)
{
    return ask_address(host, regs, winsock.calls.getpeername);
}

cpu_next_t wsk16_getsockname(W16Host *host, GuestRegs *regs)
{
    return ask_address(host, regs, winsock.calls.getsockname);
}

cpu_next_t wsk16_listen(W16Host *host, GuestRegs *regs)
{
    const Numbered *socket = named(regs, w16_arg16(host, regs, 2));

    return socket == NULL ? CpuGoOn
                          : pass(regs, winsock.calls.listen(socket->handle,
                                                            (int16_t) w16_arg16(host, regs, 0)));
}

cpu_next_t wsk16_shutdown(W16Host *host, GuestRegs *regs)
{
    const Numbered *socket = named(regs, w16_arg16(host, regs, 2));

    return socket == NULL ? CpuGoOn
                          : pass(regs, winsock.calls.shutdown(socket->handle,
                                                              (int16_t) w16_arg16(host, regs, 0)));
}

static cpu_next_t move(GuestRegs *regs, uint16_t given, uint32_t far, int length, int flags,
                       bool sends, Wish *from, const void *to, int to_length)
{
    const Numbered *socket = named(regs, given);
    void *bytes = length >= 0 ? bytes_at(far, (uint32_t) length, !sends) : NULL;
    int moved;

    if (socket == NULL) {
        return CpuGoOn;
    }
    if (bytes == NULL) {
        return fail(regs, WSAEFAULT);
    }

    Before before = begin(regs, true);

    if (sends) {
        moved = to != NULL
                    ? winsock.calls.sendto(socket->handle, bytes, length, flags, to, to_length)
                    : winsock.calls.send(socket->handle, bytes, length, flags);
    } else {
        moved = from != NULL ? winsock.calls.recvfrom(socket->handle, bytes, length, flags,
                                                      from->address, &from->length)
                             : winsock.calls.recv(socket->handle, bytes, length, flags);
    }
    end(before);
    if (moved != SOCKET_ERROR && from != NULL) {
        grant_wish(winsock.host, from);
    }

    return pass(regs, moved);
}

cpu_next_t wsk16_recv(W16Host *host, GuestRegs *regs)
{
    return move(regs, w16_arg16(host, regs, 8), w16_arg32(host, regs, 4),
                (int16_t) w16_arg16(host, regs, 2), w16_arg16(host, regs, 0), false, NULL, NULL,
                0);
}

cpu_next_t wsk16_send(W16Host *host, GuestRegs *regs)
{
    return move(regs, w16_arg16(host, regs, 8), w16_arg32(host, regs, 4),
                (int16_t) w16_arg16(host, regs, 2), w16_arg16(host, regs, 0), true, NULL, NULL, 0);
}

cpu_next_t wsk16_recvfrom(W16Host *host, GuestRegs *regs)
{
    static Wish wish;
    bool right = read_wish(host, &wish, w16_arg32(host, regs, 4), w16_arg32(host, regs, 0));
    bool wants = wish.far != 0 && wish.length_far != 0;

    if (!right) {
        return fail(regs, WSAEFAULT);
    }

    return move(regs, w16_arg16(host, regs, 16), w16_arg32(host, regs, 12),
                (int16_t) w16_arg16(host, regs, 10), w16_arg16(host, regs, 8), false,
                wants ? &wish : NULL, NULL, 0);
}

cpu_next_t wsk16_sendto(W16Host *host, GuestRegs *regs)
{
    int to_length = (int16_t) w16_arg16(host, regs, 0);
    uint32_t to_far = w16_arg32(host, regs, 2);
    const void *to = to_far != 0 && to_length > 0
                         ? bytes_at(to_far, (uint32_t) to_length, false)
                         : NULL;

    return move(regs, w16_arg16(host, regs, 14), w16_arg32(host, regs, 10),
                (int16_t) w16_arg16(host, regs, 8), w16_arg16(host, regs, 6), true, NULL, to,
                to_length);
}

cpu_next_t wsk16_ioctlsocket(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint32_t command = w16_arg32(host, regs, 4);
    const Numbered *socket = named(regs, w16_arg16(host, regs, 8));
    DWORD *value = bytes_at(far, sizeof(DWORD), true);

    return socket == NULL
               ? CpuGoOn
               : pass(regs, winsock.calls.ioctlsocket(socket->handle, command, value));
}

/* An int is a word; SO_LINGER two of them, and a group's TTL four bytes for whoever asks for them. */
static bool is_word(int level, int option)
{
    return !(level == SOL_SOCKET && option == SO_LINGER);
}

cpu_next_t wsk16_getsockopt(W16Host *host, GuestRegs *regs)
{
    uint32_t length_far = w16_arg32(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 4);
    int option = w16_arg16(host, regs, 8);
    int level = w16_arg16(host, regs, 10);
    const Numbered *socket = named(regs, w16_arg16(host, regs, 12));
    uint16_t room = 0;
    uint32_t wanted = is_word(level, option) ? 2U : 4U;
    DWORD value = 0;
    int length = sizeof(value);
    int done;

    if (socket == NULL) {
        return CpuGoOn;
    }
    if (far == 0 || length_far == 0 ||
        !cpu_read16(host->vm, selector_of(length_far), offset_of(length_far), &room) ||
        room < wanted) {
        return fail(regs, WSAEFAULT);
    }
    if (level == IPPROTO_IP && option == IP_MULTICAST_TTL && room >= sizeof(value)) {
        wanted = sizeof(value);
    }
    done = winsock.calls.getsockopt(socket->handle, level, option, &value, &length);
    if (done == 0) {
        (void) cpu_write(host->vm, selector_of(far), offset_of(far), &value, wanted);
        (void) cpu_write16(host->vm, selector_of(length_far), offset_of(length_far),
                           (uint16_t) wanted);
    }

    return pass(regs, done);
}

cpu_next_t wsk16_setsockopt(W16Host *host, GuestRegs *regs)
{
    int length = (int16_t) w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    int option = w16_arg16(host, regs, 6);
    int level = w16_arg16(host, regs, 8);
    const Numbered *socket = named(regs, w16_arg16(host, regs, 10));
    const void *bytes = length >= 2 ? bytes_at(far, (uint32_t) length, false) : NULL;
    DWORD value = 0;

    if (socket == NULL) {
        return CpuGoOn;
    }
    if (bytes == NULL) {
        return fail(regs, WSAEFAULT);
    }
    if (!is_word(level, option) && length < 4) {
        /* It says that it did (W16SOCK). */
        return answer(regs, 0);
    }
    if (is_word(level, option) && length < 4) {
        memcpy(&value, bytes, 2);
        bytes = &value;
        length = sizeof(value);
    } else if (is_word(level, option) && level != IPPROTO_IP) {
        memcpy(&value, bytes, 2);
        bytes = &value;
    }

    return pass(regs, winsock.calls.setsockopt(socket->handle, level, option, bytes, length));
}

static bool read_set(W16Host *host, uint32_t far, fd_set *set, uint32_t *error)
{
    uint16_t words[1U + SET16_MAX];
    uint16_t count = 0;

    set->fd_count = 0;
    if (far == 0) {
        return true;
    }
    if (!cpu_read16(host->vm, selector_of(far), offset_of(far), &count) || count > SET16_MAX ||
        !cpu_read(host->vm, selector_of(far), offset_of(far), words, 2U + 2U * count)) {
        *error = WSAEFAULT;
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        const Numbered *socket = find(words[1U + i]);

        if (socket == NULL) {
            *error = WSAENOTSOCK;
            return false;
        }
        set->fd_array[set->fd_count++] = socket->handle;
    }

    return true;
}

static void write_set(W16Host *host, uint32_t far, const fd_set *set)
{
    uint16_t words[1U + SET16_MAX];

    if (far == 0) {
        return;
    }
    words[0] = (uint16_t) set->fd_count;
    for (uint32_t i = 0; i < set->fd_count; i++) {
        words[1U + i] = number_of(set->fd_array[i]);
    }
    (void) cpu_write(host->vm, selector_of(far), offset_of(far), words, 2U + 2U * set->fd_count);
}

cpu_next_t wsk16_select(W16Host *host, GuestRegs *regs)
{
    static fd_set sets[3];
    const uint32_t fars[3] = {w16_arg32(host, regs, 12), w16_arg32(host, regs, 8),
                              w16_arg32(host, regs, 4)};
    uint32_t time_far = w16_arg32(host, regs, 0);
    TIMEVAL time;
    uint32_t error = 0;
    int ready;

    if (!is_started()) {
        return fail(regs, WSANOTINITIALISED);
    }
    for (uint32_t i = 0; i < 3U; i++) {
        if (!read_set(host, fars[i], &sets[i], &error)) {
            return fail(regs, error);
        }
    }
    if (time_far != 0 &&
        !cpu_read(host->vm, selector_of(time_far), offset_of(time_far), &time, sizeof(time))) {
        return fail(regs, WSAEFAULT);
    }

    /* Messages come through where there is no limit alone (W16SOCK). */
    Before before = begin(regs, time_far == 0);

    ready = winsock.calls.select(0, fars[0] != 0 ? &sets[0] : NULL, fars[1] != 0 ? &sets[1] : NULL,
                                 fars[2] != 0 ? &sets[2] : NULL, time_far != 0 ? &time : NULL);
    end(before);
    for (uint32_t i = 0; i < 3U; i++) {
        /* A call that fails leaves none in them (W16SOCK). */
        sets[i].fd_count = ready != SOCKET_ERROR ? sets[i].fd_count : 0;
        write_set(host, fars[i], &sets[i]);
    }

    return pass(regs, ready);
}

cpu_next_t wsk16___WSAFDIsSet(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint16_t wanted = w16_arg16(host, regs, 4);
    uint16_t count = 0;
    uint16_t one = 0;
    bool is_set = false;

    (void) cpu_read16(host->vm, selector_of(far), offset_of(far), &count);
    for (uint32_t i = 0; i < count && i < SET16_MAX && !is_set; i++) {
        is_set = cpu_read16(host->vm, selector_of(far), offset_of(far) + 2U + 2U * i, &one) &&
                 one == wanted;
    }

    return answer(regs, is_set ? 1U : 0);
}

cpu_next_t wsk16_swap_word(W16Host *host, GuestRegs *regs)
{
    uint16_t value = w16_arg16(host, regs, 0);

    return answer(regs, (uint16_t) (value << 8 | value >> 8));
}

cpu_next_t wsk16_swap_long(W16Host *host, GuestRegs *regs)
{
    uint32_t value = w16_arg32(host, regs, 0);

    w16_set_dx_ax(regs, load() ? winsock.calls.htonl(value) : 0);

    return CpuGoOn;
}

cpu_next_t wsk16_inet_addr(W16Host *host, GuestRegs *regs)
{
    const char *text;

    winsock.host = host;
    text = text_at(w16_arg32(host, regs, 0));
    w16_set_dx_ax(regs, load() && text != NULL ? winsock.calls.inet_addr(text) : INADDR_NONE);

    return CpuGoOn;
}

cpu_next_t wsk16_inet_ntoa(W16Host *host, GuestRegs *regs)
{
    const char *text = is_started() ? winsock.calls.inet_ntoa(w16_arg32(host, regs, 0)) : NULL;
    /* Behind any answer about a host. */
    uint32_t at = 2U * ANSWER_SIZE - 32U;

    if (text == NULL) {
        w16_set_dx_ax(regs, 0);
        return CpuGoOn;
    }
    (void) cpu_write(host->vm, winsock.segment, at, text, (uint32_t) lstrlenA(text) + 1U);
    w16_set_dx_ax(regs, (uint32_t) winsock.segment << 16 | at);

    return CpuGoOn;
}

cpu_next_t wsk16_gethostname(W16Host *host, GuestRegs *regs)
{
    int length = (int16_t) w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    char *name = length > 0 ? bytes_at(far, (uint32_t) length, true) : NULL;

    if (!is_started()) {
        return fail(regs, WSANOTINITIALISED);
    }

    return name == NULL ? fail(regs, WSAEFAULT)
                        : pass(regs, winsock.calls.gethostname(name, length));
}

/* A lookup may begin: what to answer where Winsock was not started. */
static bool may_look_up(GuestRegs *regs)
{
    if (!is_started()) {
        winsock.error = WSANOTINITIALISED;
        w16_set_dx_ax(regs, 0);
    }

    return is_started();
}

cpu_next_t wsk16_gethostbyname(W16Host *host, GuestRegs *regs)
{
    const HOSTENT *found;

    if (!may_look_up(regs)) {
        return CpuGoOn;
    }

    Before before = begin(regs, false);

    found = winsock.calls.gethostbyname(text_at(w16_arg32(host, regs, 0)));
    end(before);

    return give(regs, AnswerHost, found);
}

cpu_next_t wsk16_gethostbyaddr(W16Host *host, GuestRegs *regs)
{
    int type = (int16_t) w16_arg16(host, regs, 0);
    int length = (int16_t) w16_arg16(host, regs, 2);
    const HOSTENT *found;

    if (!may_look_up(regs)) {
        return CpuGoOn;
    }

    Before before = begin(regs, false);

    found = winsock.calls.gethostbyaddr(bytes_at(w16_arg32(host, regs, 4), 4, false), length, type);
    end(before);

    return give(regs, AnswerHost, found);
}

cpu_next_t wsk16_getservbyname(W16Host *host, GuestRegs *regs)
{
    return may_look_up(regs)
               ? give(regs, AnswerService,
                      winsock.calls.getservbyname(text_at(w16_arg32(host, regs, 4)),
                                                  text_at(w16_arg32(host, regs, 0))))
               : CpuGoOn;
}

cpu_next_t wsk16_getservbyport(W16Host *host, GuestRegs *regs)
{
    return may_look_up(regs)
               ? give(regs, AnswerService,
                      winsock.calls.getservbyport(w16_arg16(host, regs, 4),
                                                  text_at(w16_arg32(host, regs, 0))))
               : CpuGoOn;
}

cpu_next_t wsk16_getprotobyname(W16Host *host, GuestRegs *regs)
{
    return may_look_up(regs)
               ? give(regs, AnswerProtocol,
                      winsock.calls.getprotobyname(text_at(w16_arg32(host, regs, 0))))
               : CpuGoOn;
}

cpu_next_t wsk16_getprotobynumber(W16Host *host, GuestRegs *regs)
{
    return may_look_up(regs)
               ? give(regs, AnswerProtocol,
                      winsock.calls.getprotobynumber((int16_t) w16_arg16(host, regs, 0)))
               : CpuGoOn;
}

cpu_next_t wsk16_WSAAsyncSelect(W16Host *host, GuestRegs *regs)
{
    LONG events = (LONG) w16_arg32(host, regs, 0);
    UINT message = w16_arg16(host, regs, 4);
    HWND window = (HWND) (uintptr_t) w16_window32(host, w16_arg16(host, regs, 6));
    Numbered *socket = named(regs, w16_arg16(host, regs, 8));

    if (socket == NULL) {
        return CpuGoOn;
    }
    if (!IsWindow(window)) {
        return fail(regs, WSAEINVAL);
    }

    Numbered before = *socket;

    socket->window = window;
    socket->message = message;
    if (winsock.calls.WSAAsyncSelect(socket->handle, own_window(), WM_SOCKET, events) != 0) {
        *socket = before;
        return pass(regs, SOCKET_ERROR);
    }

    return answer(regs, 0);
}

/* A request about to be asked, with the program's room at @p far; NULL with 0 in the registers. */
static Request *new_request(W16Host *host, GuestRegs *regs, answer_t kind, uint16_t window,
                            uint16_t message, uint32_t far, uint16_t size)
{
    Request *request = NULL;

    w16_set_ax(regs, 0);
    if (!is_started()) {
        winsock.error = WSANOTINITIALISED;
        return NULL;
    }
    request = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*request));
    if (request == NULL) {
        winsock.error = WSAENOBUFS;
        return NULL;
    }
    request->kind = kind;
    request->window = (HWND) (uintptr_t) w16_window32(host, window);
    request->message = message;
    request->far = far;
    request->size = size;

    return request;
}

static cpu_next_t asked(GuestRegs *regs, Request *request, HANDLE given)
{
    if (given == 0) {
        winsock.error = (uint16_t) winsock.calls.WSAGetLastError();
        HeapFree(GetProcessHeap(), 0, request);
        return answer(regs, 0);
    }
    request->number = given;
    request->next = winsock.requests;
    winsock.requests = request;

    return answer(regs, (uint16_t) (uintptr_t) given);
}

cpu_next_t wsk16_WSAAsyncGetHostByName(W16Host *host, GuestRegs *regs)
{
    Request *request =
        new_request(host, regs, AnswerHost, w16_arg16(host, regs, 12), w16_arg16(host, regs, 10),
                    w16_arg32(host, regs, 2), w16_arg16(host, regs, 0));

    return request == NULL
               ? CpuGoOn
               : asked(regs, request,
                       winsock.calls.WSAAsyncGetHostByName(own_window(), WM_NAME,
                                                           text_at(w16_arg32(host, regs, 6)),
                                                           request->room, ANSWER_SIZE));
}

cpu_next_t wsk16_WSAAsyncGetHostByAddr(W16Host *host, GuestRegs *regs)
{
    Request *request =
        new_request(host, regs, AnswerHost, w16_arg16(host, regs, 16), w16_arg16(host, regs, 14),
                    w16_arg32(host, regs, 2), w16_arg16(host, regs, 0));

    return request == NULL
               ? CpuGoOn
               : asked(regs, request,
                       winsock.calls.WSAAsyncGetHostByAddr(
                           own_window(), WM_NAME, bytes_at(w16_arg32(host, regs, 10), 4, false),
                           (int16_t) w16_arg16(host, regs, 8), (int16_t) w16_arg16(host, regs, 6),
                           request->room, ANSWER_SIZE));
}

cpu_next_t wsk16_WSAAsyncGetProtoByName(W16Host *host, GuestRegs *regs)
{
    Request *request = new_request(host, regs, AnswerProtocol, w16_arg16(host, regs, 12),
                                   w16_arg16(host, regs, 10), w16_arg32(host, regs, 2),
                                   w16_arg16(host, regs, 0));

    return request == NULL
               ? CpuGoOn
               : asked(regs, request,
                       winsock.calls.WSAAsyncGetProtoByName(own_window(), WM_NAME,
                                                            text_at(w16_arg32(host, regs, 6)),
                                                            request->room, ANSWER_SIZE));
}

cpu_next_t wsk16_WSAAsyncGetProtoByNumber(W16Host *host, GuestRegs *regs)
{
    Request *request = new_request(host, regs, AnswerProtocol, w16_arg16(host, regs, 10),
                                   w16_arg16(host, regs, 8), w16_arg32(host, regs, 2),
                                   w16_arg16(host, regs, 0));

    return request == NULL
               ? CpuGoOn
               : asked(regs, request,
                       winsock.calls.WSAAsyncGetProtoByNumber(
                           own_window(), WM_NAME, (int16_t) w16_arg16(host, regs, 6), request->room,
                           ANSWER_SIZE));
}

cpu_next_t wsk16_WSAAsyncGetServByName(W16Host *host, GuestRegs *regs)
{
    Request *request = new_request(host, regs, AnswerService, w16_arg16(host, regs, 16),
                                   w16_arg16(host, regs, 14), w16_arg32(host, regs, 2),
                                   w16_arg16(host, regs, 0));

    return request == NULL
               ? CpuGoOn
               : asked(regs, request,
                       winsock.calls.WSAAsyncGetServByName(
                           own_window(), WM_NAME, text_at(w16_arg32(host, regs, 10)),
                           text_at(w16_arg32(host, regs, 6)), request->room, ANSWER_SIZE));
}

cpu_next_t wsk16_WSAAsyncGetServByPort(W16Host *host, GuestRegs *regs)
{
    Request *request = new_request(host, regs, AnswerService, w16_arg16(host, regs, 14),
                                   w16_arg16(host, regs, 12), w16_arg32(host, regs, 2),
                                   w16_arg16(host, regs, 0));

    return request == NULL
               ? CpuGoOn
               : asked(regs, request,
                       winsock.calls.WSAAsyncGetServByPort(
                           own_window(), WM_NAME, w16_arg16(host, regs, 10),
                           text_at(w16_arg32(host, regs, 6)), request->room, ANSWER_SIZE));
}

/* It is over all the same, and told as a name that has no answer (W16SOCK). */
cpu_next_t wsk16_WSACancelAsyncRequest(W16Host *host, GuestRegs *regs)
{
    uint16_t given = w16_arg16(host, regs, 0);
    Request *request = winsock.requests;

    while (request != NULL && (uint16_t) (uintptr_t) request->number != given) {
        request = request->next;
    }
    if (request == NULL || !is_started()) {
        return fail(regs, is_started() ? WSAEINVAL : WSANOTINITIALISED);
    }
    if (!request->over) {
        request->over = true;
        (void) winsock.calls.WSACancelAsyncRequest(request->number);
        PostMessageA(request->window, request->message, given, MAKELPARAM(0, WSANO_DATA));
    }

    return answer(regs, 0);
}
