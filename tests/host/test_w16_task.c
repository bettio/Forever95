/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "segments.h"
#include "vmhost_fake.h"
#include "w16_global.h"
#include "w16_load.h"
#include "w16_ne.h"
#include "w16_ne_image.h"
#include "w16_task.h"

static VmhostFake fake;
static CpuSegments segments;
static W16Global global;
static Vm vm;
static uint8_t file[4096];
static W16Ne ne;
static W16Loaded loaded;
static W16Task task;
static uint8_t data[0x260];
static const uint8_t code[] = {0x90, 0x90};

/* W1's environment, as GetEnvironmentStrings gave Q101TASK's. */
static const char strings[] = "TMP=C:\\WINDOWS\\TEMP\0TEMP=C:\\WINDOWS\\TEMP\0PROMPT=$p$g\0"
                              "winbootdir=C:\\WINDOWS\0PATH=C:\\WINDOWS;C:\\WINDOWS\\COMMAND\0"
                              "COMSPEC=C:\\WINDOWS\\COMMAND.COM\0windir=C:\\WINDOWS\0";

static bool never(void *context, const char *module, uint32_t module_length, uint16_t ordinal,
                  const char *name, uint32_t name_length, W16Target *out)
{
    (void) context;
    (void) module;
    (void) module_length;
    (void) ordinal;
    (void) name;
    (void) name_length;
    (void) out;

    return false;
}

static const W16Imports imports = {never, NULL};

/* Q101TASK's shape: 260h bytes of data, a 4000h stack and a 1000h heap. It is started with two
 * words here, after two blanks where Q101TASK had one. */
static bool started(void)
{
    NeImageSpec spec;

    memset(&spec, 0, sizeof(spec));
    spec.name = "Q101TASK";
    spec.flags = W16_NE_MULTIPLE_DATA;
    spec.autodata = 1;
    spec.heap = 0x1000;
    spec.stack = 0x4000;
    spec.cs = 2;
    spec.ss = 1;
    spec.segments[0] = (NeImageSegment) {W16_NE_SEGMENT_DATA, data, 0x242, 0x260, NULL, 0};
    spec.segments[1] = (NeImageSegment) {0, code, sizeof(code), sizeof(code), NULL, 0};
    spec.segment_count = 2;
    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    memset(&global, 0, sizeof(global));
    w16_global_start(&global, &vm);

    uint32_t size = ne_image_build(&spec, file, sizeof(file));

    return size != 0 && w16_ne_read(file, size, &ne) == W16NeOk &&
           w16_load(&global, &ne, &imports, &loaded) == W16LoadOk &&
           w16_task_lay(&global, &ne, &loaded, "  first second", 14, strings, sizeof(strings), 1,
                        &task);
}

static bool bytes_at(uint16_t selector, uint32_t offset, const void *expected, uint32_t size)
{
    uint8_t read[256];

    return size <= sizeof(read) && cpu_read(&vm, selector, offset, read, size) &&
           memcmp(read, expected, size) == 0;
}

/* The loader's registers at the entry (W1 §1). */
static void test_entry(void)
{
    GuestRegs regs;

    host_expect("started", started());
    w16_task_entry(&task, &regs);
    host_expect_u32("AX 0", regs.eax, 0);
    host_expect_u32("BX the stack's size", regs.ebx, 0x4000);
    host_expect_u32("CX the heap's", regs.ecx, 0x1000);
    host_expect_u32("SI hPrevInstance 0", regs.esi, 0);
    host_expect_u32("DI hInstance, DGROUP minus one", regs.edi, (uint32_t) (task.dgroup - 1U));
    host_expect_u32("BP 0", regs.ebp, 0);
    host_expect_u32("SP 4260h", regs.esp, 0x4260);
    host_expect_u32("DS DGROUP", regs.ds, task.dgroup);
    host_expect_u32("SS DGROUP", regs.ss, task.dgroup);
    host_expect_u32("ES the PSP", regs.es, task.psp);
    host_expect_u32("CS the code", regs.cs, loaded.selectors[1]);
    host_expect_u32("flags 0246h", regs.eflags, 0x0246);
}

