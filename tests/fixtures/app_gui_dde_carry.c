/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DDE between processes, as an installer talks to the shell's Program
 * Manager: the program starts itself with "/server", which shows a raw DDE
 * server's window, and then talks to it through DDEML. The server reads the
 * execute's command through the handle it was given, acknowledges it with
 * that handle, and answers a request with a block of its own, which is gone
 * once it is posted; it exits with a bit for each command that read right and
 * for the block. The client checks the executes' answers, the requests' data
 * and the server's exit, with short texts and with some of many pages. Before
 * that it talks to a server that answers it with two windows. Each part
 * reports in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall GlobalAlloc(unsigned int uFlags, unsigned long dwBytes);
__declspec(dllimport) void *__stdcall GlobalLock(void *hMem);
__declspec(dllimport) int __stdcall GlobalUnlock(void *hMem);
__declspec(dllimport) unsigned long __stdcall GlobalSize(void *hMem);
__declspec(dllimport) unsigned short __stdcall GlobalAddAtomA(const char *lpString);
__declspec(dllimport) unsigned int __stdcall GlobalGetAtomNameA(unsigned short nAtom,
                                                                char *lpBuffer, int nSize);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName, const char *lpWindowName);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) long __stdcall PackDDElParam(unsigned int msg, unsigned int uiLo,
                                                   unsigned int uiHi);
__declspec(dllimport) unsigned int __stdcall DdeInitializeA(unsigned long *pidInst,
                                                            void *pfnCallback,
                                                            unsigned long afCmd,
                                                            unsigned long ulRes);
__declspec(dllimport) unsigned long __stdcall DdeCreateStringHandleA(unsigned long idInst,
                                                                     const char *psz,
                                                                     int iCodePage);
__declspec(dllimport) unsigned long __stdcall DdeConnect(unsigned long idInst,
                                                         unsigned long hszService,
                                                         unsigned long hszTopic, void *pCC);
__declspec(dllimport) unsigned long __stdcall DdeClientTransaction(
    unsigned char *pData, unsigned long cbData, unsigned long hConv, unsigned long hszItem,
    unsigned int wFmt, unsigned int wType, unsigned long dwTimeout, unsigned long *pdwResult);
__declspec(dllimport) unsigned long __stdcall DdeGetData(unsigned long hData,
                                                         unsigned char *pDst,
                                                         unsigned long cbMax,
                                                         unsigned long cbOff);
__declspec(dllimport) int __stdcall DdeFreeDataHandle(unsigned long hData);
__declspec(dllimport) int __stdcall DdeDisconnect(unsigned long hConv);
__declspec(dllimport) int __stdcall DdeUninitialize(unsigned long idInst);

#define WS_POPUP 0x80000000UL
#define GMEM_MOVEABLE 0x0002U
#define GMEM_DDESHARE 0x2000U
#define CF_TEXT 1U
#define APPCMD_CLIENTONLY 0x00000010UL
#define XTYP_EXECUTE 0x4050U
#define XTYP_REQUEST 0x20B0U
#define XTYP_DISCONNECT 0x80C2U
#define WM_DDE_INITIATE 0x03E0U
#define WM_DDE_TERMINATE 0x03E1U
#define WM_DDE_ACK 0x03E4U
#define WM_DDE_DATA 0x03E5U
#define WM_DDE_REQUEST 0x03E6U
#define WM_DDE_EXECUTE 0x03E8U
#define DDE_FACK 0x8000U
/* A request's answer: fResponse and fRelease, no acknowledgement asked for. */
#define DATA_FLAGS 0x3000U

static const char class_name[] = "F95_DDE_CARRY";
static const char command_text[] = "[CreateGroup(Carried,1)]";
static const char answer_text[] = "answer";
/* Each longer than a page, and the answer longer than 64 KB. */
#define LONG_COMMAND 9000UL
#define LONG_ANSWER 70000UL
static unsigned char long_text[LONG_ANSWER];
static int command_read;
static int long_read;
static int answer_freed;
/* How often the client was told that a conversation ended. */
static int disconnected;

/* Text whose every byte says where it stands: "abc...", the period no power of two. */
static void fill_long(unsigned char *bytes, unsigned long size)
{
    for (unsigned long index = 0; index < size; index++) {
        bytes[index] = (unsigned char) ('a' + index % 23);
    }
    bytes[size - 1] = 0;
}

static int is_long(const unsigned char *bytes, unsigned long size)
{
    unsigned long index = 0;

    while (index < size - 1 && bytes[index] == (unsigned char) ('a' + index % 23)) {
        index++;
    }

    return index == size - 1 && bytes[index] == 0;
}

