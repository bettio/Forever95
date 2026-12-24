/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * DOSHOST's side of a picture on the screen (ADR-360). The host is a console
 * program and stays one: the window is another program's, DOSVIEW.EXE, which
 * shares one block of memory with it. A program that draws in 256 colours
 * draws straight into that block, whose pages the kernel shows it at A000h
 * (0xF034, ADR-358).
 *
 * Where there is no DOSVIEW.EXE, or no window system for it, the program
 * draws all the same and nobody sees it.
 */
#include "viewer.h"

#include "video.h"

#define SYSCALL_VIDEO_WINDOW 0xF034UL
#define PATH_ROOM 300
#define NAME_ROOM 32

static BOOL show_window(HANDLE mapping, DWORD offset)
{
    unsigned long shown = SYSCALL_VIDEO_WINDOW;
    HANDLE handle = mapping;
    unsigned long at = offset;

    __asm__ __volatile__("int $0x30" : "+a"(shown), "+c"(handle), "+d"(at) : : "memory", "cc");

    return shown != 0;
}

uint8_t *viewer_memory(Viewer *viewer, uint32_t size)
{
    char name[NAME_ROOM];
    char digits[DOS_VIEW_DIGITS + 1];

    if (viewer->block == 0) {
        dos_view_digits(digits, GetCurrentProcessId());
        lstrcpyA(name, DOS_VIEW_NAME);
        lstrcatA(name, digits);
        viewer->mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0,
                                             DOS_VIEW_MEMORY + size, name);
        if (viewer->mapping == 0) {
            return NULL;
        }
        viewer->block = MapViewOfFile(viewer->mapping, FILE_MAP_WRITE, 0, 0, 0);
        if (viewer->block == 0) {
            CloseHandle(viewer->mapping);
            viewer->mapping = 0;
            return NULL;
        }
        viewer->block->version = DOS_VIEW_VERSION;
        viewer->block->host = GetCurrentProcessId();
        viewer->block->memory = size;
    }

    return (uint8_t *) viewer->block + DOS_VIEW_MEMORY;
}

bool viewer_window(Viewer *viewer, uint32_t offset)
{
    /* No mapping closes it (0xF034). */
    if (offset == VIDEO_WINDOW_CLOSED) {
        return show_window(0, 0) != FALSE;
    }

    return show_window(viewer->mapping,
                       offset == VIDEO_WINDOW_OWN ? offset : DOS_VIEW_MEMORY + offset) != FALSE;
}

/* The console's title as it is to be, with the mark at its end while the viewer looks for it. */
static void put_title(const Viewer *viewer)
{
    char marked[DOS_VIEW_TITLE];

    if (viewer->looking) {
        dos_view_mark(marked, viewer->title, GetCurrentProcessId());
        SetConsoleTitleA(marked);
    } else {
        SetConsoleTitleA(viewer->title);
    }
}

/* The title without the mark, for the viewer's own window. */
static void tell_title(const Viewer *viewer)
{
    if (viewer->block != 0) {
        lstrcpyA(viewer->block->title, viewer->title);
        DOS_VIEW_FENCE();
        viewer->block->titled++;
    }
}

void viewer_title(Viewer *viewer, const char *title)
{
    lstrcpynA(viewer->title, title, sizeof(viewer->title));
    put_title(viewer);
    tell_title(viewer);
}

/* DOSVIEW.EXE from Windows' own directory, or from what the machine was started with. */
static void start(Viewer *viewer, BOOL console)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    char path[PATH_ROOM];
    char line[NAME_ROOM];
    char digits[DOS_VIEW_DIGITS + 1];
    UINT length = GetSystemDirectoryA(path, PATH_ROOM - sizeof("\\" DOS_VIEW_PROGRAM));

    viewer->started = TRUE;
    if (viewer->title[0] == '\0') {
        /* It answers what it copied, and ends that only where there is room (Q57). */
        DWORD titled = GetConsoleTitleA(viewer->title, sizeof(viewer->title) - 1);

        viewer->title[titled < sizeof(viewer->title) ? titled : 0] = '\0';
    }
    tell_title(viewer);
    viewer->block->console_ends = viewer->console_ends;
    viewer->looking = console;
    viewer->block->looked = !console;
    if (console) {
        put_title(viewer);
    }
    for (DWORD at = 0; at < sizeof(startup); at++) {
        ((char *) &startup)[at] = 0;
    }
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_FORCEOFFFEEDBACK;
    dos_view_digits(digits, GetCurrentProcessId());
    lstrcpyA(line, DOS_VIEW_PROGRAM " ");
    lstrcatA(line, digits);
    path[length < PATH_ROOM ? length : 0] = '\0';
    lstrcatA(path, "\\" DOS_VIEW_PROGRAM);
    if (CreateProcessA(path, line, 0, 0, FALSE, 0, 0, 0, &startup, &process) ||
        CreateProcessA(0, line, 0, 0, FALSE, 0, 0, 0, &startup, &process)) {
        CloseHandle(process.hThread);
        viewer->process = process.hProcess;
    } else if (viewer->looking) {
        viewer->looking = FALSE;
        put_title(viewer);
    }
}

