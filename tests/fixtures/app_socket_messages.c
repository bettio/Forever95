/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * gui.socket_messages (ADR-708): what Windows 95's traces of WSAAsyncSelect
 * leave out (w95t.q114ase and q114asr have those). Datagrams; a queue with no
 * room for a message; two callers at once; a handle that is closed while
 * another names the socket; a program that ends, whose window's message it was
 * not; what the program shut itself; a cut with bytes still to be read; a
 * second call after a refused one; an urgent byte that came before its
 * connection was accepted; a watch that is called off; the message for what is
 * left beside one that the program posts itself; and a network process that
 * ends. The suite names the program init, so that it may end that one. It starts itself with
 * "/child", which watches a socket it inherited for its parent's window. It
 * reports what it found in its exit status (ADR-029), and says what it heard
 * where that is not what it was to hear.
 */

#include "app_checks.h"
#include "app_support.h"
#include "app_winsock.h"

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

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long unused[8];
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    void *lpReserved2;
    void *handles[3];
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, const STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) int __stdcall DuplicateHandle(void *hSourceProcessHandle, void *hSourceHandle,
                                                    void *hTargetProcessHandle,
                                                    void **lpTargetHandle,
                                                    unsigned long dwDesiredAccess,
                                                    int bInheritHandle, unsigned long dwOptions);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize, void *lpStartAddress,
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall GetCurrentProcess(void);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int x, int y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) unsigned long __stdcall GetQueueStatus(unsigned int flags);
__declspec(dllimport) unsigned long __stdcall MsgWaitForMultipleObjects(
    unsigned long nCount, void *const *pHandles, int fWaitAll, unsigned long dwMilliseconds,
    unsigned long dwWakeMask);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned long wParam,
                                                 unsigned long lParam);

__declspec(dllimport) int __stdcall shutdown(SOCKET s, int how);
__declspec(dllimport) int __stdcall WSAAsyncSelect(SOCKET s, void *hWnd, unsigned int wMsg,
                                                   long lEvent);

#define PM_REMOVE 1U
#define QS_POSTMESSAGE 0x0008U
#define WM_USER 0x0400U
#define WM_HEARD (WM_USER + 1U)
#define WM_FILLING (WM_USER + 2U)
#define DUPLICATE_SAME_ACCESS 2UL
#define INFINITE 0xFFFFFFFFUL

#define MSG_OOB 1
#define MSG_PEEK 2

#define FD_READ 0x01L
#define FD_ACCEPT 0x08L
#define FD_ALL 0x3FL
#define SHUT_BOTH 2
/* Nothing more comes once nothing came for so long. */
#define QUIET 200UL

/* Init's call, which the suite lets this program make (kernel/win32/user_startup.h). */
#define SYSCALL_INIT_RESTART 0xF015UL

static void *out;
static void *window;

/* The sockets a message may be about, each by a letter. */
#define LISTENER 0
#define CALLER 1
#define CALLED 2
#define OTHER 3
#define SOCKETS 4
static SOCKET sockets[SOCKETS];
static const char letters[] = "LCSO";

/* What was heard: for each message the socket, "rwuace" for the event, and its error. */
static char heard_text[120];
static unsigned long heard_length;
static unsigned long fillings;

static void put(char character)
{
    if (heard_length < sizeof(heard_text) - 1) {
        heard_text[heard_length++] = character;
        heard_text[heard_length] = '\0';
    }
}

static void put_message(const MSG *message)
{
    static const char events[] = "rwuace";
    unsigned long event = message->lParam & 0xFFFFUL;
    unsigned long error = message->lParam >> 16;
    char digits[11];
    int which = 0;
    int bit = 0;

    while (which < SOCKETS && sockets[which] != message->wParam) {
        which++;
    }
    while (bit < 6 && event != 1UL << bit) {
        bit++;
    }
    if (heard_length != 0) {
        put(' ');
    }
    put(which < SOCKETS ? letters[which] : '?');
    put(bit < 6 ? events[bit] : '?');
    if (error != 0) {
        app_dec(error, digits);
        for (const char *digit = digits; *digit != '\0'; digit++) {
            put(*digit);
        }
    }
}

