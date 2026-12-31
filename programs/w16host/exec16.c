/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * WinExec and LoadModule from 16-bit code (W1: Q101EXEC). Every child is a
 * process of its own, so the instance they answer stands for it: a block of the task's
 * global heap (an even handle, as Windows 95's were). Through it a 16-bit
 * child shows its path and a usage of 1 until it ends, a DOS child
 * WinOldAp's module and 1 while it lives, a 32-bit child an empty name and
 * 0 at once, as Windows 95 showed them (PROVISIONAL: one process a task).
 */

#include "w16_handlers.h"

#include <stddef.h>

#include "dos_calls.h"

#define ERROR_FILE_NOT_FOUND 2U
#define ERROR_NOT_ENOUGH_MEMORY 8U
#define COMMAND_SIZE 256U
#define WINOLDAP "\\WINOA386.MOD"

static uint32_t length_of(const char *text)
{
    uint32_t length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

W16Child *w16_child_of(W16Host *host, uint16_t instance)
{
    for (uint32_t at = 0; instance != 0 && at < W16_CHILDREN; at++) {
        if (host->children[at].instance == instance) {
            return &host->children[at];
        }
    }

    return NULL;
}

uint16_t w16_child_usage(W16Host *host, const W16Child *child)
{
    if (child->kind == W16ChildWin32) {
        return 0;
    }

    return host->os->process_alive(host->os_context, child->process) ? 1U : 0U;
}

/* What GetModuleFileName shows of a child: a DOS one is WinOldAp's, a 32-bit one nothing. */
uint32_t w16_child_path(W16Host *host, const W16Child *child, char *out, uint32_t size)
{
    uint32_t length = 0;

    out[0] = '\0';
    if (child->kind == W16ChildWin16) {
        for (; child->path[length] != '\0' && length + 1U < size; length++) {
            out[length] = child->path[length];
        }
        out[length] = '\0';
    } else if (child->kind == W16ChildDos) {
        length = host->os->system_directory(host->os_context, out, size);
        for (uint32_t at = 0; WINOLDAP[at] != '\0' && length + 1U < size; at++) {
            out[length++] = WINOLDAP[at];
        }
        out[length] = '\0';
    }

    return length;
}

/* A program started, @p name found as OpenFile finds one when it has no directory, with the @p
 * length characters of @p tail after a blank: its stand-in instance in AX, or DOS's error below 32.
 */
static cpu_next_t start(W16Host *host, GuestRegs *regs, const char *name, const char *tail,
                        uint32_t length, uint16_t show)
{
    char path[DOS_PATH_SIZE];
    char command[COMMAND_SIZE];
    bool directory = false;
    uint16_t attributes = 0;
    uint16_t error = ERROR_FILE_NOT_FOUND;
    W16Child *child = NULL;
    uint32_t path_length;

    for (uint32_t at = 0; name[at] != '\0'; at++) {
        directory = directory || name[at] == '\\' || name[at] == ':';
    }
    if (directory) {
        (void) host->os->full_path(host->os_context, name, path, sizeof(path));
    } else {
        w16_search(host, name, path, sizeof(path));
    }
    if (!host->dos.os->path_attributes(host->dos.os_context, path, false, &attributes, &error)) {
        w16_set_ax(regs, error);
        return CpuGoOn;
    }
    for (uint32_t slot = 0; slot < W16_CHILDREN && child == NULL; slot++) {
        if (host->children[slot].instance == 0) {
            child = &host->children[slot];
        }
    }
    path_length = length_of(path);
    if (child == NULL || path_length + length + 2U > sizeof(command)) {
        w16_set_ax(regs, ERROR_NOT_ENOUGH_MEMORY);
        return CpuGoOn;
    }
    for (uint32_t at = 0; at < path_length; at++) {
        command[at] = path[at];
    }
    command[path_length] = length != 0 ? ' ' : '\0';
    for (uint32_t at = 0; at < length; at++) {
        command[path_length + 1U + at] = tail[at];
    }
    command[path_length + 1U + length] = '\0';
    if (!host->os->start_program(host->os_context, path, command, show, &child->process,
                                 &child->kind, &error)) {
        w16_set_ax(regs, error);
        return CpuGoOn;
    }
    child->instance = w16_global_alloc(host->global, 0, 32);
    for (uint32_t at = 0; at <= path_length && at < sizeof(child->path); at++) {
        child->path[at] = path[at];
    }
    w16_set_ax(regs, child->instance);

    return CpuGoOn;
}

/*
 * WinExec(lpCmdLine, nCmdShow): the program, .EXE added to a name with none,
 * started with the rest of the line.
 */
cpu_next_t k16_WinExec(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 2);
    uint32_t length = 0;
    const char *line =
        cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length);
    char name[DOS_PATH_SIZE];
    uint32_t at = 0;
    uint32_t end = 0;
    bool dotted = false;

    while (line != NULL && line[at] == ' ') {
        at++;
    }
    for (; line != NULL && line[at] != '\0' && line[at] != ' ' && end + 5U < sizeof(name); at++) {
        name[end++] = line[at];
        dotted = line[at] != '\\' && (dotted || line[at] == '.');
    }
    if (end == 0) {
        w16_set_ax(regs, ERROR_FILE_NOT_FOUND);
        return CpuGoOn;
    }
    if (!dotted) {
        name[end++] = '.';
        name[end++] = 'E';
        name[end++] = 'X';
        name[end++] = 'E';
    }
    name[end] = '\0';
    if (at < length) {
        at++;
    }

    return start(host, regs, name, line + at, length - at, w16_arg16(host, regs, 0));
}

