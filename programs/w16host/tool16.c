/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * TOOLHELP's walk over the tasks, and what it says of the memory. A task is a
 * process here (ADR-276), so the others are the programs KERNEL32's snapshot
 * has, each named by its process's number, as GetWindowTask names it, with no
 * module, stack or queue to tell of; the program's own task comes last, whole.
 * Windows 95 lists its 32-bit programs too, their stacks as 0, but each with a
 * module and a queue (Q130TSK). And TerminateApp, which ends one.
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define PROCESS_TERMINATE 0x0001UL
/* TerminateApp's flag for an end without a word. */
#define NO_UAE_BOX 1U
#define ENDED_TITLE "Program Error"
#define ENDED_TEXT                                                                                 \
    "This program has to be closed.\n"                                                             \
    "If this keeps happening, tell the people who made it."

/* TASKENTRY, by its fields' places. */
#define PROCESS_QUERY_INFORMATION 0x0400UL
#define TASK_SIZE 40U
#define TASK_HANDLE 4U
#define TASK_PARENT 6U
#define TASK_INSTANCE 8U
#define TASK_MODULE 10U
#define TASK_SS 12U
#define TASK_SP 14U
#define TASK_STACK_TOP 16U
#define TASK_STACK_LEAST 18U
#define TASK_STACK_BOTTOM 20U
#define TASK_NAME 26U
#define TASK_NAME_SIZE 10U
#define TASK_PSP 36U
#define TASK_NEXT 38U

/* DGROUP's words that hold the stack's bounds: its end, the least SP so far, its start. */
#define STACK_WORDS 0x0AU

/* MEMMANINFO past its size: nine DWORDs, then a page's bytes as a word. */
#define MEMORY_FIELDS 9U
#define MEMORY_SIZE (MEMORY_FIELDS * 4U + 2U)
#define PAGE_SIZE 4096U

static void put16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static uint16_t word_in(const uint8_t *at)
{
    return (uint16_t) (at[0] | (uint32_t) at[1] << 8);
}

/* The program's TASKENTRY at @p far, when it says that it is one. */
static uint8_t *entry_at(W16Host *host, uint32_t far)
{
    uint8_t *entry =
        cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, TASK_SIZE, true);

    return entry != NULL && word_in(entry) == TASK_SIZE && word_in(entry + 2) == 0 ? entry : NULL;
}

static void put_name(uint8_t *entry, const char *name, uint32_t length)
{
    uint32_t most = TASK_NAME_SIZE - 1U;

    for (uint32_t at = 0; at < TASK_NAME_SIZE; at++) {
        entry[TASK_NAME + at] = at < length && at < most ? (uint8_t) name[at] : 0U;
    }
}

/* This program's own task, the last of all. */
static void own_task(W16Host *host, const GuestRegs *regs, uint8_t *entry)
{
    uint16_t dgroup = (uint16_t) (host->task.hinstance + 1U);
    const char *name = "";
    uint32_t length = 0;

    for (uint32_t at = TASK_HANDLE; at < TASK_SIZE; at++) {
        entry[at] = 0;
    }
    put16(entry + TASK_HANDLE, host->task.htask);
    put16(entry + TASK_INSTANCE, host->task.hinstance);
    put16(entry + TASK_MODULE, host->module);
    put16(entry + TASK_SS, regs->ss);
    put16(entry + TASK_SP, regs->esp);
    (void) cpu_read(host->vm, dgroup, STACK_WORDS, entry + TASK_STACK_TOP, 6U);
    (void) w16_ne_module_name(host->ne, &name, &length);
    put_name(entry, name, length);
    put16(entry + TASK_PSP, host->task.psp);
}

/*
 * The program's entry becomes the first task after the process @p after, all
 * of them for 0, or the program's own once there is no other.
 */
static void task_after(W16Host *host, const GuestRegs *regs, uint8_t *entry, uint32_t after)
{
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32 process = {sizeof(process)};
    DWORD own = GetCurrentProcessId();
    bool passed = after == 0;
    bool found = false;
    BOOL more = snapshot != INVALID_HANDLE_VALUE && Process32First(snapshot, &process);

    while (more && !found) {
        if (process.th32ProcessID != own && passed) {
            const char *name = process.szExeFile;
            uint32_t length = 0;

            for (const char *at = name; *at != '\0'; at++) {
                if (*at == '\\') {
                    name = at + 1;
                }
            }
            while (name[length] != '\0' && name[length] != '.') {
                length++;
            }
            for (uint32_t at = TASK_HANDLE; at < TASK_SIZE; at++) {
                entry[at] = 0;
            }
            put16(entry + TASK_HANDLE, process.th32ProcessID);
            put16(entry + TASK_PARENT, process.th32ParentProcessID);
            put_name(entry, name, length);
            put16(entry + TASK_NEXT, process.th32ProcessID);
            found = true;
        }
        passed = passed || (uint16_t) process.th32ProcessID == (uint16_t) after;
        process.dwSize = sizeof(process);
        more = !found && Process32Next(snapshot, &process);
    }
    if (snapshot != INVALID_HANDLE_VALUE) {
        (void) CloseHandle(snapshot);
    }
    if (!found) {
        own_task(host, regs, entry);
    }
}

/* TaskFirst(lpte). */
cpu_next_t th16_TaskFirst(W16Host *host, GuestRegs *regs)
{
    uint8_t *entry = entry_at(host, w16_arg32(host, regs, 0));

    if (entry != NULL) {
        task_after(host, regs, entry, 0);
    }
    w16_set_ax(regs, entry != NULL ? 1U : 0U);

    return CpuGoOn;
}

