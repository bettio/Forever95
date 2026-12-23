/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What tools/net-try.sh has Forever95 do on a network, as the boot's module
 * NETTRY.TXT says: "fetch HOST[:PORT][/PATH]", a page asked of a web server,
 * whose first lines go into the log; or "answer", where whoever connects to
 * port 2323 is greeted and gets back what they send, one caller after the
 * other, for as long as the machine runs.
 *
 * A line that is somebody else's, of a page or of what a caller sent, begins
 * with a bar.
 */

#include <stddef.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "forever95/module.h"
#include "microkit.h"
#include "netclient.h"
#include "sddf/timer/client.h"
#include "test_print.h"

#define NETWORK 0U
#define WHAT_MODULE "NETTRY.TXT"
#define WHAT_SIZE 256U

/* An address of its own, where no server lends one, takes some 20 s; a wait ends after 5. */
#define ADDRESS_WAITS 6U
#define NS_PER_MS 1000000U

#define HTTP_PORT 80U
#define ANSWER_PORT 2323U

/* What is shown of a page. */
#define SHOWN_LINES 24U
#define SHOWN_WIDTH 100U

/* Where the region is, written there by the start list. */
uintptr_t network_region;

static char what[WHAT_SIZE];
static uint8_t bytes[NET_AREA_SIZE];
static NetSocket lookup;
static NetSocket listening;
static NetSocket stream;

/* Somebody else's lines, shown as they come. */
typedef struct
{
    uint32_t lines;
    uint32_t width;
} Shown;

static void say_error(uint32_t error)
{
    switch (error) {
    case NET_ERROR_NO_SUCH_NAME:
        microkit_dbg_puts("there is no such name\n");
        return;
    case NET_ERROR_NAME_LATER:
        microkit_dbg_puts("no name server answers\n");
        return;
    case NET_ERROR_NO_ADDRESS:
        microkit_dbg_puts("that name has no address\n");
        return;
    case NET_ERROR_REFUSED:
        microkit_dbg_puts("the connection was refused\n");
        return;
    case NET_ERROR_TIMED_OUT:
    case NET_ERROR_HOST_UNREACHABLE:
        microkit_dbg_puts("nobody answers\n");
        return;
    case NET_ERROR_UNREACHABLE:
        microkit_dbg_puts("there is no way there\n");
        return;
    default:
        microkit_dbg_puts("error ");
        test_print_number(error);
        microkit_dbg_puts("\n");
    }
}

static void say_address(const NetAddress *address)
{
    for (uint32_t i = 0; i < address->length; i++) {
        test_print_number(address->bytes[i]);
        if (i + 1U < address->length) {
            microkit_dbg_puts(".");
        }
    }
}

static void end_line(Shown *shown)
{
    if (shown->width != 0) {
        microkit_dbg_puts("\n");
        shown->lines++;
        shown->width = 0;
    }
}

static void show(Shown *shown, const uint8_t *text, uint32_t length, uint32_t lines_max)
{
    for (uint32_t i = 0; i < length && shown->lines < lines_max; i++) {
        if (text[i] == '\n') {
            /* An empty line too is one. */
            if (shown->width == 0) {
                microkit_dbg_puts("|");
                shown->width = 1;
            }
            end_line(shown);
        } else if (text[i] != '\r') {
            if (shown->width == 0) {
                microkit_dbg_puts("| ");
            }
            microkit_dbg_putc(text[i]);
            if (++shown->width == SHOWN_WIDTH) {
                end_line(shown);
            }
        }
    }
}

static bool has_address(void)
{
    NetStatus status;

    if (!netclient_start((NetRegion *) network_region, NETWORK) || netclient_status(&status) != 0) {
        microkit_dbg_puts("the network does not run\n");
        return false;
    }
    for (uint32_t i = 0; i < ADDRESS_WAITS; i++) {
        if (netclient_wait(&netclient_network, NET_STATE_CONNECTED) != 0) {
            return true;
        }
    }
    microkit_dbg_puts("no address: is the cable in?\n");

    return false;
}

/* The digits from *text on, which moves past them; more than most is no number. */
static bool read_number(const char **text, uint32_t most, uint32_t *number)
{
    const char *at = *text;

    *number = 0;
    while (*at >= '0' && *at <= '9' && *number <= most) {
        *number = *number * 10U + (uint32_t) (*at++ - '0');
    }

    bool some = at != *text && *number <= most;

    *text = at;

    return some;
}

/* An address in numbers, which is no name. */
static bool read_address(const char *text, NetAddress *address)
{
    *address = (NetAddress) {.family = NET_FAMILY_IPV4, .length = 4};
    for (uint32_t i = 0; i < 4U; i++) {
        uint32_t part;

        if (!read_number(&text, 0xFF, &part) || *text != (i < 3U ? '.' : '\0')) {
            return false;
        }
        address->bytes[i] = (uint8_t) part;
        text++;
    }

    return true;
}

static bool find(const char *host, NetAddress *address)
{
    static NetFound found;

    if (read_address(host, address)) {
        return true;
    }

    uint32_t error = netclient_look_up(&lookup, host, NULL);

    if (error == 0) {
        error = netclient_found(&lookup, &found);
        netclient_close(&lookup);
    }
    microkit_dbg_puts(host);
    if (error != 0) {
        microkit_dbg_puts(": ");
        say_error(error);
        return false;
    }
    microkit_dbg_puts(" is ");
    say_address(&found.addresses[0]);
    microkit_dbg_puts("\n");
    *address = found.addresses[0];

    return true;
}

