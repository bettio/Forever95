/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "dde.h"
#include "frames.h"
#include "global_memory.h"
#include "gui_dde.h"
#include "phys.h"
#include "process.h"
#include "user32_internal.h"
#include "user_access.h"

/*
 * DDE between processes (ADR-208's amendment). A GMEM_DDESHARE block is an
 * ordinary block of its process's Global memory, which another process
 * cannot read (Q93SHR), so a message posted to another process's window
 * carries its block's bytes: kept here at the post, the lParam a mark of
 * them, and made into a block of the receiver's Global memory when its
 * thread takes the message. A block is as large as its bytes: what holds
 * them meanwhile is taken at the post and given back at the take, or when
 * the receiver ends without taking the message.
 *
 * Each side so has a block where Windows 95 has one that both see, and each
 * frees its own. The receiver does as the protocol has it. The sender's of
 * data that nobody acknowledges is freed at the post, and DDEML frees its
 * own at the acknowledgement. The acknowledgement of an execute names its
 * block: it goes back naming the one the copy was made from, and the copy
 * goes, as the protocol leaves the receiver nothing to do with it by then.
 */

static PhysAllocator *memory;

void user32_dde_carry_boot(PhysAllocator *allocator)
{
    memory = allocator;
}

void user32_dde_carry_gone(GuiDdeCarry *carry)
{
    size_t none = 0;

    if (carry->bytes != NULL) {
        (void) frame_table_room(carry->bytes, carry->room, 0, &none, memory);
        carry->bytes = NULL;
    }
}

static void drop_carry(GuiDdeCarry *carry)
{
    user32_dde_carry_gone(carry);
    gui_dde_free(user32_dde_state(), &carry->head);
}

static bool carries_block(uint32_t message)
{
    return message == GUI_WM_DDE_EXECUTE || message == GUI_WM_DDE_DATA ||
           message == GUI_WM_DDE_POKE || message == GUI_WM_DDE_ADVISE;
}

/* The caller's block a message carries, with its size and what else the lParam holds; 0 for none.
 */
static uint32_t block_of(const MSG *message, uint32_t *size_out, uint32_t *word_out)
{
    GlobalMemory *global = process_global_memory();
    uint32_t block = 0;

    *size_out = 0;
    *word_out = 0;
    if (message->message == GUI_WM_DDE_EXECUTE) {
        block = message->lParam;
    } else if (!gui_dde_unpack(user32_dde_state(), message->message, message->lParam, &block,
                               word_out)) {
        return 0;
    }

    return global != NULL && global_size(global, block, size_out) == GlobalOk && *size_out != 0
               ? block
               : 0;
}

/* An acknowledgement naming a copy its sender was given: the original, and the copy freed. */
static void carry_back(MSG *message)
{
    GuiDde *dde = user32_dde_state();
    uint32_t status = 0;
    uint32_t high = 0;

    if (!gui_dde_unpack(dde, GUI_WM_DDE_ACK, message->lParam, &status, &high) || high <= 0xFFFFU) {
        return;
    }

    GuiDdeCopy *copy = gui_dde_copy(dde, process_id(process_current()), high);

    if (copy != NULL) {
        message->lParam =
            gui_dde_pack(dde, copy->from_pid, GUI_WM_DDE_ACK, status, copy->original, false, true);
        user32_dde_free_block(copy->block);
        gui_dde_free(dde, &copy->head);
    }
}

/* @p size bytes of a block of the caller's kept in memory of the carry's own. */
static bool keep_bytes(GuiDdeCarry *carry, uint32_t block, uint32_t size)
{
    GlobalMemory *global = process_global_memory();
    uint32_t pointer = 0;
    bool locked;

    carry->bytes = frame_table_room(NULL, 0, size, &carry->room, memory);
    if (carry->bytes == NULL || global_lock(global, block, &pointer) != GlobalOk || pointer == 0) {
        return false;
    }

    bool copied = process_copy_in(carry->bytes, (const void *) (uintptr_t) pointer, size);

    (void) global_unlock(global, block, &locked);

    return copied;
}

