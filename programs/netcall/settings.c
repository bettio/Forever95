/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#include "settings.h"

void *memset(void *to, int value, unsigned int length);
void *memcpy(void *to, const void *from, unsigned int length);

#define SERVICES "System\\CurrentControlSet\\Services\\"
/* Windows 95 numbers the protocols; there is one here. */
#define PROTOCOL_KEY SERVICES "Class\\NetTrans\\0000"
#define NAMES_KEY SERVICES "VxD\\MSTCP"
#define LIST_SIZE (NETWORK_GATEWAYS * NETWORK_ADDRESS_SIZE)

_Static_assert(NET_NAME_SERVERS <= NETWORK_GATEWAYS, "one list of addresses is no longer");

void network_address_text(DWORD address, char text[NETWORK_ADDRESS_SIZE])
{
    for (DWORD shift = 32; shift != 0; shift -= 8U) {
        DWORD part = address >> (shift - 8U) & 0xFFU;

        if (part >= 100U) {
            *text++ = (char) ('0' + part / 100U);
        }
        if (part >= 10U) {
            *text++ = (char) ('0' + part / 10U % 10U);
        }
        *text++ = (char) ('0' + part % 10U);
        *text++ = shift != 8U ? '.' : '\0';
    }
}

BOOL network_address_read(const char **text, DWORD *address)
{
    const char *at = *text;
    DWORD value = 0;

    for (DWORD part = 0; part < 4U; part++) {
        DWORD number = 0;
        DWORD digits = 0;

        if (part != 0 && *at++ != '.') {
            return FALSE;
        }
        for (; digits < 3U && *at >= '0' && *at <= '9'; digits++) {
            number = number * 10U + (DWORD) (*at++ - '0');
        }
        if (digits == 0 || number > 255U) {
            return FALSE;
        }
        value = value << 8 | number;
    }
    *text = at;
    *address = value;

    return TRUE;
}

DWORD network_mask_bits(DWORD mask)
{
    DWORD bits = 0;

    while ((mask & 0x80000000UL) != 0) {
        mask <<= 1;
        bits++;
    }

    return mask == 0 ? bits : 0;
}

/* Empty for a value that is not there, is no text or is too long. */
static void read_text(HKEY key, const char *name, char *text, DWORD size)
{
    DWORD kind = 0;
    DWORD length = size;

    if (RegQueryValueExA(key, name, 0, &kind, (BYTE *) text, &length) != ERROR_SUCCESS ||
        kind != REG_SZ) {
        length = 0;
    }
    /* A text need not be kept with its end. */
    text[length < size ? length : size - 1U] = '\0';
}

static void write_text(HKEY key, const char *name, const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }
    RegSetValueExA(key, name, 0, REG_SZ, (const BYTE *) text, length + 1U);
}

static void read_list(HKEY key, const char *name, DWORD *addresses, DWORD most)
{
    char text[LIST_SIZE];
    const char *at = text;
    DWORD address;
    DWORD count = 0;

    read_text(key, name, text, sizeof(text));
    while (count < most && network_address_read(&at, &address)) {
        if (address != 0) {
            addresses[count++] = address;
        }
        if (*at++ != ',') {
            break;
        }
    }
    while (count < most) {
        addresses[count++] = 0;
    }
}

static void write_list(HKEY key, const char *name, const DWORD *addresses, DWORD most)
{
    char text[LIST_SIZE];
    char *at = text;

    if (addresses[0] == 0) {
        RegDeleteValueA(key, name);
        return;
    }
    for (DWORD i = 0; i < most && addresses[i] != 0; i++) {
        if (i != 0) {
            *at++ = ',';
        }
        network_address_text(addresses[i], at);
        while (*at != '\0') {
            at++;
        }
    }
    write_text(key, name, text);
}

static BOOL names_used(HKEY key)
{
    char enabled[2];

    read_text(key, "EnableDNS", enabled, sizeof(enabled));

    return enabled[0] == '1';
}