/* LoadModule's block: an environment, the command's tail behind a byte with its length, and where
 * two words say how the window is shown, the second of them. */
#define MODULE_TAIL 2U
#define MODULE_SHOW 6U
#define SHOW_COMMAND 2U
#define SW_SHOWNORMAL 1U

/*
 * LoadModule(lpszModuleName, lpvParameterBlock): the program of just that
 * name, with what the block has for it. PROVISIONAL: an environment of the
 * block's own is not handed on, and a block of -1, which asks for a library,
 * is refused.
 */
cpu_next_t k16_LoadModule(W16Host *host, GuestRegs *regs)
{
    uint32_t block_far = w16_arg32(host, regs, 0);
    uint32_t name_far = w16_arg32(host, regs, 4);
    uint16_t selector = (uint16_t) (block_far >> 16);
    uint32_t offset = block_far & DOS_OFFSET_MASK;
    uint32_t length = 0;
    const char *name =
        cpu_string_at(host->vm, (uint16_t) (name_far >> 16), name_far & DOS_OFFSET_MASK, &length);
    uint32_t tail_far = 0;
    uint32_t show_far = 0;
    uint16_t show = SW_SHOWNORMAL;
    uint8_t tail_length = 0;
    const char *tail = NULL;

    if (name == NULL || length == 0 || length >= DOS_PATH_SIZE ||
        !cpu_read(host->vm, selector, offset + MODULE_TAIL, &tail_far, sizeof(tail_far)) ||
        !cpu_read(host->vm, selector, offset + MODULE_SHOW, &show_far, sizeof(show_far))) {
        w16_set_ax(regs, name == NULL || length == 0 ? ERROR_FILE_NOT_FOUND : 0U);
        return CpuGoOn;
    }
    if (show_far != 0) {
        (void) cpu_read16(host->vm, (uint16_t) (show_far >> 16),
                          (show_far & DOS_OFFSET_MASK) + SHOW_COMMAND, &show);
    }
    if (tail_far != 0 &&
        cpu_read(host->vm, (uint16_t) (tail_far >> 16), tail_far & DOS_OFFSET_MASK, &tail_length,
                 1) &&
        tail_length != 0) {
        tail = cpu_host_at(host->vm, (uint16_t) (tail_far >> 16), (tail_far & DOS_OFFSET_MASK) + 1U,
                           tail_length, false);
    }

    return start(host, regs, name, tail, tail != NULL ? tail_length : 0U, show);
}
