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
 * The three pages of TCP/IP Properties. Each shows its part of what is typed
 * in, and takes it over when it is left or OK is pressed.
 */

#include "netcpl.h"

#define PSN_KILLACTIVE ((UINT) - 201)
#define PSN_APPLY ((UINT) - 202)
#define DWL_MSGRESULT 0
#define TITLE "Network"

/* A list of addresses, with the field and the buttons that change it. */
typedef struct
{
    int list;
    int field;
    int add;
    int remove;
    DWORD *addresses;
    DWORD most;
} AddressList;

static void enable(HWND page, int control, BOOL enabled)
{
    EnableWindow(GetDlgItem(page, control), enabled);
}

static BOOL refuse(HWND page, int control, const char *why)
{
    MessageBoxA(page, why, TITLE, MB_OK | MB_ICONEXCLAMATION);
    SetFocus(GetDlgItem(page, control));
    SetWindowLongA(page, DWL_MSGRESULT, TRUE);

    return TRUE;
}

static UINT notice_of(UINT message, LPARAM second)
{
    return message == WM_NOTIFY ? ((const NMHDR *) second)->code : 0;
}

static void show_choice(HWND page, int first, int last, BOOL typed)
{
    CheckRadioButton(page, first, last, typed ? last : first);
}

static void enable_address(HWND page)
{
    BOOL typed = IsDlgButtonChecked(page, ID_ADDRESS_TYPED) != 0;

    for (int control = ID_ADDRESS_TEXT; control <= ID_MASK; control++) {
        enable(page, control, typed);
    }
}

/* One machine's: neither its network's own number nor everybody's on it. */
static BOOL is_machine(DWORD address, DWORD mask)
{
    DWORD first = address >> 24;
    DWORD rest = address & ~mask;

    return first != 0 && first != 127U && first < 224U && (rest != 0 || ~mask == 0) &&
           (rest != ~mask || ~mask == 0);
}

static BOOL take_address(HWND page)
{
    DWORD address = 0;
    DWORD mask = 0;

    if (IsDlgButtonChecked(page, ID_ADDRESS_TYPED) != 0) {
        if (!address_field_get(GetDlgItem(page, ID_ADDRESS), &address)) {
            return refuse(page, ID_ADDRESS, "Type all four numbers of the IP address.");
        }
        if (!address_field_get(GetDlgItem(page, ID_MASK), &mask) || network_mask_bits(mask) == 0) {
            return refuse(page, ID_MASK,
                          "Type a subnet mask, such as 255.255.255.0: it says how much of the IP "
                          "address is the network's.");
        }
        if (!is_machine(address, mask)) {
            return refuse(page, ID_ADDRESS,
                          "No computer can have this IP address with this subnet mask.");
        }
    }
    netcpl_edited.address = address;
    netcpl_edited.mask = mask;

    return FALSE;
}

/* The mask most networks with such an address have, for whoever has typed none. */
static void offer_mask(HWND page)
{
    DWORD address;
    DWORD mask;
    HWND field = GetDlgItem(page, ID_MASK);

    if (address_field_get(GetDlgItem(page, ID_ADDRESS), &address) && address != 0 &&
        !address_field_get(field, &mask)) {
        address_field_set(field, address >> 31 == 0    ? 0xFF000000UL
                                 : address >> 30 == 2U ? 0xFFFF0000UL
                                                       : 0xFFFFFF00UL);
    }
}

BOOL WINAPI netcpl_address_page(HWND page, UINT message, WPARAM first, LPARAM second)
{
    switch (message) {
    case WM_INITDIALOG:
        show_choice(page, ID_ADDRESS_LENT, ID_ADDRESS_TYPED, netcpl_edited.address != 0);
        address_field_set(GetDlgItem(page, ID_ADDRESS), netcpl_edited.address);
        address_field_set(GetDlgItem(page, ID_MASK), netcpl_edited.mask);
        enable_address(page);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(first) == ID_ADDRESS_LENT || LOWORD(first) == ID_ADDRESS_TYPED) {
            enable_address(page);
            return TRUE;
        }
        if (LOWORD(first) == ID_ADDRESS && HIWORD(first) == EN_CHANGE && IsWindowVisible(page)) {
            offer_mask(page);
        }
        return FALSE;
    }
    if (notice_of(message, second) == PSN_KILLACTIVE) {
        return take_address(page);
    }
    if (notice_of(message, second) == PSN_APPLY) {
        netcpl_accepted = TRUE;
    }

    return FALSE;
}

static DWORD count_of(const AddressList *list)
{
    DWORD count = 0;

    while (count < list->most && list->addresses[count] != 0) {
        count++;
    }

    return count;
}

static int selected(HWND page, const AddressList *list)
{
    return (int) SendMessageA(GetDlgItem(page, list->list), LB_GETCURSEL, 0, 0);
}

