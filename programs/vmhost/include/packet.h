/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A packet driver (ADR-718), for DOS programs that bring a TCP/IP of their own
 * and want a network card for it: INT 60h, as FTP Software's Packet Driver
 * Specification has it. The card is the program's own, on the PC's network;
 * with none in the PC, the vector stays empty.
 */

#ifndef _VMHOST_PACKET_H_
#define _VMHOST_PACKET_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PACKET_ADDRESS 6U
#define PACKET_FRAME_MAX 1514U
/* The longest type a program can ask for, from the frame's thirteenth byte on. */
#define PACKET_TYPE_MAX 8U

/* The ROM's HLT services that packet_service() has. */
#define PACKET_SERVICE_CALL 0x07U
#define PACKET_SERVICE_ASK 0x08U
#define PACKET_SERVICE_GIVEN 0x09U
#define PACKET_SERVICE_DONE 0x0AU

/* The ROM's routine that hands a frame to a program's receiver. */
#define PACKET_ROM_RECEIVER 0xD00FU

/* The card, which is on the network from its opening to its closing. */
typedef struct
{
    bool (*open)(void *context, uint8_t address[PACKET_ADDRESS]);
    void (*close)(void *context);
    bool (*send)(void *context, const uint8_t *frame, uint32_t length);
    /* How long the frame is that came first, 0 for none; it stays until it is taken. */
    uint32_t (*waiting)(void *context, const uint8_t **frame);
    void (*taken)(void *context);
    void *(*allocate)(void *context, uint32_t size);
    void (*release)(void *context, void *memory);
    /* The PSP of the program that runs. */
    uint16_t (*program)(void *context);
    void *context;
} PacketCard;

/* A type of frames that a program asked for, and its receiver. */
typedef struct PacketHandle
{
    struct PacketHandle *next;
    uint16_t number;
    uint16_t program;
    uint16_t segment;
    uint16_t offset;
    uint32_t type_length;
    uint8_t type[PACKET_TYPE_MAX];
} PacketHandle;

/* As get_statistics gives them. */
typedef struct
{
    uint32_t packets_in;
    uint32_t packets_out;
    uint32_t bytes_in;
    uint32_t bytes_out;
    uint32_t errors_in;
    uint32_t errors_out;
    uint32_t packets_lost;
} PacketCounts;

typedef struct
{
    const PacketCard *card;
    PacketHandle *handles;
    uint8_t address[PACKET_ADDRESS];
    uint16_t mode;
    /* How many addresses of groups there are in the ROM's list. */
    uint32_t groups;
    PacketCounts counts;
    /* The frame a receiver is asked about, and whose it is; one at a time. */
    bool in_call;
    uint16_t to;
    const uint8_t *frame;
    uint32_t length;
} DosPacket;

/**
 * @brief Lay the driver into the ROM and INT 60h's vector
 *
 * @return false when the guest's memory could not be written
 */
bool packet_start(DosPacket *packet, Vm *vm, const PacketCard *card);

/** @brief One of the ROM's PACKET_SERVICE_* */
void packet_service(DosPacket *packet, Vm *vm, GuestRegs *regs, uint8_t service);

/** @brief Whether a program has the card open */
bool packet_open(const DosPacket *packet);

/** @brief Whether PACKET_ROM_RECEIVER is to be entered: a frame waits that somebody asked for */
bool packet_due(DosPacket *packet, Vm *vm);

/** @brief It was */
void packet_entered(DosPacket *packet);

/** @brief The program at @p psp has ended, and hears of no more frames */
void packet_program_ends(DosPacket *packet, uint16_t psp);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_PACKET_H_ */
