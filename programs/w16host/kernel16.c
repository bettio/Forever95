/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* KERNEL's entries: a task's start, and DOS through DOS3Call (W1 §1). */

#include "w16_handlers.h"

#include "dos_calls.h"
#include "segments.h"

#define RETURN_ADDRESS 4U

uint16_t w16_arg16(W16Host *host, const GuestRegs *regs, uint32_t at)
{
    uint16_t value = 0;

    (void) cpu_read16(host->vm, regs->ss, ((regs->esp & 0xFFFFU) + RETURN_ADDRESS + at) & 0xFFFFU,
                      &value);

    return value;
}

uint32_t w16_arg32(W16Host *host, const GuestRegs *regs, uint32_t at)
{
    return (uint32_t) w16_arg16(host, regs, at) | ((uint32_t) w16_arg16(host, regs, at + 2U) << 16);
}

void w16_set_ax(GuestRegs *regs, uint16_t value)
{
    regs->eax = (regs->eax & 0xFFFF0000UL) | value;
}

void w16_set_dx_ax(GuestRegs *regs, uint32_t value)
{
    w16_set_ax(regs, (uint16_t) (value & 0xFFFFU));
    regs->edx = (regs->edx & 0xFFFF0000UL) | (value >> 16);
}

/* InitTask: register-based; AX 0 tells the startup it failed. */
cpu_next_t k16_InitTask(W16Host *host, GuestRegs *regs)
{
    if (!w16_init_task(host->vm, &host->task, regs)) {
        w16_set_ax(regs, 0);
    }

    return cpu_far_return(host->vm, regs, 0) ? CpuGoOn : CpuStop;
}

/* WaitEvent(hTask): one task to a process, so nothing ever waits (PROVISIONAL). */
cpu_next_t k16_WaitEvent(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_wait_event(&host->task));

    return CpuGoOn;
}

/*
 * DOS3Call: INT 21h's registers in, its answers out, the flags included, as a
 * raw INT 21h's (W1: the two answer alike).
 */
cpu_next_t k16_DOS3Call(W16Host *host, GuestRegs *regs)
{
    if (dos_int21(host->vm, regs) != CpuGoOn) {
        return CpuStop;
    }

    return cpu_far_return(host->vm, regs, 0) ? CpuGoOn : CpuStop;
}

/* GetCurrentTask: the task's database; DX the first task's, the same one, one task a process. */
cpu_next_t k16_GetCurrentTask(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, ((uint32_t) host->task.htask << 16) | host->task.htask);

    return CpuGoOn;
}

/* GetCurrentPDB: the task's PSP. */
cpu_next_t k16_GetCurrentPDB(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, host->task.psp);

    return CpuGoOn;
}

/* Whether @p handle names the task's module: its handle, or its instance. */
static bool own_module(const W16Host *host, uint16_t handle)
{
    return handle != 0 && (handle == host->module || handle == host->task.hinstance);
}

const char *w16_module_path(W16Host *host, uint16_t handle)
{
    int32_t library = w16_library_of(host, handle);
    w16_module_t system;

    if (w16_system_of(host, handle, &system)) {
        return w16_system_path(host, system);
    }

    return library >= 0               ? host->libraries[library]->path
           : own_module(host, handle) ? host->path
                                      : NULL;
}

/* The module's name, read from its file, against the NUL-ended @p name, case ignored. */
static bool module_named(const W16Host *host, const char *name, uint32_t length)
{
    const char *own;
    uint32_t own_length;

    if (!w16_ne_module_name(host->ne, &own, &own_length) || own_length != length) {
        return false;
    }
    for (uint32_t at = 0; at < length; at++) {
        char a = own[at];
        char b = name[at];

        if (a >= 'a' && a <= 'z') {
            a = (char) (a - 'a' + 'A');
        }
        if (b >= 'a' && b <= 'z') {
            b = (char) (b - 'a' + 'A');
        }
        if (a != b) {
            return false;
        }
    }

    return true;
}

