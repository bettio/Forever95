/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A DOS box in one process of this machine: DOSHOST's own layers, all but its
 * screen and its keyboard, over an engine and memory of ours. It runs one of
 * tests/dos's programs and prints what the program printed, so that it can be
 * held to the lines that Windows 95 gave. Its only file is the program's own,
 * out of which a DOS extender reads the rest of it.
 *
 *     dos_box PROGRAM [TAIL]
 *
 * The program's exit code is this one's; 200 is a program that a fault ended,
 * and 201 a box that could not be made.
 *
 * Nothing here looks at this machine's clock. The box's own goes on a little
 * with each stretch of instructions that the engine runs, and to the end of
 * each wait, so that a run is the same every time.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdbool.h>
#include <stdint.h>

#include "bios.h"
#include "cmos.h"
#include "cpu.h"
#include "dos.h"
#include "dos_memory.h"
#include "dos_process.h"
#include "dpmi.h"
#include "emulated.h"
#include "engine.h"
#include "machine.h"
#include "multiplex.h"
#include "xms.h"

#define EXIT_FAULTED 200
#define EXIT_NOT_RUN 201

/* The megabyte, and past it a machine of 32 MB, in pages. */
#define PAGE ENGINE_PAGE_SIZE
#define HIGH_BASE 0x00400000U
#define HIGH_PAGES 0x2000U
#define HIGH_SIZE (HIGH_PAGES * PAGE)
#define KILOBYTES (HIGH_SIZE / 1024U)
/* The high memory area is in the megabyte itself, as under the V86 backend (v86.c). */
#define HIGH_AREA CPU_MEMORY_SIZE
#define HIGH_AREA_SIZE 0xFFF0U
#define HIGH_AREA_MOVED 0x30000U
#define HIGH_AREA_BYTE 0xFF

/*
 * A PC timer's counts in a millisecond, in a stretch of instructions, which is
 * ten thousand of them or up to an event, and in one look at the counts.
 */
#define COUNTS_A_MILLISECOND 1193U
#define COUNTS_A_STRETCH 48U
#define COUNTS_A_LOOK 4U
#define IMAGE_MOST 0x100000U
#define PROGRAM_PATH "C:\\PROGRAM.EXE"
#define PROGRAM_FILE 1U
#define DIVIDE_ERROR_TEXT "\r\nDivide overflow\r\n"

typedef enum
{
    PageFree,
    PageReserved,
    PageCommitted
} page_state_t;

typedef struct
{
    uint8_t low[CPU_MEMORY_SIZE];
    /* So that the high memory is where its addresses say, from the megabyte's start on. */
    uint8_t between[HIGH_BASE - CPU_MEMORY_SIZE];
    uint8_t high[HIGH_SIZE];
    uint8_t states[HIGH_PAGES];
    /* At a block's first page, how many it has. */
    uint32_t spans[HIGH_PAGES];
    uint8_t table[ENGINE_PAGES];
} Memory;

static Memory memory;
static Vm vm;
static Emulated emulated;
static Dos dos;
static DosMemory chain;
static DosProcesses processes;
static DosMultiplex multiplex;
static Machine machine;
static DosXms xms;
static Cmos cmos;
static Dpmi dpmi;
static uint64_t counts;

static uint8_t image[IMAGE_MOST];
static uint32_t image_size;
static uint32_t image_at;

static uint8_t *place_of(uint32_t linear, uint32_t size)
{
    uint32_t past = linear - HIGH_BASE;

    if (linear <= CPU_MEMORY_SIZE && size <= CPU_MEMORY_SIZE - linear) {
        return &memory.low[linear];
    }

    return linear >= HIGH_BASE && past <= HIGH_SIZE && size <= HIGH_SIZE - past ? &memory.high[past]
                                                                                : NULL;
}

static engine_page_t page(void *context, uint32_t linear, uint8_t **place_out)
{
    (void) context;
    if (linear - HIGH_AREA < HIGH_AREA_SIZE) {
        linear -= HIGH_AREA_MOVED;
    }
    *place_out = place_of(linear, PAGE);

    return *place_out != NULL && (linear < HIGH_BASE ||
                                  memory.states[(linear - HIGH_BASE) / PAGE] == PageCommitted)
               ? EnginePageWrite
               : EnginePageNone;
}

/* The table says what the @p count high pages from @p first on are now, and the one behind them. */
static void pages_note(uint32_t first, uint32_t count)
{
    for (uint32_t at = first; at <= first + count && at < HIGH_PAGES; at++) {
        bool is_first = at == 0 || memory.states[at - 1U] != PageCommitted;

        memory.table[HIGH_BASE / PAGE + at] = memory.states[at] != PageCommitted ? EngineTableNone
                                              : is_first                         ? EngineTableFirst
                                                                                 : EngineTableHere;
    }
}

