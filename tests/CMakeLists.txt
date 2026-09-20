# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# Host-native tests cover the parts of the kernel that are pure functions over
# a buffer, giving fast feedback without booting anything.
find_program(FOREVER95_HOST_CC NAMES cc gcc clang)

if(FOREVER95_HOST_CC)
    set(host_test_binary "${CMAKE_BINARY_DIR}/tests/host_tests_runner")
    set(host_test_sources
        "${CMAKE_SOURCE_DIR}/tests/host/host_test.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_main.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_libk.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_boot_info.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_phys.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_pe.c"
        "${CMAKE_SOURCE_DIR}/kernel/libk/string.c"
        "${CMAKE_SOURCE_DIR}/kernel/boot/boot_info.c"
        "${CMAKE_SOURCE_DIR}/kernel/mm/phys.c"
        "${CMAKE_SOURCE_DIR}/kernel/pe/validate.c")

    set(host_test_suites libk boot_info phys pe)

    add_custom_command(
        OUTPUT "${host_test_binary}"
        COMMAND "${FOREVER95_HOST_CC}" -std=c11 -Wall -Wextra -g
                -I "${CMAKE_SOURCE_DIR}/kernel/libk"
                -I "${CMAKE_SOURCE_DIR}/kernel/boot"
                -I "${CMAKE_SOURCE_DIR}/kernel/mm"
                -I "${CMAKE_SOURCE_DIR}/kernel/pe"
                -o "${host_test_binary}" ${host_test_sources}
        DEPENDS ${host_test_sources}
        COMMENT "Building host-native unit tests"
        VERBATIM)

    add_custom_target(host_tests ALL DEPENDS "${host_test_binary}")

    # One CTest entry per suite, so a failure names the subject that broke
    # rather than collapsing every suite into a single verdict.
    foreach(suite IN LISTS host_test_suites)
        add_test(NAME host.${suite} COMMAND "${host_test_binary}" "${suite}")
        set_tests_properties(host.${suite} PROPERTIES LABELS "host")
    endforeach()
else()
    message(STATUS "no host C compiler found, host-native tests disabled")
endif()

# Module discovery does not look inside the file, so these stand in for a real
# Windows executable until the PE loader needs one.
set(FOREVER95_MODULE_PROBE "${CMAKE_BINARY_DIR}/tests/fixtures/module_probe.bin")
set(FOREVER95_MODULE_EMPTY "${CMAKE_BINARY_DIR}/tests/fixtures/module_empty.bin")
file(WRITE "${FOREVER95_MODULE_PROBE}" "Forever95 module discovery probe\n")
file(WRITE "${FOREVER95_MODULE_EMPTY}" "")

forever95_add_qemu_test(
    NAME boot.serial
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "boot"
    EXPECT
        "TEST_BEGIN: boot.serial"
        "BOOT: entered"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

forever95_add_qemu_test(
    NAME boot.machine_state
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "boot"
    EXPECT
        "CHECK: gdt PASS"
        "CHECK: idt PASS"
        "CHECK: stack PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

# Dispatching a deliberate breakpoint is the only way to show the IDT is wired
# up, without making exceptions part of a normal boot.
forever95_add_qemu_test(
    NAME boot.exception
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "boot"
    EXPECT
        "CHECK: idt_dispatch PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

# An unexpected fault must be reported in the documented format and end the
# run, rather than hanging or being silently swallowed.
forever95_add_qemu_test(
    NAME boot.fault
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "boot;negative"
    EXPECT_FAILURE
    EXPECT
        "CPU_EXCEPTION: #UD"
        "ERROR_CODE: 00000000"
    REJECT
        "TEST_RESULT: PASS")

forever95_add_qemu_test(
    NAME boot.module
    LABELS "boot"
    APP "${FOREVER95_MODULE_PROBE}"
    EXPECT
        "CHECK: memory_map PASS"
        "MODULE_COUNT: 1"
        "MODULE_NAME: APP.EXE"
        "CHECK: app_module_found PASS"
        "CHECK: app_module_nonempty PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

# The physical range manager has to agree with both boot paths: through GRUB
# every bootloader structure sits below 1 MiB and is outside managed memory,
# while QEMU's own loader puts the module table above 1 MiB behind the kernel.
forever95_add_qemu_test(
    NAME mm.phys
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "mm"
    EXPECT
        "TEST_BEGIN: mm.phys"
        "CHECK: physical_memory PASS"
        "CHECK: kernel_reserved PASS"
        "CHECK: module_reserved PASS"
        "CHECK: allocator_region PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

forever95_add_qemu_test(
    NAME boot.module_missing
    LABELS "boot;negative"
    EXPECT_FAILURE
    EXPECT
        "MODULE_COUNT: 0"
        "CHECK: app_module_found FAIL"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

forever95_add_qemu_test(
    NAME boot.module_empty
    LABELS "boot;negative"
    APP "${FOREVER95_MODULE_EMPTY}"
    EXPECT_FAILURE
    EXPECT
        "CHECK: app_module_nonempty FAIL"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")