/*
 * GetModuleHandle(lpModuleName): the module whose name is given, or, with a
 * selector of 0, the module of the instance in the offset (PROVISIONAL: a
 * file name is looked for among the system's modules alone).
 */
cpu_next_t k16_GetModuleHandle(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint32_t length = 0;
    const char *name = (far >> 16) != 0
                           ? cpu_string_at(host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, &length)
                           : NULL;
    bool found = (far >> 16) == 0 ? own_module(host, (uint16_t) (far & 0xFFFFU))
                                  : name != NULL && module_named(host, name, length);
    int32_t library = (far >> 16) == 0 ? w16_library_of(host, (uint16_t) (far & 0xFFFFU))
                      : name != NULL   ? w16_library_called(host, name, length)
                                       : -1;
    w16_module_t system;
    bool is_system =
        !found && library < 0 &&
        ((far >> 16) == 0 ? w16_system_of(host, (uint16_t) (far & 0xFFFFU), &system)
                          : name != NULL && w16_system_named(name, length, false, &system));

    w16_set_ax(regs, found          ? host->module
                     : library >= 0 ? host->libraries[library]->loaded.module
                     : is_system    ? w16_system_handle(host, system, false)
                                    : 0);

    return CpuGoOn;
}

/* GetModuleUsage(hModule): 1 for the task's own module, which its one task uses, and the
 * system's. */
/*
 * GetInstanceData(hInstance, npbData, cbData): the bytes copied from an
 * instance's data to the same place in the program's own. A task is alone in
 * its process and never hears of another instance (hPrevInstance is 0), so
 * the one instance there is to copy from is its own.
 */
cpu_next_t k16_GetInstanceData(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs,
               w16_arg16(host, regs, 4) == host->task.hinstance ? w16_arg16(host, regs, 0) : 0U);

    return CpuGoOn;
}

cpu_next_t k16_GetModuleUsage(W16Host *host, GuestRegs *regs)
{
    uint16_t handle = w16_arg16(host, regs, 0);
    int32_t library = w16_library_of(host, handle);

    W16Child *child = w16_child_of(host, handle);
    w16_module_t system;

    w16_set_ax(regs, own_module(host, handle) || w16_system_of(host, handle, &system) ? 1U
                     : library >= 0  ? host->libraries[library]->usage
                     : child != NULL ? w16_child_usage(host, child)
                                     : 0U);

    return CpuGoOn;
}

/*
 * GetModuleFileName(hModule, lpFilename, nSize): the program's path, its
 * short form, cut to nSize - 1 bytes and NUL-ended; the bytes copied.
 */
cpu_next_t k16_GetModuleFileName(W16Host *host, GuestRegs *regs)
{
    uint16_t size = w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    uint16_t length = 0;

    W16Child *child = w16_child_of(host, w16_arg16(host, regs, 6));
    char child_path[W16_LIBRARY_PATH_SIZE];
    const char *path = w16_module_path(host, w16_arg16(host, regs, 6));

    if (path == NULL && child != NULL) {
        path = child_path;
        (void) w16_child_path(host, child, child_path, sizeof(child_path));
    }

    if (size != 0 && path != NULL) {
        while (path[length] != '\0' && length + 1U < size) {
            length++;
        }
        if (!cpu_write(host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, path, length) ||
            !cpu_write(host->vm, (uint16_t) (far >> 16), (far + length) & 0xFFFFU, "", 1)) {
            length = 0;
        }
    }
    w16_set_ax(regs, length);

    return CpuGoOn;
}

/* GetDOSEnvironment: the task's environment, at its selector's start. */
cpu_next_t k16_GetDOSEnvironment(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, (uint32_t) host->task.environment << 16);

    return CpuGoOn;
}

