/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "w16_task.h"

#include <stddef.h>

#include "w16_local.h"

#define START_FLAGS 0x0246U
#define OFFSET_MASK 0xFFFFU
#define JFT_SIZE 20U
#define DOS_VERSION 0x0A07U
/* What lies between the stack's lowest byte and what InitTask calls its top (W1: 2F4h, 2A4h). */
#define STACK_SLOP 0x96U
#define FAR_RETURN 4U

static void put_word(uint8_t *block, uint32_t at, uint16_t value)
{
    block[at] = (uint8_t) (value & 0xFFU);
    block[at + 1U] = (uint8_t) (value >> 8);
}

static void fill(uint8_t *block, uint8_t value, uint32_t size)
{
    for (uint32_t at = 0; at < size; at++) {
        block[at] = value;
    }
}

/*
 * The PSP as Windows 95 gives a 16-bit task one (W1 Q101TASK): DOS's own
 * fields where a DOS program's would be, the environment's selector, the
 * handle table, and the tail at 80h, its count then its bytes then a NUL.
 * The fields W1 could not explain (02h, 0Ah-15h, 16h, 2Eh) are DOS's usual
 * or 0 (PROVISIONAL).
 */
static bool lay_psp(W16Global *global, uint16_t psp, uint16_t environment, const char *tail,
                    uint32_t length)
{
    static const uint8_t handles[5] = {0x01, 0x01, 0x01, 0x00, 0x02};
    uint8_t block[W16_PSP_SIZE];

    fill(block, 0, sizeof(block));
    block[0x00] = 0xCD;
    block[0x01] = 0x20;
    put_word(block, 0x02, 0xA000U);
    block[0x05] = 0x9A;
    put_word(block, 0x06, 0xFEF0U);
    put_word(block, 0x08, 0xF01DU);
    fill(&block[0x18], 0xFF, JFT_SIZE);
    for (uint32_t at = 0; at < sizeof(handles); at++) {
        block[0x18 + at] = handles[at];
    }
    put_word(block, 0x2C, environment);
    put_word(block, 0x32, JFT_SIZE);
    put_word(block, 0x34, 0x18);
    put_word(block, 0x36, psp);
    fill(&block[0x38], 0xFF, 4);
    put_word(block, 0x40, DOS_VERSION);
    block[0x50] = 0xCD;
    block[0x51] = 0x21;
    block[0x52] = 0xCB;
    fill(&block[0x5D], ' ', 11);
    fill(&block[0x6D], ' ', 11);
    block[W16_PSP_TAIL] = (uint8_t) length;
    for (uint32_t at = 0; at < length; at++) {
        block[W16_PSP_TAIL + 1U + at] = (uint8_t) tail[at];
    }

    return cpu_write(global->vm, psp, 0, block, sizeof(block));
}

/* The environment: the strings, the NUL ending them, then a count of 0 and an empty path (W1). */
static uint16_t lay_environment(W16Global *global, const char *strings, uint32_t size)
{
    static const uint8_t tail[3] = {0, 0, 0};
    uint16_t handle = w16_global_alloc(global, 0, size + sizeof(tail));
    uint16_t selector = w16_global_selector(handle);

    if (handle == 0 || !cpu_write(global->vm, selector, 0, strings, size) ||
        !cpu_write(global->vm, selector, size, tail, sizeof(tail))) {
        return 0;
    }

    return selector;
}

/* The task's database, zeroed but for its module's name and its signature. */
static uint16_t lay_task_database(W16Global *global, const W16Ne *ne)
{
    uint8_t block[W16_TDB_SIZE];
    const char *name;
    uint32_t length = 0;
    uint16_t handle = w16_global_alloc(global, 0, sizeof(block));

    fill(block, 0, sizeof(block));
    if (w16_ne_module_name(ne, &name, &length)) {
        for (uint32_t at = 0; at < length && at < W16_TDB_NAME_SIZE; at++) {
            block[W16_TDB_NAME + at] = (uint8_t) name[at];
        }
    }
    block[W16_TDB_SIGNATURE] = 'T';
    block[W16_TDB_SIGNATURE + 1U] = 'D';
    if (handle == 0 ||
        !cpu_write(global->vm, w16_global_selector(handle), 0, block, sizeof(block))) {
        return 0;
    }

    return handle;
}

