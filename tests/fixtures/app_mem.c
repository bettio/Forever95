/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The M11 program. It reserves, commits, dirties, decommits and releases its own
 * memory, checks what it sees at every step, and reports the verdict as its exit
 * status (ADR-029).
 *
 * Memory QEMU has never written is already zero, so a page read as zero on its
 * first commit proves nothing about the allocator. Every zero-fill claim below is
 * made about a page this program has itself filled with 0xA5 first.
 *
 * What it cannot check is that its own image is a region of its address space:
 * committing into it is refused either way. The kernel checks that one itself.
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) int __stdcall VirtualFree(void *lpAddress, unsigned long dwSize,
                                                unsigned long dwFreeType);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);

#define MEM_COMMIT 0x00001000
#define MEM_RESERVE 0x00002000
#define MEM_DECOMMIT 0x00004000
#define MEM_RELEASE 0x00008000
#define PAGE_NOACCESS 0x01
#define PAGE_READONLY 0x02
#define PAGE_READWRITE 0x04
#define PAGE_WRITECOPY 0x08
#define PAGE_EXECUTE_READWRITE 0x40
#define PAGE_GUARD 0x100

#define ERROR_NOT_ENOUGH_MEMORY 8
#define ERROR_INVALID_PARAMETER 87
#define ERROR_INVALID_ADDRESS 487

#define PAGE 0x1000UL
#define GRANULARITY 0x10000UL

/* Four pages, so a commit can be made in the middle of a reservation and a
 * decommit can leave committed pages on either side of it. */
#define RESERVATION (4 * PAGE)

/* More than the private arena holds, and still a size Win32 would accept. */
#define TOO_MUCH 0x7FFF0000UL

/* The base this fixture is linked at, where its own code is running. */
#define IMAGE_BASE 0x400000UL

#define DIRTY 0xA5

static unsigned long checks;

static int stack_balanced = 1;

static unsigned long before_call;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* The reservation every positive check works in, and its first base. */
static unsigned char *region;

static unsigned char *first_base;

/*
 * The last error has to be seen to change, or a refusal could pass on a code a
 * previous call left behind. Each refusal is preceded by a call documented to set
 * a different one.
 */
static void seed_error(unsigned long expected)
{
    void *ignored;

    if (expected == ERROR_NOT_ENOUGH_MEMORY) {
        CALL(ignored = GetStdHandle(0));
    } else {
        CALL(ignored = VirtualAlloc(0, TOO_MUCH, MEM_RESERVE, PAGE_READWRITE));
    }

    (void) ignored;
}

static int refused_with(unsigned long expected)
{
    unsigned long error;

    CALL(error = GetLastError());

    return error == expected;
}

static int check_reserve(void)
{
    CALL(region = (unsigned char *) VirtualAlloc(0, RESERVATION, MEM_RESERVE, PAGE_READWRITE));
    first_base = region;

    return region != 0 && ((unsigned long) region & (GRANULARITY - 1)) == 0;
}

/*
 * Committed in the middle, from an address that is not page aligned, so the
 * rounding is part of what is checked. Written and read back, because a
 * committed page the program cannot use is not committed.
 */
static int check_commit(void)
{
    unsigned char *page;

    CALL(page = (unsigned char *) VirtualAlloc(region + PAGE + 0x10, 0x20, MEM_COMMIT,
                                               PAGE_READWRITE));

    if (page != region + PAGE) {
        return 0;
    }

    app_fill(page, DIRTY, PAGE);

    return app_all_bytes_are(page, DIRTY, PAGE);
}

/* The page committed above is still committed and still dirty. Committing it
 * again must succeed and must not wipe it, both on its own and together with the
 * untouched page after it: the two are different paths through the allocator. */
