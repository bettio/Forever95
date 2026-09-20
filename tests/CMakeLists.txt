# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# Host-native tests cover the parts of the kernel that are pure functions over
# a buffer, giving fast feedback without booting anything.
find_program(FOREVER95_HOST_CC NAMES cc gcc clang)

if(FOREVER95_HOST_CC)
    set(host_test_binary "${CMAKE_BINARY_DIR}/tests/host_tests_runner")
    set(host_test_sources
        "${CMAKE_SOURCE_DIR}/tests/host/test_main.c"
        "${CMAKE_SOURCE_DIR}/kernel/libk/string.c")

    add_custom_command(
        OUTPUT "${host_test_binary}"
        COMMAND "${FOREVER95_HOST_CC}" -std=c11 -Wall -Wextra -g
                -I "${CMAKE_SOURCE_DIR}/kernel/libk"
                -o "${host_test_binary}" ${host_test_sources}
        DEPENDS ${host_test_sources}
        COMMENT "Building host-native unit tests"
        VERBATIM)

    add_custom_target(host_tests ALL DEPENDS "${host_test_binary}")

    add_test(NAME host.libk COMMAND "${host_test_binary}")
    set_tests_properties(host.libk PROPERTIES LABELS "host")
else()
    message(STATUS "no host C compiler found, host-native tests disabled")
endif()

forever95_add_qemu_test(
    NAME boot.serial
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
    LABELS "boot;negative"
    EXPECT_FAILURE
    EXPECT
        "CPU_EXCEPTION: #UD"
        "ERROR_CODE: 00000000"
    REJECT
        "TEST_RESULT: PASS")
