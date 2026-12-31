/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * gui.name_messages (ADR-713): what Windows 95's trace of names asked for with
 * a message leaves out (w95t.q114ash has that). A service that has another
 * name, and a room one byte too small for it; several requests at once; a
 * queue with no room for the message; one that is cancelled, and one whose
 * window goes, though both names are found; requests until no thread is left
 * for one; WSACleanup in the middle of one, and Winsock started again; and
 * WSOCK32.DLL let go meanwhile, which stays until the last request is over.
 * One name's answers wait until the program asks for another, and one takes two
 * seconds, since the first name server never answers for it (tools/net_peer.py).
 * The program loads WSOCK32.DLL itself, and reports in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned long wParam;
    unsigned long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

__declspec(dllimport) int __stdcall FreeLibrary(void *hLibModule);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);

__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int x, int y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned long wParam,
                                                 unsigned long lParam);

#define PM_REMOVE 1U
#define WM_USER 0x0400U
#define WM_TOLD (WM_USER + 1U)
#define WM_FILLING (WM_USER + 2U)

#define WSAEINVAL 10022
#define WSAENOBUFS 10055
#define WSATRY_AGAIN 11002

#define HELD "held.test.example"
#define LET_GO "go.test.example"
#define SLOW "silent.test.example"
#define LONG_ENOUGH 10000UL
/* Requests whose answers came together are over at about the same moment. */
#define A_MOMENT 200UL
#define TRIES 50
#define LIBRARY "WSOCK32.DLL"
#define MANY 8
#define THREADS_THERE_ARE_NOT 80
#define UNTOUCHED 0xAA

#pragma pack(push, 2)
typedef struct
{
    char *name;
    char **aliases;
    unsigned short port;
    char *protocol;
} Service;
#pragma pack(pop)

typedef struct
{
    unsigned long number;
    unsigned long length;
    unsigned long error;
} Told;

static void *library;
static int(__stdcall *start)(unsigned short version, void *data);
static int(__stdcall *clean_up)(void);
static int(__stdcall *last_error)(void);
static int(__stdcall *cancel)(unsigned long number);
static void *(__stdcall *find_host)(const char *name);
static unsigned long(__stdcall *host_named)(void *window, unsigned int message, const char *name,
                                            char *room, int size);
static unsigned long(__stdcall *protocol_named)(void *window, unsigned int message,
                                                const char *name, char *room, int size);
static unsigned long(__stdcall *service_named)(void *window, unsigned int message, const char *name,
                                               const char *protocol, char *room, int size);

static void *window;
static char data[1024];
static char rooms[MANY][1024];
static Told told[MANY * 2];
static unsigned long told_count;

/* Every answer that comes, until there are so many or the time is over. */
static void hear(unsigned long wanted, unsigned long milliseconds)
{
    unsigned long began = GetTickCount();
    MSG message;

    do {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            if (message.hwnd == window && message.message == WM_TOLD &&
                told_count < sizeof(told) / sizeof(told[0])) {
                told[told_count].number = message.wParam;
                told[told_count].length = message.lParam & 0xFFFFUL;
                told[told_count].error = message.lParam >> 16;
                told_count++;
            }
        }
        if (told_count >= wanted) {
            return;
        }
        Sleep(10);
    } while (GetTickCount() - began < milliseconds);
}

/* Every answer about the name that is held comes before this one's. */
static int let_go(void)
{
    return find_host(LET_GO) != 0;
}

/*
 * Whether one request alone is told, once those that were called off are over.
 * The answers are let go of again and again: a thread that had not asked yet
 * finds its own held once more.
 */
static int one_is_told(const unsigned long *called_off, unsigned long count)
{
    int over = 0;

    for (int i = 0; i < TRIES && !over; i++) {
        if (!let_go()) {
            return 0;
        }
        hear(sizeof(told) / sizeof(told[0]), A_MOMENT);
        over = told_count != 0;
        for (unsigned long at = 0; at < count; at++) {
            over = cancel(called_off[at]) == -1 && over;
        }
    }

    return over && told_count == 1;
}

static int was_told(unsigned long number, unsigned long length, unsigned long error)
{
    unsigned long found = 0;

    for (unsigned long i = 0; i < told_count; i++) {
        found += told[i].number == number && told[i].length == length && told[i].error == error;
    }

    return found == 1;
}