static int check_recommit_keeps_data(void)
{
    unsigned char *page;

    CALL(page = (unsigned char *) VirtualAlloc(region + PAGE, PAGE, MEM_COMMIT, PAGE_READWRITE));

    if (page != region + PAGE || !app_all_bytes_are(region + PAGE, DIRTY, PAGE)) {
        return 0;
    }

    CALL(page = (unsigned char *) VirtualAlloc(region + PAGE, 2 * PAGE, MEM_COMMIT,
                                               PAGE_READWRITE));

    return page == region + PAGE && app_all_bytes_are(region + PAGE, DIRTY, PAGE) &&
           app_all_bytes_are(region + 2 * PAGE, 0, PAGE);
}

/* The dirty page goes back to reserved and comes back zeroed, while its
 * committed neighbour, dirtied too, keeps what was written to it. */
static int check_decommit(void)
{
    unsigned char *page;
    int freed;

    app_fill(region + 2 * PAGE, DIRTY, PAGE);

    CALL(freed = VirtualFree(region + PAGE, PAGE, MEM_DECOMMIT));
    CALL(page = (unsigned char *) VirtualAlloc(region + PAGE, PAGE, MEM_COMMIT, PAGE_READWRITE));

    return freed && page == region + PAGE && app_all_bytes_are(region + PAGE, 0, PAGE) &&
           app_all_bytes_are(region + 2 * PAGE, DIRTY, PAGE);
}

static int check_release_refusals(void)
{
    int freed;

    seed_error(ERROR_INVALID_PARAMETER);
    CALL(freed = VirtualFree(region, PAGE, MEM_RELEASE));

    if (freed || !refused_with(ERROR_INVALID_PARAMETER)) {
        return 0;
    }

    checks |= APP_MEM_RELEASE_NONZERO_SIZE;

    seed_error(ERROR_INVALID_ADDRESS);
    CALL(freed = VirtualFree(region + PAGE, 0, MEM_RELEASE));

    if (freed || !refused_with(ERROR_INVALID_ADDRESS)) {
        return 0;
    }

    checks |= APP_MEM_RELEASE_NOT_BASE;

    /* Neither refusal may have taken anything away. */
    return app_all_bytes_are(region + 2 * PAGE, DIRTY, PAGE);
}

static int check_commit_incompatible(void)
{
    void *result;

    /* Runs off the end of the reservation into memory nobody reserved. */
    seed_error(ERROR_INVALID_ADDRESS);
    CALL(result = VirtualAlloc(region + RESERVATION - PAGE, 2 * PAGE, MEM_COMMIT, PAGE_READWRITE));

    if (result != 0 || !refused_with(ERROR_INVALID_ADDRESS)) {
        return 0;
    }

    /* Reserving what is already reserved. */
    seed_error(ERROR_INVALID_ADDRESS);
    CALL(result = VirtualAlloc(region, PAGE, MEM_RESERVE, PAGE_READWRITE));

    if (result != 0 || !refused_with(ERROR_INVALID_ADDRESS)) {
        return 0;
    }

    /* Committing the program's own image, which is no reservation of its own. */
    seed_error(ERROR_INVALID_ADDRESS);
    CALL(result = VirtualAlloc((void *) IMAGE_BASE, PAGE, MEM_COMMIT, PAGE_READWRITE));

    return result == 0 && refused_with(ERROR_INVALID_ADDRESS);
}

static int accepted(unsigned long protection)
{
    unsigned char *page;
    int freed;

    CALL(page = (unsigned char *) VirtualAlloc(0, PAGE, MEM_RESERVE | MEM_COMMIT, protection));

    if (page == 0 || !app_all_bytes_are(page, 0, PAGE)) {
        return 0;
    }

    CALL(freed = VirtualFree(page, 0, MEM_RELEASE));

    return freed;
}

