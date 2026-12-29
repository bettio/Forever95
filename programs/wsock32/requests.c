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
 * Names asked for with a message (ADR-713). Each request is a thread of its
 * own, which looks the name up as a call that waits does, lays the answer out
 * in the program's room and posts what came of it: the request's number, and
 * the answer's length with the error above it (Q114ASH). It ends then.
 */

#include "requests.h"

#include "names.h"
#include "services.h"

/* A message carries the number to programs of 16 bits too. */
#define LAST_NUMBER 0xFFFFUL
/* How long a queue that is full is left alone before the next try (PROVISIONAL). */
#define FULL_QUEUE_WAIT 50UL
#define HOST_ALIGNMENT 8U

typedef BOOL(WINAPI *PostMessageCall)(HWND, UINT, WPARAM, LPARAM);
typedef BOOL(WINAPI *IsWindowCall)(HWND);

typedef struct Request Request;

/* What a program asks for, and how it is to be told. */
typedef struct Question
{
    DWORD (*find)(Request *request);
    HWND window;
    UINT message;
    /* Each NULL when the program gave none. */
    const char *name;
    const char *protocol;
    /* An address, a port or a protocol's number; an address has a length and a kind as well. */
    DWORD number;
    int length;
    int type;
    char *room;
    int size;
} Question;

/* An answer in one piece. What points into it does so where the program will have it. */
typedef struct Packed
{
    char bytes[HOST_ANSWER_SIZE];
    UINT used;
    char *room;
} Packed;

struct Request
{
    Request *next;
    DWORD number;
    BOOL cancelled;
    /* This DLL once more, so that it stays while the thread runs its code. */
    HINSTANCE library;
    Question question;
    /* The lookups' own, as if the program's thread waited in them. */
    WinsockThread waits;
    union
    {
        HostAnswer host;
        ServiceAnswer service;
    } found;
    Packed packed;
    /* The question's names, which the program may forget. */
    char texts[];
};

static CRITICAL_SECTION lock;
static Request *requests;
static DWORD last_number;

/* USER32's, looked for at the first request: a program without windows does without it. */
static PostMessageCall post_message;
static IsWindowCall is_window;

void requests_start(void)
{
    InitializeCriticalSection(&lock);
}

void requests_end(void)
{
    DeleteCriticalSection(&lock);
}

static char *pack(Packed *packed, const void *bytes, UINT length)
{
    char *place = packed->room + packed->used;

    memcpy(packed->bytes + packed->used, bytes, length);
    packed->used += length;

    return place;
}

static char *pack_text(Packed *packed, const char *text)
{
    return pack(packed, text, text_length(text) + 1U);
}

/* Room for so many pointers and the 0 behind them, which is there already. */
static UINT pack_list(Packed *packed, UINT count)
{
    UINT at = packed->used;

    packed->used += (count + 1U) * sizeof(char *);

    return at;
}

/* The lists of services and protocols are at odd places, so a pointer goes in as bytes. */
static void point(Packed *packed, UINT list, UINT index, const char *to)
{
    memcpy(packed->bytes + list + index * sizeof(to), &to, sizeof(to));
}

/* The structure, both lists, the addresses, the names: as long as 8 divides (Q114ASH). */
static void pack_host(Packed *packed, const HostAnswer *answer)
{
    HOSTENT host = answer->host;

    packed->used = sizeof(host);

    UINT aliases = pack_list(packed, answer->aliases_count);
    UINT addresses = pack_list(packed, answer->addresses_count);

    host.h_aliases = (char **) (packed->room + aliases);
    host.h_addr_list = (char **) (packed->room + addresses);
    for (UINT i = 0; i < answer->addresses_count; i++) {
        point(packed, addresses, i, pack(packed, answer->addresses[i], sizeof(DWORD)));
    }
    host.h_name = pack_text(packed, answer->host.h_name);
    for (UINT i = 0; i < answer->aliases_count; i++) {
        point(packed, aliases, i, pack_text(packed, answer->aliases[i]));
    }
    memcpy(packed->bytes, &host, sizeof(host));
    packed->used = (packed->used + HOST_ALIGNMENT - 1U) & ~(HOST_ALIGNMENT - 1U);
}

/*
 * The list of other names and the names themselves, behind a structure of
 * @p size bytes: its own first, then a service's protocol, then the others (Q114ASV).
 */
static char *pack_names(Packed *packed, UINT size, const char *name, char **protocol,
                        char *const *aliases)
{
    UINT count = 0;

    while (aliases[count] != 0) {
        count++;
    }
    packed->used = size;

    UINT list = pack_list(packed, count);
    char *own = pack_text(packed, name);

    if (protocol != 0) {
        *protocol = pack_text(packed, *protocol);
    }
    for (UINT i = 0; i < count; i++) {
        point(packed, list, i, pack_text(packed, aliases[i]));
    }

    return own;
}

