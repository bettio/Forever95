/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's clipboard for 16-bit code, over USER32's, which both widths share.
 * What is in it crosses by its format: a bitmap and a palette by their
 * handles, anything else as memory, copied, since a 16-bit block is a block
 * of this task's alone. The blocks handed to the clipboard, or by it, are the
 * clipboard's: they stay until it is emptied or holds something else, so the
 * block a program gave is the one it is given back (run.w16_clip). USER32's
 * keeps no metafile's picture and has no format made only when it is asked
 * for: both are answered 0, as it answers them.
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define CF_BITMAP16 2U
#define CF_METAFILEPICT16 3U
#define CF_PALETTE16 9U
#define CF_DSPBITMAP16 0x82U
#define CF_DSPMETAFILEPICT16 0x83U
#define COMPARE_PIECE 256U

/* A block of the clipboard's in 16-bit memory. */
typedef struct
{
    uint16_t format;
    uint16_t block;
} ClipBlock;

static struct
{
    ClipBlock *blocks;
    uint32_t count;
    /* The window the program has opened the clipboard for, while it has. */
    HWND opener;
} clip;

/* Its place in the list, made when there is none; NULL without memory. */
static ClipBlock *block_for(uint16_t format)
{
    ClipBlock *grown;

    for (uint32_t index = 0; index < clip.count; index++) {
        if (clip.blocks[index].format == format) {
            return &clip.blocks[index];
        }
    }
    grown = clip.blocks == NULL ? HeapAlloc(GetProcessHeap(), 0, sizeof(*grown))
                                : HeapReAlloc(GetProcessHeap(), 0, clip.blocks,
                                              (clip.count + 1U) * (DWORD) sizeof(*grown));
    if (grown == NULL) {
        return NULL;
    }
    clip.blocks = grown;
    clip.blocks[clip.count].format = format;
    clip.blocks[clip.count].block = 0;
    clip.count++;

    return &clip.blocks[clip.count - 1U];
}

static void put_block(W16Host *host, uint16_t format, uint16_t block)
{
    ClipBlock *kept = block_for(format);

    if (kept != NULL) {
        if (kept->block != 0 && kept->block != block) {
            (void) w16_global_free(host->global, kept->block);
        }
        kept->block = block;
    }
}

static bool is_object(uint16_t format)
{
    return format == CF_BITMAP16 || format == CF_PALETTE16 || format == CF_DSPBITMAP16;
}

static bool is_picture(uint16_t format)
{
    return format == CF_METAFILEPICT16 || format == CF_DSPMETAFILEPICT16;
}

/* A 16-bit block's bytes in memory of USER32's own; NULL when there are none. */
static HANDLE copy_out(W16Host *host, uint16_t block)
{
    uint32_t size = w16_global_size(host->global, block);
    HANDLE made = size != 0 ? GlobalAlloc(GMEM_MOVEABLE, size) : NULL;
    void *to = made != NULL ? GlobalLock(made) : NULL;
    bool read = to != NULL && cpu_read(host->vm, w16_global_selector(block), 0, to, size);

    if (to != NULL) {
        (void) GlobalUnlock(made);
    }
    if (!read && made != NULL) {
        (void) GlobalFree(made);
        made = NULL;
    }

    return made;
}

/* Whether a 16-bit block still holds what the clipboard does. */
static bool is_same(W16Host *host, uint16_t block, const uint8_t *bytes, uint32_t size)
{
    uint8_t piece[COMPARE_PIECE];

    if (block == 0 || w16_global_size(host->global, block) < size) {
        return false;
    }
    for (uint32_t at = 0; at < size; at += COMPARE_PIECE) {
        uint32_t count = size - at < COMPARE_PIECE ? size - at : COMPARE_PIECE;

        if (!cpu_read(host->vm, w16_global_selector(block), at, piece, count)) {
            return false;
        }
        for (uint32_t index = 0; index < count; index++) {
            if (piece[index] != bytes[at + index]) {
                return false;
            }
        }
    }

    return true;
}

/* The clipboard's memory @p data as a block of 16-bit memory: the one it was before, or a new. */
static uint16_t copy_in(W16Host *host, uint16_t format, HANDLE data)
{
    uint32_t size = GlobalSize(data);
    const uint8_t *bytes = size != 0 ? GlobalLock(data) : NULL;
    ClipBlock *kept = bytes != NULL ? block_for(format) : NULL;
    uint16_t block = 0;

    if (kept != NULL && is_same(host, kept->block, bytes, size)) {
        block = kept->block;
    } else if (kept != NULL) {
        block = w16_global_alloc(host->global, W16_GMEM_MOVEABLE, size);
        if (block != 0 && !cpu_write(host->vm, w16_global_selector(block), 0, bytes, size)) {
            (void) w16_global_free(host->global, block);
            block = 0;
        }
        put_block(host, format, block);
    }
    if (bytes != NULL) {
        (void) GlobalUnlock(data);
    }

    return block;
}