/* The port is one named, NULL for the web's own. */
static uint32_t ask_for(const char *path, const char *host, const char *port)
{
    const char *const request[] = {"GET /",
                                   path,
                                   " HTTP/1.0\r\nHost: ",
                                   host,
                                   port != NULL ? ":" : "",
                                   port != NULL ? port : "",
                                   "\r\n\r\n"};

    for (uint32_t i = 0; i < sizeof(request) / sizeof(request[0]); i++) {
        uint32_t error = *request[i] != '\0' ? netclient_send(&stream, request[i],
                                                              (uint32_t) strlen(request[i]), NULL)
                                             : 0;

        if (error != 0) {
            return error;
        }
    }

    return 0;
}

/* host is cut out of what the module says, in place. */
static void fetch(char *host)
{
    static const char scheme[] = "http://";
    NetAddress server;
    NetAddress from;
    Shown shown = {0};
    uint32_t port = HTTP_PORT;
    uint32_t length = 1;
    uint32_t total = 0;

    if (strncmp(host, scheme, sizeof(scheme) - 1U) == 0) {
        host += sizeof(scheme) - 1U;
    }

    char *path = strchr(host, '/');

    if (path != NULL) {
        *path++ = '\0';
    }

    char *colon = strchr(host, ':');
    const char *number = colon != NULL ? colon + 1 : NULL;

    if (colon != NULL && (!read_number(&number, 0xFFFF, &port) || *number != '\0')) {
        microkit_dbg_puts("a port that is no number\n");
        return;
    }
    if (colon != NULL) {
        *colon = '\0';
    }
    if (!find(host, &server)) {
        return;
    }
    server.port = (uint16_t) port;

    uint64_t began = sddf_timer_time_now(0);
    uint32_t error = netclient_open(&stream, NET_KIND_STREAM);

    if (error == 0) {
        error = netclient_connect(&stream, &server);
    }
    if (error == 0) {
        microkit_dbg_puts("connected to port ");
        test_print_number(port);
        microkit_dbg_puts(", which answers:\n");
        error = ask_for(path != NULL ? path : "", host, colon != NULL ? colon + 1 : NULL);
    }
    while (error == 0 && length != 0) {
        error = netclient_receive(&stream, bytes, sizeof(bytes), &from, &length);
        if (error == 0) {
            show(&shown, bytes, length, SHOWN_LINES);
            total += length;
        }
    }
    end_line(&shown);
    if (error != 0) {
        say_error(error);
    } else {
        test_print_number(total);
        microkit_dbg_puts(" bytes in ");
        test_print_number((uint32_t) ((sddf_timer_time_now(0) - began) / NS_PER_MS));
        microkit_dbg_puts(shown.lines == SHOWN_LINES ? " ms, of which these are the first\n"
                                                     : " ms\n");
    }
    netclient_close(&stream);
}

/* One caller, until they leave. */
static void talk(void)
{
    static const char greeting[] = "This is Forever95. What you type comes back.\r\n";
    NetAddress from;
    Shown shown = {0};
    uint32_t length = 1;
    uint32_t error = netclient_send(&stream, greeting, sizeof(greeting) - 1U, NULL);

    while (length != 0 && (error == 0 || error == NET_ERROR_TIMED_OUT)) {
        error = netclient_receive(&stream, bytes, sizeof(bytes), &from, &length);
        if (error == NET_ERROR_TIMED_OUT) {
            /* Somebody who thinks before they type. */
            length = 1;
        } else if (error == 0 && length != 0) {
            show(&shown, bytes, length, UINT32_MAX);
            error = netclient_send(&stream, bytes, length, NULL);
        }
    }
    end_line(&shown);
}

static void answer(void)
{
    static const NetAddress here = {.family = NET_FAMILY_IPV4, .length = 4, .port = ANSWER_PORT};
    NetAddress caller;
    uint32_t error = netclient_open(&listening, NET_KIND_STREAM);

    if (error == 0) {
        error = netclient_bind(&listening, &here);
    }
    if (error == 0) {
        error = netclient_listen(&listening, 1);
    }
    while (error == 0) {
        microkit_dbg_puts("waiting for a call on port ");
        test_print_number(ANSWER_PORT);
        microkit_dbg_puts("\n");
        do {
            error = netclient_accept(&listening, &stream, &caller);
        } while (error == NET_ERROR_TIMED_OUT);
        if (error == 0) {
            say_address(&caller);
            microkit_dbg_puts(" calls, from port ");
            test_print_number(caller.port);
            microkit_dbg_puts("\n");
            talk();
            netclient_close(&stream);
            microkit_dbg_puts("the caller has left\n");
        }
    }
    say_error(error);
}

void init(void)
{
    static const char fetch_word[] = "fetch ";
    uint32_t length = forever95_module_read(WHAT_MODULE, 0, what, sizeof(what) - 1U);

    if (length == FOREVER95_NO_MODULE) {
        microkit_dbg_puts("no module " WHAT_MODULE "\n");
        return;
    }
    while (length != 0 && (uint8_t) what[length - 1U] <= ' ') {
        length--;
    }
    what[length] = '\0';
    if (!has_address()) {
        return;
    }
    if (strncmp(what, fetch_word, sizeof(fetch_word) - 1U) == 0) {
        fetch(what + sizeof(fetch_word) - 1U);
    } else {
        answer();
    }
}

void notified(microkit_channel ch)
{
    (void) ch;
}
