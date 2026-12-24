/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * F95.COM starts Forever95 from DOS, as WIN.COM started Windows 95. It reads
 * BOOT.TXT in the SYSTEM\F95 folder beside it, loads the kernel and the boot
 * modules that file names through DOS, and hands the machine over as GRUB's
 * Multiboot loader does, so the kernel finds what it finds when an ISO
 * starts it. A mark the Shut Down box leaves for MS-DOS mode makes it give
 * DOS's prompt first, and EXIT there starts Forever95 again. F95 /messages
 * shows Forever95's messages as it starts, in place of its window (ADR-800).
 *
 * Everything F95 keeps lives in one context in its segment's zeroed data:
 * a .COM program has one 64 KiB segment, and the stack below its top is
 * too small to hold it.
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "f95_elf.h"
#include "f95_go.h"
#include "f95_info.h"
#include "f95_layout.h"
#include "f95_list.h"
#include "f95_real.h"

#define DOS_VERSION_LOWEST 3U
#define STACK_TOP 0xFFF0U

#define PATH_SIZE 80
#define CHUNK 0x4000U
#define ENVIRONMENT_READ 0x1000U
#define REGIONS_MAX 32
#define LINES_SIZE 0x0C00U
#define LOADER_NAME "F95"

#define XMS_QUERY_FREE 0x0800U
#define XMS_ALLOCATE 0x0900U
#define XMS_FREE 0x0A00U
#define XMS_MOVE 0x0B00U
#define XMS_LOCK 0x0C00U
#define XMS_UNLOCK 0x0D00U
#define XMS_ENABLE_A20 0x0300U

/*
 * VCPI's switch structure (INT 67h DE0Ch): CR3, the linear addresses of the
 * GDTR's and the IDTR's values, LDTR, TR, then the entry's EIP and CS.
 */
#define VCPI_SWITCH_CR3 0
#define VCPI_SWITCH_GDTR 4
#define VCPI_SWITCH_IDTR 8
#define VCPI_SWITCH_LDTR 12
#define VCPI_SWITCH_TR 14
#define VCPI_SWITCH_EIP 16
#define VCPI_SWITCH_CS 20
#define VCPI_SWITCH_SIZE 24
/* The 32-bit TSS VCPI's switch loads, with no I/O map; nothing else reads it. */
#define TSS_SIZE 104
#define TSS_IO_MAP 102
#define PAGE_PRESENT_WRITABLE_USER 0x07U

#define VBE_VERSION_2 0x0200U
#define VBE_VERSION_3 0x0300U
#define VBE_MODES_MAX 128
#define VIDEO_INTERRUPT 0x10U
#define VBE_SUPPORTED 0x0001U
#define VBE_GRAPHICS 0x0010U
#define VBE_LINEAR 0x0080U
#define VBE_DIRECT_COLOUR 6U

typedef struct Boot
{
    char folder[PATH_SIZE];
    char files[PATH_SIZE];
    char comspec[PATH_SIZE];
    char path[PATH_SIZE];
    F95List list;
    F95Kernel kernel;
    F95Layout layout;
    uint32_t sizes[F95_LIST_MODULES_MAX];
    F95Region regions[REGIONS_MAX];
    uint32_t regions_len;
    bool xms;
    uint32_t xms_handle;
    uint32_t xms_base;
    bool xms_locked;
    bool xms_allocated;
    uint32_t staging;
    bool video;
    uint32_t vbe_mode;
    F95Framebuffer framebuffer;
    char command[F95_LIST_COMMAND_SIZE];
    uint32_t lines_at[F95_LIST_MODULES_MAX];
    char lines[LINES_SIZE];
    uint8_t info[F95_INFO_SIZE] __attribute__((aligned(4)));
    uint8_t records[F95_LIST_MODULES_MAX * F95_INFO_MODULE_SIZE] __attribute__((aligned(4)));
    uint8_t map[REGIONS_MAX * F95_INFO_REGION_SIZE] __attribute__((aligned(4)));
    uint8_t go[F95_GO_SIZE] __attribute__((aligned(8)));
    uint8_t vbe_controller[512];
    uint8_t vbe_mode_info[256];
    uint16_t vbe_modes[VBE_MODES_MAX];
    /* The BIOS's interrupts DOS kept, and what was in their places meanwhile. */
    F95Vector bios[F95_VECTORS_COUNT];
    F95Vector resident[F95_VECTORS_COUNT];
    uint32_t vectors_len;
    uint8_t buffer[CHUNK] __attribute__((aligned(4)));
    bool vcpi;
    uint8_t vcpi_switch[VCPI_SWITCH_SIZE] __attribute__((aligned(4)));
    uint8_t tss[TSS_SIZE] __attribute__((aligned(4)));
    uint8_t idtr[8] __attribute__((aligned(4)));
} Boot;

static Boot boot;

static void say_path(const char *before, const char *path, const char *after)
{
    Dos16Text text;

    dos16_text_start(&text);
    dos16_text_add(&text, before);
    dos16_text_add(&text, path);
    dos16_text_add(&text, after);
    dos16_say(text.text);
}

