/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "handles.h"

/* Distinct addresses to be dispatched to; their contents are never read. */
static int input_object;
static int output_object;
static int spare_object;

static void test_issued_values(void)
{
    Win32HandleTable table;

    win32_handle_table_init(&table);

    uint32_t input = win32_handle_insert(&table, Win32HandleCharInput, &input_object);
    uint32_t output = win32_handle_insert(&table, Win32HandleCharOutput, &output_object);
    uint32_t spare = win32_handle_insert(&table, Win32HandleCharOutput, &spare_object);

    host_expect("handles are distinct", input != output && output != spare && input != spare);

    /* The prohibition is the point of ADR-012, so it is checked on the values
     * themselves rather than trusted to the encoding that produced them. */
    uint32_t issued[] = {input, output, spare};

    for (size_t i = 0; i < sizeof(issued) / sizeof(issued[0]); i++) {
        host_expect("handle is not a file descriptor",
                    issued[i] != 0 && issued[i] != 1 && issued[i] != 2);
        host_expect("handle is not INVALID_HANDLE_VALUE", issued[i] != 0xFFFFFFFFU);
    }
}

static void test_lookup_resolves(void)
{
    Win32HandleTable table;

    win32_handle_table_init(&table);

    uint32_t input = win32_handle_insert(&table, Win32HandleCharInput, &input_object);
    uint32_t output = win32_handle_insert(&table, Win32HandleCharOutput, &output_object);

    const Win32HandleEntry *entry = win32_handle_lookup(&table, input);

    host_expect("input resolves", entry != NULL);
    if (entry != NULL) {
        host_expect("input type", entry->type == Win32HandleCharInput);
        host_expect("input object", entry->object == &input_object);
    }

    entry = win32_handle_lookup(&table, output);

    host_expect("output resolves", entry != NULL);
    if (entry != NULL) {
        host_expect("output type", entry->type == Win32HandleCharOutput);
        host_expect("output object", entry->object == &output_object);
    }
}

static void test_lookup_rejects(void)
{
    Win32HandleTable table;

    win32_handle_table_init(&table);

    uint32_t output = win32_handle_insert(&table, Win32HandleCharOutput, &output_object);

    host_expect("rejects zero", win32_handle_lookup(&table, 0) == NULL);
    host_expect("rejects one", win32_handle_lookup(&table, 1) == NULL);
    host_expect("rejects two", win32_handle_lookup(&table, 2) == NULL);
    host_expect("rejects INVALID_HANDLE_VALUE", win32_handle_lookup(&table, 0xFFFFFFFFU) == NULL);
    host_expect("rejects below the base",
                win32_handle_lookup(&table, WIN32_HANDLE_BASE - WIN32_HANDLE_STRIDE) == NULL);
    host_expect("rejects unaligned", win32_handle_lookup(&table, output + 1) == NULL);
    host_expect("rejects past the live entries",
                win32_handle_lookup(&table, output + WIN32_HANDLE_STRIDE) == NULL);
    host_expect("rejects past capacity",
                win32_handle_lookup(&table, WIN32_HANDLE_BASE + WIN32_HANDLE_CAPACITY *
                                                                    WIN32_HANDLE_STRIDE) == NULL);
}

static void test_exhaustion(void)
{
    Win32HandleTable table;
    uint32_t first;

    win32_handle_table_init(&table);

    first = win32_handle_insert(&table, Win32HandleCharOutput, &output_object);

    for (size_t i = 1; i < WIN32_HANDLE_CAPACITY; i++) {
        win32_handle_insert(&table, Win32HandleCharOutput, &spare_object);
    }

    host_expect("full table issues nothing",
                win32_handle_insert(&table, Win32HandleCharOutput, &spare_object) ==
                    WIN32_HANDLE_NONE);

    /* A failed insert must not have disturbed what was already there, which is
     * the part a table that overwrote its last slot would still pass without. */
    const Win32HandleEntry *entry = win32_handle_lookup(&table, first);

    host_expect("first entry survives a failed insert",
                entry != NULL && entry->object == &output_object);
}

static void test_reinit_invalidates(void)
{
    Win32HandleTable table;

    win32_handle_table_init(&table);

    uint32_t output = win32_handle_insert(&table, Win32HandleCharOutput, &output_object);

    win32_handle_table_init(&table);

    host_expect("reinit invalidates", win32_handle_lookup(&table, output) == NULL);
}

void test_handles(void)
{
    test_issued_values();
    test_lookup_resolves();
    test_lookup_rejects();
    test_exhaustion();
    test_reinit_invalidates();
}
