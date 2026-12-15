/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _CONSOLE_H_
#define _CONSOLE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "char_device.h"
#include "console_input.h"
#include "console_screen.h"
#include "phys.h"
#include "wait_queue.h"

/*
 * The machine's consoles (ADR-170). A console has an input and an active
 * screen buffer, a title, and the processes attached to it, which share it;
 * it ends when the last of them leaves, and from then on every handle to it
 * fails as Windows 95's did after FreeConsole (Q57CON `after`). Handles name
 * a console's input or one of its screen buffers, and each holds what it
 * names, so a slot is used again only once nothing names it.
 *
 * Everything is taken at boot, so no run grows the kernel's memory.
 */

#define CONSOLE_CAPACITY 24U
#define CONSOLE_BUFFER_CAPACITY 24U
#define CONSOLE_TITLE_SIZE 256U

typedef struct Console Console;

/* The raw keys a console holds for its DOS host, as a keyboard holds what is not read yet. */
#define CONSOLE_RAW_RECORDS 32U

typedef struct ConsoleBuffer
{
    bool in_use;
    /* Handles naming it, and its console while it is the active one. */
    uint32_t references;
    /* NULL once its console has ended: every call on it then fails. */
    Console *console;
    ConsoleScreen screen;
    ConsoleCell cells[CONSOLE_SCREEN_MAX_CELLS];
} ConsoleBuffer;

struct Console
{
    bool in_use;
    bool ended;
    /* Handles naming its input, and threads waiting on it. */
    uint32_t references;
    /* The processes attached to it. */
    uint32_t clients;
    /* The process it was made for. */
    uint32_t owner_pid;
    ConsoleBuffer *active;
    ConsoleInput input;
    WaitQueue readers;
    char title[CONSOLE_TITLE_SIZE];
    /*
     * A shown console has a window, when the boot holds CONSOLE.EXE, drawn
     * by the view the kernel starts for it (ADR-171). A mirrored one is a
     * program's standard output, and what is written onto it goes to the
     * serial line too, as the standard output's device writes it, so a run
     * headless reads the same.
     */
    bool shown;
    bool mirrored;
    CharDevice mirror;
    /* The view's process, attached as its viewer, or 0. */
    uint32_t view_pid;
    /* Whether the process it was made for still runs: the view stays while it does. */
    bool owner_alive;
    /*
     * A DOS host's raw keys (ADR-308): the process that took them, or 0, and
     * the records the viewer gave for it, whole, apart from the input's own
     * queue, which the console's programs go on writing into and reading.
     */
    uint32_t raw_pid;
    ConsoleRecord raw[CONSOLE_RAW_RECORDS];
    uint32_t raw_head;
    uint32_t raw_count;
    /*
     * What a DOS host last told the console's window (ADR-320): a word one of
     * the console's programs leaves and its viewer reads. Nothing here reads
     * it.
     */
    uint32_t host_word;
};

/*
 * How the kernel tells a console's view, which another layer draws: that
 * what it shows changed, that its title did, and that the console has
 * ended, which answers whether the view had a window to tell. None may
 * block or call into a program. A build without a window system has none.
 */
typedef struct
{
    void (*changed)(uint32_t view_pid);
    void (*titled)(uint32_t view_pid, const char *title);
    bool (*ended)(uint32_t view_pid);
} ConsoleViewHooks;

/**
 * @brief Take the consoles' memory at boot
 */
bool consoles_boot(PhysAllocator *allocator);

/**
 * @brief How many consoles and screen buffers are in use
 *
 * Nothing outlives the processes of a run, so this is 0 after each one.
 */
uint32_t consoles_live(void);

/**
 * @brief A new console with a blank active buffer
 *
 * @param title Its first title; cut to fit
 * @return The console, with no client yet, or NULL when every slot is taken
 */
Console *console_create(uint32_t owner_pid, const char *title);

/**
 * @brief A new blank screen buffer for a console, which no handle names yet
 *
 * @return The buffer, or NULL when every slot is taken
 */
ConsoleBuffer *console_buffer_new(Console *console);

/**
 * @brief Make a buffer its console's active one, the one CONOUT$ opens and the window shows
 */
void console_set_active(Console *console, ConsoleBuffer *buffer);

/**
 * @brief Give a console a window, and mirror it to the serial line when it is
 *        a program's standard output
 */
void console_show(Console *console, bool mirrored);

/**
 * @brief Set how views are told; NULL for none
 */
void consoles_set_view_hooks(const ConsoleViewHooks *hooks);

/**
 * @brief Tell a console's view that what it shows changed
 */
void console_changed(const Console *console);

/**
 * @brief Tell a console's view that its title changed
 */
void console_titled(const Console *console);

/**
 * @brief The process a window of @p pid is reported to belong to
 *
 * A console's window belongs to its view, but Windows 95 says it is the
 * console's own program's (Q57CON `own`): the owner's pid for a view, any
 * other pid as it is.
 */
uint32_t console_reported_pid(uint32_t pid);

/**
 * @brief Tell a view that its console has ended, for it to close its window
 *
 * @return Whether the view had a window to tell; with none, or with no
 *         window system, its end is the caller's to make
 */
bool console_view_told_end(uint32_t view_pid);

/**
 * @brief Whether a console has ended and its owner gone: its view's time to go
 */
bool console_gone(const Console *console);

/**
 * @brief The process made for consoles that ended: whose views can go now
 *
 * @param end_view Called with each view's pid that is to end
 */
void console_owner_gone(uint32_t owner_pid, void (*end_view)(uint32_t view_pid));

/**
 * @brief Mirror text written onto a shown console's screen buffer
 */
void console_mirror(Console *console, const uint8_t *bytes, uint32_t count);

/**
 * @brief Keep a raw key for the console's DOS host
 *
 * @return false when the ring is full, the key dropped as a keyboard drops one
 */
bool console_raw_push(Console *console, const ConsoleRecord *record);

/**
 * @brief Up to @p count raw keys, oldest first
 *
 * @return How many were taken
 */
uint32_t console_raw_take(Console *console, ConsoleRecord *out, uint32_t count);

/**
 * @brief Count one more process attached
 */
void console_attach(Console *console);

/**
 * @brief Count one process less; the last one leaving ends the console
 *
 * @return The pid of the console's view, when the console ended with its
 *         owner gone and the view is to end too, or 0
 */
uint32_t console_detach(Console *console);

/**
 * @brief A key the console's window received: records made of it as
 *        Windows 95 made them, and the console's readers woken for them
 *
 * @return What the key made; Ctrl+C and Ctrl+Break in processed mode are
 *         for the caller to raise as control events
 */
console_key_result_t console_key(Console *console, const ConsoleKey *key);

/**
 * @brief Wake every thread waiting on the console's input, to look again
 */
void console_wake_readers(Console *console);

/**
 * @brief One more handle, or waiting thread, names the console's input
 */
void console_hold(Console *console);

/**
 * @brief One handle less names the console's input
 */
void console_release(Console *console);

/**
 * @brief One more handle names a screen buffer
 */
void console_buffer_hold(ConsoleBuffer *buffer);

/**
 * @brief One handle less names a screen buffer
 */
void console_buffer_release(ConsoleBuffer *buffer);

/**
 * @brief The console's title, a module's file name without its folder or extension
 *
 * Windows 95 titles a console after its program (Q57CON `gettitle0`).
 *
 * @param out CONSOLE_TITLE_SIZE bytes
 */
void console_title_of_program(const char *path, char *out);

#ifdef __cplusplus
}
#endif

#endif /* _CONSOLE_H_ */
