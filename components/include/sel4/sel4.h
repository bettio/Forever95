/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: the names below are seL4's (seL4_Word, seL4_MessageInfo_t,
 * seL4_SetMR, ...), so that code written for seL4's Microkit builds against
 * them unchanged.
 */

#ifndef _SEL4_SEL4_H_
#define _SEL4_SEL4_H_

/*
 * Only what native components use of seL4's library, written for this kernel
 * (ADR-176): the word and message types of a 32-bit seL4, and the message
 * registers, which live in the component's own page. There are no
 * capabilities and no system call stubs here; the calls are Microkit's, in
 * microkit.h.
 */

#include <stdint.h>

#include "forever95/component_abi.h"

typedef uint32_t seL4_Word;
typedef seL4_Word seL4_CPtr;
typedef int8_t seL4_Bool;
typedef uint8_t seL4_Uint8;
typedef uint16_t seL4_Uint16;
typedef uint32_t seL4_Uint32;
typedef uint64_t seL4_Uint64;

#define seL4_True 1
#define seL4_False 0

#define seL4_MsgMaxLength COMPONENT_MESSAGE_REGISTERS

/* A 32-bit seL4's message info: label 20 bits, caps unwrapped 3, extra caps 2, length 7. */
typedef struct seL4_MessageInfo
{
    seL4_Word words[1];
} seL4_MessageInfo_t;

static inline seL4_MessageInfo_t seL4_MessageInfo_new(seL4_Word label, seL4_Word capsUnwrapped,
                                                      seL4_Word extraCaps, seL4_Word length)
{
    seL4_MessageInfo_t info;

    info.words[0] = ((label & 0xFFFFFU) << 12) | ((capsUnwrapped & 0x7U) << 9) |
                    ((extraCaps & 0x3U) << 7) | (length & 0x7FU);

    return info;
}

static inline seL4_Word seL4_MessageInfo_get_label(seL4_MessageInfo_t info)
{
    return (info.words[0] >> 12) & 0xFFFFFU;
}

static inline seL4_Word seL4_MessageInfo_get_capsUnwrapped(seL4_MessageInfo_t info)
{
    return (info.words[0] >> 9) & 0x7U;
}

static inline seL4_Word seL4_MessageInfo_get_extraCaps(seL4_MessageInfo_t info)
{
    return (info.words[0] >> 7) & 0x3U;
}

static inline seL4_Word seL4_MessageInfo_get_length(seL4_MessageInfo_t info)
{
    return info.words[0] & 0x7FU;
}

/*
 * A message register through a seL4 word, 32 bits here: setting one clears
 * the slot's high half, as a 32-bit seL4 would hold no more.
 */
static inline void seL4_SetMR(int index, seL4_Word value)
{
    ((uint64_t *) COMPONENT_PAGE_ADDRESS)[index] = value;
}

static inline seL4_Word seL4_GetMR(int index)
{
    return (seL4_Word) ((const uint64_t *) COMPONENT_PAGE_ADDRESS)[index];
}

#endif /* _SEL4_SEL4_H_ */
