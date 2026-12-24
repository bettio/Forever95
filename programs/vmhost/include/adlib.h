/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The FM chip a DOS program finds (ADR-369): an AdLib's at 388h, and a Sound
 * Blaster's at that card's own ports. What a program writes to it goes to the
 * PC's chip. Its two timers are counted here, since programs know the chip
 * by them and no driver tells what the PC's own count. Portable C, with what
 * is behind it given as hooks, so the host tests drive it with a chip and a
 * time of their own. Only DOSHOST links it.
 */

#ifndef _VMHOST_ADLIB_H_
#define _VMHOST_ADLIB_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The voices of a YM3812, and of a YMF262, which has a second bank of registers. */
#define ADLIB_VOICES_OPL2 9U
#define ADLIB_VOICES_OPL3 18U
#define ADLIB_REGISTERS 0x200U
#define ADLIB_TIMERS 2U

/* The PC's chip and the time. */
typedef struct
{
    /*
     * The chip is this program's from now on, every voice silent: how many it
     * has, or 0 when the PC has none or another program holds it.
     */
    uint32_t (*open)(void *context);
    /* A register written: false when the chip is no longer this program's. */
    bool (*write)(void *context, uint16_t number, uint8_t value);
    /* Another program may have the chip, which plays what it was given. */
    void (*close)(void *context);
    /* The time in the PC timer's counts, 1193182 a second. */
    uint32_t (*counts)(void *context);
} AdlibHost;

typedef struct
{
    /* What it counts up from: it runs out as it passes 255. */
    uint8_t preset;
    bool running;
    bool masked;
    /* It ran out since its flag was last cleared. */
    bool over;
    /* When its count began, in the host's counts. */
    uint32_t since;
} AdlibTimer;

typedef struct
{
    const AdlibHost *host;
    void *context;
    /* The voices of the chip while it is held, 0 while it is not. */
    uint32_t voices;
    /* The register the next value goes to, 100h and up in the second bank. */
    uint16_t index;
    AdlibTimer timers[ADLIB_TIMERS];
    /*
     * What the registers hold for this machine's programs, whoever had the
     * PC's chip in between, and whether any was ever written.
     */
    uint8_t registers[ADLIB_REGISTERS];
    bool written;
} Adlib;

/** @brief A chip nobody has touched: the PC's is asked for at the first access */
void adlib_start(Adlib *adlib, const AdlibHost *host, void *context);

/**
 * @brief Read one of the chip's ports: false when the port is none of them
 *
 * Every one of them reads as nothing (FFh) while the PC's chip cannot be had.
 */
bool adlib_port_in(Adlib *adlib, uint16_t port, uint8_t *value_out);

/** @brief Write one of the chip's ports: false when the port is none of them */
bool adlib_port_out(Adlib *adlib, uint16_t port, uint8_t value);

/**
 * @brief The program that asked for the PC's chip has ended: every key up, and
 *        the chip free for other programs
 *
 * The next access asks for it again and finds the registers as they were left.
 */
void adlib_release(Adlib *adlib);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_ADLIB_H_ */
