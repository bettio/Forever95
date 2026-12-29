/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#include "winipcfg.h"

#include "../netcall/settings.h"
#include "winsock_api.h"

void *memset(void *to, int value, unsigned int length);
void *memcpy(void *to, const void *from, unsigned int length);

/* The one kind Forever95 knows. */
#define ADAPTER "Realtek RTL8139 Adapter"
#define TICKS_A_SECOND 10000000ULL
#define LINE_SIZE 400U
/* How far the clock and the network's count of seconds may be apart, for the same lease. */
#define SAME_LEASE 3UL

typedef unsigned long long Ticks;

static void address_text(const NetAddress *address, char *text)
{
    static const BYTE none[4];
    const BYTE *bytes = address->family != 0 ? address->bytes : none;

    wsprintfA(text, "%u.%u.%u.%u", bytes[0], bytes[1], bytes[2], bytes[3]);
}

/* Empty where there is none. */
static void other_address_text(const NetAddress *address, char *text)
{
    text[0] = '\0';
    if (address->family != 0) {
        address_text(address, text);
    }
}

/*
 * As Windows 95's own file had it in the second run, "Sun Dec 27 26 9:00:05 AM";
 * a day below 10 has a 0 (PROVISIONAL).
 */
static void time_text(Ticks at, char *text)
{
    static const char days[] = "Sun\0Mon\0Tue\0Wed\0Thu\0Fri\0Sat";
    static const char months[] = "Jan\0Feb\0Mar\0Apr\0May\0Jun\0Jul\0Aug\0Sep\0Oct\0Nov\0Dec";
    FILETIME file_time = {(DWORD) at, (DWORD) (at >> 32)};
    SYSTEMTIME when;

    if (!FileTimeToSystemTime(&file_time, &when)) {
        text[0] = '\0';
        return;
    }
    wsprintfA(text, "%s %s %02u %02u %u:%02u:%02u %s", days + 4U * when.wDayOfWeek,
              months + 4U * (when.wMonth - 1U), when.wDay, when.wYear % 100U,
              when.wHour % 12U != 0 ? when.wHour % 12U : 12U, when.wMinute, when.wSecond,
              when.wHour < 12U ? "AM" : "PM");
}

/*
 * When the lease began and when it ends, by the PC's clock. The network tells
 * how many seconds ago that was: the times stay as they were first made out,
 * or they would go to and fro by a second.
 */
static void lease_times(const NetStatus *status, Facts *facts)
{
    static Ticks obtained;
    SYSTEMTIME local;
    FILETIME file_time;
    Ticks now;

    facts->text[FactObtained][0] = '\0';
    facts->text[FactExpires][0] = '\0';
    if (status->lender.family == 0) {
        return;
    }
    GetLocalTime(&local);
    SystemTimeToFileTime(&local, &file_time);
    now = (Ticks) file_time.dwHighDateTime << 32 | file_time.dwLowDateTime;

    Ticks began = now - status->lent_for * TICKS_A_SECOND;
    Ticks apart = began > obtained ? began - obtained : obtained - began;

    if (apart > SAME_LEASE * TICKS_A_SECOND) {
        obtained = began;
    }
    time_text(obtained, facts->text[FactObtained]);
    if (status->lent_left == NET_LENT_FOR_EVER) {
        lstrcpyA(facts->text[FactExpires], "Never");
    } else {
        time_text(obtained + (status->lent_for + status->lent_left + 1ULL) * TICKS_A_SECOND,
                  facts->text[FactExpires]);
    }
}

static void hardware_text(const BYTE *address, char *text)
{
    wsprintfA(text, "%02X-%02X-%02X-%02X-%02X-%02X", address[0], address[1], address[2], address[3],
              address[4], address[5]);
}