static uint32_t read_u16(const uint8_t *at)
{
    return (uint32_t) at[0] | ((uint32_t) at[1] << 8);
}

static uint32_t read_u32(const uint8_t *at)
{
    return read_u16(at) | (read_u16(at + 2) << 16);
}

static void write_u16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static void write_u32(uint8_t *at, uint32_t value)
{
    write_u16(at, value);
    write_u16(at + 2, value >> 16);
}

/*
 * DOS puts a program's own path after its environment's last string and a
 * word: F95's folder is that path's, and its files are in SYSTEM\F95 there,
 * whether DOS ran it as F95.COM or, through IO.SYS, as WIN.COM. COMSPEC is
 * kept for MS-DOS mode.
 */
static bool find_folders(void)
{
    char *environment = (char *) boot.buffer;
    uint32_t at = 0;

    dos16_far_read(dos16_psp_word(DOS16_PSP_ENVIRONMENT) << 4, environment, ENVIRONMENT_READ);
    environment[ENVIRONMENT_READ - 1] = '\0';
    dos16_path_join(boot.comspec, PATH_SIZE, "C:\\COMMAND.COM", "");
    while (at + 4 < ENVIRONMENT_READ && environment[at] != '\0') {
        if (dos16_starts_with(environment + at, "COMSPEC=") &&
            dos16_length(environment + at + 8) < PATH_SIZE) {
            dos16_path_join(boot.comspec, PATH_SIZE, environment + at + 8, "");
        }
        at += dos16_length(environment + at) + 1;
    }

    const char *program = environment + at + 3;
    uint32_t cut = 0;

    if (at + 3 >= ENVIRONMENT_READ || dos16_length(program) >= PATH_SIZE) {
        return false;
    }
    for (uint32_t i = 0; program[i] != '\0'; i++) {
        if (program[i] == '\\') {
            cut = i + 1;
        }
    }
    if (cut == 0) {
        return false;
    }
    for (uint32_t i = 0; i < cut; i++) {
        boot.folder[i] = program[i];
    }
    boot.folder[cut] = '\0';

    return dos16_path_join(boot.files, PATH_SIZE, boot.folder, "SYSTEM\\F95\\");
}

static const char *list_problem(f95_list_result_t result)
{
    switch (result) {
    case F95ListNoKernel:
        return "names no kernel";
    case F95ListSecondKernel:
        return "names a second kernel";
    case F95ListUnknownLine:
        return "is neither a kernel line nor a module line";
    case F95ListNoFile:
        return "names no file";
    case F95ListBadFile:
        return "names a file that is not a short name in its folder";
    case F95ListTooLong:
        return "is longer than the kernel keeps";
    case F95ListTooManyModules:
        return "is one module too many";
    case F95ListOk:
        break;
    }

    return "is wrong";
}

/* A whole small file into the buffer, terminated; false if missing, unreadable or too big. */
static bool read_small_file(const char *path, uint32_t *size)
{
    uint32_t handle;
    uint32_t done = 0;
    bool read;

    if (!dos16_open(path, &handle)) {
        return false;
    }
    read = dos16_read(handle, boot.buffer, CHUNK, &done);
    dos16_close(handle);
    if (!read || done == CHUNK) {
        return false;
    }
    boot.buffer[done] = 0;
    *size = done;

    return true;
}

static bool messages_asked(void)
{
    static char tail[DOS16_PSP_TAIL_MAX];
    uint32_t length = dos16_psp_word(DOS16_PSP_TAIL) & 0xFFU;

    dos16_far_read((dos16_segment() << 4) + DOS16_PSP_TAIL + 1U, tail, sizeof(tail));

    return f95_list_messages_asked(tail, length < sizeof(tail) ? length : sizeof(tail));
}

static bool read_list(void)
{
    uint32_t size = 0;
    uint32_t line = 0;
    Dos16Text text;

    if (!dos16_path_join(boot.path, PATH_SIZE, boot.files, "BOOT.TXT") ||
        !read_small_file(boot.path, &size)) {
        say_path("F95: cannot read ", boot.path, "");
        return false;
    }

    f95_list_result_t result = f95_list_read((const char *) boot.buffer, size, &boot.list, &line);

    if (result != F95ListOk) {
        dos16_text_start(&text);
        dos16_text_add(&text, "F95: ");
        dos16_text_add(&text, boot.path);
        if (line != 0) {
            dos16_text_add(&text, " line ");
            dos16_text_decimal(&text, line);
        }
        dos16_text_add(&text, " ");
        dos16_text_add(&text, list_problem(result));
        dos16_say(text.text);
        return false;
    }
    if (!f95_list_command_line(boot.files, &boot.list, messages_asked(), boot.command,
                               sizeof(boot.command))) {
        dos16_say("F95: the kernel's command line is longer than the kernel keeps");
        return false;
    }

    return true;
}

