/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1994 Martin Ayotte (functions marked "From Wine")
 * Copyright 1996 Alex Korobka (functions marked "From Wine")
 * Copyright 1999 Noel Borthwick (functions marked "From Wine")
 * Copyright 2003 Ulrich Czekalla for CodeWeavers (functions marked "From Wine")
 * Copyright 2016 Alexandre Julliard (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

#include "user32.h"

#include "gdi32_internal.h"
#include "global_memory.h"
#include "gui_clipboard.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "user32_internal.h"

/*
 * The clipboard, as Q22MEMO measured it on Windows 95. Its state is
 * gui_clipboard's and lives in the kernel image, so what one program puts
 * there outlives it and every other program reads it. CF_TEXT is kept as
 * text, CF_LOCALE and CF_OEMTEXT made from it. Every other format is kept as
 * bytes in a store taken at boot (ADR-249): a block's as they are, a bitmap
 * as its packed DIB, a palette as its LOGPALETTE; the program's own block or
 * object is left to it (PROVISIONAL). Metafiles are not kept, and nothing is
 * rendered later: SetClipboardData with no data answers NULL.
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

/* The text's room: Windows 95 held 100 KB of text with no sign of a cap (run 12's Q100CLIP). */
#define CLIPBOARD_TEXT_SIZE (128U * 1024U)

typedef struct HandedBlock
{
    bool used;
    uint32_t pid;
    uint32_t format;
    uint32_t generation;
    uint32_t handle;
    /* A bitmap or palette made for the reader, rather than a block of its memory. */
    bool object;
} HandedBlock;

static GuiClipboard clipboard;
static HandedBlock handed[HANDED_CAPACITY];

#define WM_DRAWCLIPBOARD 0x0308U
#define WM_CHANGECBCHAIN 0x030DU

/*
 * The clipboard viewer chain: its first window, which tells the next one
 * itself; and the data's generation when the clipboard was opened, so that
 * a close after a change tells the chain.
 */
static uint32_t viewer;
static uint32_t opened_generation;

/*
 * A format's bytes in frames of their own, taken as they come and given back
 * when they go: a store taken at boot would keep its memory from every
 * program whether anything is copied or not, and Paint at 1024x768 needs all
 * there is (ADR-249's amendment).
 */
static uint8_t *take_room(void *context, uint32_t size)
{
    PhysRange range;

    if (phys_allocate_aligned_range(context, size, PHYS_FRAME_SIZE, &range) != PhysOk) {
        return NULL;
    }

    /* Frames come as the last user left them, and a program reads every byte. */
    uint8_t *bytes = phys_to_virt(range.base);

    memset(bytes, 0, size);

    return bytes;
}

static void give_room(void *context, uint8_t *bytes, uint32_t size)
{
    PhysRange range = {virt_to_phys_kernel_direct(bytes), (uint32_t) phys_whole_frames(size)};

    (void) phys_release_range(context, range);
}

bool user32_clipboard_boot(PhysAllocator *allocator)
{
    GuiClipboardMemory memory = {take_room, give_room, allocator};
    char *text = user32_take_zeroed(allocator, CLIPBOARD_TEXT_SIZE);

    gui_clipboard_set_memory(&clipboard, &memory);
    gui_clipboard_set_text_room(&clipboard, text, CLIPBOARD_TEXT_SIZE);

    return text != NULL;
}

void user32_clipboard_release(void)
{
    gui_clipboard_release(&clipboard);
}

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

/*
 * The chain's first window hears of a change: sent from its own thread, a
 * notice from another (ADR-202); a window gone leaves no chain (PROVISIONAL:
 * Q100CBV).
 */
static void tell_viewer(const GuiCall *call)
{
    const GuiWindow *window = user32_window(viewer);

    if (window == NULL || window->destroying) {
        viewer = 0;
        return;
    }
    if (window->owner_tid == call->context.tid) {
        user32_send(call, viewer, WM_DRAWCLIPBOARD, 0, 0, NULL);
    } else {
        user32_notify(window, WM_DRAWCLIPBOARD, 0, 0);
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

    if (opened) {
        opened_generation = clipboard.generation;
    }
    gui_gateway_leave(&call);

    return opened ? TRUE : FALSE;
}

BOOL WINAPI u32_CloseClipboard(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpClipboard);
    bool closed = gui_clipboard_close(&clipboard, call.context.pid, call.context.tid);

    if (closed && clipboard.generation != opened_generation) {
        tell_viewer(&call);
    }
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
    if (size > CLIPBOARD_TEXT_SIZE - 1) {
        size = CLIPBOARD_TEXT_SIZE - 1;
    }

    bool copied = pointer != 0 && process_copy_in(text, (const void *) (uintptr_t) pointer, size);

    (void) global_unlock(global, block, &locked);
    if (copied) {
        gui_clipboard_end_text(&clipboard, size);
    }

    return copied;
}

/* A block of the caller's Global memory, all of its bytes, as the format's. */
static bool take_block(const GuiCall *call, uint32_t format, uint32_t block)
{
    GlobalMemory *global = process_global_memory();
    uint32_t pointer;
    uint32_t size;
    bool locked;

    if (global == NULL || global_size(global, block, &size) != GlobalOk ||
        global_lock(global, block, &pointer) != GlobalOk) {
        return false;
    }

    uint8_t *bytes =
        gui_clipboard_begin_bytes(&clipboard, call->context.pid, call->context.tid, format, size);
    bool copied = bytes != NULL && pointer != 0 &&
                  process_copy_in(bytes, (const void *) (uintptr_t) pointer, size);

    (void) global_unlock(global, block, &locked);
    if (copied) {
        gui_clipboard_end_bytes(&clipboard, format, size);
    } else {
        gui_clipboard_abandon_bytes(&clipboard);
    }

    return copied;
}

/* A bitmap's pixels as a packed DIB, or a palette's entries as its LOGPALETTE. */
static bool take_object(const GuiCall *call, uint32_t format, uint32_t object)
{
    uint32_t size = format == GUI_CF_BITMAP ? gdi32_pack_bitmap(object, NULL, 0)
                                            : gdi32_palette_logpalette(object, NULL, 0);
    uint8_t *bytes = size != 0 ? gui_clipboard_begin_bytes(&clipboard, call->context.pid,
                                                           call->context.tid, format, size)
                               : NULL;

    if (bytes == NULL) {
        return false;
    }
    if (format == GUI_CF_BITMAP) {
        /* A DIB section's pixels as its program's bytes hold them now. */
        user32_bitmap_pull(object);
        (void) gdi32_pack_bitmap(object, bytes, size);
    } else {
        (void) gdi32_palette_logpalette(object, bytes, size);
    }
    gui_clipboard_end_bytes(&clipboard, format, size);

    return true;
}

DWORD WINAPI u32_SetClipboardData(DWORD uFormat, DWORD hMem)
{
    GuiCall call;
    bool taken = false;

    gui_gateway_enter(&call, GuiOpClipboard);
    /* The program's block or object is left to it, though it is the clipboard's now (PROVISIONAL).
     */
    if (hMem != 0 && uFormat == GUI_CF_TEXT) {
        taken = take_text(&call, hMem);
    } else if (hMem != 0 && (uFormat == GUI_CF_BITMAP || uFormat == GUI_CF_PALETTE)) {
        taken = take_object(&call, uFormat, hMem);
    } else if (hMem != 0 && uFormat != GUI_CF_METAFILEPICT && uFormat != GUI_CF_ENHMETAFILE &&
               uFormat != GUI_CF_OEMTEXT && uFormat != GUI_CF_LOCALE) {
        taken = take_block(&call, uFormat, hMem);
    }
    gui_gateway_leave(&call);

    return taken ? hMem : 0;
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

/* A handed block or object the data has moved past, given back. */
static void hand_back(HandedBlock *block)
{
    GlobalMemory *global = process_global_memory();

    if (block->used && block->object) {
        User32Desktop *state = user32_desktop();
        uint32_t deleting = block->pid;

        /* One the reader still has selected is left to it, and goes with its process. */
        (void) gui_gdi_delete(&state->gdi, block->handle,
                              gui_dc_selects(&state->dcs, block->handle), user32_gdi_freed,
                              &deleting);
    } else if (block->used && global != NULL) {
        (void) global_free(global, block->handle);
    }
    block->used = false;
}

/*
 * A bitmap or palette of the caller's made from the format's bytes, which go
 * to its memory first, since that is where a DIB or a LOGPALETTE is read
 * from.
 */
static uint32_t hand_out_object(const GuiCall *call, uint32_t format)
{
    GlobalMemory *global = process_global_memory();
    uint32_t block = hand_out(format == GUI_CF_BITMAP ? GUI_CF_DIB : format);
    uint32_t pointer = 0;
    uint32_t made = 0;
    bool locked;

    if (block == 0 || global == NULL) {
        return 0;
    }
    if (global_lock(global, block, &pointer) == GlobalOk && pointer != 0) {
        made = format == GUI_CF_BITMAP
                   ? gdi32_bitmap_from_packed(call->context.pid, (const void *) (uintptr_t) pointer)
                   : gdi32_palette_create(call->context.pid, (const void *) (uintptr_t) pointer);
        (void) global_unlock(global, block, &locked);
    }
    (void) global_free(global, block);

    return made;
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
            bool object = uFormat == GUI_CF_BITMAP || uFormat == GUI_CF_PALETTE;

            hand_back(block);
            answer = object ? hand_out_object(&call, uFormat) : hand_out(uFormat);
            if (answer != 0) {
                *block = (HandedBlock) {
                    true, call.context.pid, uFormat, clipboard.generation, answer, object};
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

/*
 * The new viewer is first in the chain and hears of the clipboard at once;
 * the one it displaced is answered, for it to tell in turn (PROVISIONAL:
 * Q100CBV).
 */
DWORD WINAPI u32_SetClipboardViewer(DWORD hWndNewViewer)
{
    GuiCall call;
    uint32_t old;

    gui_gateway_enter(&call, GuiOpClipboard);

    old = user32_window(viewer) != NULL ? viewer : 0;
    viewer = user32_window(hWndNewViewer) != NULL ? hWndNewViewer : 0;
    if (viewer != 0) {
        tell_viewer(&call);
    }

    gui_gateway_leave(&call);

    return old;
}

/*
 * The first window leaving makes its next one first, and nobody is told;
 * any other's leaving is sent to the first window, which passes it on, and
 * its answer is the answer (PROVISIONAL: Q100CBV, Wine's order).
 *
 * From Wine's NtUserChangeClipboardChain (win32u/clipboard.c), changed December 2026.
 */
BOOL WINAPI u32_ChangeClipboardChain(DWORD hWndRemove, DWORD hWndNewNext)
{
    GuiCall call;
    uint32_t answer = 0;

    gui_gateway_enter(&call, GuiOpClipboard);

    const GuiWindow *first = user32_window(viewer);

    if (first == NULL) {
        viewer = 0;
    } else if (hWndRemove == viewer) {
        viewer = user32_window(hWndNewNext) != NULL ? hWndNewNext : 0;
    } else if (first->owner_tid == call.context.tid) {
        user32_send(&call, viewer, WM_CHANGECBCHAIN, hWndRemove, hWndNewNext, &answer);
    } else {
        user32_notify(first, WM_CHANGECBCHAIN, hWndRemove, hWndNewNext);
    }

    gui_gateway_leave(&call);

    return answer != 0 ? TRUE : FALSE;
}

DWORD WINAPI u32_GetClipboardOwner(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpClipboard);
    uint32_t owner = clipboard.owner;
    gui_gateway_leave(&call);

    return owner;
}

bool user32_clipboard_put_text(const GuiCall *call, uint32_t hwnd, user32_selected_text_t selected,
                               uint32_t length)
{
    bool was_open = gui_clipboard_is_opener(&clipboard, call->context.pid, call->context.tid);

    if (!gui_clipboard_open(&clipboard, hwnd, call->context.pid, call->context.tid) ||
        !empty(call)) {
        return false;
    }

    uint32_t there = 0;
    const char *bytes = selected(hwnd, &there);

    if (bytes != NULL) {
        char *text = gui_clipboard_begin_text(&clipboard, call->context.pid, call->context.tid);

        if (length > there) {
            length = there;
        }
        if (length > CLIPBOARD_TEXT_SIZE - 1) {
            length = CLIPBOARD_TEXT_SIZE - 1;
        }
        memcpy(text, bytes, length);
        gui_clipboard_end_text(&clipboard, length);
    }

    if (!was_open) {
        (void) gui_clipboard_close(&clipboard, call->context.pid, call->context.tid);
        tell_viewer(call);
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
    if (hwnd == viewer) {
        viewer = 0;
    }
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