/* lstrlen(lpString): its bytes before the NUL; 0 for a string that cannot be read. */
cpu_next_t k16_lstrlen(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint32_t length = 0;

    if (cpu_string_at(host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, &length) == NULL) {
        length = 0;
    }
    w16_set_ax(regs, (uint16_t) length);

    return CpuGoOn;
}

/* GetVersion: Windows 3.95 in AX, as Windows 95 tells a 16-bit program, and DOS 7.10 in DX (W1). */
cpu_next_t k16_GetVersion(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_dx_ax(regs, W16_VERSION);

    return CpuGoOn;
}

/* GetWinFlags: __WINFLAGS's value (PROVISIONAL: a 386 would be told CPU486 too). */
cpu_next_t k16_GetWinFlags(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_dx_ax(regs, W16_WINFLAGS);

    return CpuGoOn;
}

bool k16_constant(uint16_t ordinal, uint16_t *value_out)
{
    switch (ordinal) {
    case W16_KERNEL_AHSHIFT:
        *value_out = W16_AHSHIFT;
        return true;
    case W16_KERNEL_AHINCR:
        *value_out = 1U << W16_AHSHIFT;
        return true;
    case W16_KERNEL_WINFLAGS:
        *value_out = W16_WINFLAGS;
        return true;
    default:
        *value_out = 0;
        return false;
    }
}

/* FatalAppExit(wAction, lpMessageText): the message in a box, then the task's end (PROVISIONAL). */
cpu_next_t k16_FatalAppExit(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint32_t length = 0;
    const char *text = cpu_string_at(host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, &length);

    (void) host->os->message_box(host->os_context, 0, text != NULL ? text : "", NULL, 0);

    return w16_end(host, W16_EXIT_FATAL);
}

/* A descriptor's high doubleword: present, a segment of the program's, code. */
#define CODE_DESCRIPTOR 0x00009800UL

/* Whether @p far's segment lacks some of the @p size bytes there, to be read or written. No bytes
 * are always there, even at NULL. */
static bool is_bad(W16Host *host, uint32_t far, uint32_t size, bool write)
{
    return size != 0 && cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, size,
                                    write) == NULL;
}

/* IsBadReadPtr and IsBadWritePtr (lp, cb). */
cpu_next_t k16_IsBadReadPtr(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, is_bad(host, w16_arg32(host, regs, 2), w16_arg16(host, regs, 0), false));

    return CpuGoOn;
}

cpu_next_t k16_IsBadWritePtr(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, is_bad(host, w16_arg32(host, regs, 2), w16_arg16(host, regs, 0), true));

    return CpuGoOn;
}

/* IsBadHugeReadPtr and IsBadHugeWritePtr (lp, cb): past 64 KB too, as the first selector reaches.
 */
cpu_next_t k16_IsBadHugeReadPtr(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, is_bad(host, w16_arg32(host, regs, 4), w16_arg32(host, regs, 0), false));

    return CpuGoOn;
}

cpu_next_t k16_IsBadHugeWritePtr(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, is_bad(host, w16_arg32(host, regs, 4), w16_arg32(host, regs, 0), true));

    return CpuGoOn;
}

/* IsBadStringPtr(lpsz, cchMax): bad when no NUL can be read within so many bytes (run.w16_asks). */
cpu_next_t k16_IsBadStringPtr(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 2);
    uint32_t offset = far & DOS_OFFSET_MASK;
    uint16_t most = w16_arg16(host, regs, 0);
    uint8_t byte = 1;

    for (uint32_t at = 0; byte != 0 && at < most && offset + at <= DOS_OFFSET_MASK; at++) {
        if (!cpu_read(host->vm, (uint16_t) (far >> 16), offset + at, &byte, 1)) {
            break;
        }
    }
    w16_set_ax(regs, byte != 0 ? 1U : 0U);

    return CpuGoOn;
}