static BOOL same_picture(const DosViewBlock *block, const Picture *picture, const uint32_t *colours)
{
    if (!block->shown || block->width != picture->width || block->height != picture->height ||
        block->across != picture->across || block->down != picture->down ||
        block->start != picture->start || block->pitch != picture->pitch ||
        block->wrap != picture->wrap || (block->whole_only != FALSE) != picture->whole_only) {
        return FALSE;
    }
    for (int pixel = 0; pixel < DOS_VIEW_COLOURS; pixel++) {
        if (block->colours[pixel] != colours[pixel]) {
            return FALSE;
        }
    }

    return TRUE;
}

void viewer_show(Viewer *viewer, const Picture *picture, const Vga *card, BOOL console)
{
    DosViewBlock *block = viewer->block;
    uint32_t colours[DOS_VIEW_COLOURS];

    if (block == 0) {
        return;
    }
    if (viewer->looking && block->looked) {
        viewer->looking = FALSE;
        put_title(viewer);
    }
    if (picture == NULL) {
        if (block->shown) {
            block->shown = FALSE;
            DOS_VIEW_FENCE();
            block->changes++;
        }
        return;
    }
    picture_colours(card, colours);
    if (!same_picture(block, picture, colours)) {
        block->width = picture->width;
        block->height = picture->height;
        block->across = picture->across;
        block->down = picture->down;
        block->start = picture->start;
        block->pitch = picture->pitch;
        block->wrap = picture->wrap;
        block->whole_only = picture->whole_only;
        for (int pixel = 0; pixel < DOS_VIEW_COLOURS; pixel++) {
            block->colours[pixel] = colours[pixel];
        }
        block->shown = TRUE;
        DOS_VIEW_FENCE();
        block->changes++;
    }
    if (!viewer->started) {
        start(viewer, console);
    }
}

BOOL viewer_record(Viewer *viewer, INPUT_RECORD *record_out)
{
    DosViewBlock *block = viewer->block;

    if (block == 0 || block->taken == block->put) {
        return FALSE;
    }
    DOS_VIEW_FENCE();
    *record_out = block->records[block->taken % DOS_VIEW_RECORDS];
    DOS_VIEW_FENCE();
    block->taken++;

    return TRUE;
}

BOOL viewer_gone(Viewer *viewer)
{
    if (viewer->process == 0 || WaitForSingleObject(viewer->process, 0) != WAIT_OBJECT_0) {
        return FALSE;
    }
    CloseHandle(viewer->process);
    viewer->process = 0;
    if (viewer->looking) {
        viewer->looking = FALSE;
        put_title(viewer);
    }

    return viewer->block->hidden != FALSE;
}

BOOL viewer_windowed(const Viewer *viewer)
{
    return viewer->process != 0 && viewer->block->windowed;
}

void viewer_end(Viewer *viewer, BOOL console_ends)
{
    if (viewer->block == 0) {
        return;
    }
    if (viewer->looking) {
        viewer->looking = FALSE;
        put_title(viewer);
    }
    viewer->block->console_ends = console_ends;
    viewer->block->shown = FALSE;
    DOS_VIEW_FENCE();
    viewer->block->changes++;
}

void viewer_finish(Viewer *viewer)
{
    viewer->block->finished = TRUE;
    DOS_VIEW_FENCE();
    viewer->block->changes++;
}

void viewer_wait(const Viewer *viewer)
{
    (void) WaitForSingleObject(viewer->process, INFINITE);
}