static bool memory_read(Vm *guest, uint32_t linear, void *out, uint32_t size)
{
    const uint8_t *place = place_of(linear, size);

    (void) guest;
    if (place == NULL) {
        return false;
    }
    memcpy(out, place, size);

    return true;
}

static bool memory_write(Vm *guest, uint32_t linear, const void *bytes, uint32_t size)
{
    uint8_t *place = place_of(linear, size);

    (void) guest;
    if (place == NULL) {
        return false;
    }
    memcpy(place, bytes, size);

    return true;
}

static bool memory_reserve(Vm *guest, uint32_t size, uint32_t *linear_out)
{
    uint32_t pages = size / PAGE + (size % PAGE != 0);
    uint32_t run = 0;

    (void) guest;
    for (uint32_t at = 0; pages != 0 && at < HIGH_PAGES; at++) {
        run = memory.states[at] == PageFree ? run + 1U : 0;
        if (run == pages) {
            uint32_t first = at + 1U - pages;

            memset(&memory.states[first], PageReserved, pages);
            memory.spans[first] = pages;
            *linear_out = HIGH_BASE + first * PAGE;
            return true;
        }
    }

    return false;
}

static bool memory_commit(Vm *guest, uint32_t linear, uint32_t size)
{
    (void) guest;
    if (size == 0 || place_of(linear, size) == NULL || linear < HIGH_BASE) {
        return false;
    }
    for (uint32_t at = (linear - HIGH_BASE) / PAGE; at <= (linear - HIGH_BASE + size - 1U) / PAGE;
         at++) {
        if (memory.states[at] != PageCommitted) {
            memory.states[at] = PageCommitted;
            memset(&memory.high[at * PAGE], 0, PAGE);
            pages_note(at, 1);
        }
    }

    return true;
}

static void pages_free(uint32_t first, uint32_t count)
{
    memset(&memory.states[first], PageFree, count);
    pages_note(first, count);
}

static void memory_release(Vm *guest, uint32_t linear)
{
    uint32_t first = (linear - HIGH_BASE) / PAGE;

    (void) guest;
    pages_free(first, memory.spans[first]);
    memory.spans[first] = 0;
}

static void memory_shrink(Vm *guest, uint32_t linear, uint32_t size)
{
    uint32_t first = (linear - HIGH_BASE) / PAGE;
    uint32_t kept = size / PAGE;

    (void) guest;
    pages_free(first + kept, memory.spans[first] - kept);
    memory.spans[first] = kept;
}

static uint32_t memory_free(Vm *guest)
{
    uint32_t pages = 0;

    (void) guest;
    for (uint32_t at = 0; at < HIGH_PAGES; at++) {
        pages += memory.states[at] == PageFree;
    }

    return pages * PAGE;
}

static void *memory_at(Vm *guest, uint32_t linear, uint32_t size)
{
    (void) guest;

    return linear >= HIGH_BASE ? place_of(linear, size) : NULL;
}

static bool segments_set(Vm *guest, uint16_t first, uint32_t count, const CpuDescriptor *made)
{
    (void) guest;
    (void) first;
    (void) count;
    (void) made;

    return true;
}

static void segments_clear(Vm *guest, uint16_t first, uint32_t count)
{
    (void) guest;
    (void) first;
    (void) count;
}

static const CpuBackend memory_backend = {.read = memory_read,
                                          .write = memory_write,
                                          .segments_set = segments_set,
                                          .segments_clear = segments_clear,
                                          .memory_reserve = memory_reserve,
                                          .memory_commit = memory_commit,
                                          .memory_release = memory_release,
                                          .host_at = memory_at,
                                          .memory_free = memory_free,
                                          .memory_shrink = memory_shrink};

/* It is looked at before each stretch. */
static uint32_t clock_looked(void)
{
    counts += COUNTS_A_STRETCH;

    return (uint32_t) (counts / COUNTS_A_MILLISECOND);
}

static uint32_t clock_now(void *context)
{
    (void) context;

    return (uint32_t) (counts / COUNTS_A_MILLISECOND);
}

static void clock_wait(void *context, uint32_t until)
{
    int32_t left = (int32_t) (until - clock_now(context));

    counts += left > 0 ? (uint64_t) left * COUNTS_A_MILLISECOND : 0;
}

