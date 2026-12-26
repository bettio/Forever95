/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DDEML at both ends of a conversation between two processes. The program
 * starts itself with "/server", which registers a service, keeps a note that
 * a client may read, write and be told the changes of, and has a long text
 * to give. The client hears the service's name come, connects, and tries
 * each transaction, several at once among them; then it has the server end
 * in the middle of one, and hears that too. At the end no atom of either is
 * left. Each part reports in the exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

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
    void *words[8];
    unsigned long numbers[5];
    void *more[4];
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

typedef struct
{
    unsigned long cb;
    unsigned long hUser;
    unsigned long hConvPartner;
    unsigned long hszSvcPartner;
    unsigned long hszServiceReq;
    unsigned long hszTopic;
    unsigned long hszItem;
    unsigned int wFmt;
    unsigned int wType;
    unsigned int wStatus;
    unsigned int wConvst;
    unsigned long rest[13];
} CONVINFO;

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
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) unsigned short __stdcall GlobalFindAtomA(const char *lpString);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) unsigned int __stdcall DdeInitializeA(unsigned long *pidInst,
                                                            void *pfnCallback,
                                                            unsigned long afCmd,
                                                            unsigned long ulRes);
__declspec(dllimport) int __stdcall DdeUninitialize(unsigned long idInst);
__declspec(dllimport) unsigned int __stdcall DdeGetLastError(unsigned long idInst);
__declspec(dllimport) unsigned long __stdcall DdeCreateStringHandleA(unsigned long idInst,
                                                                     const char *psz,
                                                                     int iCodePage);
__declspec(dllimport) int __stdcall DdeCmpStringHandles(unsigned long hsz1, unsigned long hsz2);
__declspec(dllimport) unsigned long __stdcall DdeNameService(unsigned long idInst,
                                                             unsigned long hsz1, unsigned long hsz2,
                                                             unsigned int afCmd);
__declspec(dllimport) unsigned long __stdcall DdeConnect(unsigned long idInst,
                                                         unsigned long hszService,
                                                         unsigned long hszTopic, void *pCC);
__declspec(dllimport) int __stdcall DdeDisconnect(unsigned long hConv);
__declspec(dllimport) unsigned int __stdcall DdeQueryConvInfo(unsigned long hConv,
                                                              unsigned long idTransaction,
                                                              CONVINFO *pConvInfo);
__declspec(dllimport) int __stdcall DdeSetUserHandle(unsigned long hConv, unsigned long id,
                                                     unsigned long hUser);
__declspec(dllimport) int __stdcall DdeAbandonTransaction(unsigned long idInst, unsigned long hConv,
                                                          unsigned long idTransaction);
__declspec(dllimport) int __stdcall DdePostAdvise(unsigned long idInst, unsigned long hszTopic,
                                                  unsigned long hszItem);
__declspec(dllimport) unsigned long __stdcall DdeClientTransaction(
    const void *pData, unsigned long cbData, unsigned long hConv, unsigned long hszItem,
    unsigned int wFmt, unsigned int wType, unsigned long dwTimeout, unsigned long *pdwResult);
__declspec(dllimport) unsigned long __stdcall DdeCreateDataHandle(
    unsigned long idInst, const void *pSrc, unsigned long cb, unsigned long cbOff,
    unsigned long hszItem, unsigned int wFmt, unsigned int afCmd);
__declspec(dllimport) unsigned long __stdcall DdeGetData(unsigned long hData, void *pDst,
                                                         unsigned long cbMax, unsigned long cbOff);
__declspec(dllimport) int __stdcall DdeFreeDataHandle(unsigned long hData);

