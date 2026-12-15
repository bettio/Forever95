/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "console.h"

#include <stddef.h>

#include "libk.h"
#include "panic.h"
#include "physmap.h"
#include "scheduler.h"

_Static_assert(sizeof(Console) <= PHYS_FRAME_SIZE, "a console fits a page");
_Static_assert(sizeof(ConsoleBuffer) <= 2U * PHYS_FRAME_SIZE, "a screen buffer fits two pages");

/* The machine's consoles, in frames taken at boot; NULL before consoles_boot. */
static Console *consoles;
static ConsoleBuffer *buffers;
static const ConsoleViewHooks *view_hooks;

static bool take(PhysAllocator *allocator, uint32_t size, void **out)
{
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, size, PHYS_FRAME_SIZE, &range) != PhysOk) {
        return false;
    }
    *out = phys_to_virt(range.base);

    return true;
}

bool consoles_boot(PhysAllocator *allocator)
{
    void *console_frames;
    void *buffer_frames;

    if (!take(allocator, CONSOLE_CAPACITY * sizeof(Console), &console_frames) ||
        !take(allocator, CONSOLE_BUFFER_CAPACITY * sizeof(ConsoleBuffer), &buffer_frames)) {
        return false;
    }

    /* Frames taken at boot hold whatever was there before. */
    consoles = console_frames;
    buffers = buffer_frames;
    memset(consoles, 0, CONSOLE_CAPACITY * sizeof(Console));
    memset(buffers, 0, CONSOLE_BUFFER_CAPACITY * sizeof(ConsoleBuffer));

    return true;
}

uint32_t consoles_live(void)
{
    uint32_t live = 0;

    if (consoles == NULL) {
        return 0;
    }
    for (uint32_t i = 0; i < CONSOLE_CAPACITY; i++) {
        live += consoles[i].in_use ? 1U : 0U;
    }
    for (uint32_t i = 0; i < CONSOLE_BUFFER_CAPACITY; i++) {
        live += buffers[i].in_use ? 1U : 0U;
    }

    return live;
}

ConsoleBuffer *console_buffer_new(Console *console)
{
    for (uint32_t i = 0; i < CONSOLE_BUFFER_CAPACITY; i++) {
        ConsoleBuffer *buffer = &buffers[i];

        if (!buffer->in_use) {
            memset(buffer, 0, offsetof(ConsoleBuffer, cells));
            buffer->in_use = true;
            buffer->console = console;
            console_screen_init(&buffer->screen, buffer->cells, CONSOLE_SCREEN_DEFAULT_WIDTH,
                                CONSOLE_SCREEN_DEFAULT_HEIGHT);
            return buffer;
        }
    }

    return NULL;
}

Console *console_create(uint32_t owner_pid, const char *title)
{
    Console *console = NULL;

    for (uint32_t i = 0; i < CONSOLE_CAPACITY && console == NULL; i++) {
        console = consoles[i].in_use ? NULL : &consoles[i];
    }
    if (console == NULL) {
        return NULL;
    }

    ConsoleBuffer *active = console_buffer_new(console);

    if (active == NULL) {
        return NULL;
    }

    memset(console, 0, sizeof(*console));
    console->in_use = true;
    console->owner_pid = owner_pid;
    console->owner_alive = true;
    console->active = active;
    active->references = 1;
    console_input_init(&console->input);
    wait_queue_init(&console->readers);

    size_t length = strlen(title);

    if (length >= CONSOLE_TITLE_SIZE) {
        length = CONSOLE_TITLE_SIZE - 1U;
    }
    memcpy(console->title, title, length);
    console->title[length] = '\0';

    return console;
}

static void free_if_unnamed(Console *console)
{
    if (console->ended && console->references == 0) {
        console->in_use = false;
    }
}

static void free_buffer_if_unnamed(ConsoleBuffer *buffer)
{
    if (buffer->references == 0) {
        buffer->in_use = false;
        buffer->console = NULL;
    }
}

void console_wake_readers(Console *console)
{
    Thread *waiter;

    while ((waiter = wait_queue_pop(&console->readers)) != NULL) {
        scheduler_wake(waiter, 0);
    }
}

/* Its buffers go stale, the active one is no longer held by it, and its readers find it gone. */
static void end(Console *console)
{
    ConsoleBuffer *active = console->active;

    console->ended = true;
    console_wake_readers(console);
    /* What is left of a line goes out as the standard output's device lets it go at an end. */
    if (console->mirrored) {
        char_device_flush(&console->mirror);
    }
    console->active = NULL;
    for (uint32_t i = 0; i < CONSOLE_BUFFER_CAPACITY; i++) {
        if (buffers[i].in_use && buffers[i].console == console) {
            buffers[i].console = NULL;
        }
    }
    if (active != NULL) {
        console_buffer_release(active);
    }
    free_if_unnamed(console);
}