/*
 * The Shut Down box's MS-DOS mode restarts the machine and leaves MSDOS.TAG:
 * F95 deletes it and gives DOS's prompt in a shell of its own, running
 * DOSSTART.BAT as Windows 95 did there, and starts Forever95 when the shell
 * ends. Answers false when F95 is to stay in DOS instead.
 */
static bool ms_dos_mode(void)
{
    static char tail[PATH_SIZE + 8];
    static uint8_t parameters[14];
    uint32_t handle;
    uint32_t segment = dos16_segment();

    if (!dos16_path_join(boot.path, PATH_SIZE, boot.files, "MSDOS.TAG") ||
        !dos16_open(boot.path, &handle)) {
        return true;
    }
    dos16_close(handle);
    if (!dos16_delete(boot.path)) {
        say_path("F95: cannot delete ", boot.path, "");
    }
    dos16_serial_line("F95: MS-DOS mode");
    dos16_screen_line("Forever95 is not running. Type EXIT to start it again.");

    uint32_t length = 0;

    if (dos16_path_join(boot.path, PATH_SIZE, boot.folder, "DOSSTART.BAT") &&
        dos16_open(boot.path, &handle)) {
        dos16_close(handle);
        static const char k[] = " /K ";

        for (uint32_t i = 0; k[i] != '\0'; i++) {
            tail[1 + length++] = k[i];
        }
        for (uint32_t i = 0; boot.path[i] != '\0'; i++) {
            tail[1 + length++] = boot.path[i];
        }
    }
    tail[0] = (char) length;
    tail[1 + length] = '\r';

    write_u16(parameters, 0);
    write_u16(parameters + 2, (uint32_t) (uintptr_t) tail);
    write_u16(parameters + 4, segment);
    write_u16(parameters + 6, DOS16_PSP_FIRST_FCB);
    write_u16(parameters + 8, segment);
    write_u16(parameters + 10, DOS16_PSP_SECOND_FCB);
    write_u16(parameters + 12, segment);
    if (!dos16_resize(DOS16_SEGMENT_PARAGRAPHS) ||
        (dos16_exec(boot.comspec, parameters) & 0x80000000U) != 0) {
        say_path("F95: cannot start ", boot.comspec, "");
        return false;
    }

    return true;
}

static const char *kernel_problem(f95_elf_result_t result)
{
    switch (result) {
    case F95ElfNotElf:
        return "is not an ELF image";
    case F95ElfNotI386:
        return "is not a 32-bit 386 image";
    case F95ElfNotExecutable:
        return "is not an executable";
    case F95ElfHeadersOutside:
        return "has its headers past its first 8 KiB";
    case F95ElfTooManySegments:
        return "has more segments than F95 loads";
    case F95ElfNoSegments:
        return "has nothing to load";
    case F95ElfBadSegment:
        return "has a segment that does not fit";
    case F95ElfBelowOneMiB:
        return "wants memory below 1 MiB";
    case F95ElfOverlap:
        return "has segments that overlap";
    case F95ElfEntryOutside:
        return "starts outside what it loads";
    case F95ElfNoMultiboot:
        return "has no Multiboot header";
    case F95ElfUnsupported:
        return "asks for what F95 cannot give";
    case F95ElfOk:
        break;
    }

    return "cannot be loaded";
}

static bool read_kernel(void)
{
    uint32_t handle;
    uint32_t done = 0;
    bool read;

    if (!dos16_path_join(boot.path, PATH_SIZE, boot.files, boot.list.kernel) ||
        !dos16_open(boot.path, &handle)) {
        say_path("F95: cannot read ", boot.path, "");
        return false;
    }
    read = dos16_read(handle, boot.buffer, F95_ELF_HEAD_SIZE, &done);
    dos16_close(handle);
    if (!read) {
        say_path("F95: cannot read ", boot.path, "");
        return false;
    }

    f95_elf_result_t result = f95_elf_read(boot.buffer, done, &boot.kernel);

    if (result != F95ElfOk) {
        say_path("F95: ", boot.path, "");
        dos16_say(kernel_problem(result));
        return false;
    }

    return true;
}

static bool size_modules(void)
{
    for (uint32_t i = 0; i < boot.list.modules_len; i++) {
        uint32_t handle;
        bool sized;

        if (!dos16_path_join(boot.path, PATH_SIZE, boot.files, boot.list.modules[i].file) ||
            !dos16_open(boot.path, &handle)) {
            say_path("F95: cannot read ", boot.path, "");
            return false;
        }
        sized = dos16_seek(handle, 0, DOS16_SEEK_FROM_END, &boot.sizes[i]);
        dos16_close(handle);
        if (!sized) {
            say_path("F95: cannot read ", boot.path, "");
            return false;
        }
    }

    return true;
}

