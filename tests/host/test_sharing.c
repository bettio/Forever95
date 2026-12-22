/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * What the opens of one file allow each other (components/fat/sharing.c)
 * against what Windows 95 answered, read from Q55FILE's trace at run time:
 * every pair of accesses and sharings, and its locks in the order it made
 * them. Then the cases no trace holds.
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "forever95/fs_protocol.h"
#include "sharing.h"

#define STRINGIFY_INNER(x) #x
#define STRINGIFY(x) STRINGIFY_INNER(x)
#define SHARING_TEST_TRACE STRINGIFY(FOREVER95_W95T_RESULTS) "/Q55FILE.TXT"
#define SHARING_TEST_PREFIX "Q55FILE|"

#define LINE_SIZE 256U
#define LOCKS_COUNT 4U

typedef enum
{
    SharingTestLock,
    SharingTestUnlock,
    SharingTestUse,
    SharingTestClose
} sharing_test_kind_t;

typedef struct
{
    sharing_test_kind_t kind;
    /* Its line in the trace, up to the 1 or 0 it answered. */
    const char *line;
    uint32_t open;
    uint32_t offset;
    uint32_t length;
} SharingTestStep;

/*
 * Q55FILE.C's calls on lock.dat, its first open 0 and its second 1, but for
 * those KERNEL32 answers without a server: a range past 4 GB, a bad handle.
 */
static const SharingTestStep sharing_test_steps[] = {
    {SharingTestLock, "ans|f=lock_10_10|r=", 0, 10, 10},
    {SharingTestLock, "ans|f=lock_same|r=", 0, 10, 10},
    {SharingTestLock, "ans|f=lock_overlap|r=", 0, 15, 10},
    {SharingTestLock, "ans|f=lock2_inside|r=", 1, 12, 2},
    {SharingTestLock, "ans|f=lock2_next|r=", 1, 20, 5},
    {SharingTestUse, "read|f=h2_locked|ok=", 1, 12, 4},
    {SharingTestUse, "write|f=h2_locked|ok=", 1, 12, 2},
    {SharingTestUse, "read|f=h2_free|ok=", 1, 0, 4},
    {SharingTestUse, "read|f=h2_span|ok=", 1, 8, 4},
    {SharingTestUse, "read|f=h1_own|ok=", 0, 12, 4},
    {SharingTestUse, "read|f=h1_on_h2s|ok=", 0, 20, 4},
    {SharingTestUnlock, "ans|f=unlock_none|r=", 0, 40, 5},
    {SharingTestUnlock, "ans|f=unlock_part|r=", 0, 10, 5},
    {SharingTestUnlock, "ans|f=unlock_by_h2|r=", 1, 10, 10},
    {SharingTestUnlock, "ans|f=unlock|r=", 0, 10, 10},
    {SharingTestUnlock, "ans|f=unlock_again|r=", 0, 10, 10},
    {SharingTestUnlock, "ans|f=unlock2|r=", 1, 20, 5},
    {SharingTestLock, "ans|f=lock_past|r=", 0, 1000, 10},
    {SharingTestUnlock, "ans|f=unlock_past|r=", 0, 1000, 10},
    {SharingTestLock, "ans|f=lock_zero|r=", 0, 5, 0},
    {SharingTestUnlock, "ans|f=unlock_zero|r=", 0, 5, 0},
    {SharingTestLock, "ans|f=lock_kept|r=", 0, 30, 10},
    {SharingTestClose, NULL, 0, 0, 0},
    {SharingTestUse, "read|f=after_close|ok=", 1, 30, 4},
};

/* "r", "w" or "rw" as the protocol's bits, an access's or a sharing's; "0" as none. */
static uint32_t sharing_test_bits(const char *letters, uint32_t read, uint32_t write)
{
    return (strchr(letters, 'r') != NULL ? read : 0) | (strchr(letters, 'w') != NULL ? write : 0);
}

/*
 * A "share" line is one first open; its "got" has a letter for each second
 * open, 'o' for one had and 's' for one refused, the access outer (r, w, rw)
 * and the sharing inner (0, r, w, rw), then '/' and one that asks for no
 * access and shares everything.
 */
static void sharing_test_pairs(FILE *trace)
{
    static const char *const accesses[] = {"r", "w", "rw"};
    static const char *const shares[] = {"0", "r", "w", "rw"};
    char line[LINE_SIZE];
    uint32_t lines = 0;

    rewind(trace);
    while (fgets(line, sizeof(line), trace) != NULL) {
        char access[4];
        char share[4];
        char expected[16];
        char got[16];
        uint32_t length = 0;

        if (sscanf(line, SHARING_TEST_PREFIX "share|a=%3[rw]|s=%3[0rw]|ok=1|err=keep|got=%15[os/]|",
                   access, share, expected) != 3) {
            continue;
        }

        uint32_t first_access = sharing_test_bits(access, FS_ACCESS_READ, FS_ACCESS_WRITE);
        uint32_t first_share = sharing_test_bits(share, FS_SHARE_READ, FS_SHARE_WRITE);

        for (uint32_t i = 0; i < sizeof(accesses) / sizeof(accesses[0]); i++) {
            for (uint32_t j = 0; j < sizeof(shares) / sizeof(shares[0]); j++) {
                bool had =
                    sharing_allows(sharing_test_bits(accesses[i], FS_ACCESS_READ, FS_ACCESS_WRITE),
                                   sharing_test_bits(shares[j], FS_SHARE_READ, FS_SHARE_WRITE),
                                   first_access, first_share);

                got[length++] = had ? 'o' : 's';
            }
        }
        got[length++] = '/';
        got[length++] = sharing_allows(0, FS_SHARE_READ | FS_SHARE_WRITE, first_access, first_share)
                            ? 'o'
                            : 's';
        got[length] = '\0';
        host_expect_string(line, got, expected);
        lines++;
    }
    host_expect_u32("Q55FILE's first opens", lines, 12);
}