/* Whether these messages come, in this order, and no other. */
static int heard(const char *expected)
{
    unsigned long last = GetTickCount();
    MSG message;

    heard_length = 0;
    heard_text[0] = '\0';
    fillings = 0;
    while (GetTickCount() - last < QUIET) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            if (message.message == WM_HEARD) {
                put_message(&message);
                last = GetTickCount();
            }
            fillings += message.message == WM_FILLING ? 1UL : 0UL;
            DispatchMessageA(&message);
        }
        Sleep(10);
    }

    unsigned long length = app_strlen(expected);

    if (heard_length == length && app_bytes_equal(heard_text, expected, length)) {
        return 1;
    }
    app_report(out, "to be heard: ", expected);
    app_report(out, "was heard: ", heard_text);

    return 0;
}

static int watch(int which, long events)
{
    return WSAAsyncSelect(sockets[which], window, WM_HEARD, events) == 0;
}

static void place_of(SOCKET socket_at, SOCKADDR_IN *at)
{
    int size = sizeof(*at);

    getsockname(socket_at, at, &size);
}

static SOCKET bound(int type)
{
    SOCKADDR_IN at;
    SOCKET made = socket(AF_INET, type, 0);

    app_fill(&at, 0, sizeof(at));
    at.sin_family = AF_INET;
    at.sin_addr = LOOPBACK;
    bind(made, &at, sizeof(at));

    return made;
}

static void listen_at_some_port(void)
{
    sockets[LISTENER] = bound(SOCK_STREAM);
    listen(sockets[LISTENER], 5);
}

static int call(SOCKET caller)
{
    SOCKADDR_IN at;

    place_of(sockets[LISTENER], &at);

    return connect(caller, &at, sizeof(at));
}

/* The three of one connection, none of them watched. */
static int talk(void)
{
    listen_at_some_port();
    sockets[CALLER] = socket(AF_INET, SOCK_STREAM, 0);

    int right = call(sockets[CALLER]) == 0;

    sockets[CALLED] = accept(sockets[LISTENER], 0, 0);

    return right && sockets[CALLED] != INVALID_SOCKET;
}

static void hang_up(void)
{
    for (int i = 0; i < SOCKETS; i++) {
        if (sockets[i] != INVALID_SOCKET) {
            closesocket(sockets[i]);
        }
        sockets[i] = INVALID_SOCKET;
    }
}

static int receives(int which, const char *text)
{
    char got[32];
    int length = (int) app_strlen(text);

    return recv(sockets[which], got, sizeof(got), 0) == length &&
           app_bytes_equal(got, text, (unsigned long) length);
}

/* Datagrams come one by one, an empty one too; whom they are for is no event. */
static int check_datagrams(void)
{
    SOCKADDR_IN at;
    int right;

    sockets[CALLED] = bound(SOCK_DGRAM);
    sockets[OTHER] = bound(SOCK_DGRAM);
    place_of(sockets[CALLED], &at);
    right = watch(CALLED, FD_ALL) && heard("Sw");
    right = sendto(sockets[OTHER], "abc", 3, 0, &at, sizeof(at)) == 3 && right;
    right = sendto(sockets[OTHER], "", 0, 0, &at, sizeof(at)) == 0 && right;
    right = heard("Sr") && right;
    right = receives(CALLED, "abc") && heard("Sr") && right;
    right = receives(CALLED, "") && heard("") && right;
    place_of(sockets[OTHER], &at);
    right = connect(sockets[CALLED], &at, sizeof(at)) == 0 && heard("") && right;
    hang_up();

    return right;
}

