# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Cross toolchain for the Forever95 kernel.
#
# The triple is i386-elf rather than i686-elf on purpose: Forever95 targets real
# 80386 compatibility, and an i686 libgcc may assume a newer baseline.

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR i386)

get_filename_component(FOREVER95_ROOT_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(FOREVER95_CROSS_BIN_DIR "${FOREVER95_ROOT_DIR}/opt/cross/bin")

find_program(CMAKE_C_COMPILER i386-elf-gcc HINTS "${FOREVER95_CROSS_BIN_DIR}" REQUIRED)
find_program(CMAKE_ASM_COMPILER i386-elf-gcc HINTS "${FOREVER95_CROSS_BIN_DIR}" REQUIRED)
find_program(CMAKE_AR i386-elf-ar HINTS "${FOREVER95_CROSS_BIN_DIR}" REQUIRED)
find_program(CMAKE_RANLIB i386-elf-ranlib HINTS "${FOREVER95_CROSS_BIN_DIR}" REQUIRED)
find_program(CMAKE_NM i386-elf-nm HINTS "${FOREVER95_CROSS_BIN_DIR}" REQUIRED)
find_program(CMAKE_OBJCOPY i386-elf-objcopy HINTS "${FOREVER95_CROSS_BIN_DIR}" REQUIRED)
find_program(CMAKE_OBJDUMP i386-elf-objdump HINTS "${FOREVER95_CROSS_BIN_DIR}" REQUIRED)

# The kernel cannot be executed on the host, so CMake must probe the compiler
# by building a library rather than by linking and running a test program.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