void facts_read(Facts *facts, DWORD name_server)
{
    static NetStatus status;
    static NetworkSettings settings;
    const NetConfiguration *now = &status.now;
    NetAsk ask = {.op = NET_OP_STATUS, .data = (DWORD) &status, .length = sizeof(status)};
    DWORD bits;

    memset(facts, 0, sizeof(*facts));
    memset(&status, 0, sizeof(status));
    (void) network_ask(&ask);
    network_settings_read(&settings);
    facts->card = status.card != 0;
    facts->lent = status.from == NET_FROM_LEASE || status.from == NET_FROM_ITSELF;
    facts->lendable = facts->card && settings.address == 0;
    facts->asking = status.asking != 0;

    if (gethostname(facts->text[FactHost], FACT_SIZE) != 0) {
        facts->text[FactHost][0] = '\0';
    }
    if (!facts->card) {
        return;
    }
    while (facts->name_servers < NET_NAME_SERVERS &&
           now->name_servers[facts->name_servers].family != 0) {
        facts->name_servers++;
    }
    if (facts->name_servers != 0) {
        address_text(&now->name_servers[name_server % facts->name_servers],
                     facts->text[FactNameServer]);
    }
    lstrcpyA(facts->text[FactAdapter], ADAPTER);
    hardware_text(status.hardware_address, facts->text[FactHardware]);
    address_text(&now->address, facts->text[FactAddress]);
    bits = now->prefix;
    network_address_text(bits == 0 ? 0 : 0xFFFFFFFFUL << (32U - bits), facts->text[FactMask]);
    other_address_text(&now->gateway, facts->text[FactGateway]);
    if (status.from == NET_FROM_NOWHERE && facts->lendable) {
        /* It would ask everybody. */
        lstrcpyA(facts->text[FactLender], "255.255.255.255");
    } else {
        other_address_text(&status.lender, facts->text[FactLender]);
    }
    lease_times(&status, facts);
}

DWORD facts_release(void)
{
    NetAsk ask = {.op = NET_OP_CONFIGURE, .arguments = {NET_FROM_NOWHERE}};

    return network_ask(&ask);
}

/* With what was typed in to go before the server's word. */
DWORD facts_renew(void)
{
    static NetworkSettings settings;

    network_settings_read(&settings);

    return network_settings_apply(&settings);
}

static void write_line(HANDLE file, const char *name, const char *value)
{
    char line[LINE_SIZE];
    DWORD written;

    WriteFile(file, line, (DWORD) wsprintfA(line, "\t%s: %s\r\n", name, value), &written, 0);
}

static void write_text(HANDLE file, const char *text)
{
    DWORD written;

    WriteFile(file, text, (DWORD) lstrlenA(text), &written, 0);
}

BOOL facts_write(const char *path)
{
    static Facts facts;
    static Facts next;
    HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);

    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    facts_read(&facts, 0);
    write_text(file, "\r\nForever95 IP Configuration\r\n\r\n");
    write_line(file, "Host Name . . . . . . . . . ", facts.text[FactHost]);
    write_line(file, "DNS Servers . . . . . . . . ", facts.text[FactNameServer]);
    for (DWORD i = 1; i < facts.name_servers; i++) {
        facts_read(&next, i);
        write_text(file, "\t                              ");
        write_text(file, next.text[FactNameServer]);
        write_text(file, "\r\n");
    }
    write_text(file, "\r\nEthernet adapter :\r\n\r\n");
    write_line(file, "Description . . . . . . . . ", facts.text[FactAdapter]);
    write_line(file, "Physical Address. . . . . . ", facts.text[FactHardware]);
    write_line(file, "DHCP Enabled. . . . . . . . ", facts.lendable ? "Yes" : "No");
    write_line(file, "IP Address. . . . . . . . . ", facts.text[FactAddress]);
    write_line(file, "Subnet Mask . . . . . . . . ", facts.text[FactMask]);
    write_line(file, "Default Gateway . . . . . . ", facts.text[FactGateway]);
    if (facts.lendable) {
        write_line(file, "DHCP Server . . . . . . . . ", facts.text[FactLender]);
    }
    write_line(file, "Lease Obtained. . . . . . . ", facts.text[FactObtained]);
    write_line(file, "Lease Expires . . . . . . . ", facts.text[FactExpires]);
    CloseHandle(file);

    return TRUE;
}
