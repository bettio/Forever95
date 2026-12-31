/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SHELL, the 16-bit module of Windows 95's SHELL.DLL: its about box, which is
 * SHELL32's, and the files dropped on a window, which are read where they lie.
 */

#include "w16_handlers.h"

/*
 * ShellAbout(hWnd, szApp, szOtherStuff, hIcon): SHELL32's about box, its
 * owner and icon the ones the 16-bit handles name; TRUE once it is closed.
 */
cpu_next_t sh16_ShellAbout(W16Host *host, GuestRegs *regs)
{
    uint16_t window = w16_arg16(host, regs, 10);
    uint32_t app_far = w16_arg32(host, regs, 6);
    uint32_t other_far = w16_arg32(host, regs, 2);
    uint16_t icon = w16_arg16(host, regs, 0);
    uint32_t length = 0;
    const char *app =
        cpu_string_at(host->vm, (uint16_t) (app_far >> 16), app_far & 0xFFFFU, &length);
    const char *other =
        cpu_string_at(host->vm, (uint16_t) (other_far >> 16), other_far & 0xFFFFU, &length);

    w16_set_ax(regs, (uint16_t) host->os->shell_about(
                         host->os_context, window != 0 ? w16_window32(host, window) : 0,
                         app != NULL ? app : "", other,
                         icon != 0 ? w16_object32(host, W16HandleIcon, icon) : 0));

    return CpuGoOn;
}

/*
 * A block of dropped files: where its names begin, the point, and whether that
 * is outside the client area; then the names, each with its NUL, and one NUL
 * more. The four are words in Windows 3.1's layout, whose names begin at 8,
 * and longs in Win32's; either is taken (gui.w16_launch).
 */
#define DROP_WORDS 8U
#define DROP_LONGS 20U
#define ALL_FILES 0xFFFFU

typedef struct
{
    const char *names;
    uint32_t size;
    uint16_t x;
    uint16_t y;
    bool frame;
} Drop;

static uint16_t word_in(const uint8_t *at)
{
    return (uint16_t) (at[0] | (uint32_t) at[1] << 8);
}

static bool drop_of(W16Host *host, uint16_t handle, Drop *drop)
{
    uint32_t size = w16_global_size(host->global, handle);
    const uint8_t *block = size > DROP_LONGS
                               ? cpu_host_at(host->vm, w16_global_selector(handle), 0, size, false)
                               : NULL;
    uint32_t start = block != NULL ? word_in(block) : 0;
    uint32_t step = start == DROP_WORDS ? 2U : 4U;

    if (start < DROP_WORDS || start >= size) {
        return false;
    }
    *drop = (Drop) {(const char *) block + start, size - start, word_in(block + step),
                    word_in(block + 2U * step), word_in(block + 3U * step) != 0};

    return true;
}

/* The name of file @p index, its length in @p length_out; past the last one NULL, and how many
 * there are in @p length_out. */
static const char *dropped_name(const Drop *drop, uint32_t index, uint32_t *length_out)
{
    uint32_t at = 0;
    uint32_t passed = 0;

    while (at < drop->size && drop->names[at] != '\0') {
        uint32_t length = 0;

        while (at + length < drop->size && drop->names[at + length] != '\0') {
            length++;
        }
        if (passed == index) {
            *length_out = length;
            return drop->names + at;
        }
        at += length + 1U;
        passed++;
    }
    *length_out = passed;

    return NULL;
}

/* DragQueryFile(hDrop, iFile, lpszFile, cb): how many files for FFFFh; else the name, as much as
 * there is room for, and its whole length. */
cpu_next_t sh16_DragQueryFile(W16Host *host, GuestRegs *regs)
{
    uint16_t room = w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    uint16_t index = w16_arg16(host, regs, 6);
    uint32_t length = 0;
    const char *name = NULL;
    Drop drop;

    if (drop_of(host, w16_arg16(host, regs, 8), &drop)) {
        name = dropped_name(&drop, index, &length);
    }
    if (name != NULL && far != 0 && room != 0) {
        uint32_t kept = length < room ? length : room - 1U;

        (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, name, kept);
        (void) cpu_write(host->vm, (uint16_t) (far >> 16), (far & 0xFFFFU) + kept, "", 1);
    }
    w16_set_ax(regs, name != NULL || index == ALL_FILES ? (uint16_t) length : 0U);

    return CpuGoOn;
}

/* DragQueryPoint(hDrop, lppt): where they were dropped, and whether in the client area. */
cpu_next_t sh16_DragQueryPoint(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    Drop drop;
    bool there = drop_of(host, w16_arg16(host, regs, 4), &drop);

    if (there) {
        const uint8_t point[] = {(uint8_t) drop.x, (uint8_t) (drop.x >> 8), (uint8_t) drop.y,
                                 (uint8_t) (drop.y >> 8)};

        (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, point, sizeof(point));
    }
    w16_set_ax(regs, there && !drop.frame ? 1U : 0U);

    return CpuGoOn;
}

cpu_next_t sh16_DragFinish(W16Host *host, GuestRegs *regs)
{
    (void) w16_global_free(host->global, w16_arg16(host, regs, 0));

    return CpuGoOn;
}