static bool read_memory_map(void)
{
    uint32_t cursor = 0;
    uint8_t entry[24];

    boot.regions_len = 0;
    do {
        uint32_t size = 0;

        if (!f95_bios_memory_map(&cursor, entry, &size) || size < 20) {
            break;
        }

        F95Region *region = &boot.regions[boot.regions_len];

        region->base_low = read_u32(entry);
        region->base_high = read_u32(entry + 4);
        region->length_low = read_u32(entry + 8);
        region->length_high = read_u32(entry + 12);
        region->type = read_u32(entry + 16);
        f95_info_region(boot.map + boot.regions_len * F95_INFO_REGION_SIZE, region);
        boot.regions_len++;
    } while (cursor != 0 && boot.regions_len < REGIONS_MAX);

    if (boot.regions_len == 0) {
        /* A BIOS older than E820h gives the memory by sizes: E801h, else 88h. */
        uint32_t below_16m_kb = 0;
        uint32_t above_16m_blocks = 0;

        if (!f95_bios_e801(&below_16m_kb, &above_16m_blocks)) {
            above_16m_blocks = 0;
            if (!f95_bios_extended_kb(&below_16m_kb)) {
                below_16m_kb = 0;
            }
        }
        boot.regions_len = f95_layout_sized_regions(f95_bios_conventional_kb(), below_16m_kb,
                                                    above_16m_blocks, boot.regions);
        for (uint32_t i = 0; i < boot.regions_len; i++) {
            f95_info_region(boot.map + i * F95_INFO_REGION_SIZE, &boot.regions[i]);
        }
    }
    if (boot.regions_len == 0) {
        dos16_say("F95: the BIOS gives no memory map");
        return false;
    }

    return true;
}

/* The layout, and each module's line, both checked before a byte is staged. */
static bool plan(void)
{
    uint32_t used = 0;

    if (!f95_layout_place(&boot.kernel, boot.sizes, boot.list.modules_len, &boot.layout) ||
        !f95_layout_available(boot.regions, boot.regions_len, boot.layout.base, boot.layout.end)) {
        dos16_say("F95: there is not enough memory where the kernel and its modules go");
        return false;
    }
    for (uint32_t i = 0; i < boot.list.modules_len; i++) {
        if (!f95_list_module_line(boot.files, &boot.list.modules[i], boot.lines + used,
                                  LINES_SIZE - used)) {
            say_path("F95: the line of ", boot.list.modules[i].file, " is too long");
            return false;
        }
        boot.lines_at[i] = used;
        used += dos16_length(boot.lines + used) + 1;
        if (dos16_length(boot.lines + boot.lines_at[i]) >= F95_LIST_LINE_SIZE) {
            say_path("F95: the line of ", boot.list.modules[i].file,
                     " is longer than the kernel keeps");
            return false;
        }
    }

    return true;
}

static bool mode_matches(uint32_t version)
{
    const uint8_t *info = boot.vbe_mode_info;
    uint32_t attributes = read_u16(info);
    const F95Video *video = &boot.kernel.video;

    if ((attributes & (VBE_SUPPORTED | VBE_GRAPHICS | VBE_LINEAR)) !=
            (VBE_SUPPORTED | VBE_GRAPHICS | VBE_LINEAR) ||
        read_u16(info + 18) != video->width || read_u16(info + 20) != video->height ||
        info[25] != video->depth || info[27] != VBE_DIRECT_COLOUR) {
        return false;
    }

    F95Framebuffer *framebuffer = &boot.framebuffer;
    /* VBE 3 gives the linear framebuffer's pitch and colours fields of their own. */
    const uint8_t *colours = version >= VBE_VERSION_3 ? info + 54 : info + 31;

    framebuffer->address = read_u32(info + 40);
    framebuffer->pitch = version >= VBE_VERSION_3 ? read_u16(info + 50) : read_u16(info + 16);
    framebuffer->width = video->width;
    framebuffer->height = video->height;
    framebuffer->depth = (uint8_t) video->depth;
    framebuffer->red_bits = colours[0];
    framebuffer->red_shift = colours[1];
    framebuffer->green_bits = colours[2];
    framebuffer->green_shift = colours[3];
    framebuffer->blue_bits = colours[4];
    framebuffer->blue_shift = colours[5];

    return true;
}

/* The mode the kernel's header asks for, found before anything is loaded; set only at the end. */
static bool find_video(void)
{
    Dos16Text text;

    boot.video = false;
    if (!boot.kernel.video.wanted) {
        return true;
    }
    if (f95_vbe_controller(boot.vbe_controller) && read_u32(boot.vbe_controller) == 0x41534556U &&
        read_u16(boot.vbe_controller + 4) >= VBE_VERSION_2) {
        uint32_t version = read_u16(boot.vbe_controller + 4);
        uint32_t list =
            read_u16(boot.vbe_controller + 14) + (read_u16(boot.vbe_controller + 16) << 4);

        dos16_far_read(list, boot.vbe_modes, sizeof(boot.vbe_modes));
        for (uint32_t i = 0; i < VBE_MODES_MAX && boot.vbe_modes[i] != 0xFFFFU; i++) {
            if (f95_vbe_mode(boot.vbe_modes[i], boot.vbe_mode_info) && mode_matches(version)) {
                boot.video = true;
                boot.vbe_mode = boot.vbe_modes[i];
                return true;
            }
        }
    }

    dos16_text_start(&text);
    dos16_text_add(&text, "F95: the display has no ");
    dos16_text_decimal(&text, boot.kernel.video.width);
    dos16_text_add(&text, "x");
    dos16_text_decimal(&text, boot.kernel.video.height);
    dos16_text_add(&text, "x");
    dos16_text_decimal(&text, boot.kernel.video.depth);
    dos16_text_add(&text, " mode with a linear framebuffer");
    dos16_say(text.text);

    return false;
}