/* A message that finds no room comes once there is some. */
static int check_full(void)
{
    unsigned long filled = 0;
    int right = talk() && watch(CALLED, FD_READ);

    while (PostMessageA(window, WM_FILLING, 0, 0) && filled < 100000UL) {
        filled++;
    }
    right = send(sockets[CALLER], "x", 1, 0) == 1 && right;
    Sleep(QUIET);
    right = heard("Sr") && fillings == filled && filled != 0 && right;
    right = receives(CALLED, "x") && heard("") && right;
    hang_up();

    return right;
}

/* Of two who call, the second is told of once the first was accepted. */
static int check_callers(void)
{
    int right;

    listen_at_some_port();
    sockets[CALLER] = socket(AF_INET, SOCK_STREAM, 0);
    sockets[OTHER] = socket(AF_INET, SOCK_STREAM, 0);
    right = watch(LISTENER, FD_ACCEPT);
    right = call(sockets[CALLER]) == 0 && call(sockets[OTHER]) == 0 && heard("La") && right;
    sockets[CALLED] = accept(sockets[LISTENER], 0, 0);
    right = heard("La") && right;
    closesocket(sockets[CALLED]);
    sockets[CALLED] = accept(sockets[LISTENER], 0, 0);
    right = heard("") && sockets[CALLED] != INVALID_SOCKET && right;
    hang_up();

    return right;
}

/* A watch goes with the handle it was asked for by, not with the socket. */
static int check_handles(void)
{
    void *self = GetCurrentProcess();
    void *copy = 0;
    int right = talk() && watch(CALLED, FD_READ);

    right = DuplicateHandle(self, (void *) sockets[CALLED], self, &copy, 0, 0,
                            DUPLICATE_SAME_ACCESS) &&
            closesocket(sockets[CALLED]) == 0 && right;
    sockets[CALLED] = (SOCKET) copy;
    right = send(sockets[CALLER], "one", 3, 0) == 3 && heard("") && right;
    right = watch(CALLED, FD_READ) && heard("Sr") && right;
    right = receives(CALLED, "one") && right;
    hang_up();

    return right;
}

static unsigned long number_at(const char **at)
{
    unsigned long value = 0;

    while (**at == ' ') {
        (*at)++;
    }
    while (**at >= '0' && **at <= '9') {
        value = value * 10UL + (unsigned long) (*(*at)++ - '0');
    }

    return value;
}

static void be_child(const char *line)
{
    static WSADATA data;
    SOCKET inherited = number_at(&line);
    void *parents = (void *) number_at(&line);
    int right = WSAStartup(0x0101, &data) == 0 &&
                WSAAsyncSelect(inherited, parents, WM_HEARD, FD_READ) == 0;

    ExitProcess(right ? 0 : 1);
}

/* What another program asked for this window ends with that one. */
static int check_program_ends(void)
{
    static STARTUPINFOA startup;
    static char line[64] = "APP.EXE /child ";
    PROCESS_INFORMATION started;
    char *end = line + app_strlen(line);
    void *self = GetCurrentProcess();
    void *copy = 0;
    int right = talk() && send(sockets[CALLER], "two", 3, 0) == 3;

    /* The child has it by the same number. */
    right = DuplicateHandle(self, (void *) sockets[CALLED], self, &copy, 0, 1,
                            DUPLICATE_SAME_ACCESS) &&
            closesocket(sockets[CALLED]) == 0 && right;
    sockets[CALLED] = (SOCKET) copy;
    app_dec(sockets[CALLED], end);
    end += app_strlen(end);
    *end++ = ' ';
    app_dec((unsigned long) window, end);
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, line, 0, 0, 1, 0, 0, 0, &startup, &started)) {
        return 0;
    }
    WaitForSingleObject(started.hProcess, INFINITE);
    CloseHandle(started.hThread);
    CloseHandle(started.hProcess);
    right = heard("Sr") && receives(CALLED, "two") && right;
    right = send(sockets[CALLER], "three", 5, 0) == 5 && heard("") && right;
    right = receives(CALLED, "three") && right;
    hang_up();

    return right;
}

