/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * WinExec from 16-bit code (W1: Q101EXEC). Every child is a process of its
 * own, so the instance WinExec answers stands for it: a block of the task's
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

/*
 * WinExec(lpCmdLine, nCmdShow): the program, a bare name found as OpenFile
 * finds one and .EXE added to a name with none, started with the rest of
 * the line; its stand-in instance, or DOS's error below 32.
 */
cpu_next_t k16_WinExec(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 2);
    uint32_t length = 0;
    const char *line =
        cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length);
    char name[DOS_PATH_SIZE];
    char path[DOS_PATH_SIZE];
    char command[COMMAND_SIZE];
    uint32_t at = 0;
    uint32_t end = 0;
    bool dotted = false;
    bool directory = false;
    uint16_t attributes = 0;
    uint16_t error = ERROR_FILE_NOT_FOUND;
    W16Child *child = NULL;

    while (line != NULL && line[at] == ' ') {
        at++;
    }
    for (; line != NULL && line[at] != '\0' && line[at] != ' ' && end + 5U < sizeof(name); at++) {
        name[end++] = line[at];
        dotted = dotted || line[at] == '.';
        directory = directory || line[at] == '\\' || line[at] == ':';
        if (line[at] == '\\') {
            dotted = false;
        }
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

    uint32_t command_length = length_of(path);

    if (child == NULL || command_length + (length - at) + 1U > sizeof(command)) {
        w16_set_ax(regs, ERROR_NOT_ENOUGH_MEMORY);
        return CpuGoOn;
    }
    for (uint32_t i = 0; i <= command_length; i++) {
        command[i] = path[i];
    }
    for (uint32_t i = at; i <= length; i++) {
        command[command_length + i - at] = line[i];
    }
    if (!host->os->start_program(host->os_context, path, command, w16_arg16(host, regs, 0),
                                 &child->process, &child->kind, &error)) {
        w16_set_ax(regs, error);
        return CpuGoOn;
    }
    child->instance = w16_global_alloc(host->global, 0, 32);
    for (uint32_t i = 0; i <= command_length && i < sizeof(child->path); i++) {
        child->path[i] = path[i];
    }
    w16_set_ax(regs, child->instance);

    return CpuGoOn;
}
