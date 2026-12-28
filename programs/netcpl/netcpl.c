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
 * NETCPL.CPL (ADR-714), ours: the Control Panel's Network applet. Windows 95's
 * opens on a list of clients, adapters, protocols and services; Forever95 has
 * one adapter and one protocol, so this one opens straight on that one's
 * pages, laid out as Windows 95's.
 *
 * What is typed in works at once, where Windows 95 asks for a restart: a new
 * address in place of a restart was introduced in Windows 2000; not in Windows
 * 95.
 */

#include "netcpl.h"

#define CPL_INIT 1U
#define CPL_GETCOUNT 2U
#define CPL_INQUIRE 3U
#define CPL_DBLCLK 5U
#define CPL_STARTWPARMS 10U
#define PSP_DEFAULT 0x0000UL
#define PSH_PROPTITLE 0x0001UL
#define PSH_PROPSHEETPAGE 0x0008UL
#define PSH_NOAPPLYNOW 0x0080UL
#define PAGES 3
#define PAGE_OF_GATEWAYS 1U

typedef struct
{
    int idIcon;
    int idName;
    int idInfo;
    LONG lData;
} CPLINFO;

typedef struct
{
    DWORD dwSize;
    DWORD dwFlags;
    HINSTANCE hInstance;
    const char *pszTemplate;
    HICON hIcon;
    const char *pszTitle;
    void *pfnDlgProc;
    LPARAM lParam;
    void *pfnCallback;
    UINT *pcRefParent;
} PROPSHEETPAGEA;

typedef struct
{
    DWORD dwSize;
    DWORD dwFlags;
    HWND hwndParent;
    HINSTANCE hInstance;
    HICON hIcon;
    const char *pszCaption;
    UINT nPages;
    UINT nStartPage;
    const PROPSHEETPAGEA *ppsp;
    void *pfnCallback;
} PROPSHEETHEADERA;

__declspec(dllimport) int WINAPI PropertySheetA(const PROPSHEETHEADERA *header);
__declspec(dllimport) void WINAPI InitCommonControls(void);

HINSTANCE netcpl_instance;
NetworkSettings netcpl_edited;
BOOL netcpl_accepted;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        netcpl_instance = instance;
        InitCommonControls();
        return address_field_register();
    }
    if (reason == DLL_PROCESS_DETACH) {
        UnregisterClassA("F95Address", instance);
    }

    return TRUE;
}

static void show_sheet(HWND owner, UINT start)
{
    static const int templates[PAGES] = {PAGE_ADDRESS, PAGE_GATEWAY, PAGE_NAMES};
    static void *const procedures[PAGES] = {(void *) netcpl_address_page,
                                            (void *) netcpl_gateway_page,
                                            (void *) netcpl_names_page};
    static PROPSHEETPAGEA pages[PAGES];
    PROPSHEETHEADERA header = {.dwSize = sizeof(header),
                               .dwFlags = PSH_PROPSHEETPAGE | PSH_PROPTITLE | PSH_NOAPPLYNOW,
                               .hwndParent = owner,
                               .hInstance = netcpl_instance,
                               .pszCaption = "TCP/IP",
                               .nPages = PAGES,
                               .nStartPage = start < PAGES ? start : 0,
                               .ppsp = pages};

    for (int i = 0; i < PAGES; i++) {
        pages[i].dwSize = sizeof(pages[i]);
        pages[i].dwFlags = PSP_DEFAULT;
        pages[i].hInstance = netcpl_instance;
        pages[i].pszTemplate = MAKEINTRESOURCEA(templates[i]);
        pages[i].pfnDlgProc = procedures[i];
    }
    netcpl_accepted = FALSE;
    (void) PropertySheetA(&header);
}

static BOOL same_settings(const NetworkSettings *one, const NetworkSettings *other)
{
    const BYTE *first = (const BYTE *) one;
    const BYTE *second = (const BYTE *) other;
    DWORD i = 0;

    while (i < sizeof(*one) && first[i] == second[i]) {
        i++;
    }

    return i == sizeof(*one);
}

/* A text's room behind its end may hold what was there before. */
static void clear_rests(NetworkSettings *settings)
{
    DWORD host = (DWORD) lstrlenA(settings->host);
    DWORD domain = (DWORD) lstrlenA(settings->domain);

    while (host < sizeof(settings->host)) {
        settings->host[host++] = '\0';
    }
    while (domain < sizeof(settings->domain)) {
        settings->domain[domain++] = '\0';
    }
}

/*
 * The sheet, and what was typed in used and kept. The network itself says
 * whether all of it goes together. A PC without a card keeps it for one.
 */
static void run_applet(HWND owner, UINT page)
{
    static NetworkSettings before;

    network_settings_read(&before);
    clear_rests(&before);
    netcpl_edited = before;
    for (;;) {
        show_sheet(owner, page);
        clear_rests(&netcpl_edited);
        if (!netcpl_accepted || same_settings(&netcpl_edited, &before)) {
            return;
        }
        if (network_settings_apply(&netcpl_edited) != NET_ERROR_INVALID) {
            network_settings_write(&netcpl_edited);
            return;
        }
        MessageBoxA(owner,
                    "The network cannot use this. The first gateway has to be another computer on "
                    "the network of the IP address: with the subnet mask 255.255.255.0, one whose "
                    "address begins with the same three numbers.",
                    "Network", MB_OK | MB_ICONEXCLAMATION);
        page = PAGE_OF_GATEWAYS;
    }
}

LONG WINAPI CPlApplet(HWND owner, UINT message, LPARAM first, LPARAM second)
{
    (void) first;
    switch (message) {
    case CPL_INIT:
        return TRUE;
    case CPL_GETCOUNT:
        return 1;
    case CPL_INQUIRE: {
        CPLINFO *info = (CPLINFO *) second;

        if (info != 0) {
            info->idIcon = NETCPL_ICON;
            info->idName = NETCPL_STRING_NAME;
            info->idInfo = NETCPL_STRING_INFO;
            info->lData = 0;
        }
        return 0;
    }
    case CPL_DBLCLK:
        run_applet(owner, 0);
        return 0;
    case CPL_STARTWPARMS: {
        const char *page = (const char *) second;

        run_applet(owner, page != 0 && page[0] >= '0' && page[0] <= '9' ? (UINT) (page[0] - '0')
                                                                        : 0);
        return TRUE;
    }
    }

    return 0;
}
