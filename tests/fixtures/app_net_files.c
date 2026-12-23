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
 * winsock.files: sockets in KERNEL32's hands (ADR-703), at 127.0.0.1, as
 * Q114HND has them on Windows 95. ReadFile and WriteFile receive and send: they
 * wait, or do not, or for some time, as the words kept with the socket say; the
 * end is no bytes, a cut the network's own error. The other calls on files know
 * no socket, and GetOverlappedResult says what its structure does. The words
 * kept with a socket are the socket's, whichever handle they are given
 * through, and an accepted one begins with the listening one's. All of a
 * program's sockets can be closed at once; and a program that ends cuts its
 * connections. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

#include "app_net.h"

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
__declspec(dllimport) int __stdcall DuplicateHandle(void *hSourceProcessHandle, void *hSourceHandle,
                                                    void *hTargetProcessHandle,
                                                    void **lpTargetHandle,
                                                    unsigned long dwDesiredAccess,
                                                    int bInheritHandle, unsigned long dwOptions);
__declspec(dllimport) void *__stdcall GetCurrentProcess(void);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) unsigned long __stdcall GetFileType(void *hFile);
__declspec(dllimport) unsigned long __stdcall GetFileSize(void *hFile,
                                                          unsigned long *lpFileSizeHigh);
__declspec(dllimport) unsigned long __stdcall SetFilePointer(void *hFile, long lDistanceToMove,
                                                             long *lpDistanceToMoveHigh,
                                                             unsigned long dwMoveMethod);
__declspec(dllimport) int __stdcall FlushFileBuffers(void *hFile);
__declspec(dllimport) int __stdcall GetHandleInformation(void *hObject, unsigned long *lpdwFlags);
__declspec(dllimport) int __stdcall GetOverlappedResult(void *hFile, void *lpOverlapped,
                                                        unsigned long *lpNumberOfBytesTransferred,
                                                        int bWait);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INFINITE 0xFFFFFFFFUL
#define FAILED 0xFFFFFFFFUL
#define ERROR_INVALID_HANDLE 6UL
#define ERROR_INVALID_PARAMETER 87UL
#define ERROR_CALL_NOT_IMPLEMENTED 120UL
#define ERROR_IO_INCOMPLETE 996UL
#define DUPLICATE_SAME_ACCESS 2UL
/* An error nothing here gives, so that a call that leaves the last one alone shows. */
#define KEPT 0x5A5AUL

#define WSAEINTR 10004UL

/* How long a thread that is to do something lets the others come to wait first. */
#define A_WHILE 100UL
/* More than both ends of a connection hold. */
#define MUCH 300000UL
/* The most a request takes at once. */
#define PIECE 4096UL

/* One call, with its answer, its count and the error it leaves. */
typedef struct
{
    void *thread;
    uint32_t socket;
    int writes;
    char bytes[8];
    int answer;
    unsigned long count;
    unsigned long error;
    unsigned long took;
} Moved;

static char much[MUCH];

static Moved move(uint32_t socket, int writes, void *bytes, unsigned long length)
{
    Moved moved;
    unsigned long before = GetTickCount();

    moved.count = 77;
    SetLastError(KEPT);
    moved.answer = writes ? WriteFile((void *) socket, bytes, length, &moved.count, 0)
                          : ReadFile((void *) socket, bytes, length, &moved.count, 0);
    moved.error = GetLastError();
    moved.took = GetTickCount() - before;

    return moved;
}

static int moves(uint32_t socket, int writes, void *bytes, unsigned long length, unsigned long count)
{
    Moved moved = move(socket, writes, bytes, length);

    return moved.answer == 1 && moved.count == count && moved.error == 0;
}

static int refuses(uint32_t socket, int writes, unsigned long error)
{
    char bytes[8] = "refused";
    Moved moved = move(socket, writes, bytes, sizeof(bytes));

    return moved.answer == 0 && moved.count == 0 && moved.error == error;
}

static uint32_t note(uint32_t socket, uint32_t which, uint32_t keep, uint32_t set)
{
    NetNote change = {.socket = socket, .which = which, .keep = keep, .set = set};

    return net_call(NET_CALL_NOTE, &change);
}

/* The words that a request brings back. */
static uint32_t noted(uint32_t socket, uint32_t which)
{
    NetAsk ask = {.op = NET_OP_STATE, .socket = socket};

    return net_call(NET_CALL_ASK, &ask) == 0 ? ask.notes[which] : 0xDEADU;
}