#define CF_TEXT 1U
#define PM_REMOVE 1U
#define DNS_REGISTER 1U
#define DDE_FACK 0x8000UL
#define QID_SYNC 0xFFFFFFFFUL
#define TIMEOUT_ASYNC 0xFFFFFFFFUL
#define SIZE_OF_HANDLE 0xFFFFFFFFUL
#define DMLERR_REENTRANCY 0x400DU
/* ST_CONNECTED, ST_ISLOCAL and ST_CLIENT. */
#define CLIENT_STATUS 0x15U
#define XTYPF_NODATA 0x0004U
#define XTYPF_ACKREQ 0x0008U
#define XTYP_ADVSTART 0x1030U
#define XTYP_CONNECT 0x1062U
#define XTYP_ADVREQ 0x2022U
#define XTYP_REQUEST 0x20B0U
#define XTYP_ADVDATA 0x4010U
#define XTYP_EXECUTE 0x4050U
#define XTYP_POKE 0x4090U
#define XTYP_ADVSTOP 0x8040U
#define XTYP_CONNECT_CONFIRM 0x8072U
#define XTYP_XACT_COMPLETE 0x8080U
#define XTYP_REGISTER 0x80A2U
#define XTYP_DISCONNECT 0x80C2U

#define PATIENCE 3000UL
#define NOTE_SIZE 64UL
#define LONG_SIZE 70000UL
#define SERVER_CONFIRMED 0x51U

static unsigned long instance;
static unsigned long service;
static unsigned long topic;
static unsigned long note_item;
static unsigned long long_item;
static char note[NOTE_SIZE];
static unsigned char long_text[LONG_SIZE];
static unsigned int server_code;

/* What the client's callback has heard. */
static int registered;
static int disconnected;
static int told;
static int told_silently;
static unsigned int inside_error;
static char heard[NOTE_SIZE];
static unsigned long users[4];
static int completed;

/* Text whose every byte says where it stands; the period is no power of two. */
static unsigned char long_byte(unsigned long index)
{
    return index == LONG_SIZE - 1 ? 0 : (unsigned char) ('a' + index % 23);
}

static int strings(void)
{
    service = DdeCreateStringHandleA(instance, "PAIRSRV", 0);
    topic = DdeCreateStringHandleA(instance, "PAIRTOPIC", 0);
    note_item = DdeCreateStringHandleA(instance, "PAIRNOTE", 0);
    long_item = DdeCreateStringHandleA(instance, "PAIRLONG", 0);

    return service != 0 && topic != 0 && note_item != 0 && long_item != 0;
}

static unsigned long __stdcall serve(unsigned int type, unsigned int format, unsigned long hconv,
                                     unsigned long one, unsigned long two, unsigned long data,
                                     unsigned long data1, unsigned long data2)
{
    (void) hconv;
    (void) data1;
    (void) data2;

    switch (type) {
    case XTYP_CONNECT:
        return DdeCmpStringHandles(one, topic) == 0 && DdeCmpStringHandles(two, service) == 0;
    case XTYP_CONNECT_CONFIRM:
        server_code = SERVER_CONFIRMED;
        return 0;
    case XTYP_REQUEST:
    case XTYP_ADVREQ:
        if (two == long_item) {
            return DdeCreateDataHandle(instance, long_text, LONG_SIZE, 0, two, format, 0);
        }
        return two == note_item
                   ? DdeCreateDataHandle(instance, note, app_strlen(note) + 1, 0, two, format, 0)
                   : 0;
    case XTYP_ADVSTART:
        return two == note_item;
    case XTYP_POKE:
        if (two != note_item) {
            return 0;
        }
        DdeGetData(data, note, NOTE_SIZE - 1, 0);
        DdePostAdvise(instance, topic, note_item);
        return DDE_FACK;
    case XTYP_EXECUTE:
        DdeGetData(data, note, NOTE_SIZE - 1, 0);
        if (app_text_equal(note, "[die]")) {
            ExitProcess(server_code);
        }
        return DDE_FACK;
    default:
        return 0;
    }
}

static void server(void)
{
    MSG message;

    for (unsigned long index = 0; index < LONG_SIZE; index++) {
        long_text[index] = long_byte(index);
    }
    if (DdeInitializeA(&instance, (void *) serve, 0, 0) != 0 || !strings() ||
        DdeNameService(instance, service, 0, DNS_REGISTER) == 0) {
        ExitProcess(2);
    }
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    ExitProcess(3);
}