static uint32_t xms(uint32_t ax, uint32_t dx)
{
    F95XmsRegisters registers = {ax, 0, dx, 0};

    (void) f95_xms_call(&registers);

    return registers.ax;
}

static void release_staging(void)
{
    if (boot.xms_locked) {
        (void) xms(XMS_UNLOCK, boot.xms_handle);
        boot.xms_locked = false;
    }
    if (boot.xms_allocated) {
        (void) xms(XMS_FREE, boot.xms_handle);
        boot.xms_allocated = false;
    }
}

/*
 * With an XMS driver the staging area is a block it gives, its largest, so
 * nothing else that keeps memory there (SMARTDRV's cache) is overwritten
 * while DOS still runs. Without one, nothing keeps memory above 1 MiB, and
 * the area goes right above the layout.
 */
static bool make_staging(void)
{
    uint32_t span = boot.layout.end - boot.layout.base;
    bool fits = false;

    boot.xms = f95_xms_find();
    if (boot.xms) {
        F95XmsRegisters registers = {XMS_QUERY_FREE, 0, 0, 0};
        uint32_t largest;

        (void) f95_xms_call(&registers);
        largest = registers.ax;
        registers.ax = XMS_ALLOCATE;
        registers.dx = largest;
        if (largest != 0 && f95_xms_call(&registers) == 1) {
            boot.xms_allocated = true;
            boot.xms_handle = registers.dx;
            registers.ax = XMS_LOCK;
            registers.dx = boot.xms_handle;
            if (f95_xms_call(&registers) == 1) {
                boot.xms_locked = true;
                boot.xms_base = (registers.dx << 16) | registers.bx;
                fits = f95_layout_staging(&boot.layout, boot.xms_base,
                                          boot.xms_base + largest * 1024U, &boot.staging);
            }
        }
    } else {
        fits =
            f95_layout_staging(&boot.layout, boot.layout.end, 0xFFFFFFFFU, &boot.staging) &&
            f95_layout_available(boot.regions, boot.regions_len, boot.staging, boot.staging + span);
    }
    if (!fits) {
        release_staging();
        dos16_say("F95: there is not enough memory to load Forever95");
        return false;
    }

    return true;
}

static void put_descriptor(uint8_t *at, uint32_t base, uint32_t limit, uint8_t access)
{
    write_u16(at, limit);
    write_u16(at + 2, base);
    at[4] = (uint8_t) (base >> 16);
    at[5] = access;
    at[6] = 0;
    at[7] = (uint8_t) (base >> 24);
}

/* Bytes of the buffer to a staged place. Both ways move words, so an odd count takes one more. */
static bool stage(uint32_t target, uint32_t length)
{
    uint32_t linear = (dos16_segment() << 4) + (uint32_t) (uintptr_t) boot.buffer;
    uint32_t even = (length + 1U) & ~1U;

    if (boot.xms) {
        static uint8_t move[16] __attribute__((aligned(4)));
        F95XmsRegisters registers = {XMS_MOVE, 0, 0, (uint32_t) (uintptr_t) move};

        write_u32(move, even);
        write_u16(move + 4, 0);
        write_u32(move + 6, (dos16_segment() << 16) | (uint32_t) (uintptr_t) boot.buffer);
        write_u16(move + 10, boot.xms_handle);
        write_u32(move + 12, target - boot.xms_base);
        return f95_xms_call(&registers) == 1;
    }

    static uint8_t table[48];

    for (uint32_t i = 0; i < sizeof(table); i++) {
        table[i] = 0;
    }
    put_descriptor(table + 16, linear, 0xFFFFU, 0x93U);
    put_descriptor(table + 24, target, 0xFFFFU, 0x93U);

    return f95_bios_move(table, even / 2U);
}

/* Bytes of an open file, from where it stands, to a staged place. */
static bool copy_file(uint32_t handle, uint32_t target, uint32_t length)
{
    while (length != 0) {
        uint32_t want = length < CHUNK ? length : CHUNK;
        uint32_t done = 0;

        if (!dos16_read(handle, boot.buffer, want, &done) || done != want || !stage(target, want)) {
            return false;
        }
        target += want;
        length -= want;
    }

    return true;
}