static uint32_t copy_of(uint32_t socket)
{
    void *copy = 0;

    DuplicateHandle(GetCurrentProcess(), (void *) socket, GetCurrentProcess(), &copy, 0, 0,
                    DUPLICATE_SAME_ACCESS);

    return (uint32_t) copy;
}

static void close_two(uint32_t one, uint32_t other)
{
    net_ask(NET_OP_CLOSE, one, 0);
    net_ask(NET_OP_CLOSE, other, 0);
}

static void *start(unsigned long(__stdcall *run)(void *), void *argument)
{
    unsigned long id;

    return CreateThread(0, 0, run, argument, 0, &id);
}

static void finish(void *thread)
{
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
}

static unsigned long __stdcall move_in_thread(void *argument)
{
    Moved *job = argument;
    Moved moved = move(job->socket, job->writes, job->bytes, sizeof(job->bytes));

    job->answer = moved.answer;
    job->count = moved.count;
    job->error = moved.error;
    job->took = moved.took;

    return 0;
}

static unsigned long __stdcall write_later(void *argument)
{
    unsigned long count;

    Sleep(A_WHILE);
    WriteFile((void *) *(uint32_t *) argument, "late", 4, &count, 0);

    return 0;
}

static int check_pass(void)
{
    char got[16] = "";
    uint32_t one;
    uint32_t other;
    int right = net_pair(&one, &other);
    uint32_t copy = copy_of(one);

    right = right && moves(one, 1, "written", 7, 7) &&
            net_state(other, NET_STATE_READABLE) != 0 && moves(other, 0, got, sizeof(got), 7) &&
            app_bytes_equal(got, "written", 7) && moves(copy, 1, "through a copy", 14, 14) &&
            net_state(other, NET_STATE_READABLE) != 0 && moves(other, 0, got, 7, 7) &&
            app_bytes_equal(got, "through", 7) && moves(other, 0, got, sizeof(got), 7) &&
            app_bytes_equal(got, " a copy", 7) && moves(other, 0, got, 0, 0);
    net_ask(NET_OP_CLOSE, copy, 0);
    close_two(one, other);

    return right;
}

/* It waits until something comes, or for as long as it may, or not at all. */
static int check_waits(void)
{
    static char got[16];
    uint32_t one;
    uint32_t other;
    int right = net_pair(&one, &other);
    void *thread = start(write_later, &one);
    Moved moved = move(other, 0, got, sizeof(got));

    finish(thread);
    right = right && moved.answer == 1 && moved.count == 4 && moved.took >= A_WHILE - 20UL &&
            app_bytes_equal(got, "late", 4);

    right = right && note(other, NET_NOTE_RECEIVE_TIME, 0, 200U + 1U) == 0;
    moved = move(other, 0, got, sizeof(got));
    right = right && moved.answer == 0 && moved.count == 0 && moved.error == NET_ERROR_TIMED_OUT &&
            moved.took >= 190UL && moved.took < 5000UL;
    right = right && moves(one, 1, "again", 5, 5) && net_state(other, NET_STATE_READABLE) != 0 &&
            moves(other, 0, got, sizeof(got), 5);
    /* No time at all. */
    right = right && note(other, NET_NOTE_RECEIVE_TIME, 0, 1U) == 0 &&
            refuses(other, 0, NET_ERROR_TIMED_OUT);
    right = right && note(other, NET_NOTE_FLAGS, 0xFFFFFFFFU, NET_NOTED_NO_WAITING) == 0 &&
            refuses(other, 0, NET_ERROR_WOULD_BLOCK);
    close_two(one, other);

    return right;
}

static unsigned long __stdcall write_much(void *argument)
{
    Moved *job = argument;
    Moved moved = move(job->socket, 1, much, MUCH);

    job->answer = moved.answer;
    job->count = moved.count;
    job->error = moved.error;

    return 0;
}

/* A writer waits for the reader as well, for ever or for some time, or gives what it can. */
static int check_much(void)
{
    static Moved writer;
    static char part[PIECE];
    uint32_t one;
    uint32_t other;
    int right = net_pair(&one, &other);
    unsigned long got = 0;
    unsigned long count;

    for (unsigned long i = 0; i < MUCH; i++) {
        much[i] = (char) (i * 7UL + i / 251UL);
    }
    writer.socket = one;

    void *thread = start(write_much, &writer);

    while (got < MUCH && ReadFile((void *) other, part, PIECE, &count, 0) && count != 0) {
        for (unsigned long i = 0; i < count; i++) {
            right = right && part[i] == (char) ((got + i) * 7UL + (got + i) / 251UL);
        }
        got += count;
    }
    finish(thread);
    right = right && got == MUCH && writer.answer == 1 && writer.count == MUCH && writer.error == 0;

    /* Nobody reads now. */
    right = right && note(one, NET_NOTE_SEND_TIME, 0, 200U + 1U) == 0;

    Moved moved = move(one, 1, much, MUCH);

    right = right && moved.answer == 0 && moved.error == NET_ERROR_TIMED_OUT && moved.took >= 190UL;
    close_two(one, other);
    right = net_pair(&one, &other) && right &&
            note(one, NET_NOTE_FLAGS, 0, NET_NOTED_NO_WAITING) == 0;
    moved = move(one, 1, much, MUCH);
    right = right && moved.answer == 1 && moved.count != 0 && moved.count < MUCH &&
            refuses(one, 1, NET_ERROR_WOULD_BLOCK);
    close_two(one, other);

    return right;
}