/* A button is there for what can be done. */
static void enable_list(HWND page, const AddressList *list, BOOL used)
{
    DWORD address;
    BOOL whole = address_field_get(GetDlgItem(page, list->field), &address);

    enable(page, list->list, used);
    enable(page, list->field, used && count_of(list) < list->most);
    enable(page, list->add, used && whole && count_of(list) < list->most);
    enable(page, list->remove, used && selected(page, list) >= 0);
}

static void show_list(HWND page, const AddressList *list, BOOL used)
{
    HWND box = GetDlgItem(page, list->list);

    SendMessageA(box, LB_RESETCONTENT, 0, 0);
    for (DWORD i = 0; i < count_of(list); i++) {
        char text[NETWORK_ADDRESS_SIZE];

        network_address_text(list->addresses[i], text);
        SendMessageA(box, LB_ADDSTRING, 0, (LPARAM) text);
    }
    enable_list(page, list, used);
}

/* As it is asked of the buttons; FALSE for what is no matter of theirs. */
static BOOL change_list(HWND page, const AddressList *list, WPARAM first)
{
    HWND field = GetDlgItem(page, list->field);
    int control = LOWORD(first);
    DWORD address;

    if (control == list->add && address_field_get(field, &address)) {
        if (!is_machine(address, 0)) {
            MessageBoxA(page, "No computer can have this IP address.", TITLE,
                        MB_OK | MB_ICONEXCLAMATION);
            SetFocus(field);
            return TRUE;
        }
        list->addresses[count_of(list)] = address;
        address_field_set(field, 0);
        show_list(page, list, TRUE);
        return TRUE;
    }
    if (control == list->remove && selected(page, list) >= 0) {
        for (DWORD i = (DWORD) selected(page, list); i < list->most; i++) {
            list->addresses[i] = i + 1U < list->most ? list->addresses[i + 1U] : 0;
        }
        show_list(page, list, TRUE);
        return TRUE;
    }
    if (control == list->field || control == list->list) {
        enable_list(page, list, TRUE);
    }

    return FALSE;
}

BOOL WINAPI netcpl_gateway_page(HWND page, UINT message, WPARAM first, LPARAM second)
{
    static const AddressList gateways = {.list = ID_GATEWAYS,
                                         .field = ID_GATEWAY,
                                         .add = ID_GATEWAY_ADD,
                                         .remove = ID_GATEWAY_REMOVE,
                                         .addresses = netcpl_edited.gateways,
                                         .most = NETWORK_GATEWAYS};

    if (message == WM_INITDIALOG) {
        show_list(page, &gateways, TRUE);
        return TRUE;
    }
    if (message == WM_COMMAND) {
        return change_list(page, &gateways, first);
    }
    if (notice_of(message, second) == PSN_APPLY) {
        netcpl_accepted = TRUE;
    }

    return FALSE;
}

static void enable_names(HWND page, const AddressList *servers)
{
    for (int control = ID_HOST_TEXT; control <= ID_SERVERS_TEXT; control++) {
        enable(page, control, netcpl_edited.names);
    }
    enable_list(page, servers, netcpl_edited.names);
}

static void take_names(HWND page)
{
    GetWindowTextA(GetDlgItem(page, ID_HOST), netcpl_edited.host, sizeof(netcpl_edited.host));
    GetWindowTextA(GetDlgItem(page, ID_DOMAIN), netcpl_edited.domain,
                   sizeof(netcpl_edited.domain));
}

BOOL WINAPI netcpl_names_page(HWND page, UINT message, WPARAM first, LPARAM second)
{
    static const AddressList servers = {.list = ID_SERVERS,
                                        .field = ID_SERVER,
                                        .add = ID_SERVER_ADD,
                                        .remove = ID_SERVER_REMOVE,
                                        .addresses = netcpl_edited.name_servers,
                                        .most = NET_NAME_SERVERS};

    switch (message) {
    case WM_INITDIALOG:
        show_choice(page, ID_NAMES_LENT, ID_NAMES_TYPED, netcpl_edited.names);
        SendMessageA(GetDlgItem(page, ID_HOST), EM_LIMITTEXT, sizeof(netcpl_edited.host) - 1U, 0);
        SendMessageA(GetDlgItem(page, ID_DOMAIN), EM_LIMITTEXT, sizeof(netcpl_edited.domain) - 1U,
                     0);
        SetDlgItemTextA(page, ID_HOST, netcpl_edited.host);
        SetDlgItemTextA(page, ID_DOMAIN, netcpl_edited.domain);
        show_list(page, &servers, netcpl_edited.names);
        enable_names(page, &servers);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(first) == ID_NAMES_LENT || LOWORD(first) == ID_NAMES_TYPED) {
            netcpl_edited.names = LOWORD(first) == ID_NAMES_TYPED;
            enable_names(page, &servers);
            return TRUE;
        }
        return netcpl_edited.names && change_list(page, &servers, first);
    }
    if (notice_of(message, second) == PSN_KILLACTIVE) {
        take_names(page);
    }
    if (notice_of(message, second) == PSN_APPLY) {
        netcpl_accepted = TRUE;
    }

    return FALSE;
}
