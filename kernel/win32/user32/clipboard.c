/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "global_memory.h"
#include "gui_clipboard.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

/*
 * The clipboard, as Q22MEMO measured it on Windows 95. Its state is
 * gui_clipboard's and lives in the kernel image, so what one program puts
 * there outlives it and every other program reads it. Only CF_TEXT is kept,
 * CF_LOCALE and CF_OEMTEXT are made from it, and SetClipboardData takes
 * nothing else: no other format and no delayed rendering (PROVISIONAL, as
 * nothing measured needs them).
 *
 * What GetClipboardData answers is a block of the caller's own Global
 * memory, which the clipboard owns: Windows 95 answered a handle other than
 * the one SetClipboardData had been given (Q22MEMO again=no). One block is
 * kept per process and format, handed out again while the data is unchanged
 * and freed once it has changed, the next time that process asks.
 */

/* Windows 95's GlobalSize for the text "First" and for "a\nb\r\nc" (Q22MEMO). */
#define HANDED_GRANULE 32U

#define HANDED_CAPACITY 48U

/* GMEM_MOVEABLE | GMEM_ZEROINIT | GMEM_DDESHARE, as a program allocates for the clipboard. */
#define HANDED_FLAGS (GLOBAL_FLAG_MOVEABLE | GLOBAL_FLAG_ZEROINIT | 0x2000U)

#define COPY_CHUNK 256U

typedef struct HandedBlock
{
    bool used;
    uint32_t pid;
    uint32_t format;
    uint32_t generation;
    uint32_t handle;
} HandedBlock;

static GuiClipboard clipboard;
static HandedBlock handed[HANDED_CAPACITY];

static uint32_t opener_window(DWORD hwnd)
{
    return hwnd != 0 && user32_window(hwnd) != NULL ? hwnd : 0;
}

/*
 * The owner hears that its data went. A window of another thread is told by
 * notice, as there is no cross-thread SendMessage yet (PROVISIONAL); nobody
 * reads its answer in either case.
 */
static void tell_destroyed(const GuiCall *call, uint32_t owner)
{
    const GuiWindow *window = user32_window(owner);

    if (window == NULL || window->destroying) {
        return;
    }
    if (window->owner_tid == call->context.tid) {
        user32_send(call, owner, WM_DESTROYCLIPBOARD, 0, 0, NULL);
    } else {
        user32_notify(window, WM_DESTROYCLIPBOARD, 0, 0);
    }
}

static bool empty(const GuiCall *call)
{
    uint32_t old_owner;

    if (!gui_clipboard_empty(&clipboard, call->context.pid, call->context.tid, &old_owner)) {
        return false;
    }
    tell_destroyed(call, old_owner);

    return true;
}

BOOL WINAPI u32_OpenClipboard(DWORD hWndNewOwner)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpClipboard);
    bool opened = gui_clipboard_open(&clipboard, opener_window(hWndNewOwner), call.context.pid,
                                     call.context.tid);
    gui_gateway_leave(&call);

    return opened ? TRUE : FALSE;
}

BOOL WINAPI u32_CloseClipboard(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpClipboard);
    bool closed = gui_clipboard_close(&clipboard, call.context.pid, call.context.tid);
    gui_gateway_leave(&call);

    return closed ? TRUE : FALSE;
}

BOOL WINAPI u32_EmptyClipboard(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpClipboard);
    bool emptied = empty(&call);
    gui_gateway_leave(&call);

    return emptied ? TRUE : FALSE;
}

/* The text of a block of the caller's Global memory, up to its NUL or its end. */
static bool take_text(const GuiCall *call, uint32_t block)
{
    GlobalMemory *global = process_global_memory();
    char *text = gui_clipboard_begin_text(&clipboard, call->context.pid, call->context.tid);
    uint32_t pointer;
    uint32_t size;
    bool locked;

    if (global == NULL || text == NULL || global_size(global, block, &size) != GlobalOk ||
        global_lock(global, block, &pointer) != GlobalOk) {
        return false;
    }
    if (size > GUI_CLIPBOARD_TEXT_SIZE - 1) {
        size = GUI_CLIPBOARD_TEXT_SIZE - 1;
    }

    bool copied = pointer != 0 && process_copy_in(text, (const void *) (uintptr_t) pointer, size);

    (void) global_unlock(global, block, &locked);
    if (copied) {
        gui_clipboard_end_text(&clipboard, size);
    }

    return copied;
}

DWORD WINAPI u32_SetClipboardData(DWORD uFormat, DWORD hMem)
{
    GuiCall call;
    DWORD answer = 0;

    gui_gateway_enter(&call, GuiOpClipboard);
    /* The program's block is left to it, though it is the clipboard's now (PROVISIONAL). */
    if (uFormat == GUI_CF_TEXT && hMem != 0 && take_text(&call, hMem)) {
        answer = hMem;
    }
    gui_gateway_leave(&call);

    return answer;
}

static HandedBlock *handed_of(uint32_t pid, uint32_t format)
{
    HandedBlock *free_slot = NULL;

    for (uint32_t index = 0; index < HANDED_CAPACITY; index++) {
        HandedBlock *block = &handed[index];

        if (block->used && block->pid == pid && block->format == format) {
            return block;
        }
        if (!block->used && free_slot == NULL) {
            free_slot = block;
        }
    }

    return free_slot;
}

