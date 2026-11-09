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
     * A shown console is the one a program's output goes to, and what is
     * written onto it is mirrored to the serial line as the standard
     * output's device writes it, so a run headless reads the same.
     */
    bool shown;
    CharDevice mirror;
};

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
 * @brief Make a console the one its program's output goes to, mirrored to the serial line
 */
void console_show(Console *console);

/**
 * @brief Mirror text written onto a shown console's screen buffer
 */
void console_mirror(Console *console, const uint8_t *bytes, uint32_t count);

/**
 * @brief Count one more process attached
 */
void console_attach(Console *console);

/**
 * @brief Count one process less; the last one leaving ends the console
 */
void console_detach(Console *console);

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