static int same_text(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

static int names(long lparam, const char *service, const char *topic)
{
    char got_service[16];
    char got_topic[16];

    got_service[0] = '\0';
    got_topic[0] = '\0';
    GlobalGetAtomNameA((unsigned short) (lparam & 0xFFFF), got_service, sizeof(got_service));
    GlobalGetAtomNameA((unsigned short) ((unsigned long) lparam >> 16), got_topic,
                       sizeof(got_topic));

    return same_text(got_service, service) && same_text(got_topic, topic);
}

static int names_item(long lparam, const char *item)
{
    char got[16];

    got[0] = '\0';
    GlobalGetAtomNameA((unsigned short) ((unsigned long) lparam >> 16), got, sizeof(got));

    return same_text(got, item);
}

/* The server's window, and two that both take a conversation about the topic TWICE. */
static void *server_window;
static void *twice_windows[2];

static void acknowledge(void *client, void *window, const char *topic)
{
    unsigned long service = GlobalAddAtomA("CARRY");
    unsigned long name = GlobalAddAtomA(topic);

    SendMessageA(client, WM_DDE_ACK, (unsigned int) window, (long) (service | name << 16));
}

/* The server: a raw DDE window, as Program Manager's is. */
static long __stdcall server_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                       long lparam)
{
    void *client = (void *) wparam;

    switch (message) {
    case WM_DDE_INITIATE:
        if (hwnd == server_window && names(lparam, "CARRY", "TOPIC")) {
            acknowledge(client, hwnd, "TOPIC");
        }
        if (hwnd == twice_windows[0] && names(lparam, "CARRY", "TWICE")) {
            acknowledge(client, twice_windows[0], "TWICE");
            acknowledge(client, twice_windows[1], "TWICE");
        }
        return 0;
    case WM_DDE_EXECUTE: {
        const char *text = (const char *) GlobalLock((void *) lparam);

        command_read |= text != 0 && same_text(text, command_text);
        long_read |= text != 0 && GlobalSize((void *) lparam) >= LONG_COMMAND &&
                     is_long((const unsigned char *) text, LONG_COMMAND);
        if (text != 0) {
            GlobalUnlock((void *) lparam);
        }
        PostMessageA(client, WM_DDE_ACK, (unsigned int) hwnd,
                     PackDDElParam(WM_DDE_ACK, DDE_FACK, (unsigned int) lparam));
        return 0;
    }
    case WM_DDE_REQUEST: {
        unsigned long size = names_item(lparam, "LONG") ? LONG_ANSWER : sizeof(answer_text);
        void *block = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, 4 + size);
        unsigned char *bytes = (unsigned char *) GlobalLock(block);

        if (bytes != 0) {
            bytes[0] = (unsigned char) DATA_FLAGS;
            bytes[1] = (unsigned char) (DATA_FLAGS >> 8);
            bytes[2] = (unsigned char) CF_TEXT;
            bytes[3] = 0;
            if (size == LONG_ANSWER) {
                fill_long(bytes + 4, size);
            } else {
                for (unsigned long index = 0; index < size; index++) {
                    bytes[4 + index] = (unsigned char) answer_text[index];
                }
            }
            GlobalUnlock(block);
        }
        PostMessageA(client, WM_DDE_DATA, (unsigned int) hwnd,
                     PackDDElParam(WM_DDE_DATA, (unsigned int) block,
                                   (unsigned long) lparam >> 16));
        /* The client frees the block it was given, which is not this one. */
        answer_freed = GlobalSize(block) == 0;
        return 0;
    }
    case WM_DDE_TERMINATE:
        PostMessageA(client, WM_DDE_TERMINATE, (unsigned int) hwnd, 0);
        if (hwnd == server_window) {
            PostQuitMessage(0);
        }
        return 0;
    default:
        return DefWindowProcA(hwnd, message, wparam, lparam);
    }
}

static void *make_window(const char *title)
{
    return CreateWindowExA(0, class_name, title, WS_POPUP, 0, 0, 10, 10, 0, 0, GetModuleHandleA(0),
                           0);
}

static void server(void)
{
    WNDCLASSA window_class;
    MSG message;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) server_procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = class_name;
    RegisterClassA(&window_class);

    /* The one the client looks for comes last, once the others can answer. */
    twice_windows[0] = make_window("first");
    twice_windows[1] = make_window("second");
    server_window = make_window("server");

    while (server_window != 0 && GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    DestroyWindow(server_window);
    ExitProcess((command_read ? 1U : 0U) | (long_read ? 2U : 0U) | (answer_freed ? 4U : 0U));
}

static unsigned long __stdcall callback(unsigned int type, unsigned int format,
                                        unsigned long conversation, unsigned long one,
                                        unsigned long two, unsigned long data,
                                        unsigned long data1, unsigned long data2)
{
    (void) format;
    (void) conversation;
    (void) one;
    (void) two;
    (void) data;
    (void) data1;
    (void) data2;

    if (type == XTYP_DISCONNECT) {
        disconnected++;
    }

    return 0;
}

