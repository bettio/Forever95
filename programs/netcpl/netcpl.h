/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _NETCPL_H_
#define _NETCPL_H_

/*
 * NETCPL.CPL (ADR-714): what its parts share.
 */

#include "../netcall/settings.h"

#define EM_LIMITTEXT 0x00C5
#define WM_ENABLE 0x000A
#define CS_GLOBALCLASS 0x4000U
#define ES_CENTER 0x0001UL

#define NETCPL_ICON 1
#define NETCPL_STRING_NAME 1
#define NETCPL_STRING_INFO 2

/*
 * The numbers of netcpl.rc, a hundred a page. Some are gone through in a row:
 * ID_ADDRESS_TEXT to ID_MASK, and ID_HOST_TEXT to ID_SERVERS_TEXT.
 */
#define PAGE_ADDRESS 100
#define ID_ADDRESS_LENT 101
#define ID_ADDRESS_TYPED 102
#define ID_ADDRESS_TEXT 103
#define ID_ADDRESS 104
#define ID_MASK_TEXT 105
#define ID_MASK 106

#define PAGE_GATEWAY 200
#define ID_GATEWAY 201
#define ID_GATEWAY_ADD 202
#define ID_GATEWAYS 203
#define ID_GATEWAY_REMOVE 204

#define PAGE_NAMES 300
#define ID_NAMES_LENT 301
#define ID_NAMES_TYPED 302
#define ID_HOST_TEXT 303
#define ID_HOST 304
#define ID_DOMAIN_TEXT 305
#define ID_DOMAIN 306
#define ID_SERVERS_TEXT 307
#define ID_SERVER 308
#define ID_SERVER_ADD 309
#define ID_SERVERS 310
#define ID_SERVER_REMOVE 311

extern HINSTANCE netcpl_instance;

/* What the pages show and change, and whether somebody pressed OK. */
extern NetworkSettings netcpl_edited;
extern BOOL netcpl_accepted;

BOOL WINAPI netcpl_address_page(HWND page, UINT message, WPARAM first, LPARAM second);
BOOL WINAPI netcpl_gateway_page(HWND page, UINT message, WPARAM first, LPARAM second);
BOOL WINAPI netcpl_names_page(HWND page, UINT message, WPARAM first, LPARAM second);

/**
 * @brief The window class of a field for an address, F95Address: four numbers with dots between
 *
 * Whoever types goes on to the next one with a dot, a space or a third digit.
 * Its parent hears EN_CHANGE of the field, as of an edit control. The four are
 * edit controls themselves, numbered from ten times the field's number on.
 */
BOOL address_field_register(void);

/** @brief Show an address, or an empty field for 0 */
void address_field_set(HWND field, DWORD address);

/** @brief FALSE while a number is missing */
BOOL address_field_get(HWND field, DWORD *address);

#endif /* _NETCPL_H_ */
