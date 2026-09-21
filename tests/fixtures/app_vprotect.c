/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG11 program for VirtualProtect and VirtualQuery. It changes the
 * protection of its own pages, asks what they are, checks every answer and
 * reports the verdict as its exit status (ADR-029).
 *
 * It runs at ring 0, where an 80386 lets a read-only page be written anyway, so
 * it never tries: what it can see is what the calls say and what its pages
 * still hold. The page tables are the kernel's to read, after the program has
 * exited, from three pages it leaves behind for exactly that.
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    void *BaseAddress;
    void *AllocationBase;
    unsigned long AllocationProtect;
    unsigned long RegionSize;
    unsigned long State;
    unsigned long Protect;
    unsigned long Type;
} MEMORY_BASIC_INFORMATION;

__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) int __stdcall VirtualFree(void *lpAddress, unsigned long dwSize,
                                                unsigned long dwFreeType);
__declspec(dllimport) int __stdcall VirtualProtect(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flNewProtect,
                                                   unsigned long *lpflOldProtect);
__declspec(dllimport) unsigned long __stdcall VirtualQuery(const void *lpAddress,
                                                           MEMORY_BASIC_INFORMATION *lpBuffer,
                                                           unsigned long dwLength);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);

#define MEM_COMMIT 0x00001000
#define MEM_RESERVE 0x00002000
#define MEM_RELEASE 0x00008000
#define MEM_FREE 0x00010000
#define MEM_PRIVATE 0x00020000
#define MEM_IMAGE 0x01000000
#define PAGE_NOACCESS 0x01
#define PAGE_READONLY 0x02
#define PAGE_READWRITE 0x04
#define PAGE_WRITECOPY 0x08

#define ERROR_BAD_LENGTH 24
#define ERROR_INVALID_PARAMETER 87
#define ERROR_INVALID_ADDRESS 487

#define PAGE 0x1000UL
#define GRANULARITY 0x10000UL

/* The base this fixture is linked at. */
#define IMAGE_BASE 0x400000UL

/* The private arena's end, where VirtualQuery stops answering. */
#define ARENA_LIMIT 0x80000000UL

/* A value no call sets, so a check cannot pass on what was there already. */
#define SENTINEL 0x5A5A5A5AUL

static unsigned long checks;

static int stack_balanced = 1;

static unsigned long before_call;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* Written by the program, so it lives in a writable section. */
static unsigned long written_data = 1;

/* Three committed read-write pages every check below works in. */
static unsigned long *pages;

static int succeeded(int result, unsigned long old, unsigned long expected_old)
{
    return result != 0 && old == expected_old;
}

static int refused(int result, unsigned long old, unsigned long expected_error)
{
    unsigned long error;

    CALL(error = GetLastError());

    return result == 0 && old == SENTINEL && error == expected_error;
}

static int query(const void *address, MEMORY_BASIC_INFORMATION *info)
{
    unsigned long returned;

    app_fill(info, 0xEE, sizeof(*info));
    CALL(returned = VirtualQuery(address, info, sizeof(*info)));

    return returned == sizeof(*info);
}

static int check_readonly(void)
{
    unsigned long old = SENTINEL;
    int result;

    pages[0] = APP_VPROT_PATTERN;
    CALL(result = VirtualProtect(pages, PAGE, PAGE_READONLY, &old));

    return succeeded(result, old, PAGE_READWRITE) && pages[0] == APP_VPROT_PATTERN;
}

static int check_restore(void)
{
    unsigned long old = SENTINEL;
    int result;

    CALL(result = VirtualProtect(pages, PAGE, PAGE_READWRITE, &old));

    if (!succeeded(result, old, PAGE_READONLY)) {
        return 0;
    }

    pages[0] = ~APP_VPROT_PATTERN;

    return pages[0] == ~APP_VPROT_PATTERN;
}

/* What was in the page is still there once it can be read again. */
static int check_noaccess_keeps(void)
{
    unsigned long *page = pages + PAGE / sizeof(*pages);
    unsigned long old = SENTINEL;
    int result;

    page[0] = APP_VPROT_PATTERN;
    page[PAGE / sizeof(*page) - 1] = ~APP_VPROT_PATTERN;

    CALL(result = VirtualProtect(page, PAGE, PAGE_NOACCESS, &old));

    if (!succeeded(result, old, PAGE_READWRITE)) {
        return 0;
    }

    old = SENTINEL;
    CALL(result = VirtualProtect(page, PAGE, PAGE_READWRITE, &old));

    return succeeded(result, old, PAGE_NOACCESS) && page[0] == APP_VPROT_PATTERN &&
           page[PAGE / sizeof(*page) - 1] == ~APP_VPROT_PATTERN;
}