static DWORD find_host_by_name(Request *request)
{
    DWORD error = host_by_name(&request->waits, request->question.name, &request->found.host);

    if (error == 0) {
        pack_host(&request->packed, &request->found.host);
    }

    return error;
}

static DWORD find_host_by_address(Request *request)
{
    const Question *question = &request->question;
    DWORD error = host_by_address(&request->waits, (const char *) &question->number,
                                  question->length, question->type, &request->found.host);

    if (error == 0) {
        pack_host(&request->packed, &request->found.host);
    }

    return error;
}

static DWORD find_service(Request *request)
{
    const Question *asked = &request->question;
    ServiceQuestion question = {
        .name = asked->name, .number = asked->number, .protocol = asked->protocol};
    DWORD error = service_find(&question, &request->found.service);

    if (error == 0) {
        SERVENT service = request->found.service.told.service;

        service.s_name = pack_names(&request->packed, sizeof(service), service.s_name,
                                    &service.s_proto, service.s_aliases);
        service.s_aliases = (char **) (asked->room + sizeof(service));
        memcpy(request->packed.bytes, &service, sizeof(service));
    }

    return error;
}

static DWORD find_protocol(Request *request)
{
    const Question *asked = &request->question;
    ServiceQuestion question = {.name = asked->name, .number = asked->number};
    DWORD error = protocol_find(&question, &request->found.service);

    if (error == 0) {
        PROTOENT protocol = request->found.service.told.protocol;

        protocol.p_name =
            pack_names(&request->packed, sizeof(protocol), protocol.p_name, 0, protocol.p_aliases);
        protocol.p_aliases = (char **) (asked->room + sizeof(protocol));
        memcpy(request->packed.bytes, &protocol, sizeof(protocol));
    }

    return error;
}

static Request **place_of(DWORD number)
{
    Request **at = &requests;

    while (*at != 0 && (*at)->number != number) {
        at = &(*at)->next;
    }

    return at;
}

/*
 * One try at telling the program, FALSE when its window's queue has no room.
 * A request is known until then, and neither its room nor its window is
 * touched after a cancel has come back.
 */
static BOOL told(Request *request, DWORD error, DWORD length)
{
    const Question *question = &request->question;
    BOOL over;

    EnterCriticalSection(&lock);
    over = request->cancelled || post_message == 0 || !is_window(question->window);
    if (!over) {
        if (error == 0) {
            memcpy(question->room, request->packed.bytes, length);
        }
        over = post_message(question->window, question->message, request->number,
                            MAKELPARAM(length, error));
    }
    if (over) {
        *place_of(request->number) = request->next;
    }
    LeaveCriticalSection(&lock);

    return over;
}

static DWORD WINAPI answer_request(void *argument)
{
    Request *request = argument;
    HINSTANCE library = request->library;
    DWORD error = request->question.find(request);
    DWORD length = request->packed.used;

    if (error == 0 && (int) length > request->question.size) {
        error = WSAENOBUFS;
    }
    while (!told(request, error, length)) {
        Sleep(FULL_QUEUE_WAIT);
    }
    HeapFree(GetProcessHeap(), 0, request);
    FreeLibraryAndExitThread(library, 0);

    return 0;
}

static void find_user32(void)
{
    if (post_message == 0) {
        HINSTANCE user32 = LoadLibraryA("USER32.DLL");

        is_window = (IsWindowCall) GetProcAddress(user32, "IsWindow");
        post_message = (PostMessageCall) GetProcAddress(user32, "PostMessageA");
    }
}

static UINT text_size(const char *text)
{
    return text != 0 ? text_length(text) + 1U : 0;
}

/* The next number that names no request, and the request under it. */
static DWORD begin(Request *request)
{
    DWORD number;

    EnterCriticalSection(&lock);
    do {
        last_number = last_number == LAST_NUMBER ? 1U : last_number + 1U;
    } while (*place_of(last_number) != 0);
    number = last_number;
    request->number = number;
    request->next = requests;
    requests = request;
    LeaveCriticalSection(&lock);

    return number;
}

static void give_up(Request *request)
{
    EnterCriticalSection(&lock);
    *place_of(request->number) = request->next;
    LeaveCriticalSection(&lock);
    FreeLibrary(request->library);
    HeapFree(GetProcessHeap(), 0, request);
}

