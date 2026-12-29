/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_FAULTBOX_H_
#define _VMHOST_FAULTBOX_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "cpu.h"

/** The details text's room: the place, the registers and the bytes at CS:EIP. */
#define FAULTBOX_DETAILS_SIZE 512U
/** The bytes at CS:EIP the details show. */
#define FAULTBOX_BYTES 16U
/** The caption's room: a module's name. */
#define FAULTBOX_CAPTION_SIZE 16U

/** Where and how a program faulted, as the fatal box's details say it. */
typedef struct
{
    /* The module's name, upper case, and its file's. */
    const char *module;
    const char *file;
    /* What it did: "caused an invalid page fault" and its kin, in the build's words. */
    const char *what;
    /* The place: the module's segment number, 0 for code that is no module's, and the offset. */
    uint16_t segment;
    uint32_t offset;
    GuestRegs regs;
    /* The bytes at CS:EIP, as many as could be read. */
    uint8_t bytes[FAULTBOX_BYTES];
    uint32_t byte_count;
} FaultBoxDetails;

/**
 * @brief The details text, as Windows 95's box lays it out (W3's x07, x12, x16)
 *
 * @return Its length, without the terminator
 */
uint32_t faultbox_details(const FaultBoxDetails *details, char *out, uint32_t size);

/**
 * @brief The caption: the module's name with its first letter alone upper case ("Q103flt")
 */
void faultbox_caption(const char *module, char *out, uint32_t size);

/**
 * @brief The fatal box, modal over @p owner (a HWND, NULL for none), until it is closed
 */
void faultbox_show(void *owner, const char *module, const char *details);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_FAULTBOX_H_ */
