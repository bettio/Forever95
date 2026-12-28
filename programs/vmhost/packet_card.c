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
 * A read is always under way on the open card, beside the guest (ADR-716): its
 * event ends the host's wait, and its count, which is in this process's memory,
 * tells whether a frame has come without a question to the kernel.
 */
#include "packet_card.h"

#include <stddef.h>

#include "../netcall/netcall.h"

#define ERROR_IO_PENDING 997UL

typedef struct
{
    DWORD internal;
    volatile DWORD bytes;
    DWORD offset;
    DWORD offset_high;
    HANDLE came;
} Reading;

static struct
{
    PacketCard calls;
    uint16_t (*program)(void *context);
    void *context;
    /* 0 while it is not on the network. */
    HANDLE socket;
    /* The network ended under it: it is opened anew once the program sends something. */
    bool lost;
    Reading reading;
    uint8_t frame[PACKET_FRAME_MAX];
} card;

bool packet_card_there(void)
{
    static NetStatus status;
    NetAsk ask = {.op = NET_OP_STATUS, .data = (DWORD) &status, .length = sizeof(status)};

    return network_ask(&ask) == 0 && status.card != 0;
}

/* The event is the program's to reset, as on Windows 95: a read leaves one that is set (Q114OVR). */
static void read_next(void)
{
    DWORD count;

    card.reading.bytes = 0;
    ResetEvent(card.reading.came);
    if (!ReadFile(card.socket, card.frame, sizeof(card.frame), &count, &card.reading) &&
        GetLastError() != ERROR_IO_PENDING) {
        card.lost = true;
    }
}

static void card_close(void *context)
{
    (void) context;
    if (card.socket != 0) {
        CloseHandle(card.socket);
        CloseHandle(card.reading.came);
        card.socket = 0;
    }
}

static bool card_open(void *context, uint8_t address[PACKET_ADDRESS])
{
    NetAsk open = {.op = NET_OP_OPEN, .arguments = {0, NET_KIND_FRAMES, 0}};
    NetAsk name = {.op = NET_OP_NAME};

    (void) context;
    card.reading.came = CreateEventA(0, TRUE, FALSE, 0);
    if (card.reading.came == 0) {
        return false;
    }
    if (network_ask(&open) != 0) {
        CloseHandle(card.reading.came);
        return false;
    }
    card.socket = (HANDLE) open.results[0];
    card.lost = false;
    name.socket = open.results[0];
    if (network_ask(&name) != 0) {
        card_close(NULL);
        return false;
    }
    for (DWORD i = 0; i < PACKET_ADDRESS; i++) {
        address[i] = name.address.bytes[i];
    }
    read_next();

    return true;
}

static bool card_send(void *context, const uint8_t *frame, uint32_t length)
{
    NetAsk ask = {.op = NET_OP_SEND, .data = (DWORD) frame, .length = length};
    uint8_t address[PACKET_ADDRESS];

    if (card.lost) {
        /* The first card there is has the same address each time. */
        card_close(context);
        if (!card_open(context, address)) {
            return false;
        }
    }
    ask.socket = (DWORD) card.socket;

    return card.socket != 0 && network_ask(&ask) == 0;
}

static uint32_t card_waiting(void *context, const uint8_t **frame)
{
    (void) context;
    *frame = card.frame;

    return card.socket != 0 ? card.reading.bytes : 0;
}

static void card_taken(void *context)
{
    (void) context;
    read_next();
}

static void *card_allocate(void *context, uint32_t size)
{
    (void) context;

    return HeapAlloc(GetProcessHeap(), 0, size);
}

static void card_release(void *context, void *memory)
{
    (void) context;
    HeapFree(GetProcessHeap(), 0, memory);
}

static uint16_t card_program(void *context)
{
    (void) context;

    return card.program(card.context);
}

const PacketCard *packet_card_start(uint16_t (*program)(void *context), void *context)
{
    card.program = program;
    card.context = context;
    card.calls = (PacketCard) {card_open,     card_close,   card_send,    card_waiting, card_taken,
                               card_allocate, card_release, card_program, NULL};

    return &card.calls;
}

void packet_card_wait(DWORD milliseconds)
{
    if (card.socket == 0 || card.lost) {
        Sleep(milliseconds);
        return;
    }
    if (WaitForSingleObject(card.reading.came, milliseconds) == WAIT_OBJECT_0 &&
        card.reading.bytes == 0) {
        card.lost = true;
    }
}
