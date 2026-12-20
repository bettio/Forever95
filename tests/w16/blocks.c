/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A task's global heap holding many blocks at once, as an installer's first
 * minute takes them: seventy-five blocks of 4,000 bytes and fifteen of
 * 40,004, each locked, found zeroed and written, then read back; every other
 * block freed and taken again; then one block taken and freed 5,000 times.
 */
#include "kit.h"

#define SMALL_BLOCKS 75
#define LARGE_BLOCKS 15
#define BLOCKS (SMALL_BLOCKS + LARGE_BLOCKS)
#define SMALL_BYTES 4000L
#define LARGE_BYTES 40004L
/* More than all of the backend's reservations' slots, were a freed block's not taken again. */
#define CYCLES 5000

const char w16_name[] = "W16BLKS";

static HGLOBAL handles[BLOCKS];

static long bytes_of(int index)
{
    return index < SMALL_BLOCKS ? SMALL_BYTES : LARGE_BYTES;
}

int w16_main(void)
{
    int made = 0;
    int zeroed = 0;
    int kept = 0;
    int freed = 0;
    int again = 0;
    int cycles = 0;
    int index;

    for (index = 0; index < BLOCKS; index++) {
        BYTE FAR *bytes;

        handles[index] = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes_of(index));
        if (handles[index] == NULL) {
            continue;
        }
        made++;
        bytes = (BYTE FAR *) GlobalLock(handles[index]);
        if (bytes != NULL && bytes[0] == 0 && bytes[bytes_of(index) - 1] == 0) {
            zeroed++;
            bytes[0] = (BYTE) index;
            bytes[bytes_of(index) - 1] = (BYTE) ~index;
        }
        GlobalUnlock(handles[index]);
    }
    for (index = 0; index < BLOCKS; index++) {
        BYTE FAR *bytes = handles[index] != NULL ? (BYTE FAR *) GlobalLock(handles[index]) : NULL;

        if (bytes != NULL && bytes[0] == (BYTE) index &&
            bytes[bytes_of(index) - 1] == (BYTE) ~index) {
            kept++;
        }
        if (handles[index] != NULL) {
            GlobalUnlock(handles[index]);
        }
    }
    for (index = 0; index < BLOCKS; index += 2) {
        if (handles[index] != NULL && GlobalFree(handles[index]) == NULL) {
            freed++;
        }
        handles[index] = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes_of(index));
        if (handles[index] != NULL) {
            again++;
        }
    }
    for (index = 0; index < BLOCKS; index++) {
        if (handles[index] != NULL) {
            GlobalFree(handles[index]);
        }
    }
    for (index = 0; index < CYCLES; index++) {
        HGLOBAL handle = GlobalAlloc(GMEM_MOVEABLE, SMALL_BYTES);

        if (handle != NULL && GlobalFree(handle) == NULL) {
            cycles++;
        }
    }

    w16_line("blocks");
    w16_dec("made", made);
    w16_dec("zeroed", zeroed);
    w16_dec("kept", kept);
    w16_dec("freed", freed);
    w16_dec("again", again);
    w16_dec("cycles", cycles);
    w16_flush();
    return 43;
}