/*
 * A server that takes the conversation with two windows: DDEML keeps the
 * first and ends the second, whose answer to that is not the first one's end.
 */
static int one_of_two(unsigned long id, unsigned long service, unsigned long item)
{
    unsigned char text[16];
    unsigned long conversation =
        DdeConnect(id, service, DdeCreateStringHandleA(id, "TWICE", 0), 0);
    unsigned long data = conversation != 0 ? DdeClientTransaction(0, 0, conversation, item, CF_TEXT,
                                                                  XTYP_REQUEST, 2000, 0)
                                           : 0;
    int answered;

    app_fill(text, 0, sizeof(text));
    answered = data > 1 && DdeGetData(data, text, sizeof(text) - 1, 0) >= sizeof(answer_text) &&
               same_text((const char *) text, answer_text) && disconnected == 0;
    if (data > 1) {
        DdeFreeDataHandle(data);
    }

    return conversation != 0 && DdeDisconnect(conversation) && answered;
}

static int has_word(const char *word)
{
    const char *line = GetCommandLineA();
    unsigned long i;

    for (; *line != '\0'; line++) {
        for (i = 0; word[i] != '\0' && line[i] == word[i]; i++) {
        }
        if (word[i] == '\0') {
            return 1;
        }
    }

    return 0;
}

void mainCRTStartup(void)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION started;
    char command[] = "APP.EXE /server";
    unsigned long checks = 0;
    unsigned long code = 0;
    unsigned long id = 0;
    unsigned long result = 0;
    unsigned char text[16];

    if (has_word("/server")) {
        server();
    }

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    for (int tries = 0; tries < 200 && FindWindowA(class_name, "server") == 0; tries++) {
        Sleep(10);
    }

    if (DdeInitializeA(&id, (void *) callback, APPCMD_CLIENTONLY, 0) == 0) {
        unsigned long service = DdeCreateStringHandleA(id, "CARRY", 0);
        unsigned long topic = DdeCreateStringHandleA(id, "TOPIC", 0);
        unsigned long item = DdeCreateStringHandleA(id, "ITEM", 0);

        if (one_of_two(id, service, item)) {
            checks |= APP_DDE_CARRY_TWICE;
        }

        unsigned long conversation = DdeConnect(id, service, topic, 0);

        if (conversation != 0 &&
            DdeClientTransaction((unsigned char *) command_text, sizeof(command_text),
                                 conversation, 0, 0, XTYP_EXECUTE, 2000, &result) == 1 &&
            (result & 0xFFFFU) == DDE_FACK) {
            checks |= APP_DDE_CARRY_ACKED;
        }

        unsigned long data =
            conversation != 0 ? DdeClientTransaction(0, 0, conversation, item, CF_TEXT,
                                                     XTYP_REQUEST, 2000, &result)
                              : 0;

        app_fill(text, 0, sizeof(text));
        if (data > 1 && DdeGetData(data, text, sizeof(text) - 1, 0) >= sizeof(answer_text) &&
            same_text((const char *) text, answer_text)) {
            checks |= APP_DDE_CARRY_REQUESTED;
        }
        if (data > 1) {
            DdeFreeDataHandle(data);
        }
        fill_long(long_text, LONG_COMMAND);

        unsigned long long_result =
            conversation != 0 ? DdeClientTransaction(long_text, LONG_COMMAND, conversation, 0, 0,
                                                     XTYP_EXECUTE, 2000, &result)
                              : 0;
        unsigned long long_item = DdeCreateStringHandleA(id, "LONG", 0);

        data = conversation != 0 ? DdeClientTransaction(0, 0, conversation, long_item, CF_TEXT,
                                                        XTYP_REQUEST, 2000, &result)
                                 : 0;
        app_fill(long_text, 0, sizeof(long_text));
        if (long_result == 1 && data > 1 &&
            DdeGetData(data, long_text, LONG_ANSWER, 0) == LONG_ANSWER &&
            is_long(long_text, LONG_ANSWER)) {
            checks |= APP_DDE_CARRY_LONG;
        }
        if (data > 1) {
            DdeFreeDataHandle(data);
        }
        if (conversation != 0) {
            DdeDisconnect(conversation);
        }
        /* The server ends once it is told the conversation has. */
        WaitForSingleObject(started.hProcess, 2000);
        DdeUninitialize(id);
    }

    WaitForSingleObject(started.hProcess, 2000);
    GetExitCodeProcess(started.hProcess, &code);
    CloseHandle(started.hThread);
    CloseHandle(started.hProcess);
    if ((code & 1) != 0) {
        checks |= APP_DDE_CARRY_EXECUTED;
    }
    if ((code & 2) == 0) {
        checks &= ~(unsigned long) APP_DDE_CARRY_LONG;
    }
    if ((code & 4) != 0) {
        checks |= APP_DDE_CARRY_FREED;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