/* In rising address order: a staged odd byte past one piece is overwritten by the next. */
static bool load(void)
{
    uint32_t handle;
    bool loaded = true;

    if (!dos16_path_join(boot.path, PATH_SIZE, boot.files, boot.list.kernel) ||
        !dos16_open(boot.path, &handle)) {
        say_path("F95: cannot read ", boot.path, "");
        return false;
    }
    for (uint32_t i = 0; i < boot.kernel.segments_len && loaded; i++) {
        const F95Segment *segment = &boot.kernel.segments[i];
        uint32_t position;

        loaded = dos16_seek(handle, segment->offset, DOS16_SEEK_FROM_START, &position) &&
                 copy_file(handle, boot.staging + (segment->address - boot.layout.base),
                           segment->file_size);
    }
    dos16_close(handle);
    if (!loaded) {
        say_path("F95: cannot read ", boot.path, "");
        return false;
    }

    for (uint32_t i = 0; i < boot.list.modules_len; i++) {
        if (!dos16_path_join(boot.path, PATH_SIZE, boot.files, boot.list.modules[i].file) ||
            !dos16_open(boot.path, &handle)) {
            say_path("F95: cannot read ", boot.path, "");
            return false;
        }
        loaded = copy_file(handle, boot.staging + (boot.layout.module_start[i] - boot.layout.base),
                           boot.sizes[i]);
        dos16_close(handle);
        if (!loaded) {
            say_path("F95: cannot read ", boot.path, "");
            return false;
        }
    }

    return true;
}

static void build_information(void)
{
    uint32_t linear = dos16_segment() << 4;
    F95InfoParts parts;

    for (uint32_t i = 0; i < boot.list.modules_len; i++) {
        f95_info_module(boot.records + i * F95_INFO_MODULE_SIZE, boot.layout.module_start[i],
                        boot.layout.module_end[i],
                        linear + (uint32_t) (uintptr_t) (boot.lines + boot.lines_at[i]));
    }
    parts.command_line = linear + (uint32_t) (uintptr_t) boot.command;
    parts.modules = linear + (uint32_t) (uintptr_t) boot.records;
    parts.modules_len = boot.list.modules_len;
    parts.memory_map = linear + (uint32_t) (uintptr_t) boot.map;
    parts.memory_map_size = boot.regions_len * F95_INFO_REGION_SIZE;
    parts.loader_name = linear + (uint32_t) (uintptr_t) LOADER_NAME;
    parts.framebuffer = boot.video ? &boot.framebuffer : NULL;
    f95_info_block(boot.info, &parts);
}

static void build_go(void)
{
    uint32_t linear = dos16_segment() << 4;
    uint8_t *go = boot.go;
    uint32_t zeros = 0;

    write_u16(go + F95_GO_GDTR, 8U * F95_GO_GDT_ENTRIES - 1U);
    write_u32(go + F95_GO_GDTR + 2, linear + (uint32_t) (uintptr_t) (go + F95_GO_GDT));
    write_u32(go + F95_GO_JUMP, linear + (uint32_t) (uintptr_t) f95_go_32);
    write_u16(go + F95_GO_JUMP + 4, F95_GO_CODE_SELECTOR);
    write_u32(go + F95_GO_ENTRY, boot.kernel.entry);
    write_u32(go + F95_GO_INFO, linear + (uint32_t) (uintptr_t) boot.info);
    write_u32(go + F95_GO_SOURCE, boot.staging);
    write_u32(go + F95_GO_TARGET, boot.layout.base);
    write_u32(go + F95_GO_LENGTH, boot.layout.end - boot.layout.base);
    write_u32(go + F95_GO_STACK, linear + STACK_TOP);
    for (uint32_t i = 0; i < boot.kernel.segments_len; i++) {
        const F95Segment *segment = &boot.kernel.segments[i];

        if (segment->memory_size > segment->file_size) {
            uint8_t *zero = go + F95_GO_ZERO + zeros * F95_GO_ZERO_SIZE;

            write_u32(zero, segment->address + segment->file_size);
            write_u32(zero + 4, segment->memory_size - segment->file_size);
            zeros++;
        }
    }
    write_u32(go + F95_GO_ZERO_COUNT, zeros);
    for (uint32_t i = 0; i < 8; i++) {
        go[F95_GO_GDT + i] = 0;
    }
    /* Flat 4 GiB code and data, 32-bit, as a Multiboot kernel is entered with. */
    put_descriptor(go + F95_GO_GDT + 8, 0, 0xFFFFU, 0x9AU);
    go[F95_GO_GDT + 8 + 6] = 0xCFU;
    put_descriptor(go + F95_GO_GDT + 16, 0, 0xFFFFU, 0x92U);
    go[F95_GO_GDT + 16 + 6] = 0xCFU;
}

/* Enough after a gate that checks for itself whether the line is open. */
#define A20_TICKS_ASKED 2U
/*
 * Three seconds and one second at 18.2 ticks a second, rounded up, and one tick more
 * because the first may begin at once. The line may open late after a gate that does
 * not check for itself.
 */
#define A20_TICKS_PULLED 56U
#define A20_TICKS_BETWEEN 20U
/* For a clock that stands still. */
#define A20_TRIES_MAX 5000000U