/* The end again and again, and a cut again and again. */
static int check_ends(void)
{
    char got[16];
    uint32_t one;
    uint32_t other;
    int right = net_pair(&one, &other) && moves(one, 1, "last", 4, 4);

    net_ask(NET_OP_CLOSE, one, 0);
    right = right && net_state(other, NET_STATE_ENDED) != 0 && moves(other, 0, got, sizeof(got), 4) &&
            moves(other, 0, got, sizeof(got), 0) && moves(other, 0, got, sizeof(got), 0);
    net_ask(NET_OP_CLOSE, other, 0);

    NetAsk cut = {.op = NET_OP_SET_OPTION, .arguments = {NetOptionLinger, 1, 0}};

    right = net_pair(&one, &other) && right;
    cut.socket = one;
    right = right && net_call(NET_CALL_ASK, &cut) == 0;
    net_ask(NET_OP_CLOSE, one, 0);
    right = right && net_state(other, NET_STATE_FAILED) != 0 &&
            refuses(other, 0, NET_ERROR_RESET) && refuses(other, 0, NET_ERROR_RESET) &&
            refuses(other, 1, NET_ERROR_RESET) && refuses(other, 1, NET_ERROR_RESET);
    net_ask(NET_OP_CLOSE, other, 0);

    return right;
}

/* What there is nobody at the other end of; and datagrams, which come whole or not at all. */
static int check_refused(void)
{
    char few[4];
    uint32_t stream = net_open(NET_KIND_STREAM);
    uint32_t datagrams = net_open(NET_KIND_DATAGRAM);
    int right = refuses(stream, 0, NET_ERROR_NOT_CONNECTED) &&
                refuses(stream, 1, NET_ERROR_NOT_CONNECTED) &&
                refuses(datagrams, 0, NET_ERROR_INVALID) &&
                net_ask_address(NET_OP_BIND, datagrams, net_address(LOOPBACK, 0)) == 0 &&
                net_ask_address(NET_OP_CONNECT, datagrams,
                                net_address(LOOPBACK, net_port(datagrams))) == 0 &&
                moves(datagrams, 1, "too long", 8, 8) && moves(datagrams, 1, "next", 4, 4) &&
                net_state(datagrams, NET_STATE_READABLE) != 0;
    Moved moved = move(datagrams, 0, few, sizeof(few));

    right = right && moved.answer == 0 && moved.error == NET_ERROR_MESSAGE_SIZE &&
            app_bytes_equal(few, "too ", 4) && moves(datagrams, 0, few, sizeof(few), 4) &&
            app_bytes_equal(few, "next", 4);
    close_two(stream, datagrams);

    return right;
}

/* Closed under a call that waits, by another thread. */
static int check_closed(void)
{
    static Moved waiting;
    uint32_t one;
    uint32_t other;
    int right = net_pair(&one, &other);

    waiting.socket = other;
    waiting.thread = start(move_in_thread, &waiting);
    Sleep(A_WHILE);
    SetLastError(KEPT);
    right = CloseHandle((void *) other) && GetLastError() == 0 && right;
    finish(waiting.thread);
    net_ask(NET_OP_CLOSE, one, 0);

    return right && waiting.answer == 0 && waiting.count == 0 && waiting.error == WSAEINTR;
}

/* What a file has and a socket has not. */
static int check_no_file(void)
{
    uint32_t socket = net_open(NET_KIND_STREAM);
    void *file = (void *) socket;
    int right = GetFileType(file) == 0;

    SetLastError(KEPT);
    right = GetFileSize(file, 0) == FAILED && GetLastError() == ERROR_INVALID_HANDLE && right;
    SetLastError(KEPT);
    right = SetFilePointer(file, 0, 0, 0) == FAILED && GetLastError() == ERROR_INVALID_HANDLE && right;
    SetLastError(KEPT);
    right = !FlushFileBuffers(file) && GetLastError() == ERROR_INVALID_HANDLE && right;
    SetLastError(KEPT);
    right = WaitForSingleObject(file, 0) == FAILED && GetLastError() == ERROR_INVALID_HANDLE && right;
    net_ask(NET_OP_CLOSE, socket, 0);

    return right;
}