void network_settings_read(NetworkSettings *settings)
{
    HKEY key;

    memset(settings, 0, sizeof(*settings));
    if (RegOpenKeyA(HKEY_LOCAL_MACHINE, PROTOCOL_KEY, &key) == ERROR_SUCCESS) {
        read_list(key, "IPAddress", &settings->address, 1);
        read_list(key, "IPMask", &settings->mask, 1);
        read_list(key, "DefaultGateway", settings->gateways, NETWORK_GATEWAYS);
        RegCloseKey(key);
    }
    if (RegOpenKeyA(HKEY_LOCAL_MACHINE, NAMES_KEY, &key) == ERROR_SUCCESS) {
        settings->names = names_used(key);
        read_text(key, "HostName", settings->host, sizeof(settings->host));
        read_text(key, "Domain", settings->domain, sizeof(settings->domain));
        read_list(key, "NameServer", settings->name_servers, NET_NAME_SERVERS);
        RegCloseKey(key);
    }
}

void network_settings_write(const NetworkSettings *settings)
{
    char text[NETWORK_ADDRESS_SIZE];
    HKEY key;

    if (RegCreateKeyA(HKEY_LOCAL_MACHINE, PROTOCOL_KEY, &key) == ERROR_SUCCESS) {
        network_address_text(settings->address, text);
        write_text(key, "IPAddress", text);
        network_address_text(settings->mask, text);
        write_text(key, "IPMask", text);
        write_list(key, "DefaultGateway", settings->gateways, NETWORK_GATEWAYS);
        RegCloseKey(key);
    }
    if (RegCreateKeyA(HKEY_LOCAL_MACHINE, NAMES_KEY, &key) == ERROR_SUCCESS) {
        write_text(key, "EnableDNS", settings->names ? "1" : "0");
        write_text(key, "HostName", settings->host);
        write_text(key, "Domain", settings->domain);
        write_list(key, "NameServer", settings->name_servers, NET_NAME_SERVERS);
        RegCloseKey(key);
    }
}

BOOL network_settings_plain(const NetworkSettings *settings)
{
    return settings->address == 0 && settings->gateways[0] == 0 && !settings->names;
}

static NetAddress ipv4(DWORD address)
{
    NetAddress out = {.family = 0};

    if (address != 0) {
        out.family = NET_FAMILY_IPV4;
        out.length = 4;
        for (DWORD i = 0; i < 4U; i++) {
            out.bytes[i] = (BYTE) (address >> (24U - 8U * i));
        }
    }

    return out;
}

DWORD network_settings_apply(const NetworkSettings *settings)
{
    NetConfiguration typed;
    NetAsk ask = {.op = NET_OP_CONFIGURE,
                  .arguments = {settings->address != 0 ? NET_FROM_FIXED : NET_FROM_LEASE},
                  .data = (DWORD) &typed,
                  .length = sizeof(typed)};

    memset(&typed, 0, sizeof(typed));
    typed.address = ipv4(settings->address);
    typed.prefix = network_mask_bits(settings->mask);
    typed.gateway = ipv4(settings->gateways[0]);
    if (settings->names) {
        for (DWORD i = 0; i < NET_NAME_SERVERS; i++) {
            typed.name_servers[i] = ipv4(settings->name_servers[i]);
        }
        memcpy(typed.domain, settings->domain, sizeof(typed.domain));
    }

    return network_ask(&ask);
}

BOOL network_host_name(char name[NETWORK_HOST_SIZE])
{
    HKEY key;

    name[0] = '\0';
    if (RegOpenKeyA(HKEY_LOCAL_MACHINE, NAMES_KEY, &key) == ERROR_SUCCESS) {
        if (names_used(key)) {
            read_text(key, "HostName", name, NETWORK_HOST_SIZE);
        }
        RegCloseKey(key);
    }

    return name[0] != '\0';
}
