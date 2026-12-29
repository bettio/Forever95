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
 * WINIPCFG.EXE (ADR-714), ours: how this PC is on its network, in Windows 95's
 * two boxes, and its lease given back or renewed.
 *
 *   WINIPCFG [/all] [/batch [FILE]] [/release_all] [/renew_all]
 *
 * /all begins with the large box. /batch shows none and writes FILE, or
 * WINIPCFG.OUT in Windows' folder. What Forever95 has nothing behind, WINS and
 * NetBIOS, stays empty.
 */

#include "winipcfg.h"

#include "winipcfg_ids.h"
#include "winsock_api.h"

#define WM_SETCURSOR 0x0020U
#define WM_SETICON 0x0080U
#define ICON_BIG 1
#define DWL_MSGRESULT 0
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1

#define TITLE "IP Configuration"
#define LOOK_TIMER 1
#define LOOK_EVERY 200U
/*
 * The network has asked every server twice by then (address.c). Windows 95 gives
 * up after 4 to 5 seconds while the lease is held, and after 8 to 9 without one
 * (by hand in its second run); what it says then is said here too.
 */
#define PATIENCE 12500UL
#define ARGUMENT_SIZE 260U

static const struct
{
    int control;
    fact_t fact;
} places[] = {
    {ID_HOST, FactHost},         {ID_NAME_SERVER, FactNameServer}, {ID_HARDWARE, FactHardware},
    {ID_ADDRESS, FactAddress},   {ID_MASK, FactMask},              {ID_GATEWAY, FactGateway},
    {ID_LENDER, FactLender},     {ID_OBTAINED, FactObtained},      {ID_EXPIRES, FactExpires},
};

static HINSTANCE instance;
static Facts facts;
static DWORD name_server;
/* Since when an address is waited for. */
static BOOL waiting;
static DWORD waiting_since;

/* Only what is new, so that nothing flickers. */
static void show_text(HWND dialog, int control, const char *text)
{
    static char shown[FACT_SIZE];
    HWND window = GetDlgItem(dialog, control);

    if (window == 0) {
        return;
    }
    GetWindowTextA(window, shown, sizeof(shown));
    if (lstrcmpA(shown, text) != 0) {
        SetWindowTextA(window, text);
    }
}

static void enable(HWND dialog, int control, BOOL enabled)
{
    HWND window = GetDlgItem(dialog, control);

    if (window != 0 && IsWindowEnabled(window) != enabled) {
        EnableWindow(window, enabled);
    }
}

static void show(HWND dialog)
{
    facts_read(&facts, name_server);
    for (DWORD i = 0; i < sizeof(places) / sizeof(places[0]); i++) {
        show_text(dialog, places[i].control, facts.text[places[i].fact]);
    }
    /* Release too when there is nothing to give back, which a box then says. */
    enable(dialog, ID_RELEASE, facts.lendable && !waiting);
    enable(dialog, ID_RELEASE_ALL, facts.lendable && !waiting);
    enable(dialog, ID_RENEW, facts.lendable && !waiting);
    enable(dialog, ID_RENEW_ALL, facts.lendable && !waiting);
    if (GetDlgItem(dialog, ID_NEXT_SERVER) != 0) {
        ShowWindow(GetDlgItem(dialog, ID_NEXT_SERVER),
                   facts.lendable || facts.name_servers > 1U ? SW_SHOW : SW_HIDE);
        enable(dialog, ID_NEXT_SERVER, facts.name_servers > 1U);
    }
    /* Whoever pressed a button that then was grayed goes on with it. */
    if (!waiting && GetForegroundWindow() == dialog && GetFocus() == 0) {
        SetFocus(GetDlgItem(dialog, IDOK));
    }
}

/* In the middle of the screen, as Windows 95 has both. */
static void place(HWND dialog)
{
    RECT rect;

    GetWindowRect(dialog, &rect);
    SetWindowPos(dialog, 0, (GetSystemMetrics(SM_CXSCREEN) - (rect.right - rect.left)) / 2,
                 (GetSystemMetrics(SM_CYSCREEN) - (rect.bottom - rect.top)) / 2, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER);
}

static void begin(HWND dialog)
{
    HWND adapters = GetDlgItem(dialog, ID_ADAPTERS);
    HICON icon = LoadIconA(instance, MAKEINTRESOURCEA(ICON_NETWORK));

    place(dialog);
    SendMessageA(dialog, WM_SETICON, ICON_BIG, (LPARAM) icon);
    show(dialog);
    if (facts.card) {
        SendMessageA(adapters, CB_ADDSTRING, 0, (LPARAM) facts.text[FactAdapter]);
        SendMessageA(adapters, CB_SETCURSEL, 0, 0);
    }
    SetTimer(dialog, LOOK_TIMER, LOOK_EVERY, 0);
}

static void renew(HWND dialog)
{
    if (facts_renew() == 0) {
        waiting = TRUE;
        waiting_since = GetTickCount();
        SetCursor(LoadCursorA(0, IDC_WAIT));
    }
    show(dialog);
}