/* The request's number, or 0 with the last error: what is wrong with a question its message says. */
static HANDLE ask(const Question *question)
{
    UINT name_size = text_size(question->name);
    UINT protocol_size = text_size(question->protocol);
    Request *request;
    HANDLE thread;
    DWORD number;
    DWORD id;

    if (winsock_enter() == 0) {
        return 0;
    }
    request = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
                        sizeof(*request) + name_size + protocol_size);
    if (request == 0) {
        SetLastError(WSAENOBUFS);
        return 0;
    }

    request->question = *question;
    if (question->name != 0) {
        request->question.name = memcpy(request->texts, question->name, name_size);
    }
    if (question->protocol != 0) {
        request->question.protocol =
            memcpy(request->texts + name_size, question->protocol, protocol_size);
    }
    request->packed.room = question->room;
    request->waits.blocking_hook = winsock_default_hook;
    find_user32();
    request->library = LoadLibraryA("WSOCK32.DLL");
    number = begin(request);
    thread = CreateThread(0, 0, answer_request, request, 0, &id);
    if (thread == 0) {
        give_up(request);
        SetLastError(WSAENOBUFS);
        return 0;
    }
    CloseHandle(thread);
    SetLastError(0);

    return (HANDLE) number;
}

HANDLE WINAPI WSAAsyncGetHostByName(HWND hWnd, UINT wMsg, const char *name, char *buf, int buflen)
{
    Question question = {.find = find_host_by_name,
                         .window = hWnd,
                         .message = wMsg,
                         .name = name,
                         .room = buf,
                         .size = buflen};

    return ask(&question);
}

/* No address is one of no kind (PROVISIONAL). */
HANDLE WINAPI WSAAsyncGetHostByAddr(HWND hWnd, UINT wMsg, const char *addr, int len, int type,
                                    char *buf, int buflen)
{
    Question question = {.find = find_host_by_address,
                         .window = hWnd,
                         .message = wMsg,
                         .number = addr != 0 ? *(const DWORD *) addr : 0,
                         .length = len,
                         .type = addr != 0 ? type : AF_UNSPEC,
                         .room = buf,
                         .size = buflen};

    return ask(&question);
}

HANDLE WINAPI WSAAsyncGetServByName(HWND hWnd, UINT wMsg, const char *name, const char *proto,
                                    char *buf, int buflen)
{
    Question question = {.find = find_service,
                         .window = hWnd,
                         .message = wMsg,
                         .name = name,
                         .protocol = proto,
                         .room = buf,
                         .size = buflen};

    return ask(&question);
}

HANDLE WINAPI WSAAsyncGetServByPort(HWND hWnd, UINT wMsg, int port, const char *proto, char *buf,
                                    int buflen)
{
    Question question = {.find = find_service,
                         .window = hWnd,
                         .message = wMsg,
                         .number = ntohs((WORD) port),
                         .protocol = proto,
                         .room = buf,
                         .size = buflen};

    return ask(&question);
}

HANDLE WINAPI WSAAsyncGetProtoByName(HWND hWnd, UINT wMsg, const char *name, char *buf, int buflen)
{
    Question question = {.find = find_protocol,
                         .window = hWnd,
                         .message = wMsg,
                         .name = name,
                         .room = buf,
                         .size = buflen};

    return ask(&question);
}

HANDLE WINAPI WSAAsyncGetProtoByNumber(HWND hWnd, UINT wMsg, int number, char *buf, int buflen)
{
    Question question = {.find = find_protocol,
                         .window = hWnd,
                         .message = wMsg,
                         .number = (DWORD) number,
                         .room = buf,
                         .size = buflen};

    return ask(&question);
}

/*
 * The thread of a cancelled one goes on to its end unheard: until then the
 * number is still known, and can be cancelled again (Q114ASH). 0 is no
 * request, and no error (Q113WASY).
 */
int WINAPI WSACancelAsyncRequest(HANDLE hAsyncTaskHandle)
{
    Request *request;

    if (winsock_enter() == 0) {
        return SOCKET_ERROR;
    }
    if (hAsyncTaskHandle == 0) {
        return 0;
    }

    EnterCriticalSection(&lock);
    request = *place_of((DWORD) hAsyncTaskHandle);
    if (request != 0) {
        request->cancelled = TRUE;
    }
    LeaveCriticalSection(&lock);

    return socket_answer(request != 0 ? 0 : WSAEINVAL);
}

void requests_cancel(void)
{
    EnterCriticalSection(&lock);
    for (Request *request = requests; request != 0; request = request->next) {
        const Question *question = &request->question;

        /* A program that ends Winsock is told to try again (Q114ASV, which had one under way). */
        if (!request->cancelled && post_message != 0 && is_window(question->window)) {
            (void) post_message(question->window, question->message, request->number,
                                MAKELPARAM(0, WSATRY_AGAIN));
        }
        request->cancelled = TRUE;
    }
    LeaveCriticalSection(&lock);
}