static unsigned long __stdcall hear(unsigned int type, unsigned int format, unsigned long hconv,
                                    unsigned long one, unsigned long two, unsigned long data,
                                    unsigned long data1, unsigned long data2)
{
    (void) data2;

    switch (type) {
    case XTYP_REGISTER:
        registered |= DdeCmpStringHandles(one, service) == 0 && two != 0;
        return 0;
    case XTYP_DISCONNECT:
        disconnected++;
        return 0;
    case XTYP_ADVDATA:
        if (two != note_item || format != CF_TEXT) {
            return 0;
        }
        if (data == 0) {
            told_silently++;
            return DDE_FACK;
        }
        app_fill(heard, 0, sizeof(heard));
        DdeGetData(data, heard, sizeof(heard) - 1, 0);
        told++;
        /* The client waits for its poke meanwhile, and may wait for nothing else. */
        if (DdeClientTransaction(0, 0, hconv, note_item, CF_TEXT, XTYP_REQUEST, 100, 0) == 0) {
            inside_error = DdeGetLastError(instance);
        }
        return DDE_FACK;
    case XTYP_XACT_COMPLETE:
        if (completed < 4) {
            CONVINFO info;

            app_fill(&info, 0, sizeof(info));
            info.cb = sizeof(info);
            DdeQueryConvInfo(hconv, data1, &info);
            users[completed++] = info.hUser;
        }
        return 0;
    default:
        return 0;
    }
}

/* The thread's messages dispatched until @p what is as much as @p enough, or patience is over. */
static int wait_until(const volatile int *what, int enough)
{
    unsigned long start = GetTickCount();
    MSG message;

    while (*what < enough && GetTickCount() - start < PATIENCE) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(10);
    }

    return *what >= enough;
}

static int note_is(unsigned long hconv, const char *text)
{
    char got[NOTE_SIZE];
    unsigned long data =
        DdeClientTransaction(0, 0, hconv, note_item, CF_TEXT, XTYP_REQUEST, PATIENCE, 0);

    app_fill(got, 0, sizeof(got));
    if (data > 1) {
        DdeGetData(data, got, sizeof(got) - 1, 0);
        DdeFreeDataHandle(data);
    }

    return data > 1 && app_text_equal(got, text);
}

static int poke(unsigned long hconv, const char *text)
{
    return DdeClientTransaction(text, app_strlen(text) + 1, hconv, note_item, CF_TEXT, XTYP_POKE,
                                PATIENCE, 0) == 1;
}

static int transact(unsigned long hconv, unsigned int type)
{
    return DdeClientTransaction(0, 0, hconv, note_item, CF_TEXT, type, PATIENCE, 0) == 1;
}

static int long_comes(unsigned long hconv)
{
    unsigned long data =
        DdeClientTransaction(0, 0, hconv, long_item, CF_TEXT, XTYP_REQUEST, PATIENCE, 0);
    unsigned long index = 0;

    if (data <= 1) {
        return 0;
    }
    if (DdeGetData(data, long_text, LONG_SIZE, 0) == LONG_SIZE) {
        while (index < LONG_SIZE && long_text[index] == long_byte(index)) {
            index++;
        }
    }
    DdeFreeDataHandle(data);

    return index == LONG_SIZE;
}

/* Three requests on their way at once: each of the first and last heard of, in turn, by its value. */
static int several(unsigned long hconv)
{
    unsigned long ids[3] = {0, 0, 0};

    for (unsigned long index = 0; index < 3; index++) {
        DdeClientTransaction(0, 0, hconv, index == 1 ? long_item : note_item, CF_TEXT,
                             XTYP_REQUEST, TIMEOUT_ASYNC, &ids[index]);
        DdeSetUserHandle(hconv, ids[index], 11 * (index + 1));
    }

    return DdeAbandonTransaction(instance, hconv, ids[1]) && wait_until(&completed, 2) &&
           note_is(hconv, note) && completed == 2 && users[0] == 11 && users[1] == 33;
}

