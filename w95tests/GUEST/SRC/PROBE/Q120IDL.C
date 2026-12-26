/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * When a program that looks for messages counts as idle for WaitForInputIdle
 * (Q120IDL).
 *
 * Q97IDLE's child peeks for ever, every 10 ms, and is idle; Q119LST's peeks
 * once and is not. A child that ran its looks at once answered now this and now
 * that, as its parent's wait had begun or not. So here either the child sleeps
 * first (early), and the wait is under way when it looks, or the parent does
 * (late), and the child's looks are over when the wait begins. Each parent asks
 * a second time, of the same child.
 */

#include "PROBE.H"

#define Q120_WAIT_MS 900
#define Q120_AGAIN_MS 300
#define Q120_EARLY_MS 150
#define Q120_LATE_MS 500
#define Q120_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

typedef enum Q120Look
{
    Q120_LOOK,    /* PeekMessage with the way's flags, count times (0: for ever) */
    Q120_GET,     /* GetMessage, for ever */
    Q120_GOT,     /* GetMessage until a timer's message comes, then no more */
    Q120_WAITED,  /* WaitMessage, for ever */
    Q120_MSGWAIT, /* MsgWaitForMultipleObjects, for ever */
    Q120_FOUND,   /* one PeekMessage that finds a message, then no more */
    Q120_READY,   /* one GetMessage that finds a message at once, then no more */
    Q120_WOKEN,   /* WaitMessage until a timer's message comes, then no more */
    Q120_MSGWOKEN, /* MsgWaitForMultipleObjects until then, then no more */
    Q120_LOOKGOT, /* one PeekMessage, then GetMessage until a timer's message */
    Q120_GOTLOOK, /* GetMessage until a timer's message, then one PeekMessage */
    Q120_MAINGETS, /* the first thread in GetMessage for ever, a second as Q120_GOT */
    Q120_MAINGOT  /* the first thread as Q120_GOT, a second in GetMessage for ever */
} Q120Look;

typedef struct Q120Way
{
    const char *argument;
    const char *name;
    Q120Look look;
    UINT flags;
    DWORD count;
    DWORD pause; /* in milliseconds, after each look */
    BOOL late; /* TRUE: the parent sleeps before it waits; FALSE: the child before it looks */
    BOOL window;
    BOOL filter;
} Q120Way;

static const Q120Way q120_ways[] = {
    {"/a1", "early look 1", Q120_LOOK, PM_NOREMOVE, 1, 0, FALSE, FALSE, FALSE},
    {"/a2", "early take 1", Q120_LOOK, PM_REMOVE, 1, 0, FALSE, FALSE, FALSE},
    {"/a3", "early take 5", Q120_LOOK, PM_REMOVE, 5, 20, FALSE, FALSE, FALSE},
    {"/a4", "early no yield 5", Q120_LOOK, PM_REMOVE | PM_NOYIELD, 5, 20, FALSE, FALSE, FALSE},
    {"/a5", "early filter 1", Q120_LOOK, PM_REMOVE, 1, 0, FALSE, FALSE, TRUE},
    {"/a6", "early window 1", Q120_LOOK, PM_REMOVE, 1, 0, FALSE, TRUE, FALSE},
    {"/a7", "early found", Q120_FOUND, PM_REMOVE, 1, 0, FALSE, FALSE, FALSE},
    {"/a8", "early got", Q120_GOT, 0, 0, 0, FALSE, FALSE, FALSE},
    {"/b1", "late look 5", Q120_LOOK, PM_NOREMOVE, 5, 20, TRUE, FALSE, FALSE},
    {"/b2", "late take 5", Q120_LOOK, PM_REMOVE, 5, 20, TRUE, FALSE, FALSE},
    {"/b3", "late window 5", Q120_LOOK, PM_REMOVE, 5, 20, TRUE, TRUE, FALSE},
    {"/b4", "late for ever", Q120_LOOK, PM_REMOVE, 0, 20, TRUE, FALSE, FALSE},
    {"/b5", "late get", Q120_GET, 0, 0, 0, TRUE, FALSE, FALSE},
    {"/b6", "late got", Q120_GOT, 0, 0, 0, TRUE, FALSE, FALSE},
    {"/b7", "late waitmessage", Q120_WAITED, 0, 0, 0, TRUE, FALSE, FALSE},
    {"/b8", "late msgwait", Q120_MSGWAIT, 0, 0, 0, TRUE, FALSE, FALSE},
    {"/c1", "early ready", Q120_READY, 0, 0, 0, FALSE, FALSE, FALSE},
    {"/c2", "early woken", Q120_WOKEN, 0, 0, 0, FALSE, FALSE, FALSE},
    {"/c3", "early msgwoken", Q120_MSGWOKEN, 0, 0, 0, FALSE, FALSE, FALSE},
    {"/c4", "early look got", Q120_LOOKGOT, PM_REMOVE, 0, 0, FALSE, FALSE, FALSE},
    {"/c5", "early got look", Q120_GOTLOOK, PM_REMOVE, 0, 0, FALSE, FALSE, FALSE},
    {"/c6", "late look got", Q120_LOOKGOT, PM_REMOVE, 0, 0, TRUE, FALSE, FALSE},
    {"/c7", "late got look", Q120_GOTLOOK, PM_REMOVE, 0, 0, TRUE, FALSE, FALSE},
    {"/e1", "late main gets", Q120_MAINGETS, 0, 0, 0, TRUE, FALSE, FALSE},
    {"/e2", "late main got", Q120_MAINGOT, 0, 0, 0, TRUE, FALSE, FALSE}};

