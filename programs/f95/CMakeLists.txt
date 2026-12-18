# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# F95.COM, which starts Forever95 from DOS (ADR-450). It is C built for real
# mode by the kernel's own compiler: -m16 runs 32-bit code with prefixes in a
# 16-bit segment, so it needs a 386, as the kernel does. Every tree builds it,
# as every tree builds the native components; Open Watcom builds test
# programs only.

set(f95_directory "${CMAKE_CURRENT_BINARY_DIR}")
set(f95_sources start.S main.c real.c f95_list.c f95_elf.c f95_layout.c f95_info.c libc.c)
file(GLOB f95_headers "${CMAKE_CURRENT_SOURCE_DIR}/*.h")
set(f95_flags
    -m16 -march=i386 -Os -std=c11 -ffreestanding -fno-pic -fno-pie -fno-stack-protector
    -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-builtin -fno-common
    -Wall -Wextra -Werror -I "${CMAKE_CURRENT_SOURCE_DIR}")

set(f95_objects "")
foreach(source IN LISTS f95_sources)
    get_filename_component(stem "${source}" NAME_WE)
    set(object "${f95_directory}/${stem}.o")
    add_custom_command(
        OUTPUT "${object}"
        COMMAND "${CMAKE_C_COMPILER}" ${f95_flags} -c "${CMAKE_CURRENT_SOURCE_DIR}/${source}"
                -o "${object}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${source}" ${f95_headers}
        COMMENT "Building F95's ${source}"
        VERBATIM)
    list(APPEND f95_objects "${object}")
endforeach()

# No libgcc: its helpers are 32-bit code, which a real-mode program cannot
# call, so a link that needs one fails here rather than at run time.
add_custom_command(
    OUTPUT "${f95_directory}/F95.ELF"
    COMMAND "${CMAKE_C_COMPILER}" -m16 -nostdlib -Wl,--no-warn-rwx-segments
            "-Wl,-T,${CMAKE_CURRENT_SOURCE_DIR}/f95.ld" -o "${f95_directory}/F95.ELF"
            ${f95_objects}
    DEPENDS ${f95_objects} "${CMAKE_CURRENT_SOURCE_DIR}/f95.ld"
    COMMENT "Linking F95"
    VERBATIM)
add_custom_command(
    OUTPUT "${f95_directory}/F95.COM"
    COMMAND "${CMAKE_OBJCOPY}" -O binary "${f95_directory}/F95.ELF" "${f95_directory}/F95.COM"
    DEPENDS "${f95_directory}/F95.ELF"
    COMMENT "Making F95.COM"
    VERBATIM)
add_custom_target(f95_program ALL DEPENDS "${f95_directory}/F95.COM")

set_property(GLOBAL PROPERTY FOREVER95_F95_PROGRAM "${f95_directory}/F95.COM")
# The i386 audit reads its 16-bit code as 16-bit code (tools/audit_i386.py).
set_property(GLOBAL APPEND PROPERTY FOREVER95_AUDIT_ELF16_FILES "${f95_directory}/F95.ELF")