/* A side that wants nothing more has not been hung up on. */
static int check_shut(void)
{
    int right = talk() && watch(CALLER, FD_ALL) && heard("Cw Cc");

    right = shutdown(sockets[CALLER], SHUT_BOTH) == 0 && heard("") && right;
    closesocket(sockets[CALLED]);
    sockets[CALLED] = INVALID_SOCKET;
    right = heard("Ce") && right;
    hang_up();

    return right;
}

/* A cut is told of at once, whatever is still to be read. */
static int check_cut(void)
{
    static const short cut[2] = {1, 0};
    int right = talk() && watch(CALLED, FD_ALL) && heard("Sw");

    right = send(sockets[CALLER], "left", 4, 0) == 4 && heard("Sr") && right;
    setsockopt(sockets[CALLER], SOL_SOCKET, SO_LINGER, (const char *) cut, sizeof(cut));
    closesocket(sockets[CALLER]);
    sockets[CALLER] = INVALID_SOCKET;
    right = heard("Se10054") && receives(CALLED, "left") && heard("") && right;
    hang_up();

    return right;
}

/* A call that was refused, and the next one. */
static int check_again(void)
{
    SOCKADDR_IN nobody;
    SOCKET gone;
    int right;

    listen_at_some_port();
    gone = bound(SOCK_STREAM);
    listen(gone, 1);
    place_of(gone, &nobody);
    closesocket(gone);
    sockets[CALLER] = socket(AF_INET, SOCK_STREAM, 0);
    right = watch(CALLER, FD_ALL) && heard("");
    right = connect(sockets[CALLER], &nobody, sizeof(nobody)) == SOCKET_ERROR &&
            WSAGetLastError() == WSAEWOULDBLOCK && heard("Cc10061") && right;
    right = call(sockets[CALLER]) == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK &&
            heard("Cc Cw") && right;
    hang_up();

    return right;
}

/* An urgent byte from before the accept, which a look leaves there; and nobody told any more. */
static int check_urgent(void)
{
    char got = 0;
    int right;

    listen_at_some_port();
    sockets[CALLER] = socket(AF_INET, SOCK_STREAM, 0);
    right = call(sockets[CALLER]) == 0 && send(sockets[CALLER], "!", 1, MSG_OOB) == 1;
    Sleep(QUIET);
    sockets[CALLED] = accept(sockets[LISTENER], 0, 0);
    right = watch(CALLED, FD_ALL) && heard("Sw Su") && right;
    right = recv(sockets[CALLED], &got, 1, MSG_OOB | MSG_PEEK) == 1 && got == '!' && heard("Su") &&
            right;
    got = 0;
    right = recv(sockets[CALLED], &got, 1, MSG_OOB) == 1 && got == '!' && heard("") && right;
    right = watch(CALLED, 0) && send(sockets[CALLER], "x", 1, 0) == 1 && heard("") && right;
    hang_up();

    return right;
}

static int receives_one(void)
{
    char got;

    return recv(sockets[CALLED], &got, 1, 0) == 1;
}

static unsigned long __stdcall receive_later(void *unused)
{
    (void) unused;
    Sleep(QUIET);

    return receives_one() ? 0UL : 1UL;
}

static unsigned long __stdcall look_for_a_message(void *unused)
{
    MSG message;

    (void) unused;

    return (unsigned long) PeekMessageA(&message, 0, 0, 0, PM_REMOVE);
}

/* Whether another thread runs to its end and says 0. */
static int beside(void *function)
{
    unsigned long said = 1;
    void *thread = CreateThread(0, 0, function, 0, 0, 0);

    WaitForSingleObject(thread, INFINITE);
    GetExitCodeThread(thread, &said);
    CloseHandle(thread);

    return said == 0;
}

static unsigned int next_message(void)
{
    MSG message;

    return GetMessageA(&message, 0, 0, 0) > 0 ? message.message : 0;
}