static unsigned long talk(unsigned long hconv)
{
    unsigned long checks = 0;
    unsigned long result = 0;
    CONVINFO info;

    app_fill(&info, 0, sizeof(info));
    info.cb = sizeof(info);
    if (DdeQueryConvInfo(hconv, QID_SYNC, &info) == sizeof(info) && info.wStatus == CLIENT_STATUS &&
        info.hConvPartner != 0 && info.hszServiceReq == service && info.hszTopic == topic) {
        checks |= APP_DDE_PAIR_CONNECTED;
    }
    if (long_comes(hconv)) {
        checks |= APP_DDE_PAIR_REQUESTED;
    }

    unsigned long data = DdeCreateDataHandle(instance, "by handle", 10, 0, note_item, CF_TEXT, 0);

    if (DdeClientTransaction((const void *) data, SIZE_OF_HANDLE, hconv, note_item, CF_TEXT,
                             XTYP_POKE, PATIENCE, 0) == 1 &&
        note_is(hconv, "by handle") && poke(hconv, "by bytes") && note_is(hconv, "by bytes")) {
        checks |= APP_DDE_PAIR_POKED;
    }
    if (DdeClientTransaction("[note]", 7, hconv, 0, 0, XTYP_EXECUTE, PATIENCE, &result) == 1 &&
        (result & 0xFFFFUL) == DDE_FACK && note_is(hconv, "[note]")) {
        checks |= APP_DDE_PAIR_EXECUTED;
    }
    if (transact(hconv, XTYP_ADVSTART | XTYPF_ACKREQ) && poke(hconv, "one") &&
        wait_until(&told, 1) && app_text_equal(heard, "one") && poke(hconv, "two") &&
        wait_until(&told, 2) && app_text_equal(heard, "two") && transact(hconv, XTYP_ADVSTOP) &&
        poke(hconv, "nobody listens") && note_is(hconv, "nobody listens") && told == 2) {
        checks |= APP_DDE_PAIR_TOLD;
    }
    if (inside_error == DMLERR_REENTRANCY) {
        checks |= APP_DDE_PAIR_ONE_AT_A_TIME;
    }
    if (transact(hconv, XTYP_ADVSTART | XTYPF_NODATA) && poke(hconv, "three") &&
        wait_until(&told_silently, 1) && told == 2 && transact(hconv, XTYP_ADVSTOP)) {
        checks |= APP_DDE_PAIR_TOLD_SILENTLY;
    }
    app_fill(note, 0, sizeof(note));
    for (unsigned long index = 0; index < 5; index++) {
        note[index] = "three"[index];
    }
    if (several(hconv)) {
        checks |= APP_DDE_PAIR_SEVERAL;
    }

    unsigned long start = GetTickCount();

    if (DdeClientTransaction("[die]", 6, hconv, 0, 0, XTYP_EXECUTE, 4 * PATIENCE, 0) == 0 &&
        GetTickCount() - start < 2 * PATIENCE && wait_until(&disconnected, 1) &&
        disconnected == 1 && !DdeDisconnect(hconv)) {
        checks |= APP_DDE_PAIR_ENDED;
    }

    return checks;
}

static int has_word(const char *word)
{
    const char *line = GetCommandLineA();
    unsigned long length = app_strlen(word);
    unsigned long end = app_strlen(line);

    return end >= length && app_text_equal(line + end - length, word);
}

void mainCRTStartup(void)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION started;
    char command[] = "APP.EXE /server";
    unsigned long checks = 0;
    unsigned long code = 0;

    if (has_word("/server")) {
        server();
    }
    if (DdeInitializeA(&instance, (void *) hear, 0, 0) != 0 || !strings()) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    if (wait_until(&registered, 1)) {
        checks |= APP_DDE_PAIR_REGISTERED;
    }

    unsigned long hconv = DdeConnect(instance, service, topic, 0);

    if (hconv != 0) {
        checks |= talk(hconv);
    }
    WaitForSingleObject(started.hProcess, PATIENCE);
    GetExitCodeProcess(started.hProcess, &code);
    CloseHandle(started.hThread);
    CloseHandle(started.hProcess);
    if (code == SERVER_CONFIRMED) {
        checks |= APP_DDE_PAIR_CONFIRMED;
    }
    if (DdeUninitialize(instance) && GlobalFindAtomA("PAIRSRV") == 0 &&
        GlobalFindAtomA("PAIRTOPIC") == 0 && GlobalFindAtomA("PAIRNOTE") == 0 &&
        GlobalFindAtomA("PAIRLONG") == 0) {
        checks |= APP_DDE_PAIR_NO_ATOM;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
