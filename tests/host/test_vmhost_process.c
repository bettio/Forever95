/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "dos.h"
#include "dos_memory.h"
#include "dos_process.h"
#include "vmhost_fake.h"

static VmhostFake fake;
static Vm vm;
static Dos dos;
static DosMemory memory;
static DosProcesses processes;

/* A program that ends with the code in AL: MOV AH,4Ch; INT 21h. */
static const uint8_t child_com[] = {0xB4, 0x4C, 0xCD, 0x21};

/* An MZ that is a Windows program: PE's signature at its new header. */
static uint8_t windows_exe[0x80];

typedef struct
{
    const char *name;
    const uint8_t *bytes;
    uint32_t size;
} ProcessFile;

static ProcessFile process_files[3];
static int process_open = -1;
static uint32_t process_position;
static uint32_t process_closes;

static bool process_write(void *context, uint16_t handle, const uint8_t *bytes, uint32_t count,
                          uint32_t *written_out)
{
    (void) context;
    (void) handle;
    (void) bytes;
    *written_out = count;

    return true;
}

static void process_stub(void *context, const char *name)
{
    (void) context;
    (void) name;
}

static uint32_t process_file_open(void *context, const char *path, uint8_t how, uint8_t mode,
                                  uint16_t attributes, uint16_t *error_out)
{
    (void) context;
    (void) how;
    (void) mode;
    (void) attributes;
    for (int at = 0; at < 3; at++) {
        if (process_files[at].name != NULL && strcmp(process_files[at].name, path) == 0) {
            process_open = at;
            process_position = 0;
            return (uint32_t) at + 1U;
        }
    }
    *error_out = 2;

    return 0;
}

static bool process_file_read(void *context, uint32_t file, uint8_t *bytes, uint32_t count,
                              uint32_t *done_out, uint16_t *error_out)
{
    const ProcessFile *read = &process_files[file - 1U];
    uint32_t left = read->size - process_position;
    uint32_t done = count < left ? count : left;

    (void) context;
    (void) error_out;
    memcpy(bytes, read->bytes + process_position, done);
    process_position += done;
    *done_out = done;

    return true;
}

static bool process_file_seek(void *context, uint32_t file, int32_t distance, uint8_t origin,
                              uint32_t *position_out, uint16_t *error_out)
{
    (void) context;
    (void) error_out;
    process_position = (uint32_t) ((origin == 2   ? (int32_t) process_files[file - 1U].size
                                    : origin == 1 ? (int32_t) process_position
                                                  : 0) +
                                   distance);
    *position_out = process_position;

    return true;
}

static void process_file_close(void *context, uint32_t file)
{
    (void) context;
    (void) file;
    process_open = -1;
    process_closes++;
}

static uint8_t process_drive_get(void *context)
{
    (void) context;

    return 2;
}

static bool process_dir_get(void *context, uint8_t drive, bool long_names, char *path_out,
                            uint32_t size, uint16_t *error_out)
{
    (void) context;
    (void) drive;
    (void) long_names;
    (void) error_out;
    strncpy(path_out, "DOS", size);

    return true;
}

/* Only C: is there. */
static bool process_drive_space(void *context, uint8_t drive, DosSpace *space_out)
{
    (void) context;
    memset(space_out, 0, sizeof(*space_out));

    return drive == 2;
}

static const DosOs process_os = {
    .write = process_write,
    .stub = process_stub,
    .file_open = process_file_open,
    .file_read = process_file_read,
    .file_seek = process_file_seek,
    .file_close = process_file_close,
    .drive_get = process_drive_get,
    .dir_get = process_dir_get,
    .drive_space = process_drive_space,
};

static const char environment[] = "PATH=C:\\DOS\0";
static const uint8_t parent_com[] = {0x90};

static uint16_t word_at(uint16_t segment, uint32_t offset)
{
    uint16_t value = 0;

    (void) cpu_read16(&vm, segment, (uint16_t) offset, &value);

    return value;
}

static uint8_t byte_at(uint16_t segment, uint32_t offset)
{
    uint8_t value = 0;

    (void) cpu_read(&vm, segment, offset, &value, 1);

    return value;
}

/*
 * A parent .COM at its PSP, cut to 64 KiB so that a child has room, its
 * EXEC's path at 200h, the block at 300h, the tail at 340h and the FCBs at
 * 380h and 390h; registers as they are at its INT 21h's return.
 */