static void look(HWND dialog)
{
    BOOL late = GetTickCount() - waiting_since > PATIENCE;
    BOOL waited = waiting;

    show(dialog);
    if (!waited || (facts.asking && !late)) {
        return;
    }
    waiting = FALSE;
    SetCursor(LoadCursorA(0, IDC_ARROW));
    show(dialog);
    if (late) {
        MessageBoxA(dialog, "Error\n\nDHCP Server Unavailable: Renewing adapter \"\"", TITLE,
                    MB_OK | MB_ICONSTOP);
    }
}

/* The adapter has no name here, nor had Windows 95's in either box. */
static void release(HWND dialog)
{
    if (facts.lent) {
        (void) facts_release();
        show(dialog);
    } else {
        MessageBoxA(dialog, "IP Address for adapter  is already released", TITLE,
                    MB_OK | MB_ICONSTOP);
    }
}

static BOOL WINAPI box_procedure(HWND dialog, UINT message, WPARAM first, LPARAM second)
{
    (void) second;
    switch (message) {
    case WM_INITDIALOG:
        begin(dialog);
        return TRUE;
    case WM_TIMER:
        look(dialog);
        return TRUE;
    case WM_SETCURSOR:
        if (!waiting) {
            return FALSE;
        }
        SetCursor(LoadCursorA(0, IDC_WAIT));
        SetWindowLongA(dialog, DWL_MSGRESULT, TRUE);
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(first)) {
        case IDOK:
        case IDCANCEL:
        case ID_MORE:
            KillTimer(dialog, LOOK_TIMER);
            EndDialog(dialog, LOWORD(first));
            return TRUE;
        case ID_RELEASE:
        case ID_RELEASE_ALL:
            release(dialog);
            return TRUE;
        case ID_RENEW:
        case ID_RENEW_ALL:
            renew(dialog);
            return TRUE;
        case ID_NEXT_SERVER:
            name_server++;
            show(dialog);
            return TRUE;
        }
        return FALSE;
    }

    return FALSE;
}

/* The next argument, without quotes; FALSE for none. */
static BOOL next_argument(const char **at, char argument[ARGUMENT_SIZE])
{
    const char *from = *at;
    BOOL quoted = FALSE;
    DWORD length = 0;

    while (*from == ' ' || *from == '\t') {
        from++;
    }
    if (*from == '\0') {
        return FALSE;
    }
    for (; *from != '\0' && (quoted || (*from != ' ' && *from != '\t')); from++) {
        if (*from == '"') {
            quoted = !quoted;
        } else if (length < ARGUMENT_SIZE - 1U) {
            argument[length++] = *from;
        }
    }
    argument[length] = '\0';
    *at = from;

    return TRUE;
}

typedef struct
{
    BOOL large;
    BOOL batch;
    BOOL release;
    BOOL renew;
    char file[ARGUMENT_SIZE];
} Wanted;

static void read_command_line(Wanted *wanted)
{
    const char *at = GetCommandLineA();
    char argument[ARGUMENT_SIZE];

    (void) next_argument(&at, argument);
    while (next_argument(&at, argument)) {
        wanted->large = wanted->large || lstrcmpiA(argument, "/all") == 0;
        wanted->batch = wanted->batch || lstrcmpiA(argument, "/batch") == 0;
        wanted->release = wanted->release || lstrcmpiA(argument, "/release_all") == 0;
        wanted->renew = wanted->renew || lstrcmpiA(argument, "/renew_all") == 0;
        if (wanted->batch && argument[0] != '/') {
            lstrcpyA(wanted->file, argument);
        }
    }
    if (wanted->file[0] == '\0') {
        DWORD length = GetWindowsDirectoryA(wanted->file, ARGUMENT_SIZE - sizeof("\\WINIPCFG.OUT"));

        lstrcpyA(wanted->file + length, "\\WINIPCFG.OUT");
    }
}

void WinMainCRTStartup(void)
{
    static Wanted wanted;
    WSADATA winsock;
    int answer;

    instance = GetModuleHandleA(0);
    (void) WSAStartup(0x0101, &winsock);
    read_command_line(&wanted);
    if (wanted.release) {
        (void) facts_release();
    }
    if (wanted.renew) {
        waiting = facts_renew() == 0;
        waiting_since = GetTickCount();
    }
    if (wanted.batch) {
        do {
            Sleep(waiting ? LOOK_EVERY : 0);
            facts_read(&facts, 0);
        } while (waiting && facts.asking && GetTickCount() - waiting_since < PATIENCE);
        ExitProcess(facts_write(wanted.file) ? 0 : 1);
    }
    answer = wanted.large ? ID_MORE
                          : DialogBoxParamA(instance, MAKEINTRESOURCEA(BOX_SMALL), 0,
                                            (DLGPROC) box_procedure, 0);
    if (answer == ID_MORE) {
        (void) DialogBoxParamA(instance, MAKEINTRESOURCEA(BOX_LARGE), 0, (DLGPROC) box_procedure,
                               0);
    }
    WSACleanup();
    ExitProcess(0);
}
