/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The DOS host with an engine in the processor's place, for tests (ADR-955).
 * It is DOSHOST.EXE's own object files, linked a second time: the linker gives
 * whoever asks there for v86_start() or viewer_window() the one here (--wrap,
 * which wants these names). So the program that a PC runs has nothing in it for
 * the engine's sake, not a byte.
 */
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "emulated.h"
#include "engine.h"
#include "plain.h"
#include "video.h"
#include "viewer.h"
#include "win32.h"

bool __wrap_v86_start(Vm *vm);
bool __wrap_viewer_window(Viewer *viewer, uint32_t offset);

static Vm *guest;
static Emulated emulated;

static uint32_t clock_now(void)
{
    return GetTickCount();
}

bool __wrap_v86_start(Vm *vm)
{
    guest = vm;
    if (!plain_start(vm)) {
        return false;
    }

    /* The guest's places are this program's own addresses, of 32 bits. */
    const EngineHost host = {.page = plain_page, .pages = plain_pages()};

    return emulated_start(vm, &emulated, &tiny386_engine, &host, clock_now);
}

/*
 * The card's window at A000h, which asks nothing of the kernel here. The video
 * layer says in Vm.closed when the guest is to find nothing there, and the
 * backend goes by it. But it opens the window for a single instruction without
 * saying so (video_window.c, do_other()), so that is said here, at each move.
 */
bool __wrap_viewer_window(Viewer *viewer, uint32_t offset)
{
    static const CpuClosed *closed;
    uint8_t *place = NULL;
    uint32_t size = 0;

    if (viewer->block != NULL) {
        uint8_t *memory = (uint8_t *) viewer->block + DOS_VIEW_MEMORY;

        if (plain_card(memory, viewer->block->memory)) {
            emulated_changed(guest, (uint32_t) (uintptr_t) memory, viewer->block->memory);
        }
        if (offset < viewer->block->memory) {
            place = &memory[offset];
            size = viewer->block->memory - offset;
        }
    }
    if (place == NULL && offset != VIDEO_WINDOW_OWN && offset != VIDEO_WINDOW_CLOSED) {
        return false;
    }
    plain_window(place, size);
    if (guest->closed != NULL) {
        closed = guest->closed;
    }
    guest->closed = offset == VIDEO_WINDOW_CLOSED ? closed : NULL;
    emulated_changed(guest, PLAIN_WINDOW, PLAIN_WINDOW_SIZE);

    return true;
}
