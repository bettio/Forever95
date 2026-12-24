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
 * winsock.no_card and winsock.no_init, on a PC without a network card
 * (ADR-706). There is no network at first. As INIT.EXE's shell this program and
 * a copy of it ask for a socket at the same time, and then talk to each other;
 * nobody outside can be reached. Without INIT.EXE, with /none, there is no
 * network at all, as on Windows 95 without TCP/IP. It prints what it finds.
 */

#include "app_support.h"
#include "app_winsock.h"

#include "forever95/net_call.h"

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
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);

#define INFINITE 0xFFFFFFFFUL
#define PORT 0x7B25
#define CHILD_RIGHT 7UL
/* 10.1.2.3, which is nowhere here. */
#define OUTSIDE 0x0302010AUL

static void *out;

static void tell(const char *what, unsigned long value)
{
    char digits[11];

    app_dec(value, digits);
    app_report(out, what, digits);
}

/* The kernel is offered a network, whoever may have asked for it. */
static unsigned long offered(void)
{
    static NetWaited network;
    static NetWait wait;
    unsigned long id = NET_CALL;

    wait.waited = (uint32_t) &network;
    wait.count = 1;
    __asm__ __volatile__("int $0x30" : "+a"(id) : "c"(NET_CALL_WAIT), "d"(&wait) : "memory");

    return id != NET_CALL_NO_NETWORK;
}

static void address_of(SOCKADDR_IN *at, unsigned long address)
{
    app_fill(at, 0, sizeof(*at));
    at->sin_family = AF_INET;
    at->sin_addr = address;
    at->sin_port = PORT;
}

/* This program again, by its own name. */
static int start_child(PROCESS_INFORMATION *child)
{
    static STARTUPINFOA startup;
    static char command[100];
    const char *line = GetCommandLineA();
    const char *ending = " /child";
    unsigned long length = 0;

    while (line[length] != '\0' && line[length] != ' ' && length < 80) {
        command[length] = line[length];
        length++;
    }
    while (*ending != '\0') {
        command[length++] = *ending++;
    }
    command[length] = '\0';
    startup.cb = sizeof(startup);

    return CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, child);
}

/* Calls the other one, once that one listens, and is answered. */
static void be_child(void)
{
    SOCKET calling = socket(AF_INET, SOCK_STREAM, 0);
    SOCKADDR_IN at;
    char got[8];
    int tries = 0;

    address_of(&at, LOOPBACK);
    while (connect(calling, &at, sizeof(at)) != 0 && WSAGetLastError() == WSAECONNREFUSED &&
           tries < 100) {
        Sleep(50);
        tries++;
    }
    ExitProcess(send(calling, "hello", 5, 0) == 5 && recv(calling, got, sizeof(got), 0) == 5 &&
                        app_bytes_equal(got, "there", 5)
                    ? CHILD_RIGHT
                    : 1);
}

static void two_programs(void)
{
    PROCESS_INFORMATION child;
    SOCKADDR_IN at;
    char got[8];
    unsigned long code = 0;

    if (!start_child(&child)) {
        return;
    }

    SOCKET listening = socket(AF_INET, SOCK_STREAM, 0);

    address_of(&at, LOOPBACK);

    int right = bind(listening, &at, sizeof(at)) == 0 && listen(listening, 1) == 0;
    SOCKET called = accept(listening, 0, 0);

    right = recv(called, got, sizeof(got), 0) == 5 && app_bytes_equal(got, "hello", 5) &&
            send(called, "there", 5, 0) == 5 && right;
    WaitForSingleObject(child.hProcess, INFINITE);
    GetExitCodeProcess(child.hProcess, &code);
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    closesocket(called);
    closesocket(listening);
    tell("two programs ", right && code == CHILD_RIGHT);
}

void mainCRTStartup(void)
{
    static WSADATA data;
    const char *line = GetCommandLineA();
    SOCKADDR_IN at;

    while (*line != '\0' && *line != '/') {
        line++;
    }
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (WSAStartup(0x0101, &data) != 0) {
        ExitProcess(2);
    }
    if (*line == '/' && line[1] == 'c') {
        be_child();
    }
    tell("a network at first ", offered());
    if (*line == '/') {
        tell("a socket ", socket(AF_INET, SOCK_STREAM, 0) == INVALID_SOCKET
                              ? (unsigned long) WSAGetLastError()
                              : 0);
        tell("a name ", gethostbyname("localhost") == 0 ? (unsigned long) WSAGetLastError() : 0);
    } else {
        two_programs();

        SOCKET calling = socket(AF_INET, SOCK_STREAM, 0);
        unsigned long began = GetTickCount();

        address_of(&at, OUTSIDE);
        connect(calling, &at, sizeof(at));
        tell("outside ", (unsigned long) WSAGetLastError());
        tell("at once ", GetTickCount() - began < 5000UL);
        tell("a name ", gethostbyname("localhost") != 0);
        closesocket(calling);
    }
    tell("a network then ", offered());
    WSACleanup();
    ExitProcess(0);
}