/* Each look takes a moment, so that a program that waits for the timer's count sees it go. */
static uint32_t clock_counts(void *context)
{
    (void) context;
    counts += COUNTS_A_LOOK;

    return (uint32_t) counts;
}

static const MachineClock box_clock = {
    .now = clock_now, .wait = clock_wait, .counts = clock_counts};

static bool box_write(void *context, uint16_t handle, const uint8_t *bytes, uint32_t count,
                      uint32_t *written_out)
{
    (void) context;
    if (handle != 1 && handle != 2) {
        return false;
    }
    *written_out = (uint32_t) fwrite(bytes, 1, count, stdout);

    return *written_out == count;
}

static uint32_t box_file_open(void *context, const char *path, uint8_t how, uint8_t mode,
                              uint16_t attributes, uint16_t *error_out)
{
    (void) context;
    (void) mode;
    (void) attributes;
    if (how != DosOpenExisting || strcasecmp(path, PROGRAM_PATH) != 0) {
        *error_out = DOS_ERROR_FILE_NOT_FOUND;
        return 0;
    }
    image_at = 0;

    return PROGRAM_FILE;
}

static bool box_file_read(void *context, uint32_t file, uint8_t *bytes, uint32_t count,
                          uint32_t *done_out, uint16_t *error_out)
{
    uint32_t left = image_at < image_size ? image_size - image_at : 0;

    (void) context;
    (void) file;
    (void) error_out;
    *done_out = count < left ? count : left;
    memcpy(bytes, &image[image_at], *done_out);
    image_at += *done_out;

    return true;
}

static bool box_file_seek(void *context, uint32_t file, int32_t distance, uint8_t origin,
                          uint32_t *position_out, uint16_t *error_out)
{
    const uint32_t from[] = {0, image_at, image_size};

    (void) context;
    (void) file;
    if (origin >= sizeof(from) / sizeof(from[0])) {
        *error_out = DOS_ERROR_INVALID_FUNCTION;
        return false;
    }
    image_at = from[origin] + (uint32_t) distance;
    *position_out = image_at;

    return true;
}

static void box_file_close(void *context, uint32_t file)
{
    (void) context;
    (void) file;
}

static void box_stub(void *context, const char *name)
{
    (void) context;
    fprintf(stderr, "DLL_STUB: %s\n", name);
}

static void box_time(void *context, DosTime *time_out)
{
    uint32_t seconds = clock_now(context) / 1000U;

    *time_out = (DosTime) {.year = 1996,
                           .month = 1,
                           .day = 1,
                           .weekday = 1,
                           .hour = (uint8_t) (seconds / 3600U % 24U),
                           .minute = (uint8_t) (seconds / 60U % 60U),
                           .second = (uint8_t) (seconds % 60U)};
}

static bool box_port_in(void *context, uint16_t port, uint8_t *value_out)
{
    (void) context;

    return machine_port_in(&machine, port, value_out) || cmos_port_in(&cmos, port, value_out);
}

static bool box_port_out(void *context, uint16_t port, uint8_t value)
{
    (void) context;

    return machine_port_out(&machine, port, value) || cmos_port_out(&cmos, port, value);
}

static void box_program_ends(void *context, Vm *guest, uint16_t psp, bool stays)
{
    (void) context;
    (void) stays;
    dpmi_program_ends(&dpmi, guest, psp);
}

/* DOSHOST's own order (on_dos_interrupt), without the devices that this box has not. */
static bool box_interrupt(void *context, Vm *guest, uint8_t vector, GuestRegs *regs,
                          cpu_next_t *next_out)
{
    DosTime now;
    uint32_t written;

    switch (vector) {
    case 0x00:
        (void) box_write(context, 1, (const uint8_t *) DIVIDE_ERROR_TEXT,
                         sizeof(DIVIDE_ERROR_TEXT) - 1U, &written);
        *next_out = dos_process_end(&processes, guest, &dos, &chain, regs, 0, DOS_END_NORMAL);
        return true;
    case 0x20:
        *next_out = dos_process_end(&processes, guest, &dos, &chain, regs, 0, DOS_END_NORMAL);
        return true;
    case 0x21:
        if (dos_process_call(&processes, guest, &dos, &chain, regs, next_out)) {
            dos_note_failure(&dos, regs);
            return true;
        }
        if (!multiplex_dos_call(guest, regs) && !dos_memory_call(guest, &chain, dos.psp, regs)) {
            return false;
        }
        dos_note_failure(&dos, regs);
        break;
    case 0x1A:
        box_time(context, &now);
        if (!machine_time_call(&machine, guest, regs, &now)) {
            return false;
        }
        break;
    case 0x2F:
        if (dpmi_found(guest, regs)) {
            break;
        }
        switch (multiplex_call(&multiplex, guest, regs)) {
        case MultiplexIdle:
            machine_idle(&machine);
            break;
        case MultiplexNotOurs:
            return false;
        default:
            break;
        }
        break;
    /* No expanded memory (ADR-346). */
    case 0x67:
        regs->eax = (regs->eax & ~0xFF00U) | (((regs->eax >> 8) & 0xFFU) == 0x40U ? 0U : 0x8400U);
        break;
    default:
        if (!pc_unclaimed(&machine.pc, vector) && !bios_call(guest, vector, regs)) {
            return false;
        }
        break;
    }
    *next_out = CpuGoOn;

    return true;
}