bool user32_dde_carry_post(MSG *message, uint32_t to_pid)
{
    uint32_t size;
    uint32_t word;

    if (message->message == GUI_WM_DDE_ACK) {
        carry_back(message);
        return true;
    }

    uint32_t block = carries_block(message->message) ? block_of(message, &size, &word) : 0;

    if (block == 0) {
        /* No block of the sender's: the lParam goes as it is, as it would on Windows 95. */
        return true;
    }

    GuiDdeCarry *carry = gui_dde_carry_new(user32_dde_state(), to_pid);

    if (carry == NULL) {
        return false;
    }
    if (!keep_bytes(carry, block, size)) {
        drop_carry(carry);
        return false;
    }
    carry->message = message->message;
    carry->from_pid = process_id(process_current());
    carry->original = block;
    carry->word = word;
    carry->size = size;
    message->lParam = gui_dde_carry_mark(carry);

    return true;
}

void user32_dde_carry_posted(const MSG *message, const MSG *carried, bool posted)
{
    uint32_t size;
    uint32_t word;
    uint8_t flags[2];
    GlobalMemory *global = process_global_memory();
    uint32_t pointer = 0;
    bool locked;

    if (carried->lParam == message->lParam || !carries_block(message->message)) {
        return;
    }
    if (!posted) {
        const GuiWindow *window = user32_window(message->hwnd);
        GuiDdeCarry *carry =
            window != NULL ? gui_dde_carry(user32_dde_state(), window->owner_pid, carried->lParam)
                           : NULL;

        if (carry != NULL) {
            drop_carry(carry);
        }
        return;
    }

    uint32_t block = message->message == GUI_WM_DDE_DATA ? block_of(message, &size, &word) : 0;

    if (block == 0 || size < sizeof(flags) || global_lock(global, block, &pointer) != GlobalOk ||
        pointer == 0) {
        return;
    }

    bool read = process_copy_in(flags, (const void *) (uintptr_t) pointer, sizeof(flags));
    uint32_t asked = (uint32_t) flags[0] | ((uint32_t) flags[1] << 8);

    (void) global_unlock(global, block, &locked);
    if (read && (asked & (USER32_DDE_FRELEASE | USER32_DDE_FACKREQ)) == USER32_DDE_FRELEASE) {
        user32_dde_free_block(block);
    }
}

/* A block of the caller's Global memory with a carry's bytes, or 0. */
static uint32_t make_copy(const GuiDdeCarry *carry)
{
    GlobalMemory *global = process_global_memory();
    uint32_t block = 0;
    uint32_t pointer = 0;
    bool locked;

    if (global == NULL ||
        global_alloc(global, USER32_DDE_BLOCK_FLAGS, carry->size, &block) != GlobalOk) {
        return 0;
    }
    if (global_lock(global, block, &pointer) != GlobalOk || pointer == 0 ||
        !process_copy_out((void *) (uintptr_t) pointer, carry->bytes, carry->size)) {
        (void) global_free(global, block);
        return 0;
    }
    (void) global_unlock(global, block, &locked);

    return block;
}

void user32_dde_carry_take(const GuiCall *call, MSG *message)
{
    GuiDde *dde = user32_dde_state();
    uint32_t pid = call->context.pid;
    GuiDdeCarry *carry =
        carries_block(message->message) ? gui_dde_carry(dde, pid, message->lParam) : NULL;

    if (carry == NULL || carry->message != message->message) {
        return;
    }

    uint32_t block = make_copy(carry);

    if (block == 0) {
        message->lParam = 0;
    } else if (message->message == GUI_WM_DDE_EXECUTE) {
        GuiDdeCopy *copy = gui_dde_copy_new(dde, pid, block);

        if (copy != NULL) {
            copy->from_pid = carry->from_pid;
            copy->original = carry->original;
        }
        message->lParam = block;
    } else {
        message->lParam = gui_dde_pack(dde, pid, message->message, block, carry->word, true, false);
    }
    drop_carry(carry);
}