static bool a20_settled(uint32_t ticks)
{
    uint32_t last = f95_bios_ticks();
    uint32_t begun = 0U;
    uint32_t tries = 0U;

    while (!f95_a20_on()) {
        uint32_t now = f95_bios_ticks();

        /*
         * Changes are counted, not a difference taken, as the clock restarts at midnight.
         * The tries start again with each, or a fast PC could run out of them too early.
         */
        if (now != last) {
            last = now;
            begun++;
            tries = 0U;
        }
        tries++;
        if (begun >= ticks || tries >= A20_TRIES_MAX) {
            return false;
        }
        f95_io_delay();
    }

    return true;
}

static bool a20_through_8042(void)
{
    if (f95_8042_a20(false) && a20_settled(A20_TICKS_BETWEEN)) {
        return true;
    }

    /* An odd controller may open the line and still seem busy, so only the line is asked. */
    (void) f95_8042_a20(true);

    return a20_settled(A20_TICKS_PULLED);
}

/*
 * A20 on, each gate tried in turn and each checked, since a PC may lack the
 * fast gate or the BIOS's call: XMS's, the BIOS's, port 92h, the 8042's.
 */
static bool a20_on(void)
{
    if (f95_a20_on()) {
        return true;
    }
    if (boot.xms && xms(XMS_ENABLE_A20, 0) == 1 && a20_settled(A20_TICKS_ASKED)) {
        return true;
    }
    if (f95_bios_a20() && a20_settled(A20_TICKS_ASKED)) {
        return true;
    }
    f95_port_92_a20();
    if (a20_settled(A20_TICKS_PULLED)) {
        return true;
    }

    return a20_through_8042();
}

/*
 * VCPI's switch made ready: the server's page table entries and descriptors,
 * a page directory over its table, a TSS and the switch structure, the
 * directory and the table in the buffer staging is done with. Paging goes off
 * right after the switch and the kernel is handed addresses in F95's memory,
 * so F95's 64 KB must be mapped where they are: as a memory manager leaves
 * conventional memory, unlike an upper memory block.
 */
static bool vcpi_ready(uint32_t linear)
{
    uint32_t buffer = linear + (uint32_t) (uintptr_t) boot.buffer;
    uint32_t directory = (buffer + F95_LAYOUT_PAGE - 1U) & ~(F95_LAYOUT_PAGE - 1U);
    uint8_t *directory_at = boot.buffer + (directory - buffer);
    uint8_t *table_at = directory_at + F95_LAYOUT_PAGE;
    uint32_t table = (uint32_t) (uintptr_t) table_at;
    uint16_t table_end = 0;
    uint32_t entries;

    for (uint32_t i = 0; i < 2U * F95_LAYOUT_PAGE; i++) {
        directory_at[i] = 0;
    }
    if (!f95_vcpi_interface((uint16_t) table,
                            (uint16_t) (uintptr_t) (boot.go + F95_GO_GDT + F95_GO_VCPI_SELECTOR),
                            &table_end) ||
        table_end <= table || table_end > table + F95_LAYOUT_PAGE) {
        dos16_say("F95: cannot take protected mode through the memory manager's VCPI");
        return false;
    }
    entries = (table_end - table) / 4U;
    for (uint32_t page = linear / F95_LAYOUT_PAGE; page <= (linear + 0xFFFFU) / F95_LAYOUT_PAGE;
         page++) {
        uint32_t entry = page < entries ? read_u32(table_at + page * 4U) : 0;

        if ((entry & 0x01U) == 0 || (entry & ~(F95_LAYOUT_PAGE - 1U)) != page * F95_LAYOUT_PAGE) {
            dos16_say("F95: cannot start the kernel from memory the memory manager has moved; "
                      "start F95 in conventional memory");
            return false;
        }
    }
    write_u32(directory_at, (directory + F95_LAYOUT_PAGE) | PAGE_PRESENT_WRITABLE_USER);
    put_descriptor(boot.go + F95_GO_GDT + F95_GO_TSS_SELECTOR,
                   linear + (uint32_t) (uintptr_t) boot.tss, TSS_SIZE - 1U, 0x89U);
    write_u16(boot.tss + TSS_IO_MAP, TSS_SIZE);
    write_u32(boot.vcpi_switch + VCPI_SWITCH_CR3, directory);
    write_u32(boot.vcpi_switch + VCPI_SWITCH_GDTR,
              linear + (uint32_t) (uintptr_t) (boot.go + F95_GO_GDTR));
    write_u32(boot.vcpi_switch + VCPI_SWITCH_IDTR, linear + (uint32_t) (uintptr_t) boot.idtr);
    write_u16(boot.vcpi_switch + VCPI_SWITCH_LDTR, 0);
    write_u16(boot.vcpi_switch + VCPI_SWITCH_TR, F95_GO_TSS_SELECTOR);
    write_u32(boot.vcpi_switch + VCPI_SWITCH_EIP, linear + (uint32_t) (uintptr_t) f95_vcpi_32);
    write_u16(boot.vcpi_switch + VCPI_SWITCH_CS, F95_GO_CODE_SELECTOR);

    return true;
}

