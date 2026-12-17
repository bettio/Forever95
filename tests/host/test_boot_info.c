/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "boot_info.h"

static void set_module(BootModule *module, const char *name, uint32_t start, uint32_t end)
{
    module->start = start;
    module->end = end;
    snprintf(module->name, BOOT_MODULE_NAME_SIZE, "%s", name);
}

static void test_boot_module_size(void)
{
    BootModule module;

    set_module(&module, "APP.EXE", 0x200000, 0x200400);
    host_expect("boot_module_size normal", boot_module_size(&module) == 0x400);

    set_module(&module, "APP.EXE", 0x200000, 0x200000);
    host_expect("boot_module_size empty", boot_module_size(&module) == 0);

    /* A reversed range is corrupt input, not a huge module. */
    set_module(&module, "APP.EXE", 0x200400, 0x200000);
    host_expect("boot_module_size reversed", boot_module_size(&module) == 0);
}

static void expect_selected(const char *what, const BootInfo *info, const char *expected_name)
{
    const BootModule *found = boot_info_find_application(info);

    if (expected_name == NULL) {
        if (found != NULL) {
            printf("FAIL %s: selected \"%s\", expected none\n", what, found->name);
            host_expect(what, false);
        }
        return;
    }

    if (found == NULL) {
        printf("FAIL %s: selected none, expected \"%s\"\n", what, expected_name);
        host_expect(what, false);
        return;
    }

    host_expect_string(what, found->name, expected_name);
}

static void test_find_application(void)
{
    BootInfo info;
    memset(&info, 0, sizeof(info));

    expect_selected("no modules", &info, NULL);

    /* A lone module is the application whatever the bootloader called it. */
    set_module(&info.modules[0], "/tmp/build/fixture.bin", 0x200000, 0x200400);
    info.modules_len = 1;
    expect_selected("single module", &info, "/tmp/build/fixture.bin");

    set_module(&info.modules[0], "initrd.img", 0x200000, 0x200400);
    set_module(&info.modules[1], "APP.EXE", 0x300000, 0x300400);
    info.modules_len = 2;
    expect_selected("named among several", &info, "APP.EXE");

    set_module(&info.modules[1], "app.exe", 0x300000, 0x300400);
    expect_selected("case insensitive", &info, "app.exe");

    /* QEMU names a module after the host path it loaded it from. */
    set_module(&info.modules[1], "/workspace/build/tests/APP.EXE", 0x300000, 0x300400);
    expect_selected("path prefixed", &info, "/workspace/build/tests/APP.EXE");

    set_module(&info.modules[1], "APP.EXE --verbose", 0x300000, 0x300400);
    expect_selected("trailing arguments", &info, "APP.EXE --verbose");

    /* QEMU's direct path, given a name after the host path. */
    set_module(&info.modules[1], "/workspace/build/tests/fixtures/app.exe APP.EXE", 0x300000,
               0x300400);
    expect_selected("named after the path", &info,
                    "/workspace/build/tests/fixtures/app.exe APP.EXE");

    set_module(&info.modules[1], "other.bin", 0x300000, 0x300400);
    expect_selected("no match among several", &info, NULL);
}

static void test_find_module(void)
{
    BootInfo info;
    memset(&info, 0, sizeof(info));

    host_expect("no modules, no input", boot_info_find_module(&info, "STDIN.TXT") == NULL);

    /* Unlike the application, a lone module is not an input by default. */
    set_module(&info.modules[0], "APP.EXE", 0x200000, 0x200400);
    info.modules_len = 1;
    host_expect("a lone application is not an input",
                boot_info_find_module(&info, "STDIN.TXT") == NULL);

    set_module(&info.modules[1], "STDIN.TXT", 0x300000, 0x300010);
    info.modules_len = 2;
    host_expect("named by GRUB", boot_info_find_module(&info, "STDIN.TXT") == &info.modules[1]);
    host_expect("the application is still the application",
                boot_info_find_application(&info) == &info.modules[0]);

    set_module(&info.modules[1], "/build/tests/input/echo.txt stdin.txt", 0x300000, 0x300010);
    host_expect("named after the path, any case",
                boot_info_find_module(&info, "STDIN.TXT") == &info.modules[1]);

    set_module(&info.modules[1], "/build/STDIN.TXT.bak", 0x300000, 0x300010);
    host_expect("a longer name is not the name", boot_info_find_module(&info, "STDIN.TXT") == NULL);
}

static void test_module_file_name(void)
{
    BootModule module;
    char name[BOOT_MODULE_NAME_SIZE];

    set_module(&module, "LIBA.DLL", 0x200000, 0x200400);
    host_expect("named by GRUB", boot_module_file_name(&module, name, sizeof(name)));
    host_expect_string("the name GRUB wrote", name, "LIBA.DLL");

    set_module(&module, "/build/tests/fixtures/lib/liba.dll LIBA.DLL", 0x200000, 0x200400);
    boot_module_file_name(&module, name, sizeof(name));
    host_expect_string("the name after the path", name, "LIBA.DLL");

    set_module(&module, "C:\\W95T\\D01LIB.DLL", 0x200000, 0x200400);
    boot_module_file_name(&module, name, sizeof(name));
    host_expect_string("a lone path names its file", name, "D01LIB.DLL");

    set_module(&module, "  ", 0x200000, 0x200400);
    host_expect("no words, no name", !boot_module_file_name(&module, name, sizeof(name)));
}

