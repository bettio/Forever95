/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOS's programs inside one DOS box, as MS-DOS keeps them (ADR-323). What a
 * program's run needs is in the programs' own memory, where DOS keeps it:
 * every INT 21h call leaves its caller's stack in the current PSP at 2Eh,
 * the registers pushed below the INT's own frame, and a child started by
 * EXEC comes back through INT 22h's address in its PSP to that frame. So
 * EXECs nest as far as memory goes, and nothing of them is kept here but
 * the box's first program and the last child's code.
 */
#include "dos_process.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "dos_calls.h"

#define PSP_TERMINATE 0x0AU
#define PSP_PARENT 0x16U
#define PSP_ENVIRONMENT 0x2CU
#define PSP_STACK 0x2EU
#define DTA 0x80U
#define VECTOR_TERMINATE 0x22U
/* INT 22h's, 23h's and 24h's handlers, which a program's PSP keeps from its start. */
#define KEPT_VECTORS 3U

/* What DOS's INT 21h pushes on its caller's stack: AX to ES, below the INT's IP, CS and FLAGS. */
#define FRAME_WORDS 12U
#define FRAME_BYTES (FRAME_WORDS * 2U)
#define FRAME_DS 7U
#define FRAME_ES 8U
#define FRAME_FLAGS 11U

#define ERROR_INVALID_FUNCTION 1U
#define ERROR_PATH_NOT_FOUND 3U
#define ERROR_NOT_ENOUGH_MEMORY 8U
#define ERROR_BAD_ENVIRONMENT 10U
#define ERROR_BAD_FORMAT 11U
/* What 31h keeps of a program at least: its PSP and a little more, as DOS does. */
#define KEPT_LEAST 6U

/* EXEC's parameter block: the environment, then the tail's and the two FCBs' far pointers. */
#define BLOCK_SIZE 14U
#define BLOCK_ENVIRONMENT 0U
#define BLOCK_TAIL 2U
#define BLOCK_FCB1 6U
#define BLOCK_FCB2 10U
/* 4B01h's answer in the same block: the child's first SS:SP and CS:IP. */
#define BLOCK_STACK 0x0EU
#define BLOCK_ENTRY 0x12U
#define EXEC_RUN 0x00U
#define EXEC_LOAD 0x01U
#define EXEC_OVERLAY 0x03U

/* DOS limits an environment to 32 KiB. */
#define ENVIRONMENT_MAX 0x8000U
/* The program's file, read only and shared with every other open. */
#define OPEN_READ_SHARED 0x40U
/* An MZ header's new header's place, and the signatures Windows' programs have there. */
#define MZ_NEW_HEADER 0x3CU
#define MZ_HEADER_SIZE 0x40U
#define LOW_MASK 0xFFFF0000U
#define FREE_HANDLE 0xFFU

typedef enum
{
    ProgramCom,
    ProgramMz,
    ProgramWindows
} program_kind_t;

/* A DOS file read through DOS's system, for the loader's reader. */
typedef struct
{
    Dos *dos;
    uint32_t file;
} ProgramFile;

static uint16_t word_of(const uint8_t *bytes, uint32_t at)
{
    return (uint16_t) (bytes[at] | (bytes[at + 1] << 8));
}

static uint16_t guest_word(Vm *vm, uint16_t segment, uint16_t offset)
{
    uint16_t value = 0;

    (void) cpu_read16(vm, segment, offset, &value);

    return value;
}