void console_show(Console *console, bool mirrored)
{
    console->shown = true;
    console->mirrored = mirrored;
    char_device_init(&console->mirror, true);
}

bool console_raw_push(Console *console, const ConsoleRecord *record)
{
    if (console->raw_count == CONSOLE_RAW_RECORDS) {
        return false;
    }
    console->raw[(console->raw_head + console->raw_count) % CONSOLE_RAW_RECORDS] = *record;
    console->raw_count++;

    return true;
}

uint32_t console_raw_take(Console *console, ConsoleRecord *out, uint32_t count)
{
    uint32_t taken = 0;

    while (taken < count && console->raw_count != 0) {
        out[taken++] = console->raw[console->raw_head];
        console->raw_head = (console->raw_head + 1U) % CONSOLE_RAW_RECORDS;
        console->raw_count--;
    }

    return taken;
}

void console_mirror(Console *console, const uint8_t *bytes, uint32_t count)
{
    uint32_t accepted = 0;

    if (console->mirrored) {
        (void) char_device_write(&console->mirror, bytes, count, &accepted);
    }
}

void consoles_set_view_hooks(const ConsoleViewHooks *hooks)
{
    view_hooks = hooks;
}

void console_changed(const Console *console)
{
    if (view_hooks != NULL && console->view_pid != 0) {
        view_hooks->changed(console->view_pid);
    }
}

void console_titled(const Console *console)
{
    if (view_hooks != NULL && console->view_pid != 0) {
        view_hooks->titled(console->view_pid, console->title);
    }
}

uint32_t console_reported_pid(uint32_t pid)
{
    for (uint32_t i = 0; consoles != NULL && pid != 0 && i < CONSOLE_CAPACITY; i++) {
        if (consoles[i].in_use && consoles[i].view_pid == pid) {
            return consoles[i].owner_pid;
        }
    }

    return pid;
}

bool console_view_told_end(uint32_t view_pid)
{
    return view_hooks != NULL && view_hooks->ended(view_pid);
}

bool console_gone(const Console *console)
{
    return console->ended && !console->owner_alive;
}

/* A console with a view is done with it once it has ended and its owner has gone too. */
static uint32_t view_to_end(const Console *console)
{
    return console_gone(console) ? console->view_pid : 0;
}

void console_owner_gone(uint32_t owner_pid, void (*end_view)(uint32_t view_pid))
{
    for (uint32_t i = 0; consoles != NULL && i < CONSOLE_CAPACITY; i++) {
        Console *console = &consoles[i];

        if (!console->in_use || console->owner_pid != owner_pid || !console->owner_alive) {
            continue;
        }
        console->owner_alive = false;

        uint32_t view = view_to_end(console);

        if (view != 0) {
            end_view(view);
        }
    }
}

console_key_result_t console_key(Console *console, const ConsoleKey *key)
{
    console_key_result_t result = console_input_key(&console->input, key);

    if (result == ConsoleKeyQueued) {
        console_wake_readers(console);
    }

    return result;
}

void console_set_active(Console *console, ConsoleBuffer *buffer)
{
    ConsoleBuffer *before = console->active;

    if (before == buffer) {
        return;
    }
    buffer->references++;
    console->active = buffer;
    if (before != NULL) {
        console_buffer_release(before);
    }
}

void console_attach(Console *console)
{
    console->clients++;
}

uint32_t console_detach(Console *console)
{
    if (console->clients == 0) {
        panic("a process left a console it was not attached to");
    }
    console->clients--;
    if (console->clients != 0) {
        return 0;
    }

    uint32_t view = console->owner_alive ? 0 : console->view_pid;

    end(console);

    return view;
}

void console_hold(Console *console)
{
    console->references++;
}

void console_release(Console *console)
{
    if (console->references == 0) {
        panic("a console input handle was closed that held no reference");
    }
    console->references--;
    free_if_unnamed(console);
}

void console_buffer_hold(ConsoleBuffer *buffer)
{
    buffer->references++;
}

void console_buffer_release(ConsoleBuffer *buffer)
{
    if (buffer->references == 0) {
        panic("a screen buffer handle was closed that held no reference");
    }
    buffer->references--;
    free_buffer_if_unnamed(buffer);
}

void console_title_of_program(const char *path, char *out)
{
    const char *name = path;
    size_t length = 0;

    for (const char *at = path; *at != '\0'; at++) {
        if (*at == '\\' || *at == '/' || *at == ':') {
            name = at + 1;
        }
    }
    while (name[length] != '\0' && name[length] != '.' && length + 1U < CONSOLE_TITLE_SIZE) {
        length++;
    }
    memcpy(out, name, length);
    out[length] = '\0';
}