/* The same rules, applied to a command line that is not inside a module. */
static void test_command_names(void)
{
    char name[BOOT_MODULE_NAME_SIZE];
    const char *command = "/build/w95tests/D13LIBA.DLL d13liba.dll";

    host_expect("any word names the file", boot_command_names(command, "D13LIBA.DLL"));
    host_expect("the path's file names it too", boot_command_names("/x/APP.EXE", "app.exe"));
    host_expect("a prefix is not the name", !boot_command_names(command, "D13LIB"));
    host_expect("no words name nothing", !boot_command_names("", "APP.EXE"));
    host_expect("the last word is the name", boot_command_file_name(command, name, sizeof(name)));
    host_expect_string("the name after the path", name, "d13liba.dll");
    host_expect("no words, no name", !boot_command_file_name(" \t", name, sizeof(name)));
}

/* Arguments follow the separator, and nothing after it names the module. */
static void test_command_arguments(void)
{
    char name[BOOT_MODULE_NAME_SIZE];
    char arguments[BOOT_MODULE_NAME_SIZE];
    const char *command = "/build/U09TIME.EXE APP.EXE -- /auto  x.dll ";

    host_expect("the name is the last word before the separator",
                boot_command_file_name(command, name, sizeof(name)));
    host_expect_string("the name before the separator", name, "APP.EXE");
    host_expect("a word before the separator names the module",
                boot_command_names(command, "U09TIME.EXE"));
    host_expect("an argument names nothing", !boot_command_names(command, "x.dll"));
    host_expect("the separator names nothing", !boot_command_names(command, "--"));
    host_expect("arguments are read",
                boot_command_arguments(command, arguments, sizeof(arguments)));
    host_expect_string("arguments keep inner blanks, lose outer ones", arguments, "/auto  x.dll");

    host_expect("no separator, no arguments",
                boot_command_arguments("/x/APP.EXE APP.EXE", arguments, sizeof(arguments)));
    host_expect_string("no separator gives the empty string", arguments, "");
    host_expect("a separator with nothing after it",
                boot_command_arguments("APP.EXE --", arguments, sizeof(arguments)));
    host_expect_string("gives the empty string", arguments, "");
    host_expect("a dash word that is not the separator is a name",
                boot_command_file_name("APP.EXE --x", name, sizeof(name)));
    host_expect_string("it is the last word", name, "--x");
    host_expect("arguments that do not fit are refused",
                !boot_command_arguments("APP.EXE -- abcdef", arguments, 4));
    host_expect("only the separator: no name",
                !boot_command_file_name("-- a b", name, sizeof(name)));
}

/*
 * The parser fills these from live bootloader storage, so the test covers the
 * shape the physical range manager consumes rather than the parsing itself,
 * which needs a Multiboot block at a real address.
 */
static void test_bootloader_ranges(void)
{
    BootInfo info;
    memset(&info, 0, sizeof(info));

    host_expect("no bootloader ranges by default", info.bootloader_ranges_len == 0);

    info.bootloader_ranges[0].base = 0x00009500;
    info.bootloader_ranges[0].size = 116;
    info.bootloader_ranges[1].base = 0x00109000;
    info.bootloader_ranges[1].size = 16;
    info.bootloader_ranges_len = 2;

    host_expect("capacity holds the three ranges the parser records",
                BOOT_INFO_BOOTLOADER_RANGES_CAPACITY >= 3);
    host_expect_u32("module table range survives", info.bootloader_ranges[1].base, 0x00109000);
}

/* The loader's RAM, unclipped, against a range a component would map (ADR-402). */
static void test_overlaps_ram(void)
{
    BootInfo info;

    memset(&info, 0, sizeof(info));
    info.memory_regions[0] = (MemoryRegion) {0x0, 0x9FC00, MemoryRegionAvailable};
    info.memory_regions[1] = (MemoryRegion) {0x100000, 0x3FF00000, MemoryRegionAvailable};
    info.memory_regions[2] = (MemoryRegion) {0xFD000000, 0x1000000, MemoryRegionReserved};
    info.memory_regions[3] = (MemoryRegion) {0x100000000ULL, 0x10000000, MemoryRegionAvailable};
    info.memory_regions_len = 4;

    host_expect("a framebuffer has none", !boot_info_overlaps_ram(&info, 0xFD000000, 0x12C000));
    host_expect("conventional memory is RAM", boot_info_overlaps_ram(&info, 0x8000, 0x1000));
    host_expect("the gap below 1 MiB is not", !boot_info_overlaps_ram(&info, 0xA0000, 0x20000));
    host_expect("RAM past the cap counts",
                boot_info_overlaps_ram(&info, 0x100000000ULL + 0x1000, 0x1000));
    host_expect("a range touching RAM's last byte",
                boot_info_overlaps_ram(&info, 0x3FFFF000, 0x2000));
    host_expect("one ending where RAM starts", !boot_info_overlaps_ram(&info, 0xF0000, 0x10000));
}

void test_boot_info(void)
{
    test_overlaps_ram();
    test_module_file_name();
    test_command_names();
    test_command_arguments();
    test_boot_module_size();
    test_find_application();
    test_find_module();
    test_bootloader_ranges();
}
