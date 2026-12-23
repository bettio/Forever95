/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component that takes memory as it needs it (ADR-694): whole pages, zeroed,
 * though it wrote them full the time before, each piece on a boundary of its
 * own; what it gives back is there to take again; and when the machine has no
 * more it is told so, however often it asks. It keeps one piece, which goes back
 * as it ends.
 */

#include <stddef.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "forever95/component_abi.h"
#include "forever95/memory.h"
#include "microkit.h"
#include "test_print.h"

#define PAGE 4096U
#define BOUNDARY 65536U
#define SMALL 1U
#define LARGE 300000U
#define PIECE 0x400000U
#define PIECES 200U
#define MEBIBYTE 0x100000U

static void say(const char *what, bool right)
{
    microkit_dbg_puts(what);
    microkit_dbg_puts(right ? ": right\n" : ": wrong\n");
}

/* Zeroed to the end of its last page, and written full for the next to find zeroed. */
static bool usable(uint8_t *piece, uint32_t size)
{
    uint32_t whole = (size + PAGE - 1U) / PAGE * PAGE;

    if (piece == NULL || (uintptr_t) piece % BOUNDARY != 0) {
        return false;
    }
    for (uint32_t i = 0; i < whole; i++) {
        if (piece[i] != 0) {
            return false;
        }
    }
    memset(piece, 0xA5, whole);

    return true;
}

/*
 * So often that no addresses would be left, did a try that fails keep its own;
 * the large ones first, of which a few take up most.
 */
static bool asked_in_vain(void)
{
    for (uint32_t size = 16U * PIECE; size >= PIECE; size /= 2U) {
        for (uint32_t i = 0; i <= (COMPONENT_ARENA_END - COMPONENT_ARENA_BASE) / size; i++) {
            if (forever95_memory_take(size) != NULL) {
                return false;
            }
        }
    }

    return true;
}

/* Of a page each, which take up BOUNDARY of addresses all the same. */
static bool many_small(uint32_t count)
{
    void **last = NULL;
    uint32_t taken = 0;

    while (taken < count) {
        void **piece = forever95_memory_take(SMALL);

        if (piece == NULL) {
            break;
        }
        *piece = last;
        last = piece;
        taken++;
    }
    while (last != NULL) {
        void **piece = last;

        last = *piece;
        forever95_memory_give(piece);
    }

    return taken == count;
}

static void take_all(void)
{
    static void *pieces[PIECES];
    uint32_t taken = 0;

    /* To the last page, so that what is asked for in vain fails at once. */
    for (uint32_t size = PIECE; size >= PAGE; size /= 2U) {
        while (taken < PIECES && (pieces[taken] = forever95_memory_take(size)) != NULL) {
            taken++;
        }
    }
    say("until there is no more", taken > 1U && taken < PIECES);
    say("however often it asks", asked_in_vain());

    /* More addresses than this gives back and than were too few for one more try. */
    forever95_memory_give(pieces[0]);
    say("and then again", many_small(2U * PIECE / BOUNDARY + 1U));
    for (uint32_t i = 1; i < taken; i++) {
        forever95_memory_give(pieces[i]);
    }
}

void init(void)
{
    microkit_dbg_puts("the machine has ");
    test_print_number((forever95_memory_of_machine() + MEBIBYTE - 1U) / MEBIBYTE);
    microkit_dbg_puts(" MB\n");

    uint8_t *small = forever95_memory_take(SMALL);
    uint8_t *large = forever95_memory_take(LARGE);

    say("a byte", usable(small, SMALL));
    say("a large piece", usable(large, LARGE));
    forever95_memory_give(small);
    forever95_memory_give(large);
    say("the same again", usable(forever95_memory_take(LARGE), LARGE));
    take_all();
    say("more than there can be", forever95_memory_take(0xFFFFFFFFU) == NULL);
}

void notified(microkit_channel ch)
{
    (void) ch;
}
