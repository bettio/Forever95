# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Locates the host tools used to package and run the kernel, preferring the
# project-local copies installed by tools/bootstrap-tools.sh.

set(FOREVER95_TOOLS_BIN_DIR "${CMAKE_SOURCE_DIR}/opt/tools/usr/bin")
set(FOREVER95_TOOLS_LIB_DIR "${CMAKE_SOURCE_DIR}/opt/tools/usr/lib/x86_64-linux-gnu")
set(FOREVER95_GRUB_MODULE_DIR "${CMAKE_SOURCE_DIR}/opt/tools/usr/lib/grub/i386-pc")

find_program(FOREVER95_QEMU qemu-system-i386 HINTS "${FOREVER95_TOOLS_BIN_DIR}")
find_program(FOREVER95_GRUB_MKRESCUE grub-mkrescue HINTS "${FOREVER95_TOOLS_BIN_DIR}")
find_program(FOREVER95_GRUB_FILE grub-file HINTS "${FOREVER95_TOOLS_BIN_DIR}")
find_program(FOREVER95_XORRISO xorriso HINTS "${FOREVER95_TOOLS_BIN_DIR}")
find_program(FOREVER95_CLANG_FORMAT NAMES clang-format clang-format-21)

if(FOREVER95_GRUB_MKRESCUE AND FOREVER95_XORRISO AND EXISTS "${FOREVER95_GRUB_MODULE_DIR}")
    set(FOREVER95_CAN_BUILD_ISO TRUE)
else()
    set(FOREVER95_CAN_BUILD_ISO FALSE)
endif()

# grub-mkrescue shells out to xorriso and, in a relocated tree, needs to be
# told where its platform modules live.
set(FOREVER95_TOOL_ENV
    "PATH=${FOREVER95_TOOLS_BIN_DIR}:$ENV{PATH}"
    "LD_LIBRARY_PATH=${FOREVER95_TOOLS_LIB_DIR}:$ENV{LD_LIBRARY_PATH}")

function(forever95_report_tools)
    message(STATUS "qemu-system-i386 : ${FOREVER95_QEMU}")
    message(STATUS "grub-mkrescue    : ${FOREVER95_GRUB_MKRESCUE}")
    message(STATUS "grub-file        : ${FOREVER95_GRUB_FILE}")
    message(STATUS "clang-format     : ${FOREVER95_CLANG_FORMAT}")
    if(FOREVER95_CAN_BUILD_ISO)
        message(STATUS "boot path        : GRUB ISO")
    else()
        message(STATUS "boot path        : QEMU -kernel (GRUB tooling unavailable)")
    endif()
    if(FOREVER95_CAN_BUILD_PE_FIXTURES)
        message(STATUS "PE fixtures      : yes")
    else()
        message(STATUS "PE fixtures      : no, the pe.* suites are disabled")
    endif()
    if(FOREVER95_CAN_BUILD_NE_FIXTURES)
        message(STATUS "16-bit programs  : yes, Open Watcom in ${FOREVER95_WATCOM_DIR}")
    else()
        message(STATUS "16-bit programs  : no, run tools/bootstrap-tools.sh for Open Watcom")
    endif()
    if(FOREVER95_DOS_EXTENDER)
        message(STATUS "32-bit DOS ones  : yes, with DOS/32A in ${FOREVER95_DOS32A_DIR}")
    else()
        message(STATUS "32-bit DOS ones  : no, run tools/bootstrap-tools.sh for DOS/32A")
    endif()
endfunction()