/* A new block of the caller's Global memory holding the format's bytes. */
static uint32_t hand_out(uint32_t format)
{
    GlobalMemory *global = process_global_memory();
    uint32_t size = gui_clipboard_size(&clipboard, format);
    uint32_t rounded = (size + HANDED_GRANULE - 1) / HANDED_GRANULE * HANDED_GRANULE;
    uint32_t handle;
    uint32_t pointer;
    bool locked;

    if (global == NULL || global_alloc(global, HANDED_FLAGS, rounded, &handle) != GlobalOk) {
        return 0;
    }
    if (global_lock(global, handle, &pointer) != GlobalOk || pointer == 0) {
        (void) global_free(global, handle);
        return 0;
    }

    char chunk[COPY_CHUNK];
    bool copied = true;

    for (uint32_t offset = 0; copied && offset < size;) {
        uint32_t length = gui_clipboard_render(&clipboard, format, offset, chunk, COPY_CHUNK);

        copied = process_copy_out((void *) (uintptr_t) (pointer + offset), chunk, length);
        offset += length;
    }
    (void) global_unlock(global, handle, &locked);

    if (!copied) {
        (void) global_free(global, handle);
        return 0;
    }

    return handle;
}

DWORD WINAPI u32_GetClipboardData(DWORD uFormat)
{
    GuiCall call;
    DWORD answer = 0;

    gui_gateway_enter(&call, GuiOpClipboard);

    HandedBlock *block = handed_of(call.context.pid, uFormat);

    if (gui_clipboard_is_opener(&clipboard, call.context.pid, call.context.tid) &&
        gui_clipboard_available(&clipboard, uFormat) && block != NULL) {
        if (block->used && block->generation == clipboard.generation) {
            answer = block->handle;
        } else {
            GlobalMemory *global = process_global_memory();

            if (block->used && global != NULL) {
                (void) global_free(global, block->handle);
            }
            block->used = false;

            answer = hand_out(uFormat);
            if (answer != 0) {
                *block =
                    (HandedBlock) {true, call.context.pid, uFormat, clipboard.generation, answer};
            }
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

BOOL WINAPI u32_IsClipboardFormatAvailable(DWORD format)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpClipboard);
    bool available = gui_clipboard_available(&clipboard, format);
    gui_gateway_leave(&call);

    return available ? TRUE : FALSE;
}

LONG WINAPI u32_CountClipboardFormats(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpClipboard);
    uint32_t count = gui_clipboard_count(&clipboard);
    gui_gateway_leave(&call);

    return (LONG) count;
}

/* Only for the thread that has it open, as the SDK says. */
UINT WINAPI u32_EnumClipboardFormats(DWORD format)
{
    GuiCall call;
    UINT next = 0;

    gui_gateway_enter(&call, GuiOpClipboard);
    if (gui_clipboard_is_opener(&clipboard, call.context.pid, call.context.tid)) {
        next = gui_clipboard_next_format(&clipboard, format);
    }
    gui_gateway_leave(&call);

    return next;
}

DWORD WINAPI u32_GetClipboardOwner(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpClipboard);
    uint32_t owner = clipboard.owner;
    gui_gateway_leave(&call);

    return owner;
}

bool user32_clipboard_put_text(const GuiCall *call, uint32_t hwnd, const char *bytes,
                               uint32_t length)
{
    bool was_open = gui_clipboard_is_opener(&clipboard, call->context.pid, call->context.tid);

    if (!gui_clipboard_open(&clipboard, hwnd, call->context.pid, call->context.tid) ||
        !empty(call)) {
        return false;
    }

    char *text = gui_clipboard_begin_text(&clipboard, call->context.pid, call->context.tid);

    if (length > GUI_CLIPBOARD_TEXT_SIZE - 1) {
        length = GUI_CLIPBOARD_TEXT_SIZE - 1;
    }
    memcpy(text, bytes, length);
    gui_clipboard_end_text(&clipboard, length);

    if (!was_open) {
        (void) gui_clipboard_close(&clipboard, call->context.pid, call->context.tid);
    }

    return true;
}

const char *user32_clipboard_text(const GuiCall *call, uint32_t *length_out)
{
    bool held_elsewhere = clipboard.open && !gui_clipboard_is_opener(&clipboard, call->context.pid,
                                                                     call->context.tid);

    if (held_elsewhere || !gui_clipboard_available(&clipboard, GUI_CF_TEXT)) {
        *length_out = 0;
        return NULL;
    }

    *length_out = clipboard.length;

    return clipboard.text;
}

void user32_clipboard_render_all(const GuiCall *call, uint32_t hwnd)
{
    if (hwnd != 0 && clipboard.owner == hwnd) {
        user32_send(call, hwnd, WM_RENDERALLFORMATS, 0, 0, NULL);
    }
}

void user32_clipboard_forget(uint32_t hwnd)
{
    gui_clipboard_forget_window(&clipboard, hwnd);
}

void user32_clipboard_release_owner(uint32_t pid)
{
    const GuiWindow *owner = user32_window(clipboard.owner);

    if (owner != NULL && owner->owner_pid == pid) {
        gui_clipboard_forget_window(&clipboard, clipboard.owner);
    }
    gui_clipboard_forget_process(&clipboard, pid);

    for (uint32_t index = 0; index < HANDED_CAPACITY; index++) {
        if (handed[index].used && handed[index].pid == pid) {
            handed[index].used = false;
        }
    }
}

uint32_t user32_clipboard_owner(void)
{
    return clipboard.owner;
}

bool user32_clipboard_open(void)
{
    return clipboard.open;
}