static uint16_t start_parent(GuestRegs *regs)
{
    static const uint8_t tail[] = {4, ' ', 'A', ' ', 'B', 0x0D};
    static const uint8_t fcb1[16] = {1, 'F', 'C', 'B', 'O', 'N', 'E', ' ', ' ', 'T', 'X', 'T'};
    static const uint8_t fcb2[16] = {0, 'F', 'C', 'B', 'T', 'W', 'O', ' ', ' ', 'D', 'A', 'T'};
    DosProgram parent = {parent_com, sizeof(parent_com), false,
                         "",         environment,        "C:\\DOS\\PARENT.COM"};
    DosLoaded loaded;
    uint16_t largest = 0;
    uint16_t error = 0;

    memset(windows_exe, 0, sizeof(windows_exe));
    windows_exe[0] = 'M';
    windows_exe[1] = 'Z';
    windows_exe[2] = 0x80;
    windows_exe[4] = 1;
    windows_exe[8] = 4;
    windows_exe[0x3C] = 0x40;
    memcpy(&windows_exe[0x40], "PE\0\0", 4);
    process_files[0] = (ProcessFile) {"C:\\DOS\\CHILD.COM", child_com, sizeof(child_com)};
    process_files[1] = (ProcessFile) {"C:\\DOS\\WIN.EXE", windows_exe, sizeof(windows_exe)};
    process_files[2] = (ProcessFile) {"C:\\DOS\\DATA.TXT", parent_com, sizeof(parent_com)};
    process_closes = 0;
    vmhost_fake_start(&vm, &fake, NULL, 0);
    (void) dos_load(&vm, &parent, &loaded);
    dos_start(&vm, &dos, &process_os, NULL, loaded.psp);
    (void) dos_memory_start(&vm, &memory, (uint16_t) (DOS_ENVIRONMENT_SEGMENT - 1U));
    (void) dos_memory_resize(&vm, loaded.psp, 0x1000, &largest, &error);
    dos_process_start(&processes, loaded.psp);

    (void) cpu_write(&vm, loaded.psp, 0x200, "C:\\DOS\\CHILD.COM", 17);
    (void) cpu_write16(&vm, loaded.psp, 0x300, 0);
    (void) cpu_write16(&vm, loaded.psp, 0x302, 0x340);
    (void) cpu_write16(&vm, loaded.psp, 0x304, loaded.psp);
    (void) cpu_write16(&vm, loaded.psp, 0x306, 0x380);
    (void) cpu_write16(&vm, loaded.psp, 0x308, loaded.psp);
    (void) cpu_write16(&vm, loaded.psp, 0x30A, 0x390);
    (void) cpu_write16(&vm, loaded.psp, 0x30C, loaded.psp);
    (void) cpu_write(&vm, loaded.psp, 0x340, tail, sizeof(tail));
    (void) cpu_write(&vm, loaded.psp, 0x380, fcb1, sizeof(fcb1));
    (void) cpu_write(&vm, loaded.psp, 0x390, fcb2, sizeof(fcb2));

    memset(regs, 0, sizeof(*regs));
    regs->eax = 0x4B00;
    regs->ebx = 0x0300;
    regs->ecx = 0x1111;
    regs->edx = 0x0200;
    regs->esi = 0x5678;
    regs->edi = 0x9ABC;
    regs->ebp = 0x1234;
    regs->ds = loaded.psp;
    regs->es = loaded.psp;
    regs->cs = loaded.psp;
    regs->eip = 0x0150;
    regs->ss = loaded.psp;
    regs->esp = 0xFFF0;
    regs->eflags = 0x0203;

    return loaded.psp;
}

static cpu_next_t call(GuestRegs *regs)
{
    cpu_next_t next = CpuStop;

    host_expect("the call is the process model's",
                dos_process_call(&processes, &vm, &dos, &memory, regs, &next));

    return next;
}