/* IsBadCodePtr(lpfn): whether it is anything but a place in a code segment. */
cpu_next_t k16_IsBadCodePtr(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    CpuDescriptor descriptor;

    w16_set_ax(regs, is_bad(host, far, 1, false) ||
                         !cpu_segment_get(host->vm, (uint16_t) (far >> 16), &descriptor) ||
                         (descriptor.high & CODE_DESCRIPTOR) != CODE_DESCRIPTOR);

    return CpuGoOn;
}

/* A PSP's table of file handles: how many it has room for, and where it is. */
#define PSP_HANDLE_COUNT 0x32U
#define PSP_HANDLE_TABLE 0x34U
#define HANDLES_MOST 255U
#define HANDLE_FREE 0xFFU

/*
 * SetHandleCount(cHandles): room for as many files, 255 at most and never
 * fewer than before; the room there is. To grow, the task's table of handles
 * moves to a block of its own.
 */
cpu_next_t k16_SetHandleCount(W16Host *host, GuestRegs *regs)
{
    uint32_t wanted = w16_arg16(host, regs, 0);
    uint16_t psp = host->task.psp;
    uint8_t table[HANDLES_MOST];
    uint16_t count = 0;
    uint16_t offset = 0;
    uint16_t segment = 0;

    wanted = wanted < HANDLES_MOST ? wanted : HANDLES_MOST;
    if (!cpu_low_read16(host->vm, psp, PSP_HANDLE_COUNT, &count) ||
        !cpu_low_read16(host->vm, psp, PSP_HANDLE_TABLE, &offset) ||
        !cpu_low_read16(host->vm, psp, PSP_HANDLE_TABLE + 2U, &segment)) {
        w16_set_ax(regs, 0);
        return CpuGoOn;
    }
    for (uint32_t at = 0; at < sizeof(table); at++) {
        table[at] = HANDLE_FREE;
    }
    if (wanted > count && cpu_read(host->vm, segment, offset, table, count)) {
        uint16_t block = w16_global_alloc(host->global, 0, wanted);
        uint16_t selector = w16_global_selector(block);
        const uint8_t place[4] = {0, 0, (uint8_t) selector, (uint8_t) (selector >> 8)};
        const uint8_t room[2] = {(uint8_t) wanted, 0};

        if (block != 0 && cpu_write(host->vm, selector, 0, table, wanted) &&
            cpu_write(host->vm, psp, PSP_HANDLE_TABLE, place, sizeof(place)) &&
            cpu_write(host->vm, psp, PSP_HANDLE_COUNT, room, sizeof(room))) {
            count = (uint16_t) wanted;
        }
    }
    w16_set_ax(regs, count);

    return CpuGoOn;
}

/* InquireSystem's questions: how long a tick of its timers is, and what a drive is. */
#define SYSTEM_TICK 0U
#define SYSTEM_TICK_MICROSECONDS 55000U
#define DRIVE_FIXED16 3U

/*
 * SYSTEM's InquireSystem(nCode, nDrive): a timer's tick, or 3 for a fixed
 * disk, nDrive 0 for A:. Of any other drive Windows 95 says 0, a diskette's
 * too (run.w16_sysdrv; PROVISIONAL for a CD-ROM's).
 */
cpu_next_t sy16_InquireSystem(W16Host *host, GuestRegs *regs)
{
    uint32_t answer = SYSTEM_TICK_MICROSECONDS;

    if (w16_arg16(host, regs, 2) != SYSTEM_TICK) {
        answer = host->os->drive_type(host->os_context, (uint8_t) w16_arg16(host, regs, 0));
        answer = answer == DRIVE_FIXED16 ? answer : 0;
    }
    w16_set_dx_ax(regs, answer);

    return CpuGoOn;
}

/* SYSTEM's GetSystemMSecCount(): GetTickCount's count. */
cpu_next_t sy16_GetSystemMSecCount(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, host->os->tick_count(host->os_context));

    return CpuGoOn;
}