static const DosOs box_os = {.write = box_write,
                             .stub = box_stub,
                             .interrupt = box_interrupt,
                             .file_open = box_file_open,
                             .file_read = box_file_read,
                             .file_seek = box_file_seek,
                             .file_close = box_file_close,
                             .program_ends = box_program_ends,
                             .local_time = box_time,
                             .port_in = box_port_in,
                             .port_out = box_port_out};

static void *host_take(void *context, uint32_t size)
{
    (void) context;

    return calloc(1, size);
}

static void host_give(void *context, void *block)
{
    (void) context;
    free(block);
}

static const DpmiOs box_dpmi_os = {.take = host_take, .give = host_give};

/* The layers, in DOSHOST's order (mainCRTStartup), and the program at its start. */
static bool box_start(const DosProgram *program, DosLoaded *loaded)
{
    const EngineHost host = {.base = (uint8_t *) &memory, .page = page, .pages = memory.table};
    const DpmiAmounts amounts = {KILOBYTES, DPMI_NO_LIMIT};

    memset(&memory.low[HIGH_AREA - HIGH_AREA_MOVED], HIGH_AREA_BYTE, HIGH_AREA_SIZE);
    vm.backend = &memory_backend;
    vm.low = true;
    if (!emulated_start(&vm, &emulated, &tiny386_engine, &host, clock_looked) ||
        dos_load(&vm, program, loaded) != DosLoadOk ||
        !dos_memory_start(&vm, &chain, (uint16_t) (DOS_ENVIRONMENT_SEGMENT - 1U)) ||
        !dos_memory_extended(&vm, KILOBYTES)) {
        return false;
    }
    dos_start(&vm, &dos, &box_os, NULL, loaded->psp);
    loaded->regs.eax = (loaded->regs.eax & 0xFFFF0000U) | dos_tail_fcbs(&vm, &dos, loaded->psp);
    dos_process_start(&processes, loaded->psp);
    if (!bios_start(&vm) || !multiplex_start(&multiplex, &vm, "", "") || !dpmi_lay(&vm) ||
        !machine_start(&machine, &vm, &loaded->regs, &box_clock, 0)) {
        return false;
    }
    cmos_start(&cmos, &box_os, NULL, KILOBYTES);
    xms_start(&xms, XMS_NO_LIMIT);
    machine.xms = &xms;
    dpmi_start(&dpmi, &box_dpmi_os, NULL, &dos, &chain, &amounts);
    machine.dpmi = &dpmi;

    return true;
}

int main(int argc, char **argv)
{
    static char tail[128];
    FILE *file = argc > 1 ? fopen(argv[1], "rb") : NULL;
    DosLoaded loaded;

    if (file != NULL) {
        image_size = (uint32_t) fread(image, 1, sizeof(image), file);
        fclose(file);
    }
    (void) setvbuf(stdout, NULL, _IOLBF, 4096);
    if (argc > 2) {
        (void) snprintf(tail, sizeof(tail), " %s", argv[2]);
    }

    const DosProgram program = {.image = image,
                                .image_size = image_size,
                                .mz = image[0] == 'M' && image[1] == 'Z',
                                .tail = tail,
                                .environment = "PATH=C:\\WINDOWS;C:\\WINDOWS\\COMMAND\0"
                                               "COMSPEC=C:\\COMMAND.COM\0",
                                .path = PROGRAM_PATH};

    if (image_size == 0 || !box_start(&program, &loaded) || !cpu_run(&vm, &loaded.regs)) {
        fprintf(stderr, "dos_box: %s could not be run\n", argc > 1 ? argv[1] : "nothing");
        return EXIT_NOT_RUN;
    }
    fflush(stdout);
    emulated_end(&vm);

    return dos.faulted ? EXIT_FAULTED : dos.exit_code;
}