static int check_argument_refusals(void)
{
    void *result;

    seed_error(ERROR_INVALID_PARAMETER);
    CALL(result = VirtualAlloc(0, 0, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));

    if (result == 0 && refused_with(ERROR_INVALID_PARAMETER)) {
        checks |= APP_MEM_ZERO_SIZE;
    }

    /* No copy-on-write, and no guard pages (ADR-055). */
    seed_error(ERROR_INVALID_PARAMETER);
    CALL(result = VirtualAlloc(0, PAGE, MEM_RESERVE | MEM_COMMIT, PAGE_WRITECOPY));

    if (result != 0 || !refused_with(ERROR_INVALID_PARAMETER)) {
        return 0;
    }

    seed_error(ERROR_INVALID_PARAMETER);
    CALL(result = VirtualAlloc(0, PAGE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE | PAGE_GUARD));

    if (result != 0 || !refused_with(ERROR_INVALID_PARAMETER)) {
        return 0;
    }

    seed_error(ERROR_INVALID_PARAMETER);
    CALL(result = VirtualAlloc(0, PAGE, MEM_RESERVE | MEM_COMMIT, 0));

    if (result != 0 || !refused_with(ERROR_INVALID_PARAMETER)) {
        return 0;
    }

    /* What a 386 can only approximate is still accepted, and still zero. */
    if (!accepted(PAGE_READONLY) || !accepted(PAGE_EXECUTE_READWRITE)) {
        return 0;
    }

    checks |= APP_MEM_BAD_PROTECTION;

    seed_error(ERROR_NOT_ENOUGH_MEMORY);
    CALL(result = VirtualAlloc(0, TOO_MUCH, MEM_RESERVE, PAGE_READWRITE));

    return result == 0 && refused_with(ERROR_NOT_ENOUGH_MEMORY);
}

/*
 * The whole reservation is dirtied and released, then asked for again at the
 * address it had. Getting that address back is what says release really
 * returned the memory; finding it zero is what says a new commit is zeroed,
 * since every byte of it was 0xA5 a moment ago.
 */
static int check_release(void)
{
    int freed;

    CALL(region = (unsigned char *) VirtualAlloc(region, RESERVATION, MEM_COMMIT,
                                                 PAGE_READWRITE));

    if (region != first_base) {
        return 0;
    }

    app_fill(region, DIRTY, RESERVATION);

    CALL(freed = VirtualFree(region, 0, MEM_RELEASE));

    return freed;
}

static int check_realloc_after_release(void)
{
    CALL(region = (unsigned char *) VirtualAlloc(first_base, RESERVATION, MEM_RESERVE,
                                                 PAGE_READWRITE));

    return region == first_base;
}

static int check_zero_fill(void)
{
    unsigned char *page;

    CALL(page = (unsigned char *) VirtualAlloc(region, RESERVATION, MEM_COMMIT, PAGE_READWRITE));

    return page == first_base && app_all_bytes_are(page, 0, RESERVATION);
}

/*
 * Reserving with no access and committing read-write inside it is what Windows
 * 95 programs do. The reservation is usable once committed. A page committed
 * with no access is committed too, and touching it would fault, so it is only
 * allocated here (ADR-055).
 */
static int check_noaccess_reserve(void)
{
    unsigned char *reserved;
    unsigned char *page;
    int freed;

    CALL(reserved = (unsigned char *) VirtualAlloc(0, GRANULARITY, MEM_RESERVE, PAGE_NOACCESS));

    if (reserved == 0) {
        return 0;
    }

    CALL(page = (unsigned char *) VirtualAlloc(reserved, PAGE, MEM_COMMIT, PAGE_READWRITE));

    if (page != reserved) {
        return 0;
    }

    app_fill(page, DIRTY, PAGE);

    if (!app_all_bytes_are(page, DIRTY, PAGE)) {
        return 0;
    }

    CALL(page = (unsigned char *) VirtualAlloc(reserved + PAGE, PAGE, MEM_COMMIT, PAGE_NOACCESS));

    if (page != reserved + PAGE) {
        return 0;
    }

    CALL(freed = VirtualFree(reserved, 0, MEM_RELEASE));

    return freed;
}