static int find_calls(void)
{
    library = LoadLibraryA(LIBRARY);
    start = (int(__stdcall *)(unsigned short, void *)) GetProcAddress(library, "WSAStartup");
    clean_up = (int(__stdcall *)(void)) GetProcAddress(library, "WSACleanup");
    last_error = (int(__stdcall *)(void)) GetProcAddress(library, "WSAGetLastError");
    cancel = (int(__stdcall *)(unsigned long)) GetProcAddress(library, "WSACancelAsyncRequest");
    find_host = (void *(__stdcall *) (const char *) ) GetProcAddress(library, "gethostbyname");
    host_named =
        (unsigned long(__stdcall *)(void *, unsigned int, const char *, char *, int)) GetProcAddress(
            library, "WSAAsyncGetHostByName");
    protocol_named =
        (unsigned long(__stdcall *)(void *, unsigned int, const char *, char *, int)) GetProcAddress(
            library, "WSAAsyncGetProtoByName");
    service_named = (unsigned long(__stdcall *)(void *, unsigned int, const char *, const char *,
                                                char *, int)) GetProcAddress(library,
                                                                             "WSAAsyncGetServByName");

    return start != 0 && clean_up != 0 && last_error != 0 && cancel != 0 && find_host != 0 &&
           host_named != 0 && protocol_named != 0 && service_named != 0;
}

/* Laid out without a gap, all of it in the room, and nothing behind it; or its length alone. */
static int check_service(void)
{
    char *room = rooms[0];
    const Service *service = (const Service *) room;
    unsigned long number;
    int right;

    told_count = 0;
    app_fill(room, UNTOUCHED, sizeof(rooms[0]));
    number = service_named(window, WM_TOLD, "WWW", "tcp", room, 34);
    hear(1, LONG_ENOUGH);
    right = number != 0 && was_told(number, 35, WSAENOBUFS) &&
            app_all_bytes_are(room, UNTOUCHED, sizeof(rooms[0]));
    told_count = 0;
    number = service_named(window, WM_TOLD, "WWW", "tcp", room, 35);
    hear(1, LONG_ENOUGH);

    return right && was_told(number, 35, 0) && service->aliases == (char **) (room + 14) &&
           service->name == room + 22 && app_text_equal(service->name, "http") &&
           service->port == 0x5000 && app_text_equal(service->aliases[0], "www") &&
           service->aliases[1] == 0 && app_text_equal(service->protocol, "tcp") &&
           app_all_bytes_are(room + 35, UNTOUCHED, sizeof(rooms[0]) - 35);
}

/* Each has a number of its own, and each is told once. */
static int check_many(void)
{
    unsigned long numbers[MANY];
    int right = 1;

    told_count = 0;
    for (int i = 0; i < MANY; i++) {
        numbers[i] = protocol_named(window, WM_TOLD, i % 2 == 0 ? "tcp" : "nobody's", rooms[i],
                                    sizeof(rooms[i]));
    }
    hear(MANY, LONG_ENOUGH);
    for (int i = 0; i < MANY; i++) {
        right = right && numbers[i] != 0 &&
                was_told(numbers[i], i % 2 == 0 ? 26 : 0, i % 2 == 0 ? 0 : 11004);
    }

    return right && told_count == MANY;
}

/* The message waits for the others to be taken. */
static int check_full(void)
{
    unsigned long number;

    told_count = 0;
    while (PostMessageA(window, WM_FILLING, 0, 0)) {
    }
    number = protocol_named(window, WM_TOLD, "udp", rooms[0], sizeof(rooms[0]));
    Sleep(A_MOMENT);
    hear(1, LONG_ENOUGH);

    return number != 0 && was_told(number, 26, 0);
}

/*
 * Three ask for the same name. One is cancelled and one's window goes before it
 * is found, so only the third is told. No number is known after that.
 */