/* The PSP's bytes where W1 could read what they mean. */
static void test_psp(void)
{
    static const uint8_t handles[] = {0x01, 0x01, 0x01, 0x00, 0x02, 0xFF, 0xFF};
    static const uint8_t far_call[] = {0x9A, 0xF0, 0xFE, 0x1D, 0xF0};
    static const char tail[] = "\x0D"
                               " first second";
    uint16_t environment = 0;
    uint16_t jft = 0;

    host_expect("INT 20h first", bytes_at(task.psp, 0, "\xCD\x20", 2));
    host_expect("DOS's far call at 5", bytes_at(task.psp, 5, far_call, sizeof(far_call)));
    host_expect("the handle table", bytes_at(task.psp, 0x18, handles, sizeof(handles)));
    host_expect("the environment's selector",
                cpu_read16(&vm, task.psp, 0x2C, &environment) && environment == task.environment);
    host_expect("20 handles", cpu_read16(&vm, task.psp, 0x32, &jft) && jft == 20);
    host_expect("DOS 7.10", bytes_at(task.psp, 0x40, "\x07\x0A", 2));
    host_expect("INT 21h; RETF at 50h", bytes_at(task.psp, 0x50, "\xCD\x21\xCB", 3));
    host_expect("the tail: less one blank, NUL-ended",
                bytes_at(task.psp, 0x80, tail, sizeof(tail)));
}

/* The strings, their NUL, then a count of 0 and no path (W1: count=0000, path=). */
static void test_environment(void)
{
    uint16_t count = 0xFFFF;
    uint8_t path = 0xFF;

    host_expect("the strings", bytes_at(task.environment, 0, strings, sizeof(strings)));
    host_expect("then a count of 0",
                cpu_read16(&vm, task.environment, sizeof(strings), &count) && count == 0);
    host_expect("and no path",
                cpu_read(&vm, task.environment, sizeof(strings) + 2U, &path, 1) && path == 0);
}

/* InitTask from the startup's call: its answer, the heap and the instance words (W1). */
static void test_init_task(void)
{
    static const uint8_t instance[16] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x90, 0x42,
                                         0x00, 0x00, 0xF4, 0x02, 0x5E, 0x42, 0x5E, 0x42};
    GuestRegs regs;

    w16_task_entry(&task, &regs);
    /* The startup pushes BP, 0, then calls InitTask far: SP at its return address. */
    regs.esp = 0x4260 - 2U - 4U;
    host_expect("InitTask", w16_init_task(&vm, &task, &regs));
    host_expect_u32("AX the PSP", regs.eax, task.psp);
    host_expect_u32("BX the tail's offset", regs.ebx, 0x81);
    host_expect_u32("CX the stack's top", regs.ecx, 0x02F4);
    host_expect_u32("DX nCmdShow", regs.edx, 1);
    host_expect_u32("SI 0", regs.esi, 0);
    host_expect_u32("DI hInstance", regs.edi, task.hinstance);
    host_expect_u32("ES the PSP", regs.es, task.psp);
    host_expect_u32("DS left", regs.ds, task.dgroup);
    host_expect("the instance words, W1's", bytes_at(task.dgroup, 0, instance, sizeof(instance)));
    host_expect_u32("WaitEvent(0)", w16_wait_event(&task), 0);
}

/* The task's database: hTask a handle, its module's name at F2h and "TD" at FAh. */
static void test_database(void)
{
    host_expect("started", started());
    host_expect("hTask a handle", task.htask != 0 && (task.htask & 1U) == 0);
    host_expect("the module's name", bytes_at((uint16_t) (task.htask + 1U), 0xF2, "Q101TASK", 8));
    host_expect("its signature", bytes_at((uint16_t) (task.htask + 1U), 0xFA, "TD", 2));
}

void test_w16_task(void)
{
    test_entry();
    test_database();
    test_psp();
    test_environment();
    test_init_task();
}