/* TaskNext(lpte): the task after the one there, none after the program's own. */
cpu_next_t th16_TaskNext(W16Host *host, GuestRegs *regs)
{
    uint8_t *entry = entry_at(host, w16_arg32(host, regs, 0));
    bool more = entry != NULL && word_in(entry + TASK_NEXT) != 0;

    if (more) {
        task_after(host, regs, entry, word_in(entry + TASK_NEXT));
    }
    w16_set_ax(regs, more ? 1U : 0U);

    return CpuGoOn;
}

/* TaskFindHandle(lpte, hTask). */
cpu_next_t th16_TaskFindHandle(W16Host *host, GuestRegs *regs)
{
    uint16_t wanted = w16_arg16(host, regs, 0);
    uint8_t *entry = entry_at(host, w16_arg32(host, regs, 2));
    bool found = entry != NULL && wanted == host->task.htask;

    if (found) {
        own_task(host, regs, entry);
    } else if (entry != NULL && wanted != 0) {
        uint8_t kept[TASK_SIZE];
        uint8_t walked[TASK_SIZE];

        for (uint32_t at = 0; at < TASK_SIZE; at++) {
            kept[at] = entry[at];
            walked[at] = entry[at];
        }
        put16(walked + TASK_NEXT, 0);
        do {
            task_after(host, regs, walked, word_in(walked + TASK_NEXT));
            found = word_in(walked + TASK_HANDLE) == wanted;
        } while (!found && word_in(walked + TASK_NEXT) != 0);
        for (uint32_t at = 0; at < TASK_SIZE; at++) {
            entry[at] = found ? walked[at] : kept[at];
        }
    }
    w16_set_ax(regs, found ? 1U : 0U);

    return CpuGoOn;
}

/* GetNumTasks(): as many as the walk finds. Windows 95 counts all in its walk but KERNEL32's own,
 * which has no like here. */
cpu_next_t k16_GetNumTasks(W16Host *host, GuestRegs *regs)
{
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32 process = {sizeof(process)};
    BOOL more = snapshot != INVALID_HANDLE_VALUE && Process32First(snapshot, &process);
    uint16_t tasks = 0;

    (void) host;
    while (more) {
        tasks++;
        process.dwSize = sizeof(process);
        more = Process32Next(snapshot, &process);
    }
    if (snapshot != INVALID_HANDLE_VALUE) {
        (void) CloseHandle(snapshot);
    }
    w16_set_ax(regs, tasks);

    return CpuGoOn;
}

/*
 * MemManInfo(lpmmi), whatever size the program wrote there: what DPMI's 0500h
 * answers, the largest block in bytes, then in pages the most that can be had
 * unlocked and locked, the address space, what is unlocked and what is free,
 * the machine's memory, the address space still free, and the swap file. As
 * the DOS programs' 0500h has it (ADR-339), all that is free is the machine's
 * memory, and there is no swap file.
 */
cpu_next_t th16_MemManInfo(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    MEMORYSTATUS status = {sizeof(status)};
    uint8_t info[MEMORY_SIZE];
    uint32_t pages;
    uint32_t machine;

    GlobalMemoryStatus(&status);
    pages = status.dwAvailPhys / PAGE_SIZE;
    machine = status.dwTotalPhys / PAGE_SIZE;

    const uint32_t fields[MEMORY_FIELDS] = {pages * PAGE_SIZE, pages, pages, machine, pages, pages,
                                            machine,           pages, 0};

    for (uint32_t at = 0; at < MEMORY_FIELDS; at++) {
        put16(info + 4U * at, fields[at]);
        put16(info + 4U * at + 2U, fields[at] >> 16);
    }
    put16(info + 4U * MEMORY_FIELDS, PAGE_SIZE);
    w16_set_ax(regs, cpu_write(host->vm, (uint16_t) (far >> 16), (far & DOS_OFFSET_MASK) + 4U, info,
                               sizeof(info))
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

/* IsTask(hTask): this one, by its handle or its selector, or a process's number (GetWindowTask). */
cpu_next_t k16_IsTask(W16Host *host, GuestRegs *regs)
{
    uint16_t task = w16_arg16(host, regs, 0);
    bool own = task != 0 && (task | 1U) == (host->task.htask | 1U);
    HANDLE process = own || task == 0 ? NULL : OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, task);

    w16_set_ax(regs, own || process != NULL ? 1U : 0U);
    if (process != NULL) {
        (void) CloseHandle(process);
    }

    return CpuGoOn;
}

/*
 * TerminateApp(hTask, wFlags): the task ends there and then, or another
 * program; a box says so first, unless the flag asks for none.
 */
cpu_next_t th16_TerminateApp(W16Host *host, GuestRegs *regs)
{
    static const uint16_t codes[3] = {SEB_CLOSE | SEB_DEFBUTTON, 0, 0};
    uint16_t flags = w16_arg16(host, regs, 0);
    uint16_t task = w16_arg16(host, regs, 2);

    if (w16_task_is_own(host, task)) {
        if ((flags & NO_UAE_BOX) == 0) {
            (void) w16_white_box(host, ENDED_TITLE, ENDED_TEXT, codes);
        }
        return w16_end(host, W16_EXIT_FATAL);
    }

    HANDLE process = OpenProcess(PROCESS_TERMINATE, FALSE, task);

    if (process != NULL) {
        (void) TerminateProcess(process, W16_EXIT_FATAL);
        (void) CloseHandle(process);
    }

    return CpuGoOn;
}