typedef struct
{
    unsigned long internal;
    unsigned long internal_high;
    unsigned long offset;
    unsigned long offset_high;
    void *event;
} Overlapped;

/* What came of a call beside the program: its answer, with the error and the count it leaves. */
static int came(void *handle, Overlapped *overlapped, int waits, int answer, unsigned long error,
                unsigned long count)
{
    unsigned long told = 77;

    SetLastError(KEPT);

    return GetOverlappedResult(handle, overlapped, &told, waits) == answer &&
           GetLastError() == error && told == count;
}

static unsigned long __stdcall complete_later(void *argument)
{
    Overlapped *overlapped = argument;

    Sleep(A_WHILE);
    overlapped->internal_high = 9;
    SetEvent(overlapped->event);

    return 0;
}

/* The structure and its event say it all, for a socket; and what a handle is Windows 95 never says. */
static int check_overlapped(void)
{
    Overlapped overlapped;
    void *socket = (void *) net_open(NET_KIND_STREAM);
    unsigned long flags = KEPT;
    int right;

    overlapped.internal = 0;
    overlapped.internal_high = 5;
    overlapped.offset = 0;
    overlapped.offset_high = 0;
    overlapped.event = CreateEventA(0, 1, 0, 0);
    right = came(socket, &overlapped, 0, 0, ERROR_IO_INCOMPLETE, 77);
    overlapped.internal = 1;
    right = came(socket, &overlapped, 0, 0, ERROR_IO_INCOMPLETE, 0) && right;

    void *thread = start(complete_later, &overlapped);

    right = came(socket, &overlapped, 1, 1, KEPT, 9) && came(socket, &overlapped, 0, 1, KEPT, 9) && right;
    finish(thread);
    overlapped.internal = 0;
    right = came(socket, &overlapped, 0, 1, KEPT, 77) && right;
    right = came(overlapped.event, &overlapped, 0, 0, KEPT, 77) && right;
    right = came(0, &overlapped, 0, 0, ERROR_INVALID_HANDLE, 77) && right;
    right = came(socket, 0, 0, 0, ERROR_INVALID_PARAMETER, 77) && right;
    CloseHandle(overlapped.event);
    right = came(socket, &overlapped, 1, 0, ERROR_INVALID_PARAMETER, 77) && right;
    right = !GetHandleInformation(socket, &flags) && GetLastError() == ERROR_CALL_NOT_IMPLEMENTED &&
            flags == KEPT && right;
    net_ask(NET_OP_CLOSE, (uint32_t) socket, 0);

    return right;
}

/* The words are the socket's own: 0 at first, changed bit by bit, seen through every handle. */
static int check_notes(void)
{
    uint16_t port;
    uint32_t listening = net_listen(1, &port);
    uint32_t caller = net_open(NET_KIND_STREAM);
    uint32_t copy = copy_of(listening);
    NetWaited waited = {.socket = copy, .states = 0};
    NetWait wait = {.waited = (uint32_t) &waited, .count = 1, .milliseconds = 0};
    int right = noted(listening, 0) == 0 && noted(listening, 1) == 0 && noted(listening, 2) == 0 &&
                note(listening, NET_NOTE_FLAGS, 0, 0xF0U) == 0 &&
                note(listening, NET_NOTE_FLAGS, ~0x30U, 0x2U) == 0 &&
                note(listening, NET_NOTE_SEND_TIME, 0, 9U) == 0 && noted(copy, 0) == 0xC2U &&
                noted(copy, 1) == 0 && noted(copy, 2) == 9U && noted(caller, 0) == 0 &&
                net_call(NET_CALL_WAIT, &wait) == 0 && waited.flags == 0xC2U;
    uint32_t error = net_ask_address(NET_OP_CONNECT, caller, net_address(LOOPBACK, port));
    uint32_t accepted = net_accept(listening);

    right = right && (error == 0 || error == NET_ERROR_IN_PROGRESS) && noted(accepted, 0) == 0xC2U &&
            noted(accepted, 2) == 9U && note(accepted, NET_NOTE_FLAGS, 0, 0) == 0 &&
            noted(listening, 0) == 0xC2U;
    right = right && note(listening, NET_NOTES, 0, 0) == NET_CALL_REFUSED &&
            note(0, 0, 0, 0) == NET_ERROR_NOT_SOCKET && note(0x1235U, 0, 0, 0) == NET_ERROR_NOT_SOCKET &&
            net_call(NET_CALL_NOTE, 0) == NET_CALL_BAD_POINTER;
    net_ask(NET_OP_CLOSE, copy, 0);
    net_ask(NET_OP_CLOSE, accepted, 0);
    close_two(listening, caller);

    return right;
}