static int check_protect_refusals(void)
{
    unsigned char *reserved;
    unsigned long old;
    int result;
    int all = 1;

    CALL(reserved = (unsigned char *) VirtualAlloc(0, GRANULARITY, MEM_RESERVE, PAGE_READWRITE));

    if (reserved == 0) {
        return 0;
    }

    old = SENTINEL;
    CALL(result = VirtualProtect(reserved, PAGE, PAGE_READONLY, &old));
    all = all && refused(result, old, ERROR_INVALID_ADDRESS);

    /* The last committed page and the first one past it. */
    old = SENTINEL;
    CALL(result = VirtualProtect(pages + 2 * PAGE / sizeof(*pages), 2 * PAGE, PAGE_READONLY,
                                 &old));
    all = all && refused(result, old, ERROR_INVALID_ADDRESS);

    old = SENTINEL;
    CALL(result = VirtualProtect((void *) (ARENA_LIMIT - GRANULARITY), PAGE, PAGE_READONLY,
                                 &old));
    all = all && refused(result, old, ERROR_INVALID_ADDRESS);

    old = SENTINEL;
    CALL(result = VirtualProtect(pages, PAGE, PAGE_WRITECOPY, &old));
    all = all && refused(result, old, ERROR_INVALID_PARAMETER);

    old = SENTINEL;
    CALL(result = VirtualProtect(pages, 0, PAGE_READONLY, &old));
    all = all && refused(result, old, ERROR_INVALID_PARAMETER);

    old = SENTINEL;
    CALL(result = VirtualProtect(pages, PAGE, PAGE_READONLY, 0));
    all = all && refused(result, SENTINEL, ERROR_INVALID_PARAMETER);

    /* None of those may have changed the page they named. */
    MEMORY_BASIC_INFORMATION info;
    all = all && query(pages, &info) && info.Protect == PAGE_READWRITE;

    CALL(result = VirtualFree(reserved, 0, MEM_RELEASE));

    return all && result != 0;
}

static int check_query_committed(void)
{
    MEMORY_BASIC_INFORMATION info;

    return query(pages, &info) && info.BaseAddress == pages && info.AllocationBase == pages &&
           info.AllocationProtect == PAGE_READWRITE && info.RegionSize == 3 * PAGE &&
           info.State == MEM_COMMIT && info.Protect == PAGE_READWRITE && info.Type == MEM_PRIVATE;
}

/* A protection change in the middle splits the run in three. */
static int check_query_split(void)
{
    unsigned char *middle = (unsigned char *) pages + PAGE;
    MEMORY_BASIC_INFORMATION info;
    unsigned long old;
    int result;
    int split;

    CALL(result = VirtualProtect(middle, PAGE, PAGE_READONLY, &old));

    split = result != 0 && query(pages, &info) && info.RegionSize == PAGE &&
            info.Protect == PAGE_READWRITE && query(middle + 0x123, &info) &&
            info.BaseAddress == middle && info.RegionSize == PAGE &&
            info.Protect == PAGE_READONLY && info.AllocationBase == pages &&
            query(middle + PAGE, &info) && info.RegionSize == PAGE &&
            info.Protect == PAGE_READWRITE;

    CALL(result = VirtualProtect(middle, PAGE, PAGE_READWRITE, &old));

    return split && result != 0 && query(pages, &info) && info.RegionSize == 3 * PAGE;
}

/*
 * Reserved with no access and one page committed: the rest is reserved, has no
 * protection of its own, and still names the reservation's.
 */
static int check_query_reserved(unsigned char **released_out)
{
    unsigned char *region;
    unsigned char *page;
    MEMORY_BASIC_INFORMATION info;

    CALL(region = (unsigned char *) VirtualAlloc(0, GRANULARITY, MEM_RESERVE, PAGE_NOACCESS));
    CALL(page = (unsigned char *) VirtualAlloc(region, PAGE, MEM_COMMIT, PAGE_READWRITE));

    *released_out = region;

    return region != 0 && page == region && query(region + PAGE, &info) &&
           info.BaseAddress == region + PAGE && info.AllocationBase == region &&
           info.AllocationProtect == PAGE_NOACCESS && info.RegionSize == GRANULARITY - PAGE &&
           info.State == MEM_RESERVE && info.Protect == 0 && info.Type == MEM_PRIVATE;
}

static int check_query_free(unsigned char *region)
{
    MEMORY_BASIC_INFORMATION info;
    int freed;

    CALL(freed = VirtualFree(region, 0, MEM_RELEASE));

    return freed && query(region, &info) && info.BaseAddress == region &&
           info.AllocationBase == 0 && info.AllocationProtect == 0 && info.State == MEM_FREE &&
           info.Protect == 0 && info.Type == 0 && info.RegionSize >= GRANULARITY;
}

/* The headers are read-only and written data is not, and both are the image's. */
static int check_query_image(unsigned long *image_protect)
{
    MEMORY_BASIC_INFORMATION info;
    int headers;

    headers = query((void *) IMAGE_BASE, &info) && info.BaseAddress == (void *) IMAGE_BASE &&
              info.AllocationBase == (void *) IMAGE_BASE && info.State == MEM_COMMIT &&
              info.Type == MEM_IMAGE;
    *image_protect = info.Protect;

    return headers && info.Protect == PAGE_READONLY && query(&written_data, &info) &&
           info.AllocationBase == (void *) IMAGE_BASE && info.Protect == PAGE_READWRITE &&
           info.Type == MEM_IMAGE;
}