/* OR of every byte, so a single byte left dirty shows in what is printed. */
/*
 * Many reservations held at once, then one more committed a page at a time
 * in alternating protections: more regions and runs of committed pages than
 * a program of thirty modules holds with its heaps (a game loading its second
 * level was refused its next page with 62 regions and 128 runs; Paint, with a
 * dozen modules, was once refused its stream's next page).
 */
#define MANY_RESERVATIONS 300
#define MANY_PAGES 600

static int check_many(void)
{
    void *held[MANY_RESERVATIONS];
    unsigned char *pages = 0;
    int all = 1;
    int count;

    for (count = 0; count < MANY_RESERVATIONS; count++) {
        CALL(held[count] = VirtualAlloc(0, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        if (held[count] == 0) {
            all = 0;
            break;
        }
    }
    if (all) {
        CALL(pages = VirtualAlloc(0, MANY_PAGES * 4096UL, MEM_RESERVE, PAGE_NOACCESS));
        all = pages != 0;
        for (int index = 0; all && index < MANY_PAGES; index++) {
            void *page;

            CALL(page = VirtualAlloc(pages + (unsigned long) index * 4096UL, 4096, MEM_COMMIT,
                                     index % 2 != 0 ? PAGE_READONLY : PAGE_READWRITE));
            all = page != 0;
        }
    }
    if (pages != 0) {
        VirtualFree(pages, 0, MEM_RELEASE);
    }
    for (int index = 0; index < count; index++) {
        VirtualFree(held[index], 0, MEM_RELEASE);
    }

    return all;
}

static unsigned long residue(const unsigned char *at, unsigned long count)
{
    unsigned long bits = 0;

    for (unsigned long index = 0; index < count; index++) {
        bits |= at[index];
    }

    return bits;
}

void mainCRTStartup(void)
{
    void *out;
    char text[9];

    CALL(out = GetStdHandle(STD_OUTPUT_HANDLE));

    if (check_reserve()) {
        checks |= APP_MEM_RESERVE;
    }

    /* Everything after this works inside the reservation, so without one there
     * is nothing to check and nothing to report as passed. */
    if (region != 0) {
        if (check_commit()) {
            checks |= APP_MEM_COMMIT;
        }

        if (check_recommit_keeps_data()) {
            checks |= APP_MEM_RECOMMIT_KEEPS_DATA;
        }

        if (check_decommit()) {
            checks |= APP_MEM_DECOMMIT;
        }

        check_release_refusals();

        if (check_commit_incompatible()) {
            checks |= APP_MEM_COMMIT_INCOMPATIBLE;
        }

        if (check_argument_refusals()) {
            checks |= APP_MEM_OUT_OF_MEMORY;
        }

        if (check_release()) {
            checks |= APP_MEM_RELEASE;

            if (check_realloc_after_release()) {
                checks |= APP_MEM_REALLOC_AFTER_RELEASE;

                if (check_zero_fill()) {
                    checks |= APP_MEM_ZERO_FILL;
                }
            }
        }
    }

    if (check_noaccess_reserve()) {
        checks |= APP_MEM_NOACCESS_RESERVE;
    }

    if (check_many()) {
        checks |= APP_MEM_MANY;
    }

    /*
     * Values rather than opinions, for the harness to assert: the low bits of
     * the first base, whether the reservation came back where it was, and what
     * is left of the 0xA5 that filled it. Each prints zero when it is right.
     */
    app_hex8((unsigned long) first_base & (GRANULARITY - 1), text);
    app_report(out, "ALIGN=", text);

    app_hex8((unsigned long) region ^ (unsigned long) first_base, text);
    app_report(out, "REALLOC=", text);

    app_hex8(region != 0 ? residue(region, RESERVATION) : 0xFFFFFFFFUL, text);
    app_report(out, "RESIDUE=", text);

    app_hex8((unsigned long) first_base, text);
    app_report(out, "BASE=", text);

    if (stack_balanced) {
        checks |= APP_MEM_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