static int check_all_closed(void)
{
    uint32_t one;
    uint32_t other;
    int right = net_pair(&one, &other);
    uint32_t copy = copy_of(one);
    NetAsk all = {.op = NET_OP_CLOSE};

    right = net_call(NET_CALL_ASK, &all) == 0 && all.results[0] == 3U && right;
    right = net_ask(NET_OP_STATE, one, 0) == NET_ERROR_NOT_SOCKET &&
            net_ask(NET_OP_STATE, other, 0) == NET_ERROR_NOT_SOCKET &&
            net_ask(NET_OP_STATE, copy, 0) == NET_ERROR_NOT_SOCKET && right;

    return net_call(NET_CALL_ASK, &all) == 0 && all.results[0] == 0 && right;
}

/*
 * A child that calls, says a word, and once that was heard ends with its socket
 * open, or closes all it has before: either way its connection is cut.
 */
static int check_cut_by(const char *how)
{
    static const char digits[] = "0123456789ABCDEF";
    char command[] = "APP.EXE /child 0000";
    STARTUPINFOA startup;
    PROCESS_INFORMATION child;
    uint16_t port;
    uint32_t listening = net_listen(1, &port);
    char got[8];

    for (int i = 0; i < 4; i++) {
        command[15 + i] = digits[port >> (12 - 4 * i) & 0xF];
    }
    for (int i = 0; how[i] != '\0'; i++) {
        command[9 + i] = how[i];
    }
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &child)) {
        return 0;
    }

    uint32_t called = net_accept(listening);
    int right = moves(called, 0, got, sizeof(got), 5) && app_bytes_equal(got, "alive", 5);

    WaitForSingleObject(child.hProcess, INFINITE);
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    right = right && net_state(called, NET_STATE_FAILED) != 0 && refuses(called, 0, NET_ERROR_RESET);
    close_two(called, listening);

    return right;
}

static void be_child(const char *digits, int closes_all)
{
    NetAsk all = {.op = NET_OP_CLOSE};
    uint32_t port = 0;
    uint32_t socket = net_open(NET_KIND_STREAM);

    for (; *digits != '\0'; digits++) {
        port = port << 4 | (uint32_t) (*digits <= '9' ? *digits - '0' : *digits - 'A' + 10);
    }
    net_ask_address(NET_OP_CONNECT, socket, net_address(LOOPBACK, (uint16_t) port));
    if (net_state(socket, NET_STATE_CONNECTED) != 0) {
        move(socket, 1, "alive", 5);
    }
    /* What was sent is there by then. */
    Sleep(A_WHILE);
    if (closes_all) {
        net_call(NET_CALL_ASK, &all);
    }
    ExitProcess(0);
}

void mainCRTStartup(void)
{
    const char *line = GetCommandLineA();
    unsigned long checks = 0;

    while (*line != '\0' && *line != '/') {
        line++;
    }
    if (*line == '/') {
        be_child(line + 7, line[1] == 'd');
    }

    checks |= check_pass() ? APP_NET_FILES_PASS : 0;
    checks |= check_waits() ? APP_NET_FILES_WAITS : 0;
    checks |= check_much() ? APP_NET_FILES_MUCH : 0;
    checks |= check_ends() ? APP_NET_FILES_ENDS : 0;
    checks |= check_refused() ? APP_NET_FILES_REFUSED : 0;
    checks |= check_closed() ? APP_NET_FILES_CLOSED : 0;
    checks |= check_no_file() ? APP_NET_FILES_NO_FILE : 0;
    checks |= check_overlapped() ? APP_NET_FILES_OVERLAPPED : 0;
    checks |= check_notes() ? APP_NET_FILES_NOTES : 0;
    checks |= check_all_closed() ? APP_NET_FILES_ALL_CLOSED : 0;
    checks |= check_cut_by("child") && check_cut_by("done!") ? APP_NET_FILES_PROGRAM_ENDS : 0;
    checks |= net_stack_balanced ? APP_NET_FILES_STACK_BALANCE : 0;
    ExitProcess(APP_CHECKS_STATUS(checks));
}
