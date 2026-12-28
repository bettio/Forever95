/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * winsock.link and its twins: the kernel's end of the network process, through
 * private call 0xF0E0 (ADR-702). With the real process the status comes, and
 * what is no program's to ask or to write is refused. With the toy one
 * (components/tests/toynet.c), /toy: as many bytes come as were asked for, and
 * no more whatever it says; a room comes back from a program that ends in the
 * middle of a request; twenty threads share sixteen rooms, and one that wants
 * the whole data area gets it before those that came after it. With /dies the
 * process ends under two threads, one of which has no room yet. With /none
 * there is no network. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

#include "forever95/net_call.h"
#include "toynet.h"

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);

#define INFINITE 0xFFFFFFFFUL
#define WAIT_OBJECT_0 0UL

/* The copy's exit code once its other thread is in the middle of a request. */
#define CHILD_LEFT_ONE_ASKING 0x600DUL

#define THREADS 20
#define GUARD 0xA5U

static int stack_balanced = 1;

/* One request of the toy's, by a thread of its own or not, and what came of it. */
typedef struct
{
    void *thread;
    uint32_t what;
    uint32_t tag;
    uint32_t at_once;
    uint32_t length;
    uint8_t *into;
    uint32_t error;
    uint32_t received;
    uint32_t sequence;
} Request;

static Request requests[THREADS];
/* One more than fits the data area, and a guard behind it. */
static uint8_t large[NET_AREA_SIZE + 2U];
static uint8_t small[THREADS][64];
static const uint8_t constant[16] = {1};

static uint32_t net_call(uint32_t call, void *at)
{
    unsigned long before = app_stack_pointer();
    uint32_t id = NET_CALL;

    __asm__ __volatile__("int $0x30" : "+a"(id) : "c"(call), "d"(at) : "memory");
    stack_balanced = stack_balanced && app_stack_pointer() == before;

    return id;
}

static void ask(Request *request)
{
    NetAsk ask = {.op = NET_OP_STATUS,
                  .arguments = {request->what, request->tag, request->at_once},
                  .data = (uint32_t) request->into,
                  .length = request->length};

    request->error = net_call(NET_CALL_ASK, &ask);
    request->received = ask.results[0];
    request->sequence = ask.results[1];
}

static unsigned long __stdcall asking(void *request)
{
    ask(request);

    return 0;
}

static int start(Request *request)
{
    unsigned long id;

    request->error = INFINITE;
    request->thread = CreateThread(0, 0, asking, request, 0, &id);

    return request->thread != 0;
}

static void finish(Request *request)
{
    WaitForSingleObject(request->thread, INFINITE);
    CloseHandle(request->thread);
}

static int is_answered(const Request *request)
{
    if (request->error != 0 || request->received != request->length) {
        return 0;
    }
    for (uint32_t i = 0; i < request->length; i++) {
        if (request->into[i] != toynet_byte(i, request->tag)) {
            return 0;
        }
    }

    return 1;
}

static int check_status(void)
{
    NetStatus status;
    NetAsk ask = {
        .op = NET_OP_STATUS, .data = (uint32_t) &status, .length = sizeof(status)};

    app_fill(&status, GUARD, sizeof(status));

    return net_call(NET_CALL_ASK, &ask) == 0 && ask.results[0] == sizeof(status) &&
           ask.report.stamp != 0 && ask.report.state == NET_STATE_FAILED && status.card == 0 &&
           status.link == 0 && status.from == NET_FROM_NOWHERE && status.now.address.family == 0;
}

/* Where the address comes from is any program's to say, though this machine has no card. */
static int check_configure(void)
{
    NetConfiguration typed;
    NetAsk half = {.op = NET_OP_CONFIGURE,
                   .arguments = {NET_FROM_FIXED, 0, 0},
                   .data = (uint32_t) &typed,
                   .length = sizeof(typed) - 1U};
    NetAsk nowhere = {.op = NET_OP_CONFIGURE, .arguments = {NET_FROM_NOWHERE, 0, 0}};
    NetAsk unread = {
        .op = NET_OP_CONFIGURE, .arguments = {NET_FROM_FIXED, 0, 0}, .length = sizeof(typed)};

    app_fill(&typed, 0, sizeof(typed));

    return net_call(NET_CALL_ASK, &half) == NET_ERROR_INVALID &&
           net_call(NET_CALL_ASK, &nowhere) == NET_ERROR_DOWN &&
           net_call(NET_CALL_ASK, &unread) == NET_CALL_BAD_POINTER;
}