/* EXEC of a .COM: its PSP and memory, what it inherits, and the parent's frame. */
static void test_exec_com(void)
{
    GuestRegs regs;
    uint16_t parent = start_parent(&regs);
    uint16_t inherited = 0;
    uint16_t kept = 0;
    uint16_t error = 0;

    host_expect("a handle a child gets",
                dos_open_path(&vm, &dos, "C:\\DOS\\DATA.TXT", DosOpenExisting, 0x00, 0, &inherited,
                              &error));
    host_expect(
        "one opened not to be handed down",
        dos_open_path(&vm, &dos, "C:\\DOS\\DATA.TXT", DosOpenExisting, 0x80, 0, &kept, &error));
    host_expect("EXEC goes on into the child", call(&regs) == CpuGoOn);

    uint16_t child = dos.psp;
    uint16_t env = word_at(child, 0x2C);
    uint8_t inherited_entry = byte_at(parent, 0x18U + inherited);

    host_expect("the child is current", child != parent);
    host_expect_u32("its DTA its PSP's", dos.dta_segment, child);
    host_expect_u32("at 80h", dos.dta_offset, 0x80);
    host_expect_u32("CS the PSP", regs.cs, child);
    host_expect_u32("IP 100h", regs.eip, 0x100);
    host_expect_u32("FCB 1 names A:, which is not there; FCB 2 the current drive", regs.eax,
                    0x00FF);
    host_expect_u32("BX the same", regs.ebx, 0x00FF);
    host_expect_u32("DX the PSP", regs.edx, child);

    host_expect_u32("the parent", word_at(child, 0x16), parent);
    host_expect_u32("INT 22h: the parent's return", word_at(child, 0x0A), 0x150);
    host_expect_u32("in its code", word_at(child, 0x0C), parent);
    host_expect_u32("INT 23h: the vector the parent had", word_at(child, 0x0E), 0x23 * 2);
    host_expect_u32("the stub's", word_at(child, 0x10), DOS_STUB_SEGMENT);
    host_expect_u32("the inherited handle", byte_at(child, 0x18U + inherited), inherited_entry);
    host_expect_u32("not the private one", byte_at(child, 0x18U + kept), 0xFF);
    host_expect_u32("counted once more", dos.files[inherited_entry].references, 2);
    host_expect_u32("the standard handles too", word_at(child, 0x18), 0x0101);
    host_expect_u32("the tail's count", byte_at(child, 0x80), 4);
    host_expect("its text and CR", memcmp(&fake.memory[child * 16U + 0x81], " A B\r", 5) == 0);
    host_expect_u32("FCB 1's drive", byte_at(child, 0x5C), 1);
    host_expect("and its name", memcmp(&fake.memory[child * 16U + 0x5D], "FCBONE  TXT", 11) == 0);
    host_expect("FCB 2's name", memcmp(&fake.memory[child * 16U + 0x6D], "FCBTWO  DAT", 11) == 0);

    host_expect("the parent's strings first",
                memcmp(&fake.memory[env * 16U], environment, sizeof(environment)) == 0);
    host_expect_u32("then the count 1", word_at(env, sizeof(environment)), 1);
    host_expect("then the program's whole path",
                strcmp((const char *) &fake.memory[env * 16U + sizeof(environment) + 2U],
                       "C:\\DOS\\CHILD.COM") == 0);
    host_expect_u32("the environment's block made to fit", word_at((uint16_t) (env - 1U), 3),
                    (sizeof(environment) + 2U + 17U + 15U) / 16U);
    host_expect_u32("owned by the child", word_at((uint16_t) (env - 1U), 1), child);
    host_expect_u32("the child's block its own", word_at((uint16_t) (child - 1U), 1), child);
    host_expect("named after its file",
                memcmp(&fake.memory[(child - 1U) * 16U + 8], "CHILD\0", 6) == 0);
    host_expect_u32("the file closed", process_closes, 1);

    host_expect_u32("the parent's stack in its PSP", word_at(parent, 0x2E), 0xFFF0 - 24);
    host_expect_u32("its segment", word_at(parent, 0x30), parent);
    host_expect_u32("the frame's AX", word_at(parent, 0xFFF0 - 24), 0x4B00);
    host_expect_u32("its IP", word_at(parent, 0xFFF0 - 6), 0x150);
    host_expect_u32("its FLAGS", word_at(parent, 0xFFF0 - 2), 0x0203);

    /* The child ends: back to the parent where its INT 21h returns, as it was. */
    regs.eax = 0x4C37;
    host_expect("the end goes on in the parent", call(&regs) == CpuGoOn);
    host_expect_u32("the parent current", dos.psp, parent);
    host_expect_u32("at its return", regs.eip, 0x150);
    host_expect_u32("in its code", regs.cs, parent);
    host_expect_u32("its stack", regs.esp, 0xFFF0);
    host_expect_u32("its stack's segment", regs.ss, parent);
    host_expect_u32("its SI", regs.esi, 0x5678);
    host_expect_u32("its DI", regs.edi, 0x9ABC);
    host_expect_u32("its BP", regs.ebp, 0x1234);
    host_expect_u32("its CX", regs.ecx, 0x1111);
    host_expect_u32("its DS", regs.ds, parent);
    host_expect_u32("the carry clear, the rest of its FLAGS", regs.eflags & 0xFFFF, 0x0202);
    host_expect_u32("its DTA back", dos.dta_segment, parent);
    host_expect_u32("the child's block free", word_at((uint16_t) (child - 1U), 1), 0);
    host_expect_u32("its environment's too", word_at((uint16_t) (env - 1U), 1), 0);
    host_expect_u32("the handle counted once", dos.files[inherited_entry].references, 1);
    host_expect_u32("INT 22h back as the child had it", word_at(0, 0x22 * 4), 0x150);

    regs.eax = 0x4D00;
    (void) call(&regs);
    host_expect_u32("4Dh: the code, a normal end", regs.eax & 0xFFFF, 0x0037);
    host_expect("with the carry clear", (regs.eflags & CPU_FLAG_CARRY) == 0);
    regs.eax = 0x4D00;
    (void) call(&regs);
    host_expect_u32("read once (D2 e1)", regs.eax & 0xFFFF, 0);

    regs.eax = 0x4C05;
    host_expect("the first program's end is the box's", call(&regs) == CpuStop);
    host_expect("ended", dos.ended);
    host_expect_u32("with its code", dos.exit_code, 5);
}

