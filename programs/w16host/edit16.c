/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * An edit box of several lines keeps its text in a block of the program's own
 * local heap, and a 16-bit program may ask for that block or give another
 * (run.w16_edithand). USER32's keeps it elsewhere, so the block is made when
 * it is asked for, with the text as it is then. What a program writes into it
 * reaches the box once it gives the block back with EM_SETHANDLE; in Windows
 * 95 the two are one (PROVISIONAL: no program at hand writes otherwise). A box
 * of one line has none.
 */

#include "w16_handlers.h"
#include "w16_local.h"
#include "w16_win32.h"

#define ES_MULTILINE 0x0004L
#define EM_SETHANDLE 0x00BCU
#define EM_GETHANDLE 0x00BDU

struct W16EditText
{
    HWND hwnd;
    uint16_t block;
    W16EditText *next;
};

static uint16_t data_of(const W16Host *host)
{
    return (uint16_t) (host->task.hinstance + 1U);
}

void w16_edit_sweep(W16Host *host)
{
    W16EditText **at = &host->edit_texts;

    while (*at != NULL) {
        W16EditText *kept = *at;

        if (IsWindow(kept->hwnd)) {
            at = &kept->next;
            continue;
        }
        *at = kept->next;
        (void) w16_local_free(host->vm, data_of(host), kept->block);
        (void) HeapFree(GetProcessHeap(), 0, kept);
    }
}

/* What is kept for @p hwnd, made when it is new. */
static W16EditText *kept_for(W16Host *host, HWND hwnd)
{
    W16EditText *made;

    w16_edit_sweep(host);
    for (W16EditText *kept = host->edit_texts; kept != NULL; kept = kept->next) {
        if (kept->hwnd == hwnd) {
            return kept;
        }
    }
    made = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*made));
    if (made != NULL) {
        made->hwnd = hwnd;
        made->next = host->edit_texts;
        host->edit_texts = made;
    }

    return made;
}

/* The block with the box's text as it is; 0 when the local heap has no room. */
static uint16_t text_block(W16Host *host, HWND hwnd)
{
    W16EditText *kept = kept_for(host, hwnd);
    uint32_t size = (uint32_t) GetWindowTextLengthA(hwnd) + 1U;
    uint16_t data = data_of(host);
    uint16_t block;
    char *text;

    if (kept == NULL || size > 0xFFFFU) {
        return 0;
    }
    block =
        kept->block != 0
            ? w16_local_realloc(host->global, data, kept->block, (uint16_t) size, W16_LMEM_MOVEABLE)
            : w16_local_alloc(host->global, data, W16_LMEM_MOVEABLE, (uint16_t) size);
    if (block == 0) {
        return 0;
    }
    kept->block = block;
    text = cpu_host_at(host->vm, data, w16_local_lock(host->vm, data, block), size, true);
    (void) w16_local_unlock(host->vm, data, block);
    if (text != NULL) {
        (void) GetWindowTextA(hwnd, text, (int) size);
    }

    return block;
}

static void take_block(W16Host *host, HWND hwnd, uint16_t block)
{
    W16EditText *kept = kept_for(host, hwnd);
    uint16_t data = data_of(host);
    uint32_t length = 0;
    const char *text =
        cpu_string_at(host->vm, data, w16_local_lock(host->vm, data, block), &length);

    (void) w16_local_unlock(host->vm, data, block);
    if (kept == NULL || text == NULL) {
        return;
    }
    kept->block = block;
    (void) SetWindowTextA(hwnd, text);
}

bool w16_edit_handle(W16Host *host, HWND hwnd, uint32_t message, uint32_t wparam, uint32_t *answer)
{
    if (message != EM_GETHANDLE && message != EM_SETHANDLE) {
        return false;
    }
    *answer = 0;
    if ((GetWindowLongA(hwnd, GWL_STYLE) & ES_MULTILINE) == 0) {
        return true;
    }
    if (message == EM_GETHANDLE) {
        *answer = text_block(host, hwnd);
    } else {
        take_block(host, hwnd, (uint16_t) wparam);
    }

    return true;
}