/* No operation, or one that there is not. */
static int check_refused(void)
{
    static const uint32_t refused[] = {0, NET_OP_ECHO + 1U, 0xFFFFFFFFU};
    int right = net_call(0xFFFFFFFFU, 0) == NET_CALL_REFUSED;

    for (uint32_t i = 0; i < sizeof(refused) / sizeof(refused[0]); i++) {
        NetAsk ask = {.op = refused[i]};

        right = right && net_call(NET_CALL_ASK, &ask) == NET_CALL_REFUSED;
    }

    return right;
}

static int check_pointers(void)
{
    NetAsk nowhere = {.op = NET_OP_STATUS, .data = 0, .length = sizeof(NetStatus)};
    NetAsk in_constants = {
        .op = NET_OP_STATUS, .data = (uint32_t) constant, .length = sizeof(NetStatus)};

    return net_call(NET_CALL_ASK, 0) == NET_CALL_BAD_POINTER &&
           net_call(NET_CALL_ASK, (void *) 0xFFFFFFF0U) == NET_CALL_BAD_POINTER &&
           net_call(NET_CALL_ASK, &nowhere) == NET_CALL_BAD_POINTER &&
           net_call(NET_CALL_ASK, &in_constants) == NET_CALL_BAD_POINTER;
}

/* Every length around a block's and the area's own, and one the area has no room for. */
static int check_bytes(void)
{
    static const uint32_t lengths[] = {
        0, 1, NET_BLOCK_SIZE - 1U, NET_BLOCK_SIZE, NET_BLOCK_SIZE + 1U, NET_AREA_SIZE};

    for (uint32_t i = 0; i < sizeof(lengths) / sizeof(lengths[0]); i++) {
        Request request = {
            .what = TOYNET_ANSWER, .tag = 20U + i, .length = lengths[i], .into = large};

        large[lengths[i]] = GUARD;
        ask(&request);
        if (!is_answered(&request) || large[lengths[i]] != GUARD) {
            return 0;
        }
    }

    Request more = {.what = TOYNET_ANSWER, .tag = 30, .length = NET_AREA_SIZE + 1U, .into = large};

    ask(&more);
    more.length = NET_AREA_SIZE;

    return is_answered(&more);
}

static int check_lies(void)
{
    NetAsk lie = {.op = NET_OP_STATUS,
                  .arguments = {TOYNET_LIE, 0, 0},
                  .data = (uint32_t) small[0],
                  .length = 8};
    Request failing = {.what = TOYNET_LIE, .tag = 1, .length = 8, .into = small[1]};
    Request after = {.what = TOYNET_ANSWER, .tag = 40, .length = sizeof(small[2]), .into = small[2]};

    small[0][8] = GUARD;
    small[1][0] = GUARD;
    if (net_call(NET_CALL_ASK, &lie) != 0 || lie.results[0] != 8 || lie.address.family != 0 ||
        lie.address.length != 0 || small[0][8] != GUARD) {
        return 0;
    }
    ask(&failing);
    if (failing.error != TOYNET_LIE_ERROR || small[1][0] != GUARD) {
        return 0;
    }
    ask(&after);

    return is_answered(&after);
}

/* A request whose answer could not be written is never asked: what it is for would be lost. */
static int check_unwritable(void)
{
    NetAsk ask = {.op = NET_OP_STATUS,
                  .arguments = {TOYNET_ANSWER, 999, 0},
                  .data = (uint32_t) constant,
                  .length = sizeof(constant)};

    return net_call(NET_CALL_ASK, &ask) == NET_CALL_BAD_POINTER;
}

/* The copy ends while its other thread's request is kept, which goes back with its answer. */
static int check_ended(void)
{
    static char command[] = "APP.EXE /child";
    STARTUPINFOA startup;
    PROCESS_INFORMATION child;
    unsigned long code = 0;
    Request second = {.what = TOYNET_HOLD, .tag = 51, .at_once = 2, .length = 16, .into = small[0]};

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &child)) {
        return 0;
    }
    WaitForSingleObject(child.hProcess, INFINITE);
    GetExitCodeProcess(child.hProcess, &code);
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    ask(&second);

    return code == CHILD_LEFT_ONE_ASKING && is_answered(&second);
}