/* A child's child: each end comes back to its own parent's frame. */
static void test_exec_nested(void)
{
    GuestRegs regs;
    uint16_t parent = start_parent(&regs);

    (void) call(&regs);

    uint16_t child = dos.psp;
    uint16_t largest = 0;
    uint16_t error = 0;

    /* The child gives back what it does not need, as a .COM must before EXEC, then makes the same
     * EXEC. */
    (void) dos_memory_resize(&vm, child, 0x1000, &largest, &error);
    (void) cpu_write(&vm, child, 0x200, "C:\\DOS\\CHILD.COM", 17);
    (void) cpu_write16(&vm, child, 0x300, 0);
    (void) cpu_write16(&vm, child, 0x302, 0x80);
    (void) cpu_write16(&vm, child, 0x304, child);
    (void) cpu_write16(&vm, child, 0x306, 0x5C);
    (void) cpu_write16(&vm, child, 0x308, child);
    (void) cpu_write16(&vm, child, 0x30A, 0x6C);
    (void) cpu_write16(&vm, child, 0x30C, child);
    regs.eax = 0x4B00;
    regs.ebx = 0x300;
    regs.edx = 0x200;
    regs.ds = child;
    regs.es = child;
    regs.eip = 0x0120;
    regs.esp = 0xFFE0;
    host_expect("the child starts its own", call(&regs) == CpuGoOn);

    uint16_t grandchild = dos.psp;

    host_expect("a third program", grandchild != child && grandchild != parent);
    regs.eax = 0x4C01;
    (void) call(&regs);
    host_expect_u32("back in the child", dos.psp, child);
    host_expect_u32("at its return", regs.eip, 0x120);
    host_expect_u32("on its stack", regs.esp, 0xFFE0);
    regs.eax = 0x4C02;
    (void) call(&regs);
    host_expect_u32("then in the parent", dos.psp, parent);
    host_expect_u32("at its own return", regs.eip, 0x150);
    host_expect_u32("on its own stack", regs.esp, 0xFFF0);
}

/* What EXEC refuses: a missing file, and a Windows program, which DOS cannot run. */
static void test_exec_refused(void)
{
    GuestRegs regs;
    uint16_t parent = start_parent(&regs);
    uint16_t largest = 0;
    uint16_t error = 0;
    uint16_t block = 0;

    (void) dos_memory_allocate(&vm, &memory, parent, 0xFFFF, &block, &largest, &error);
    (void) cpu_write(&vm, parent, 0x200, "C:\\DOS\\NOSUCH.COM", 18);
    host_expect("a missing file", call(&regs) == CpuGoOn);
    host_expect_u32("error 2", regs.eax & 0xFFFF, 2);
    host_expect("with the carry", (regs.eflags & CPU_FLAG_CARRY) != 0);
    host_expect_u32("the parent still current", dos.psp, parent);

    uint16_t after = 0;

    (void) dos_memory_allocate(&vm, &memory, parent, 0xFFFF, &block, &after, &error);
    host_expect_u32("no memory taken", after, largest);

    regs.eax = 0x4B00;
    (void) cpu_write(&vm, parent, 0x200, "C:\\DOS\\WIN.EXE", 15);
    (void) call(&regs);
    host_expect_u32("a Windows program: not DOS's format", regs.eax & 0xFFFF, 11);
    (void) dos_memory_allocate(&vm, &memory, parent, 0xFFFF, &block, &after, &error);
    host_expect_u32("nothing kept of it", after, largest);
}

/* A program ended by ^C: its parent reads type 1. */
static void test_end_break(void)
{
    GuestRegs regs;

    (void) start_parent(&regs);
    (void) call(&regs);
    host_expect("DOS's own ^C handler ends the child",
                dos_process_end(&processes, &vm, &dos, &memory, &regs, 0, DOS_END_BREAK) ==
                    CpuGoOn);
    regs.eax = 0x4D00;
    (void) call(&regs);
    host_expect_u32("4Dh: type 1", regs.eax & 0xFFFF, 0x0100);
}

void test_vmhost_process(void)
{
    test_exec_com();
    test_exec_nested();
    test_exec_refused();
    test_end_break();
}
