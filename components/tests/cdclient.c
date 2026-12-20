/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of the ATAPI component's block calls (ADR-465): the disc's size
 * and its blocks' size, its first volume descriptor (ISO 9660's CD001 and
 * the volume's label), the window's whole, and the requests refused: none,
 * too many, past the end, an unknown label, and the writes of a read-only
 * drive. With no disc, or no drive, each says so. On a disc labelled
 * CHANGE1 the test changes the disc while the client reads: the client says
 * it waits, reads until the drive tells of the change, reads twice more
 * before asking BLOCK_INFO, and then reads the new disc's label.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/block.h"
#include "microkit.h"
#include "test_print.h"

#define ATAPI 0
#define CD_BLOCK_SIZE 2048U
#define CD_WINDOW_BLOCKS (BLOCK_WINDOW_SIZE / CD_BLOCK_SIZE)
/* ISO 9660's first volume descriptor, and where its label is. */
#define VOLUME_DESCRIPTOR 16U
#define LABEL_AT 40U
#define LABEL_LENGTH 32U
/* How many reads the client makes at most while it waits for another disc. */
#define CHANGE_READS 200000U

uintptr_t block_window;

static uint8_t *window(void)
{
    return (uint8_t *) block_window;
}

static uint32_t call(uint32_t label, uint32_t first, uint32_t count)
{
    microkit_mr_set(0, first);
    microkit_mr_set(1, count);

    return (uint32_t) microkit_msginfo_get_label(
        microkit_ppcall(ATAPI, microkit_msginfo_new(label, 2)));
}

static void say(const char *what, uint32_t value)
{
    microkit_dbg_puts(what);
    test_print_number(value);
    microkit_dbg_puts("\n");
}

/* The label of the descriptor in the window, its trailing blanks taken off. */
static void say_label(const char *what)
{
    char label[LABEL_LENGTH + 1U];
    uint32_t length = 0;

    for (uint32_t i = 0; i < LABEL_LENGTH; i++) {
        label[i] = (char) window()[LABEL_AT + i];
        if (label[i] != ' ') {
            length = i + 1U;
        }
    }
    label[length] = '\0';
    microkit_dbg_puts(what);
    microkit_dbg_puts(label);
    microkit_dbg_puts("\n");
}

static bool labelled(const char *want)
{
    uint32_t i = 0;

    for (; want[i] != '\0'; i++) {
        if (window()[LABEL_AT + i] != (uint8_t) want[i]) {
            return false;
        }
    }

    return window()[LABEL_AT + i] == ' ';
}

static void wait_for_another_disc(void)
{
    uint32_t answer = BLOCK_OK;

    microkit_dbg_puts("waiting for another disc\n");
    for (uint32_t i = 0; i < CHANGE_READS && answer == BLOCK_OK; i++) {
        answer = call(BLOCK_READ, VOLUME_DESCRIPTOR, 1);
    }
    say("changed ", answer);
    say("read before asking ", call(BLOCK_READ, VOLUME_DESCRIPTOR, 1));
    /*
     * QEMU's drive answers the first two commands after a change itself, not
     * ready and then a unit attention: only a third read is answered by the
     * driver's own promise, CHANGED until BLOCK_INFO is asked (ADR-465).
     */
    say("still changed ", call(BLOCK_READ, VOLUME_DESCRIPTOR, 1));
    say("info again ", call(BLOCK_INFO, 0, 0));
    say("read again ", call(BLOCK_READ, VOLUME_DESCRIPTOR, 1));
    say_label("new label ");
}

void init(void)
{
    uint32_t answer = call(BLOCK_INFO, 0, 0);
    uint32_t blocks = (uint32_t) microkit_mr_get(0);

    say("info ", answer);
    say("block size ", (uint32_t) microkit_mr_get(1));
    if (answer != BLOCK_OK) {
        say("read with no disc ", call(BLOCK_READ, VOLUME_DESCRIPTOR, 1));
        say("write with no disc ", call(BLOCK_WRITE, 0, 1));
        return;
    }
    say("blocks ", blocks);
    say("read the volume ", call(BLOCK_READ, VOLUME_DESCRIPTOR, 1));
    say("standard ", window()[1] == 'C' && window()[2] == 'D' && window()[3] == '0' &&
                         window()[4] == '0' && window()[5] == '1');
    say_label("label ");
    if (labelled("CHANGE1")) {
        wait_for_another_disc();
        return;
    }
    say("whole window ", call(BLOCK_READ, 0, CD_WINDOW_BLOCKS));
    say("none ", call(BLOCK_READ, 0, 0));
    say("too many ", call(BLOCK_READ, 0, CD_WINDOW_BLOCKS + 1U));
    say("past the end ", call(BLOCK_READ, blocks - 1U, 2));
    say("write ", call(BLOCK_WRITE, 0, 1));
    say("sync ", call(BLOCK_SYNC, 0, 0));
    say("unknown ", call(99, 0, 1));
}

void notified(microkit_channel ch)
{
    (void) ch;
}