/*
 * The BIOS's interrupts are its own again (f95_vectors.h): the last thing
 * before the kernel, as DOS's own services may go through what is resident.
 */
static void give_interrupts_back(void)
{
    uint8_t table[F95_VECTORS_SIZE];

    dos16_far_read(F95_VECTORS_AT, table, sizeof(table));
    boot.vectors_len = f95_vectors_read(table, boot.bios);
    for (uint32_t i = 0; i < boot.vectors_len; i++) {
        boot.resident[i] = f95_vector(boot.bios[i].number);
        f95_vector_put(boot.bios[i]);
        if (boot.bios[i].number == VIDEO_INTERRUPT &&
            boot.bios[i].handler != boot.resident[i].handler) {
            dos16_serial_line("F95: the video BIOS's interrupt is its own again");
        }
    }
}

/* DOS goes on after all, with what is resident in it. */
static void take_interrupts_again(void)
{
    for (uint32_t i = 0; i < boot.vectors_len; i++) {
        f95_vector_put(boot.resident[i]);
    }
}

int dos16_main(void)
{
    Dos16Text text;

    /*
     * In virtual 8086 mode the ports belong to whatever runs DOS, so these
     * refusals go through DOS alone. Windows keeps the processor; a memory
     * manager such as EMM386 lends protected mode through VCPI, if it offers it.
     */
    if (dos16_virtual_8086()) {
        if (dos16_windows_runs()) {
            dos16_screen_line("F95: Forever95 cannot start inside Windows");
            return 1;
        }
        if (!dos16_vcpi()) {
            dos16_screen_line("F95: Forever95 cannot start while a memory manager runs DOS in "
                              "virtual 8086 mode and offers no VCPI");
            return 1;
        }
        boot.vcpi = true;
    }
    if ((dos16_version() & 0xFFU) < DOS_VERSION_LOWEST) {
        dos16_say("F95: Forever95 needs DOS 3 or later");
        return 1;
    }
    if (dos16_psp_word(DOS16_PSP_TOP_OF_MEMORY) < dos16_segment() + DOS16_SEGMENT_PARAGRAPHS) {
        dos16_say("F95: Forever95 needs 64 KB of conventional memory free");
        return 1;
    }
    if (!find_folders()) {
        dos16_say("F95: cannot find the folder F95 was started from");
        return 1;
    }
    if (!read_list()) {
        return 1;
    }
    if (!ms_dos_mode()) {
        return 0;
    }
    dos16_screen_line("Starting Forever95...");
    dos16_serial_line("F95: starting Forever95");
    dos16_text_start(&text);
    dos16_text_add(&text, "F95: the kernel's line is ");
    dos16_text_add(&text, boot.command);
    dos16_serial_line(text.text);
    if (!read_kernel() || !size_modules() || !read_memory_map() || !plan() || !find_video() ||
        !make_staging()) {
        return 1;
    }
    if (!load()) {
        release_staging();
        return 1;
    }
    build_information();
    build_go();
    dos16_commit_caches();
    dos16_flush();
    /* A memory manager keeps A20 on for its own memory, and emulates it for DOS alone. */
    if (!boot.vcpi && !a20_on()) {
        release_staging();
        dos16_say("F95: the A20 line could not be turned on");
        return 1;
    }
    if (boot.vcpi && !vcpi_ready(dos16_segment() << 4)) {
        release_staging();
        return 1;
    }

    dos16_text_start(&text);
    dos16_text_add(&text, "F95: kernel ");
    dos16_text_hex(&text, boot.layout.base);
    dos16_text_add(&text, "-");
    dos16_text_hex(&text, boot.layout.kernel_end);
    dos16_text_add(&text, ", ");
    dos16_text_decimal(&text, boot.list.modules_len);
    dos16_text_add(&text, " modules to ");
    dos16_text_hex(&text, boot.layout.end);
    dos16_text_add(&text, boot.xms ? ", staged in XMS at " : ", staged at ");
    dos16_text_hex(&text, boot.staging);
    dos16_serial_line(text.text);
    if (boot.video && !f95_vbe_set(boot.vbe_mode)) {
        release_staging();
        dos16_say("F95: the display's mode could not be set");
        return 1;
    }
    give_interrupts_back();
    if (boot.vcpi) {
        uint32_t linear = dos16_segment() << 4;

        dos16_serial_line("F95: starting the kernel through VCPI");
        f95_vcpi_switch(linear + (uint32_t) (uintptr_t) boot.vcpi_switch,
                        linear + (uint32_t) (uintptr_t) boot.go);
        take_interrupts_again();
        release_staging();
        dos16_say("F95: cannot switch to protected mode through the memory manager's VCPI");
        return 1;
    }
    dos16_serial_line("F95: starting the kernel");
    f95_go(boot.go);
}