/* What a line of the trace answered, 1 or 0; 2 when the trace has no such line. */
static uint32_t sharing_test_answer(FILE *trace, const char *start)
{
    size_t prefix = strlen(SHARING_TEST_PREFIX);
    char line[LINE_SIZE];

    rewind(trace);
    while (fgets(line, sizeof(line), trace) != NULL) {
        if (strncmp(line, SHARING_TEST_PREFIX, prefix) == 0 &&
            strncmp(line + prefix, start, strlen(start)) == 0) {
            return (uint32_t) (line[prefix + strlen(start)] - '0');
        }
    }

    return 2;
}

static void sharing_test_locks(FILE *trace)
{
    SharingLock locks[LOCKS_COUNT] = {0};
    const SharingLocks table = {locks, LOCKS_COUNT};
    const int file = 0;
    const int opens[2] = {0, 0};

    for (uint32_t i = 0; i < sizeof(sharing_test_steps) / sizeof(sharing_test_steps[0]); i++) {
        const SharingTestStep *step = &sharing_test_steps[i];
        const int *open = &opens[step->open];
        bool done = false;

        switch (step->kind) {
        case SharingTestLock:
            done = sharing_lock(&table, open, &file, step->offset, step->length);
            break;
        case SharingTestUnlock:
            done = sharing_unlock(&table, open, step->offset, step->length);
            break;
        case SharingTestUse:
            done = !sharing_locked_by_other(&table, open, &file, step->offset, step->length);
            break;
        case SharingTestClose:
        default:
            sharing_unlock_all(&table, open);
            continue;
        }
        host_expect_u32(step->line, done ? 1U : 0U, sharing_test_answer(trace, step->line));
    }
}

/* Two files' locks beside each other, a range at 32 bits' end, and a full table. */
static void sharing_test_edges(void)
{
    SharingLock locks[LOCKS_COUNT] = {0};
    const SharingLocks table = {locks, LOCKS_COUNT};
    const int files[2] = {0, 0};
    const int opens[3] = {0, 0, 0};

    host_expect("a lock", sharing_lock(&table, &opens[0], &files[0], 0, 10));
    host_expect("the same range of another file",
                sharing_lock(&table, &opens[2], &files[1], 0, 10));
    host_expect("locks nothing of the first for its own open",
                !sharing_locked_by_other(&table, &opens[0], &files[0], 0, 10));
    host_expect("its last byte is locked",
                sharing_locked_by_other(&table, &opens[1], &files[0], 9, 1));
    host_expect("the next is not", !sharing_locked_by_other(&table, &opens[1], &files[0], 10, 1));
    host_expect("a read of nothing meets no lock",
                !sharing_locked_by_other(&table, &opens[1], &files[0], 5, 0));
    host_expect("a range as long, elsewhere, is not the one locked",
                !sharing_unlock(&table, &opens[0], 3, 10));

    host_expect("a lock of nothing", sharing_lock(&table, &opens[0], &files[0], 50, 0));
    host_expect("keeps nobody out", !sharing_locked_by_other(&table, &opens[1], &files[0], 45, 10));
    host_expect("and is undone as it was made", sharing_unlock(&table, &opens[0], 50, 0));

    host_expect("a range up to the last byte 32 bits name",
                sharing_lock(&table, &opens[0], &files[0], 0xFFFFFFF0U, 0x10));
    host_expect("that byte is locked",
                sharing_locked_by_other(&table, &opens[1], &files[0], 0xFFFFFFFFU, 1));
    host_expect("the one before the range is not",
                !sharing_locked_by_other(&table, &opens[1], &files[0], 0xFFFFFFEFU, 1));

    host_expect("the last place", sharing_lock(&table, &opens[1], &files[0], 100, 1));
    host_expect("a full table refuses", !sharing_lock(&table, &opens[1], &files[0], 200, 1));
    sharing_unlock_all(&table, &opens[0]);
    host_expect("a close leaves another open's lock",
                sharing_locked_by_other(&table, &opens[0], &files[0], 100, 1));
    host_expect("and another file's", sharing_locked_by_other(&table, &opens[0], &files[1], 0, 1));
    host_expect("its own bytes are free",
                !sharing_locked_by_other(&table, &opens[1], &files[0], 0, 10));
    host_expect("and its places are taken again",
                sharing_lock(&table, &opens[1], &files[0], 200, 1));

    host_expect("an open of no access counts as a reader",
                !sharing_allows(FS_ACCESS_READ, FS_SHARE_READ | FS_SHARE_WRITE, 0, 0));
}

void test_sharing(void)
{
    FILE *trace = fopen(SHARING_TEST_TRACE, "rb");

    host_expect("Q55FILE's trace", trace != NULL);
    if (trace != NULL) {
        sharing_test_pairs(trace);
        sharing_test_locks(trace);
        fclose(trace);
    }
    sharing_test_edges();
}