/* Asked with no time at all first: does a look that comes when nobody waits any more count? */
static const Q120Way q120_asked[] = {
    {"/d1", "asked look", Q120_LOOK, PM_REMOVE, 1, 0, FALSE, FALSE, FALSE},
    {"/d2", "asked no yield", Q120_LOOK, PM_REMOVE | PM_NOYIELD, 1, 0, FALSE, FALSE, FALSE},
    {"/d3", "asked got", Q120_GOT, 0, 0, 0, FALSE, FALSE, FALSE},
    {"/d4", "asked look got", Q120_LOOKGOT, PM_REMOVE, 0, 0, FALSE, FALSE, FALSE}};

static void q120_look(const Q120Way *way)
{
    MSG message;
    DWORD empty = 0;

    /* Only the looks that find nothing are counted. */
    while (way->count == 0 || empty < way->count) {
        BOOL found = PeekMessage(&message, NULL, way->filter ? WM_USER + 5 : 0,
                                 way->filter ? WM_USER + 5 : 0, way->flags);

        if (found) {
            DispatchMessage(&message);
        } else {
            empty++;
        }
        if (way->pause != 0) {
            Sleep(way->pause);
        }
    }
}

static void q120_get(void)
{
    MSG message;

    while (GetMessage(&message, NULL, 0, 0)) {
        DispatchMessage(&message);
    }
}

static void q120_got(void)
{
    MSG message;

    SetTimer(NULL, 0, 60, NULL);
    GetMessage(&message, NULL, WM_TIMER, WM_TIMER);
}

static DWORD WINAPI q120_second(LPVOID gets)
{
    if (gets != NULL) {
        q120_get();
    } else {
        q120_got();
    }
    Sleep(INFINITE);

    return 0;
}

static void q120_child(const Q120Way *way)
{
    HANDLE event = CreateEvent(NULL, TRUE, FALSE, NULL);
    MSG message;
    DWORD id;

    if (way->window) {
        HWND window = CreateWindow("STATIC", "idle", WS_OVERLAPPED | WS_VISIBLE, 400, 300, 100, 60,
                                   NULL, NULL, GetModuleHandle(NULL), NULL);

        UpdateWindow(window);
    }
    if (!way->late) {
        Sleep(Q120_EARLY_MS);
    }
    switch (way->look) {
    case Q120_LOOK:
        q120_look(way);
        break;
    case Q120_GET:
        q120_get();
        break;
    case Q120_GOT:
        q120_got();
        break;
    case Q120_MAINGETS:
        CreateThread(NULL, 0, q120_second, NULL, 0, &id);
        q120_get();
        break;
    case Q120_MAINGOT:
        CreateThread(NULL, 0, q120_second, &id, 0, &id);
        q120_got();
        break;
    case Q120_WAITED:
        WaitMessage();
        break;
    case Q120_MSGWAIT:
        MsgWaitForMultipleObjects(1, &event, FALSE, INFINITE, QS_ALLINPUT);
        break;
    case Q120_READY:
        PostThreadMessage(GetCurrentThreadId(), WM_USER, 0, 0);
        GetMessage(&message, NULL, 0, 0);
        break;
    case Q120_WOKEN:
        SetTimer(NULL, 0, 60, NULL);
        WaitMessage();
        break;
    case Q120_MSGWOKEN:
        SetTimer(NULL, 0, 60, NULL);
        MsgWaitForMultipleObjects(1, &event, FALSE, INFINITE, QS_ALLINPUT);
        break;
    case Q120_LOOKGOT:
        PeekMessage(&message, NULL, 0, 0, way->flags);
        q120_got();
        break;
    case Q120_GOTLOOK:
        q120_got();
        PeekMessage(&message, NULL, 0, 0, way->flags);
        break;
    default:
        PostThreadMessage(GetCurrentThreadId(), WM_USER, 0, 0);
        PeekMessage(&message, NULL, 0, 0, PM_REMOVE);
        break;
    }
    WaitForSingleObject(event, INFINITE);
}

static void q120_ask(const Q120Way *way, BOOL before)
{
    PROCESS_INFORMATION process;
    DWORD first;
    DWORD again;

    if (!probe_spawn_self(way->argument, &process)) {
        return;
    }
    if (before) {
        WaitForInputIdle(process.hProcess, 0);
    }
    if (way->late || before) {
        Sleep(Q120_LATE_MS);
    }
    first = WaitForInputIdle(process.hProcess, Q120_WAIT_MS);
    Sleep(Q120_AGAIN_MS);
    again = WaitForInputIdle(process.hProcess, Q120_AGAIN_MS);
    probe_start("idle");
    probe_str("f", way->name);
    probe_u32("r", first);
    probe_u32("again", again);
    probe_end();
    TerminateProcess(process.hProcess, 0);
    WaitForSingleObject(process.hProcess, 4000);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
}

void w95t_entry(void)
{
    DWORD index;

    for (index = 0; index < Q120_COUNT_OF(q120_ways); index++) {
        if (probe_has_argument(q120_ways[index].argument)) {
            q120_child(&q120_ways[index]);
        }
    }
    for (index = 0; index < Q120_COUNT_OF(q120_asked); index++) {
        if (probe_has_argument(q120_asked[index].argument)) {
            q120_child(&q120_asked[index]);
        }
    }
    probe_begin("Q120IDL");
    probe_no_fault_box();
    probe_phase("idle");
    for (index = 0; index < Q120_COUNT_OF(q120_ways); index++) {
        q120_ask(&q120_ways[index], FALSE);
    }
    for (index = 0; index < Q120_COUNT_OF(q120_asked); index++) {
        q120_ask(&q120_asked[index], TRUE);
    }
    probe_finish();
}
