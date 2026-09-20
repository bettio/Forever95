# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# forever95_add_qemu_test registers one booted test. Each test gets its own bootable
# image so that no test can observe state left behind by another.

function(forever95_add_qemu_test)
    cmake_parse_arguments(TEST "EXPECT_FAILURE" "NAME;SUITE;APP" "EXPECT;REJECT;LABELS" ${ARGN})

    if(NOT TEST_NAME)
        message(FATAL_ERROR "forever95_add_qemu_test requires NAME")
    endif()
    if(NOT TEST_SUITE)
        set(TEST_SUITE "${TEST_NAME}")
    endif()

    set(log_file "${CMAKE_BINARY_DIR}/tests/logs/${TEST_NAME}.log")

    set(harness_args
        --log "${log_file}"
        --timeout ${FOREVER95_TEST_TIMEOUT_SECONDS}
        --qemu "${FOREVER95_QEMU}")

    if(TEST_EXPECT_FAILURE)
        list(APPEND harness_args --expect-failure)
    endif()

    foreach(marker IN LISTS TEST_EXPECT)
        list(APPEND harness_args --expect "${marker}")
    endforeach()
    foreach(marker IN LISTS TEST_REJECT)
        list(APPEND harness_args --reject "${marker}")
    endforeach()

    if(FOREVER95_CAN_BUILD_ISO)
        set(iso_root "${CMAKE_BINARY_DIR}/tests/iso/${TEST_NAME}")
        set(iso_file "${CMAKE_BINARY_DIR}/tests/${TEST_NAME}.iso")

        set(FOREVER95_TEST_SUITE "${TEST_SUITE}")
        if(TEST_APP)
            set(FOREVER95_MODULE_LINE "    module /boot/APP.EXE APP.EXE\n")
        else()
            set(FOREVER95_MODULE_LINE "")
        endif()
        configure_file("${CMAKE_SOURCE_DIR}/grub/grub.cfg.in"
            "${iso_root}/boot/grub/grub.cfg" @ONLY)

        set(iso_inputs kernel.elf "${iso_root}/boot/grub/grub.cfg")
        set(copy_app_command ${CMAKE_COMMAND} -E true)
        if(TEST_APP)
            set(copy_app_command
                ${CMAKE_COMMAND} -E copy "${TEST_APP}" "${iso_root}/boot/APP.EXE")
            list(APPEND iso_inputs "${TEST_APP}")
        endif()

        add_custom_command(
            OUTPUT "${iso_file}"
            COMMAND ${CMAKE_COMMAND} -E copy
                    $<TARGET_FILE:kernel.elf> "${iso_root}/boot/kernel.elf"
            COMMAND ${copy_app_command}
            COMMAND ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV}
                    "${FOREVER95_GRUB_MKRESCUE}" -d "${FOREVER95_GRUB_MODULE_DIR}"
                    -o "${iso_file}" "${iso_root}"
            DEPENDS ${iso_inputs}
            COMMENT "Building boot image for ${TEST_NAME}"
            VERBATIM)

        add_custom_target(${TEST_NAME}_image DEPENDS "${iso_file}")
        add_dependencies(images ${TEST_NAME}_image)

        list(APPEND harness_args --iso "${iso_file}")
    else()
        # Without GRUB tooling, QEMU loads the Multiboot kernel directly and
        # passes the application as the single boot module.
        list(APPEND harness_args
            --kernel $<TARGET_FILE:kernel.elf>
            --append "${TEST_SUITE}")
        if(TEST_APP)
            list(APPEND harness_args --initrd "${TEST_APP}")
        endif()
    endif()

    add_test(NAME ${TEST_NAME}
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/run_qemu_test.py"
                ${harness_args})

    set_tests_properties(${TEST_NAME} PROPERTIES
        TIMEOUT ${FOREVER95_CTEST_TIMEOUT_SECONDS}
        LABELS "qemu;${TEST_LABELS}")
endfunction()