static int check_unheard(void)
{
    void *other = CreateWindowExA(0, "STATIC", "", 0, 0, 0, 10, 10, 0, 0, 0, 0);
    unsigned long cancelled;
    unsigned long gone;
    unsigned long heard;
    int right;

    told_count = 0;
    app_fill(rooms[0], UNTOUCHED, sizeof(rooms[0]));
    app_fill(rooms[1], UNTOUCHED, sizeof(rooms[1]));
    cancelled = host_named(window, WM_TOLD, HELD, rooms[0], sizeof(rooms[0]));
    gone = host_named(other, WM_TOLD, HELD, rooms[1], sizeof(rooms[1]));
    heard = host_named(window, WM_TOLD, HELD, rooms[2], sizeof(rooms[2]));
    DestroyWindow(other);
    right = cancel(cancelled) == 0 && cancel(cancelled) == 0 && one_is_told(&cancelled, 1);
    /* The one without a window may have asked last, and be over last. */
    for (int i = 0; i < TRIES && cancel(gone) == 0; i++) {
        right = let_go() && right;
        hear(sizeof(told) / sizeof(told[0]), A_MOMENT);
    }

    return right && told_count == 1 && told[0].number == heard && told[0].error == 0 &&
           app_all_bytes_are(rooms[0], UNTOUCHED, sizeof(rooms[0])) &&
           app_all_bytes_are(rooms[1], UNTOUCHED, sizeof(rooms[1])) && cancel(cancelled) == -1 &&
           last_error() == WSAEINVAL && cancel(gone) == -1 && cancel(heard) == -1;
}

/* A request more than there can be threads is refused, and those under way are not hurt. */
static int check_too_many(void)
{
    unsigned long numbers[THREADS_THERE_ARE_NOT];
    unsigned long count = 0;
    int error = 0;
    int right;

    told_count = 0;
    while (count < THREADS_THERE_ARE_NOT) {
        numbers[count] = host_named(window, WM_TOLD, HELD, rooms[0], sizeof(rooms[0]));
        if (numbers[count] == 0) {
            error = last_error();
            break;
        }
        count++;
    }
    right = count > 10 && error == WSAENOBUFS;
    for (unsigned long i = 1; i < count; i++) {
        right = cancel(numbers[i]) == 0 && right;
    }
    right = one_is_told(numbers + 1, count - 1) && right;

    return right && told[0].number == numbers[0];
}

/* Nobody is told after WSACleanup, not even once Winsock is started again. */
static int check_cleanup(void)
{
    unsigned long before;
    unsigned long after;
    int right;

    told_count = 0;
    before = host_named(window, WM_TOLD, HELD, rooms[0], sizeof(rooms[0]));
    right = before != 0 && clean_up() == 0 && start(0x0101, data) == 0;
    after = host_named(window, WM_TOLD, HELD, rooms[1], sizeof(rooms[1]));
    /* The first is over with the cleanup, which says to try again. */
    hear(1, LONG_ENOUGH);
    right = was_told(before, 0, WSATRY_AGAIN) && right;
    told_count = 0;
    right = one_is_told(&before, 1) && right;

    return right && after != before && told[0].number == after;
}

/* The program is done with the DLL, but a request's thread is not. */
static int check_library(void)
{
    unsigned long began;
    int right;

    right = host_named(window, WM_TOLD, SLOW, rooms[0], sizeof(rooms[0])) != 0 && clean_up() == 0;
    right = FreeLibrary(library) && GetModuleHandleA(LIBRARY) == library && right;
    began = GetTickCount();
    while (GetModuleHandleA(LIBRARY) != 0 && GetTickCount() - began < LONG_ENOUGH) {
        Sleep(10);
    }

    return right && GetModuleHandleA(LIBRARY) == 0;
}

void mainCRTStartup(void)
{
    unsigned long before = app_stack_pointer();
    unsigned long checks = 0;

    window = CreateWindowExA(0, "STATIC", "", 0, 0, 0, 10, 10, 0, 0, 0, 0);
    if (find_calls() && start(0x0101, data) == 0) {
        checks |= check_service() ? APP_NAME_MESSAGES_SERVICE : 0;
        checks |= check_many() ? APP_NAME_MESSAGES_MANY : 0;
        checks |= check_full() ? APP_NAME_MESSAGES_FULL : 0;
        checks |= check_unheard() ? APP_NAME_MESSAGES_UNHEARD : 0;
        checks |= check_too_many() ? APP_NAME_MESSAGES_TOO_MANY : 0;
        checks |= check_cleanup() ? APP_NAME_MESSAGES_CLEANUP : 0;
        checks |= check_library() ? APP_NAME_MESSAGES_LIBRARY : 0;
    }
    DestroyWindow(window);
    checks |= app_stack_pointer() == before ? APP_NAME_MESSAGES_STACK_BALANCE : 0;

    ExitProcess(APP_CHECKS_STATUS(checks));
}