static uint32_t text_length(const char *text)
{
    uint32_t length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static char upper(char c)
{
    return c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
}

static bool read_file(void *context, uint32_t offset, uint8_t *bytes_out, uint32_t size)
{
    ProgramFile *program = context;
    const DosOs *os = program->dos->os;
    uint32_t position = 0;
    uint32_t done = 0;
    uint16_t error = 0;

    return os->file_seek(program->dos->os_context, program->file, (int32_t) offset, 0, &position,
                         &error) &&
           position == offset &&
           os->file_read(program->dos->os_context, program->file, bytes_out, size, &done, &error) &&
           done == size;
}

static uint32_t file_size(Dos *dos, uint32_t file)
{
    uint32_t position = 0;
    uint16_t error = 0;

    return dos->os->file_seek(dos->os_context, file, 0, 2, &position, &error) ? position : 0;
}

/*
 * What the file holds, as Windows itself tells: a Windows program has a new
 * header with PE's or NE's signature; any other MZ is DOS's, an LE or LX
 * extender's included, and the rest a .COM (the kernel's pe_classify).
 */
static program_kind_t kind_of(const DosImage *image)
{
    uint8_t header[MZ_HEADER_SIZE];
    uint8_t signature[4] = {0, 0, 0, 0};

    if (image->size < 2 || !image->read(image->context, 0, header, 2)) {
        return ProgramCom;
    }
    if (header[0] == 'Z' && header[1] == 'M') {
        return ProgramMz;
    }
    if (header[0] != 'M' || header[1] != 'Z') {
        return ProgramCom;
    }
    if (image->size < MZ_HEADER_SIZE || !image->read(image->context, 0, header, sizeof(header))) {
        return ProgramMz;
    }

    uint32_t at =
        word_of(header, MZ_NEW_HEADER) | ((uint32_t) word_of(header, MZ_NEW_HEADER + 2U) << 16);

    if (at < MZ_HEADER_SIZE || at > image->size - 2U ||
        !image->read(image->context, at, signature, image->size - at < 4U ? 2U : 4U)) {
        return ProgramMz;
    }
    if ((signature[0] == 'P' && signature[1] == 'E' && signature[2] == 0 && signature[3] == 0) ||
        (signature[0] == 'N' && signature[1] == 'E')) {
        return ProgramWindows;
    }

    return ProgramMz;
}

/* The environment's strings, the empty one that ends them included; 0 when 32 KiB hold no end. */
static uint32_t strings_size(Vm *vm, uint16_t segment)
{
    uint8_t previous = 0xFFU;

    for (uint32_t at = 0; at < ENVIRONMENT_MAX; at++) {
        uint8_t c = 0xFFU;

        if (!cpu_read(vm, segment, at, &c, 1)) {
            return 0;
        }
        if (c == 0 && (at == 0 || previous == 0)) {
            return at + 1U;
        }
        previous = c;
    }

    return 0;
}

/*
 * The program's path as DOS writes it after the environment: from its
 * drive's root, in capitals (D2's D2CHILD read C:\D2\BIN\D2CHILD.EXE).
 * PROVISIONAL for a path with "." or ".." in it, which is kept as given.
 */
static void full_path(Dos *dos, const char *path, char *full_out)
{
    uint32_t at = 0;
    const char *rest = path;
    uint8_t drive = dos->os->drive_get != NULL ? dos->os->drive_get(dos->os_context) : 2U;

    if (path[0] != '\0' && path[1] == ':') {
        drive = (uint8_t) (upper(path[0]) - 'A');
        rest = path + 2;
    }
    full_out[at++] = (char) ('A' + drive);
    full_out[at++] = ':';
    if (rest[0] != '\\' && rest[0] != '/') {
        char current[DOS_PATH_SIZE];
        uint16_t error = 0;

        full_out[at++] = '\\';
        if (dos->os->dir_get != NULL && dos->os->dir_get(dos->os_context, (uint8_t) (drive + 1U),
                                                         false, current, sizeof(current), &error)) {
            for (uint32_t i = 0; current[i] != '\0' && at < DOS_PATH_SIZE - 2U; i++) {
                full_out[at++] = upper(current[i]);
            }
            if (current[0] != '\0' && at < DOS_PATH_SIZE - 2U) {
                full_out[at++] = '\\';
            }
        }
    }
    for (uint32_t i = 0; rest[i] != '\0' && at < DOS_PATH_SIZE - 1U; i++) {
        full_out[at++] = rest[i] == '/' ? '\\' : upper(rest[i]);
    }
    full_out[at] = '\0';
}

/* @p size bytes of guest memory from one segment's start to another's. */
static bool copy_guest(Vm *vm, uint16_t from, uint16_t to, uint32_t size)
{
    uint8_t piece[256];

    for (uint32_t done = 0; done < size; done += sizeof(piece)) {
        uint32_t count = size - done < sizeof(piece) ? size - done : sizeof(piece);

        if (!cpu_read(vm, from, done, piece, count) || !cpu_write(vm, to, done, piece, count)) {
            return false;
        }
    }

    return true;
}

/* @p count bytes at a far pointer in the program's memory, wrapping within its segment. */
static void read_far(Vm *vm, uint16_t segment, uint16_t offset, uint8_t *bytes_out, uint32_t count)
{
    for (uint32_t at = 0; at < count; at++) {
        bytes_out[at] = 0;
        (void) cpu_read(vm, segment, (uint16_t) (offset + at), &bytes_out[at], 1);
    }
}

/*
 * The child's environment, copied from @p source to a block made to fit
 * (D2: 0Ch paragraphs for 160 bytes of strings and the path), then the
 * count 1 and the program's path. 0 with @p error_out when it cannot be.
 */
static uint16_t make_environment(Vm *vm, Dos *dos, DosMemory *memory, uint16_t source,
                                 const char *full, uint16_t *error_out)
{
    static const uint8_t count[2] = {1, 0};
    uint32_t strings = strings_size(vm, source);
    uint32_t length = text_length(full) + 1U;
    uint16_t block = 0;
    uint16_t largest = 0;

    if (strings == 0) {
        *error_out = ERROR_BAD_ENVIRONMENT;
        return 0;
    }
    if (!dos_memory_allocate(vm, memory, dos->psp,
                             (uint16_t) ((strings + sizeof(count) + length + 15U) / 16U), &block,
                             &largest, error_out)) {
        return 0;
    }
    if (!copy_guest(vm, source, block, strings) ||
        !cpu_write(vm, block, strings, count, sizeof(count)) ||
        !cpu_write(vm, block, strings + sizeof(count), full, length)) {
        (void) dos_memory_release(vm, block);
        *error_out = ERROR_NOT_ENOUGH_MEMORY;
        return 0;
    }

    return block;
}

/* Whether a file control block's drive is one DOS has: 0, the current one, always is. */
static uint8_t drive_valid(Dos *dos, uint8_t drive)
{
    return drive == 0 || dos_drive_exists(dos, (uint8_t) (drive - 1U)) ? 0x00U : 0xFFU;
}

/*
 * The child in its memory, and its PSP. @p caller is its parent's call,
 * whose return is the child's INT 22h. 0 when it is ready, else DOS's error
 * with nothing of it left.
 */
static uint16_t load_child(Vm *vm, Dos *dos, DosMemory *memory, const char *path,
                           const DosImage *image, const uint8_t *block, const GuestRegs *caller,
                           GuestRegs *child_out, uint16_t *psp_out)
{
    program_kind_t kind = kind_of(image);
    bool mz = kind == ProgramMz;
    DosNeeds needs;
    char full[DOS_PATH_SIZE];
    uint16_t error = 0;
    uint16_t largest = 0;
    uint16_t psp = 0;
    DosPsp fields;

    if (kind == ProgramWindows) {
        return ERROR_BAD_FORMAT;
    }

    dos_load_error_t needed = dos_image_needs(image, mz, &needs);

    if (needed != DosLoadOk) {
        return needed == DosLoadTooBig ? ERROR_NOT_ENOUGH_MEMORY : ERROR_BAD_FORMAT;
    }
    full_path(dos, path, full);

    uint16_t given = word_of(block, BLOCK_ENVIRONMENT);
    uint16_t environment = make_environment(
        vm, dos, memory, given != 0 ? given : guest_word(vm, dos->psp, PSP_ENVIRONMENT), full,
        &error);

    if (environment == 0) {
        return error;
    }

    /* The largest block there is, cut to what the program asks. */
    (void) dos_memory_allocate(vm, memory, dos->psp, 0xFFFFU, &psp, &largest, &error);

    uint16_t size = largest;

    if (size == 0 || !dos_memory_allocate(vm, memory, dos->psp, size, &psp, &largest, &error)) {
        (void) dos_memory_release(vm, environment);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    uint16_t top = dos_image_top(&needs, mz, psp, (uint16_t) (psp + size));

    if (top != 0 && top < psp + size) {
        (void) dos_memory_resize(vm, psp, (uint16_t) (top - psp), &largest, &error);
    }

    dos_load_error_t loaded =
        top == 0 ? DosLoadTooBig : dos_image_load(vm, image, mz, psp, top, child_out);

    if (loaded != DosLoadOk) {
        (void) dos_memory_release(vm, psp);
        (void) dos_memory_release(vm, environment);
        return loaded == DosLoadTooBig || loaded == DosLoadNoMemory ? ERROR_NOT_ENOUGH_MEMORY
                                                                    : ERROR_BAD_FORMAT;
    }
    (void) dos_memory_own(vm, environment, psp);
    (void) dos_memory_own(vm, psp, psp);
    (void) dos_arena_name(vm, (uint16_t) (psp - 1U), full);

    fields.top = top;
    fields.parent = dos->psp;
    fields.environment = environment;
    fields.terminate = ((uint32_t) caller->cs << 16) | (caller->eip & DOS_OFFSET_MASK);
    fields.control_c =
        ((uint32_t) guest_word(vm, 0, 0x23U * 4U + 2U) << 16) | guest_word(vm, 0, 0x23U * 4U);
    fields.critical =
        ((uint32_t) guest_word(vm, 0, 0x24U * 4U + 2U) << 16) | guest_word(vm, 0, 0x24U * 4U);
    dos_files_inherit(vm, dos, dos->psp, fields.handles);
    read_far(vm, word_of(block, BLOCK_FCB1 + 2U), word_of(block, BLOCK_FCB1), fields.fcbs[0],
             DOS_FCB_SIZE);
    read_far(vm, word_of(block, BLOCK_FCB2 + 2U), word_of(block, BLOCK_FCB2), fields.fcbs[1],
             DOS_FCB_SIZE);
    read_far(vm, word_of(block, BLOCK_TAIL + 2U), word_of(block, BLOCK_TAIL), fields.tail,
             DOS_TAIL_SIZE);
    (void) dos_psp_lay(vm, psp, &fields);

    /* AL and AH say whether the FCBs' drives are there, and BX says it again (D2: 00FFh in both).
     */
    uint16_t valid = (uint16_t) (drive_valid(dos, fields.fcbs[0][0]) |
                                 (drive_valid(dos, fields.fcbs[1][0]) << 8));

    child_out->eax = valid;
    child_out->ebx = valid;
    *psp_out = psp;

    return 0;
}

/* The caller's registers below the INT's frame, where its PSP's 2Eh already points. */
static bool push_frame(Vm *vm, const GuestRegs *regs)
{
    uint16_t words[FRAME_WORDS] = {
        (uint16_t) regs->eax,
        (uint16_t) regs->ebx,
        (uint16_t) regs->ecx,
        (uint16_t) regs->edx,
        (uint16_t) regs->esi,
        (uint16_t) regs->edi,
        (uint16_t) regs->ebp,
        regs->ds,
        regs->es,
        (uint16_t) regs->eip,
        regs->cs,
        (uint16_t) regs->eflags,
    };
    uint16_t sp = (uint16_t) (regs->esp - FRAME_BYTES);

    for (uint32_t at = 0; at < FRAME_WORDS; at++) {
        if (!cpu_write16(vm, regs->ss, (uint16_t) (sp + at * 2U), words[at])) {
            return false;
        }
    }

    return true;
}

/* 4B03h: the image alone at the block's segment, its relocations by the block's factor. */
static uint16_t load_overlay(Vm *vm, const DosImage *image, const uint8_t *block)
{
    program_kind_t kind = kind_of(image);

    if (kind == ProgramWindows) {
        return ERROR_BAD_FORMAT;
    }

    dos_load_error_t loaded =
        dos_image_overlay(vm, image, kind == ProgramMz, word_of(block, 0), word_of(block, 2));

    return loaded == DosLoadOk       ? 0
           : loaded == DosLoadTooBig ? ERROR_NOT_ENOUGH_MEMORY
                                     : ERROR_BAD_FORMAT;
}

/*
 * 4B00h: the child runs, and its parent goes on when it ends. 4B01h: the
 * child is loaded and made the current program, and its caller goes on at
 * once, the child's first SS:SP and CS:IP in the block and the AX it starts
 * with on its stack (D2 e4), for a debugger to run it. 4B03h: an overlay.
 */
/* What the host is given of a Windows program's environment and command line, at most. */
#define WINDOWS_ENVIRONMENT 4096U
#define WINDOWS_COMMAND_LINE 260U
/* A PE's subsystem, from its signature; the console's. */
#define PE_SUBSYSTEM 0x5CU
#define SUBSYSTEM_CONSOLE 3U
#define CMDLINE_SIZE 8U
/* A program's name in a window's title: eight characters and the NUL. */
#define DOS_NAME_SIZE 9U

static uint32_t length_of(const char *text)
{
    uint32_t length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static void copy_text(char *to, const char *from, uint32_t size)
{
    uint32_t at = 0;

    while (from[at] != '\0' && at + 1U < size) {
        to[at] = from[at];
        at++;
    }
    to[at] = '\0';
}

/*
 * Whether @p line's first word names the program at @p path: the same base
 * name, its directory and extension left out, whatever the case; quotes
 * around the word are not part of it.
 */
static bool names_program(const char *line, const char *path)
{
    const char *word = line;
    const char *end;
    const char *base = path;
    bool quoted = *line == '"';

    if (quoted) {
        word++;
    }
    end = word;
    while (*end != '\0' && (quoted ? *end != '"' : *end != ' ')) {
        end++;
    }
    for (const char *c = word; c < end; c++) {
        if (*c == '\\' || *c == '/' || *c == ':') {
            word = c + 1;
        }
    }
    for (const char *c = path; *c != '\0'; c++) {
        if (*c == '\\' || *c == '/' || *c == ':') {
            base = c + 1;
        }
    }
    while (word < end && *word != '.' && *base != '\0' && *base != '.') {
        char a = *word >= 'a' && *word <= 'z' ? (char) (*word - 'a' + 'A') : *word;
        char b = *base >= 'a' && *base <= 'z' ? (char) (*base - 'a' + 'A') : *base;

        if (a != b) {
            return false;
        }
        word++;
        base++;
    }

    return (word == end || *word == '.') && (*base == '\0' || *base == '.');
}

/*
 * A path's base name in capitals, as a window's title names a child: no
 * directory, no extension (D2's "- FIND", "- D2APP", typed in small letters
 * at COMMAND.COM's prompt; PROVISIONAL for a path a program gives EXEC in
 * small letters itself).
 */
static void base_name(const char *path, char *name, uint32_t size)
{
    const char *from = path;
    uint32_t at = 0;

    for (const char *c = path; *c != '\0'; c++) {
        if (*c == '\\' || *c == '/' || *c == ':') {
            from = c + 1;
        }
    }
    while (from[at] != '\0' && from[at] != '.' && at + 1U < size) {
        char c = from[at];

        name[at++] = c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
    }
    name[at] = '\0';
}

/* The host told of a program the current one runs, or of its end (@p path NULL). */
static void tell_runs(const Dos *dos, const char *path, bool windows)
{
    char name[DOS_NAME_SIZE];

    if (dos->os->program_runs == NULL) {
        return;
    }
    if (path == NULL) {
        dos->os->program_runs(dos->os_context, NULL, windows);
        return;
    }
    base_name(path, name, sizeof(name));
    dos->os->program_runs(dos->os_context, name, windows);
}

/* A console PE, which its starter waits for; a GUI PE or a 16-bit program runs beside it. */
static bool console_program(const DosImage *image)
{
    uint8_t header[MZ_HEADER_SIZE];
    uint8_t signature[2] = {0, 0};
    uint8_t subsystem[2] = {0, 0};

    if (!image->read(image->context, 0, header, sizeof(header))) {
        return false;
    }

    uint32_t at =
        word_of(header, MZ_NEW_HEADER) | ((uint32_t) word_of(header, MZ_NEW_HEADER + 2U) << 16);

    return image->read(image->context, at, signature, sizeof(signature)) && signature[0] == 'P' &&
           signature[1] == 'E' &&
           image->read(image->context, at + PE_SUBSYSTEM, subsystem, sizeof(subsystem)) &&
           word_of(subsystem, 0) == SUBSYSTEM_CONSOLE;
}

/*
 * EXEC of a Windows program (ADR-324): the host starts it with the EXEC's
 * environment; with CMDLINE= for its command line, which COMMAND.COM puts
 * there as the line was typed (D2's C6.2), when its first word names the
 * program, else its path and the tail (PROVISIONAL: a program's own start
 * leaves a CMDLINE= of its own in its environment, D1ENV); and with the
 * host's files behind the caller's handles 0 to 2. 4Dh then gives its exit
 * code's low byte, as Windows 95's box gave T05's.
 */
static uint16_t run_windows(DosProcesses *processes, Vm *vm, Dos *dos, const char *path,
                            const DosImage *image, const uint8_t *block)
{
    static char environment[WINDOWS_ENVIRONMENT];
    static char command_line[WINDOWS_COMMAND_LINE];
    static const char cmdline[] = "CMDLINE=";
    uint16_t given = word_of(block, BLOCK_ENVIRONMENT);
    uint16_t segment = given != 0 ? given : guest_word(vm, dos->psp, PSP_ENVIRONMENT);
    uint32_t size = 0;
    uint32_t length = 0;
    uint32_t code = 0;
    DosWindowsStart start;

    if (dos->os->start_windows == NULL) {
        return ERROR_BAD_FORMAT;
    }
    while (size + 2U < sizeof(environment)) {
        uint8_t c = 0;

        (void) cpu_read(vm, segment, (uint16_t) size, &c, 1);
        environment[size++] = (char) c;
        if (c == 0 && (size == 1U || environment[size - 2U] == '\0')) {
            break;
        }
    }
    environment[size] = '\0';
    environment[size + 1U] = '\0';
    command_line[0] = '\0';
    for (const char *at = environment; *at != '\0'; at += length_of(at) + 1U) {
        uint32_t i = 0;

        while (i < CMDLINE_SIZE && at[i] == cmdline[i]) {
            i++;
        }
        if (i == CMDLINE_SIZE && names_program(at + CMDLINE_SIZE, path)) {
            copy_text(command_line, at + CMDLINE_SIZE, sizeof(command_line));
            break;
        }
    }
    if (command_line[0] == '\0') {
        uint8_t tail[DOS_TAIL_SIZE];

        read_far(vm, word_of(block, BLOCK_TAIL + 2U), word_of(block, BLOCK_TAIL), tail,
                 sizeof(tail));
        copy_text(command_line, path, sizeof(command_line));
        length = length_of(command_line);
        for (uint32_t i = 0;
             i < tail[0] && i + 1U < sizeof(tail) && length + 1U < sizeof(command_line); i++) {
            command_line[length++] = (char) tail[1U + i];
        }
        command_line[length] = '\0';
    }
    start.path = path;
    start.command_line = command_line;
    start.environment = environment;
    start.console = console_program(image);
    for (uint16_t handle = 0; handle < 3U; handle++) {
        start.handles[handle] = dos_handle_host(vm, dos, handle);
    }
    if (start.console) {
        tell_runs(dos, path, true);
    }

    uint16_t error = dos->os->start_windows(dos->os_context, &start, &code);

    if (start.console) {
        tell_runs(dos, NULL, true);
    }

    if (error != 0) {
        return error;
    }
    processes->returned = (uint16_t) (code & 0xFFU);

    return 0;
}

static cpu_next_t exec(DosProcesses *processes, Vm *vm, Dos *dos, DosMemory *memory,
                       GuestRegs *regs)
{
    char path[DOS_PATH_SIZE];
    uint8_t block[BLOCK_SIZE];
    uint16_t error = DOS_ERROR_FILE_NOT_FOUND;
    GuestRegs child;
    uint16_t psp = 0;
    uint8_t how = (uint8_t) (regs->eax & 0xFFU);

    if (how != EXEC_RUN && how != EXEC_LOAD && how != EXEC_OVERLAY) {
        return dos_fail(regs, ERROR_INVALID_FUNCTION);
    }
    if (!dos_name_at(vm, regs->ds, regs->edx, DosNameOpened, path, &error)) {
        return dos_fail(regs, error);
    }
    error = DOS_ERROR_FILE_NOT_FOUND;
    read_far(vm, regs->es, (uint16_t) (regs->ebx & DOS_OFFSET_MASK), block, sizeof(block));
    if (dos->os->file_open == NULL) {
        return dos_fail(regs, DOS_ERROR_FILE_NOT_FOUND);
    }

    uint32_t file =
        dos->os->file_open(dos->os_context, path, DosOpenExisting, OPEN_READ_SHARED, 0, &error);

    if (file == 0) {
        return dos_fail(regs, error);
    }

    ProgramFile source = {dos, file};
    DosImage image = {read_file, &source, file_size(dos, file)};

    /* A Windows program runs only: AL 00h after it, BX and DX as they were (D2's C1.8). */
    if (how == EXEC_RUN && kind_of(&image) == ProgramWindows) {
        error = run_windows(processes, vm, dos, path, &image, block);
        dos->os->file_close(dos->os_context, file);
        if (error != 0) {
            return dos_fail(regs, error);
        }
        regs->eax &= ~0xFFU;
        return dos_succeed(regs);
    }
    error = how == EXEC_OVERLAY
                ? load_overlay(vm, &image, block)
                : load_child(vm, dos, memory, path, &image, block, regs, &child, &psp);
    dos->os->file_close(dos->os_context, file);
    if (error != 0) {
        return dos_fail(regs, error);
    }
    if (how == EXEC_OVERLAY) {
        dos_set_word(&regs->eax, 0);
        return dos_succeed(regs);
    }
    (void) push_frame(vm, regs);
    dos->psp = psp;
    dos->dta_segment = psp;
    dos->dta_offset = DTA;
    tell_runs(dos, path, false);
    if (how == EXEC_LOAD) {
        uint16_t at = (uint16_t) (regs->ebx & DOS_OFFSET_MASK);
        uint16_t sp = (uint16_t) (child.esp - 2U);

        (void) cpu_write16(vm, child.ss, sp, (uint16_t) child.eax);
        (void) cpu_write16(vm, regs->es, (uint16_t) (at + BLOCK_STACK), sp);
        (void) cpu_write16(vm, regs->es, (uint16_t) (at + BLOCK_STACK + 2U), child.ss);
        (void) cpu_write16(vm, regs->es, (uint16_t) (at + BLOCK_ENTRY), (uint16_t) child.eip);
        (void) cpu_write16(vm, regs->es, (uint16_t) (at + BLOCK_ENTRY + 2U), child.cs);
        return dos_succeed(regs);
    }
    *regs = child;

    return CpuGoOn;
}

void dos_process_start(DosProcesses *processes, uint16_t root)
{
    processes->root = root;
    processes->returned = 0;
}

/*
 * The current program's end: what DOS gives back, unless it stays resident
 * with @p kept paragraphs of its PSP's block (31h, INT 27h), and its
 * parent's frame.
 */
static cpu_next_t finish(DosProcesses *processes, Vm *vm, Dos *dos, DosMemory *memory,
                         GuestRegs *regs, uint8_t code, uint8_t how, uint16_t kept)
{
    uint16_t psp = dos->psp;
    uint16_t words[FRAME_WORDS];

    /* A DPMI client is one no more: everything from here on is real mode's (ADR-337). */
    if (dos->os->program_ends != NULL) {
        dos->os->program_ends(dos->os_context, vm, psp, how == DOS_END_RESIDENT);
    }
    if (psp == processes->root) {
        dos->ended = true;
        dos->exit_code = code;
        return CpuStop;
    }

    uint16_t parent = guest_word(vm, psp, PSP_PARENT);

    /* The handlers the program started with are back, its INT 22h the return to its parent. */
    for (uint32_t at = 0; at < KEPT_VECTORS; at++) {
        uint16_t offset = guest_word(vm, psp, (uint16_t) (PSP_TERMINATE + at * 4U));
        uint16_t segment = guest_word(vm, psp, (uint16_t) (PSP_TERMINATE + at * 4U + 2U));

        (void) cpu_write16(vm, 0, (VECTOR_TERMINATE + at) * 4U, offset);
        (void) cpu_write16(vm, 0, (VECTOR_TERMINATE + at) * 4U + 2U, segment);
    }
    if (how == DOS_END_RESIDENT) {
        uint16_t largest = 0;
        uint16_t error = 0;

        (void) dos_memory_resize(vm, psp, kept < KEPT_LEAST ? KEPT_LEAST : kept, &largest, &error);
    } else {
        dos_files_close_all(vm, dos, psp);
        dos_memory_release_owned(vm, memory, psp);
    }
    processes->returned = (uint16_t) (((uint16_t) how << 8) | code);
    tell_runs(dos, NULL, false);
    dos->psp = parent;
    dos->dta_segment = parent;
    dos->dta_offset = DTA;

    uint16_t sp = guest_word(vm, parent, PSP_STACK);
    uint16_t ss = guest_word(vm, parent, (uint16_t) (PSP_STACK + 2U));

    for (uint32_t at = 0; at < FRAME_WORDS; at++) {
        words[at] = guest_word(vm, ss, (uint16_t) (sp + at * 2U));
    }
    regs->eax = (regs->eax & LOW_MASK) | words[0];
    regs->ebx = (regs->ebx & LOW_MASK) | words[1];
    regs->ecx = (regs->ecx & LOW_MASK) | words[2];
    regs->edx = (regs->edx & LOW_MASK) | words[3];
    regs->esi = (regs->esi & LOW_MASK) | words[4];
    regs->edi = (regs->edi & LOW_MASK) | words[5];
    regs->ebp = (regs->ebp & LOW_MASK) | words[6];
    regs->ds = words[FRAME_DS];
    regs->es = words[FRAME_ES];
    regs->eflags = (regs->eflags & LOW_MASK) | (words[FRAME_FLAGS] & ~(uint32_t) CPU_FLAG_CARRY);
    regs->ss = ss;
    regs->esp = (regs->esp & LOW_MASK) | (uint16_t) (sp + FRAME_BYTES);
    regs->cs = guest_word(vm, 0, VECTOR_TERMINATE * 4U + 2U);
    regs->eip = guest_word(vm, 0, VECTOR_TERMINATE * 4U);

    /*
     * A parent whose EXEC came through DOS's stub goes on at the stub's IRET,
     * which takes the FLAGS from the frame its handler's chain left: the EXEC
     * worked there too.
     */
    if (regs->cs == dos->stub_segment) {
        uint16_t at = (uint16_t) (regs->esp + 4U);

        (void) cpu_write16(vm, regs->ss, at,
                           (uint16_t) (guest_word(vm, regs->ss, at) & ~CPU_FLAG_CARRY));
    }

    return CpuGoOn;
}

cpu_next_t dos_process_end(DosProcesses *processes, Vm *vm, Dos *dos, DosMemory *memory,
                           GuestRegs *regs, uint8_t code, uint8_t how)
{
    return finish(processes, vm, dos, memory, regs, code, how, 0);
}

cpu_next_t dos_process_keep(DosProcesses *processes, Vm *vm, Dos *dos, DosMemory *memory,
                            GuestRegs *regs, uint8_t code, uint16_t paragraphs)
{
    return finish(processes, vm, dos, memory, regs, code, DOS_END_RESIDENT, paragraphs);
}

bool dos_process_call(DosProcesses *processes, Vm *vm, Dos *dos, DosMemory *memory, GuestRegs *regs,
                      cpu_next_t *next_out)
{
    uint8_t ah = (uint8_t) ((regs->eax >> 8) & 0xFFU);

    /*
     * Where DOS's INT 21h leaves its caller's stack: below the frame it pushes
     * there. A DPMI client's own is none DOS could name, and its host has
     * named another already.
     */
    if (vm->mode == CpuModeReal) {
        (void) cpu_write16(vm, dos->psp, PSP_STACK, (uint16_t) (regs->esp - FRAME_BYTES));
        (void) cpu_write16(vm, dos->psp, (uint16_t) (PSP_STACK + 2U), regs->ss);
    }
    switch (ah) {
    case 0x00:
        *next_out = dos_process_end(processes, vm, dos, memory, regs, 0, DOS_END_NORMAL);
        return true;
    case 0x4B:
        *next_out = exec(processes, vm, dos, memory, regs);
        return true;
    case 0x4C:
        *next_out = dos_process_end(processes, vm, dos, memory, regs, (uint8_t) (regs->eax & 0xFFU),
                                    DOS_END_NORMAL);
        return true;
    /* Its PSP's block kept at DX paragraphs, its handles open (D2 e3: 4Dh gave 0344h). */
    case 0x31:
        *next_out =
            dos_process_keep(processes, vm, dos, memory, regs, (uint8_t) (regs->eax & 0xFFU),
                             (uint16_t) (regs->edx & DOS_OFFSET_MASK));
        return true;
    /* Any program's PSP made the current one, as a resident program's or a debugger's is. */
    case 0x50:
        dos->psp = (uint16_t) (regs->ebx & DOS_OFFSET_MASK);
        *next_out = CpuGoOn;
        return true;
    /* Read once: a second 4Dh finds 0000h (D2 e1). */
    case 0x4D:
        dos_set_word(&regs->eax, processes->returned);
        processes->returned = 0;
        *next_out = dos_succeed(regs);
        return true;
    default:
        return false;
    }
}