bool w16_task_lay(W16Global *global, const W16Ne *ne, const W16Loaded *loaded, const char *tail,
                  uint32_t tail_length, const char *strings, uint32_t strings_size,
                  uint16_t cmd_show, W16Task *out)
{
    uint16_t psp_handle = w16_global_alloc(global, 0, W16_PSP_SIZE);

    /* The one blank behind the program's name is not the tail's; any more are. */
    if (tail_length != 0 && (tail[0] == ' ' || tail[0] == '\t')) {
        tail++;
        tail_length--;
    }
    if (tail_length > W16_TAIL_MAX) {
        tail_length = W16_TAIL_MAX;
    }
    out->psp = w16_global_selector(psp_handle);
    out->environment = lay_environment(global, strings, strings_size);
    if (psp_handle == 0 || out->environment == 0 || ne->autodata == 0 ||
        !lay_psp(global, out->psp, out->environment, tail, tail_length)) {
        return false;
    }
    out->dgroup = loaded->dgroup;
    out->hinstance = (uint16_t) (loaded->dgroup - 1U);
    out->cs = loaded->selectors[ne->cs - 1U];
    out->ip = ne->ip;
    out->ss = ne->ss != 0 ? loaded->selectors[ne->ss - 1U] : loaded->dgroup;
    out->sp = ne->sp != 0 ? ne->sp : loaded->stack_top;
    out->stack_size = ne->stack;
    out->heap_size = ne->heap;
    out->heap_start = loaded->heap_start;
    out->heap_end = loaded->heap_end;
    out->cmd_show = cmd_show;
    out->event = true;
    out->htask = lay_task_database(global, ne);
    if (out->htask == 0) {
        return false;
    }

    return ne->cs != 0 && ne->cs <= ne->segment_count;
}

void w16_task_entry(const W16Task *task, GuestRegs *regs)
{
    regs->eax = 0;
    regs->ebx = task->stack_size;
    regs->ecx = task->heap_size;
    regs->edx = 0;
    regs->esi = 0;
    regs->edi = task->hinstance;
    regs->ebp = 0;
    regs->esp = task->sp;
    regs->eip = task->ip;
    regs->eflags = START_FLAGS;
    regs->cs = task->cs;
    regs->ss = task->ss;
    regs->ds = task->dgroup;
    regs->es = task->psp;
    regs->fs = 0;
    regs->gs = 0;
}

bool w16_init_task(Vm *vm, W16Task *task, GuestRegs *regs)
{
    uint16_t bottom = (uint16_t) ((regs->esp + FAR_RETURN) & OFFSET_MASK);
    uint16_t top = (uint16_t) (bottom - task->stack_size + STACK_SLOP);

    if (task->heap_size != 0 &&
        !w16_local_init(vm, task->dgroup, task->heap_start, task->heap_end)) {
        return false;
    }
    if (!cpu_write16(vm, task->dgroup, W16_INSTANCE_ATOMS, 0) ||
        !cpu_write16(vm, task->dgroup, W16_INSTANCE_STACK_TOP, top) ||
        !cpu_write16(vm, task->dgroup, W16_INSTANCE_STACK_MIN, bottom) ||
        !cpu_write16(vm, task->dgroup, W16_INSTANCE_STACK_BOTTOM, bottom)) {
        return false;
    }
    regs->eax = task->psp;
    regs->ebx = W16_PSP_TAIL + 1U;
    regs->ecx = top;
    regs->edx = task->cmd_show;
    regs->esi = 0;
    regs->edi = task->hinstance;
    regs->es = task->psp;

    return true;
}

uint16_t w16_wait_event(W16Task *task)
{
    task->event = false;

    return 0;
}