/* Committed, not present: only the region map can say so (ADR-055). */
static int check_query_noaccess(unsigned long *state)
{
    unsigned char *page;
    MEMORY_BASIC_INFORMATION info;
    int freed;
    int noaccess;

    CALL(page = (unsigned char *) VirtualAlloc(0, PAGE, MEM_RESERVE | MEM_COMMIT, PAGE_NOACCESS));

    noaccess = page != 0 && query(page, &info) && info.State == MEM_COMMIT &&
               info.Protect == PAGE_NOACCESS && info.AllocationProtect == PAGE_NOACCESS;
    *state = info.State;

    CALL(freed = VirtualFree(page, 0, MEM_RELEASE));

    return noaccess && freed;
}

static int check_query_refusals(void)
{
    MEMORY_BASIC_INFORMATION info[2];
    unsigned long returned;
    unsigned long error;
    int all;

    app_fill(info, 0xEE, sizeof(info));
    CALL(returned = VirtualQuery(pages, &info[0], sizeof(info[0]) - 1));
    CALL(error = GetLastError());
    all = returned == 0 && error == ERROR_BAD_LENGTH && app_all_bytes_are(info, 0xEE, sizeof(info));

    CALL(returned = VirtualQuery((void *) ARENA_LIMIT, &info[0], sizeof(info[0])));
    CALL(error = GetLastError());
    all = all && returned == 0 && error == ERROR_INVALID_PARAMETER;

    CALL(returned = VirtualQuery((void *) PAGE, &info[0], sizeof(info[0])));
    CALL(error = GetLastError());
    all = all && returned == 0 && error == ERROR_INVALID_PARAMETER;

    /* A larger buffer is fine, and nothing past the structure is written. */
    app_fill(info, 0xEE, sizeof(info));
    CALL(returned = VirtualQuery(pages, &info[0], sizeof(info)));

    return all && returned == sizeof(info[0]) && app_all_bytes_are(&info[1], 0xEE, sizeof(info[1]));
}

/*
 * The pages the kernel reads after exit: read-only, no access with the pattern
 * in it, and read-write. They are never freed.
 */
static int leave_pages_behind(void)
{
    unsigned long *left;
    unsigned long old;
    int result;

    CALL(left = (unsigned long *) VirtualAlloc((void *) APP_VPROT_LEFT_BEHIND, 3 * PAGE,
                                               MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));

    if (left != (unsigned long *) APP_VPROT_LEFT_BEHIND) {
        return 0;
    }

    left[PAGE / sizeof(*left)] = APP_VPROT_PATTERN;

    CALL(result = VirtualProtect(left, PAGE, PAGE_READONLY, &old));

    if (result == 0) {
        return 0;
    }

    CALL(result = VirtualProtect(left + PAGE / sizeof(*left), PAGE, PAGE_NOACCESS, &old));

    return result != 0;
}

void mainCRTStartup(void)
{
    void *out;
    char text[9];
    unsigned char *released = 0;
    unsigned long image_protect = 0;
    unsigned long noaccess_state = 0;
    unsigned long error;

    CALL(out = GetStdHandle(STD_OUTPUT_HANDLE));
    CALL(pages = (unsigned long *) VirtualAlloc(0, 3 * PAGE, MEM_RESERVE | MEM_COMMIT,
                                                PAGE_READWRITE));

    if (pages != 0) {
        if (check_query_committed()) {
            checks |= APP_VQ_COMMITTED;
        }

        if (check_readonly()) {
            checks |= APP_VPROT_READONLY;

            if (check_restore()) {
                checks |= APP_VPROT_RESTORE;
            }
        }

        if (check_noaccess_keeps()) {
            checks |= APP_VPROT_NOACCESS_KEEPS;
        }

        if (check_protect_refusals()) {
            checks |= APP_VPROT_REFUSALS;
        }

        if (check_query_split()) {
            checks |= APP_VQ_SPLIT;
        }

        if (check_query_refusals()) {
            checks |= APP_VQ_REFUSALS;
        }
    }

    if (check_query_reserved(&released)) {
        checks |= APP_VQ_RESERVED;
    }

    if (released != 0 && check_query_free(released)) {
        checks |= APP_VQ_FREE;
    }

    if (check_query_image(&image_protect)) {
        checks |= APP_VQ_IMAGE;
    }

    if (check_query_noaccess(&noaccess_state)) {
        checks |= APP_VQ_NOACCESS;
    }

    /* Everything above that succeeded has left the error from the refusals alone. */
    CALL(error = GetLastError());

    if (error == ERROR_INVALID_PARAMETER) {
        checks |= APP_VPROT_LAST_ERROR;
    }

    if (!leave_pages_behind()) {
        checks = 0;
    }

    app_hex8(image_protect, text);
    app_report(out, "IMAGE_PROTECT=", text);

    app_hex8(noaccess_state, text);
    app_report(out, "NOACCESS_STATE=", text);

    if (stack_balanced) {
        checks |= APP_VPROT_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