/*
 * What is left after a part was received is told of behind what the program
 * posts itself before it looks for a message, whichever way it looks and
 * whoever else does; and at once when it was another thread that received the
 * part, as this one waits.
 */
static int check_behind(void)
{
    int right = talk() && watch(CALLED, FD_READ);
    void *thread;

    right = send(sockets[CALLER], "12345", 5, 0) == 5 && heard("Sr") && right;
    right = receives_one() && beside(look_for_a_message) &&
            PostMessageA(window, WM_FILLING, 0, 0) && right;
    right = next_message() == WM_FILLING && next_message() == WM_HEARD && right;
    right = receives_one() &&
            MsgWaitForMultipleObjects(0, 0, 0, INFINITE, QS_POSTMESSAGE) == 0 && right;
    right = heard("Sr") && receives_one() && right;
    right = (GetQueueStatus(QS_POSTMESSAGE) >> 16) == QS_POSTMESSAGE && heard("Sr") && right;
    thread = CreateThread(0, 0, receive_later, 0, 0, 0);
    right = next_message() == WM_HEARD && receives(CALLED, "5") && heard("") && right;
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    hang_up();

    return right;
}

static void end_network(void)
{
    const char *name = "tcpip";
    unsigned long id = SYSCALL_INIT_RESTART;
    unsigned long length = app_strlen(name);

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(name), "+d"(length) : : "memory");
}

/* Everybody is told that the network is down, and new sockets have a new one. */
static int check_network_ends(void)
{
    int right = talk() && watch(LISTENER, FD_ALL) && watch(CALLER, FD_ALL) && heard("Cw Cc");

    end_network();
    right = heard("Le10050 Ce10050") && right;
    right = !watch(CALLED, FD_ALL) && WSAGetLastError() == WSAENETDOWN && right;
    hang_up();
    right = talk() && watch(CALLED, FD_ALL) && heard("Sw") && right;
    hang_up();

    return right;
}

void mainCRTStartup(void)
{
    static WSADATA data;
    const char *line = GetCommandLineA();
    unsigned long before = app_stack_pointer();
    unsigned long checks = 0;

    while (*line != '\0' && *line != '/') {
        line++;
    }
    if (*line == '/') {
        be_child(line + app_strlen("/child"));
    }
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    for (int i = 0; i < SOCKETS; i++) {
        sockets[i] = INVALID_SOCKET;
    }
    window = CreateWindowExA(0, "STATIC", "", 0, 0, 0, 10, 10, 0, 0, 0, 0);
    if (WSAStartup(0x0101, &data) == 0) {
        checks |= check_datagrams() ? APP_SOCKET_MESSAGES_DATAGRAMS : 0;
        checks |= check_full() ? APP_SOCKET_MESSAGES_FULL : 0;
        checks |= check_callers() ? APP_SOCKET_MESSAGES_CALLERS : 0;
        checks |= check_handles() ? APP_SOCKET_MESSAGES_HANDLES : 0;
        checks |= check_program_ends() ? APP_SOCKET_MESSAGES_PROGRAM_ENDS : 0;
        checks |= check_shut() ? APP_SOCKET_MESSAGES_SHUT : 0;
        checks |= check_cut() ? APP_SOCKET_MESSAGES_CUT : 0;
        checks |= check_again() ? APP_SOCKET_MESSAGES_AGAIN : 0;
        checks |= check_urgent() ? APP_SOCKET_MESSAGES_URGENT : 0;
        checks |= check_behind() ? APP_SOCKET_MESSAGES_BEHIND : 0;
        checks |= check_network_ends() ? APP_SOCKET_MESSAGES_NETWORK_ENDS : 0;
        WSACleanup();
    }
    DestroyWindow(window);
    checks |= app_stack_pointer() == before ? APP_SOCKET_MESSAGES_STACK_BALANCE : 0;

    ExitProcess(APP_CHECKS_STATUS(checks));
}