cpu_next_t u16_OpenClipboard(W16Host *host, GuestRegs *regs)
{
    HWND hwnd = w16_hwnd_arg(host, regs, 0);
    bool opened = OpenClipboard(hwnd);

    if (opened) {
        clip.opener = hwnd;
    }
    w16_set_ax(regs, opened ? 1U : 0U);

    return CpuGoOn;
}

/* GetOpenClipboardWindow(): the window it is open for. STAND-IN: 0 for another program's. */
cpu_next_t u16_GetOpenClipboardWindow(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_window16(host, (uint32_t) (uintptr_t) clip.opener));

    return CpuGoOn;
}

cpu_next_t u16_CloseClipboard(W16Host *host, GuestRegs *regs)
{
    (void) host;
    clip.opener = NULL;
    w16_set_ax(regs, CloseClipboard() ? 1U : 0U);

    return CpuGoOn;
}

cpu_next_t u16_EmptyClipboard(W16Host *host, GuestRegs *regs)
{
    BOOL emptied = EmptyClipboard();

    for (uint32_t index = 0; emptied && index < clip.count; index++) {
        put_block(host, clip.blocks[index].format, 0);
    }
    w16_set_ax(regs, emptied ? 1U : 0U);

    return CpuGoOn;
}

/* SetClipboardData(uFormat, hData): the handle given, the clipboard's from now on. */
cpu_next_t u16_SetClipboardData(W16Host *host, GuestRegs *regs)
{
    uint16_t given = w16_arg16(host, regs, 0);
    uint16_t format = w16_arg16(host, regs, 2);
    HANDLE data = NULL;
    bool taken;

    if (is_object(format)) {
        data = (HANDLE) (uintptr_t) given;
    } else if (given != 0 && !is_picture(format)) {
        data = copy_out(host, given);
    }
    taken = SetClipboardData(format, data) != NULL;
    if (!is_object(format)) {
        /* USER32's clipboard has taken the bytes: the block they came in is not needed. */
        if (data != NULL) {
            (void) GlobalFree(data);
        }
        if (taken) {
            put_block(host, format, given);
        }
    }
    w16_set_ax(regs, taken ? given : 0U);

    return CpuGoOn;
}

cpu_next_t u16_GetClipboardData(W16Host *host, GuestRegs *regs)
{
    uint16_t format = w16_arg16(host, regs, 0);
    HANDLE data = GetClipboardData(format);
    uint16_t answer = 0;

    if (data != NULL) {
        answer = is_object(format) ? (uint16_t) (uintptr_t) data : copy_in(host, format, data);
    }
    w16_set_ax(regs, answer);

    return CpuGoOn;
}

cpu_next_t u16_RegisterClipboardFormat(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint32_t length = 0;
    const char *name =
        cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length);

    w16_set_ax(regs, name != NULL ? (uint16_t) RegisterClipboardFormatA(name) : 0U);

    return CpuGoOn;
}

cpu_next_t u16_CountClipboardFormats(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_ax(regs, (uint16_t) CountClipboardFormats());

    return CpuGoOn;
}

/* EnumClipboardFormats(wFormat): the format after it, the first after 0. */
cpu_next_t u16_EnumClipboardFormats(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) EnumClipboardFormats(w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t u16_GetClipboardOwner(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_window16(host, (uint32_t) (uintptr_t) GetClipboardOwner()));

    return CpuGoOn;
}

cpu_next_t u16_IsClipboardFormatAvailable(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, IsClipboardFormatAvailable(w16_arg16(host, regs, 0)) ? 1U : 0U);

    return CpuGoOn;
}

/* GetClipboardFormatName(uFormat, lpszFormatName, cchMax): a registered format's name. */
cpu_next_t u16_GetClipboardFormatName(W16Host *host, GuestRegs *regs)
{
    int size = (int16_t) w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    char *out = size > 0 ? cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                       (uint32_t) size, true)
                         : NULL;

    w16_set_ax(regs, out != NULL
                         ? (uint16_t) GetClipboardFormatNameA(w16_arg16(host, regs, 6), out, size)
                         : 0U);

    return CpuGoOn;
}

/* SetClipboardViewer(hWnd): first in the chain of viewers now; the one that was. */
cpu_next_t u16_SetClipboardViewer(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_window16(host, (uint32_t) (uintptr_t) SetClipboardViewer(
                                            w16_hwnd_arg(host, regs, 0))));

    return CpuGoOn;
}

/* ChangeClipboardChain(hWndRemove, hWndNewNext). */
cpu_next_t u16_ChangeClipboardChain(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, ChangeClipboardChain(w16_hwnd_arg(host, regs, 2), w16_hwnd_arg(host, regs, 0))
                         ? 1U
                         : 0U);

    return CpuGoOn;
}