/* Sixteen are kept until they are all there, which takes every room; four find none until then. */
static int check_full(void)
{
    int right = 1;

    for (uint32_t i = 0; i < THREADS; i++) {
        requests[i] = (Request) {.what = i < NET_SLOTS ? TOYNET_HOLD : TOYNET_ANSWER,
                                 .tag = 60U + i,
                                 .at_once = NET_SLOTS,
                                 .into = small[i]};
        right = start(&requests[i]) && right;
    }
    for (uint32_t i = 0; i < THREADS; i++) {
        finish(&requests[i]);
        right = is_answered(&requests[i]) && right;
    }

    return right;
}

/*
 * The first keeps a block for a while, so that the second, which wants them
 * all, has to wait; the third could have one at once, and comes after it.
 */
static int check_turns(void)
{
    int right = 1;

    requests[0] = (Request) {.what = TOYNET_LATE, .tag = 90, .length = 32, .into = small[0]};
    requests[1] = (Request) {.tag = 91, .length = NET_AREA_SIZE, .into = large};
    requests[2] = (Request) {.tag = 92, .length = 32, .into = small[2]};
    for (uint32_t i = 0; i < 3U; i++) {
        right = start(&requests[i]) && right;
        Sleep(20);
    }
    for (uint32_t i = 0; i < 3U; i++) {
        finish(&requests[i]);
        right = is_answered(&requests[i]) && right;
    }

    return right && requests[1].sequence == requests[0].sequence + 1U &&
           requests[2].sequence == requests[1].sequence + 1U;
}

/* The process ends with one request unanswered, and another that waits for the room it has. */
static int check_dies(void)
{
    Request before = {.what = TOYNET_ANSWER, .tag = 1, .length = 32, .into = small[0]};
    Request after = {.what = TOYNET_ANSWER, .tag = 4, .length = 32, .into = small[0]};
    int right;

    ask(&before);
    right = is_answered(&before);
    requests[0] = (Request) {.what = TOYNET_DIE, .tag = 2, .length = 32, .into = small[0]};
    requests[1] =
        (Request) {.what = TOYNET_ANSWER, .tag = 3, .length = NET_AREA_SIZE, .into = large};
    for (uint32_t i = 0; i < 2U; i++) {
        right = start(&requests[i]) && right;
        Sleep(20);
    }
    for (uint32_t i = 0; i < 2U; i++) {
        finish(&requests[i]);
        right = requests[i].error == NET_CALL_NO_NETWORK && right;
    }
    ask(&after);

    return right && after.error == NET_CALL_NO_NETWORK;
}

/* The copy: a thread of it is in the middle of a request, and it ends. */
static void be_child(void)
{
    requests[0] =
        (Request) {.what = TOYNET_HOLD, .tag = 50, .at_once = 2, .length = 16, .into = small[0]};
    start(&requests[0]);
    Sleep(50);
    ExitProcess(CHILD_LEFT_ONE_ASKING);
}

static int check_none(void)
{
    Request request = {.length = 16, .into = small[0]};

    ask(&request);

    return request.error == NET_CALL_NO_NETWORK;
}

static char role(void)
{
    const char *line = GetCommandLineA();

    while (*line != '\0' && *line != '/') {
        line++;
    }

    return *line == '/' ? line[1] : '\0';
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    switch (role()) {
    case 'c':
        be_child();
        break;
    case 't':
        checks |= check_bytes() ? APP_NET_LINK_BYTES : 0;
        checks |= check_lies() ? APP_NET_LINK_LIES : 0;
        checks |= check_unwritable() ? APP_NET_LINK_UNWRITABLE : 0;
        checks |= check_ended() ? APP_NET_LINK_ENDED : 0;
        checks |= check_full() ? APP_NET_LINK_FULL : 0;
        checks |= check_turns() ? APP_NET_LINK_TURNS : 0;
        break;
    case 'd':
        checks |= check_dies() ? APP_NET_LINK_DIES : 0;
        break;
    case 'n':
        checks |= check_none() ? APP_NET_LINK_NONE : 0;
        break;
    default:
        checks |= check_status() ? APP_NET_LINK_STATUS : 0;
        checks |= check_configure() ? APP_NET_LINK_CONFIGURE : 0;
        checks |= check_refused() ? APP_NET_LINK_REFUSED : 0;
        checks |= check_pointers() ? APP_NET_LINK_POINTERS : 0;
        break;
    }
    checks |= stack_balanced ? APP_NET_LINK_STACK_BALANCE : 0;

    ExitProcess(APP_CHECKS_STATUS(checks));
}
