# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Our own 16-bit DOS programs: F95.COM (ADR-450) and SETUP.EXE, Setup's DOS
# stage (ADR-454). Each is C built for real mode by the kernel's own compiler:
# -m16 runs 32-bit code with prefixes in a 16-bit segment, so it needs a 386,
# as the kernel does. Every tree builds them, as every tree builds the native
# components; Open Watcom builds test programs only.
#
# Each links the runtime in programs/dos16: the entry, DOS's EXEC, copies to
# and from other segments, the DOS calls, and its lines on the screen and on
# COM1. It is one segment, its image at offset 0x100 after the PSP, as a .COM
# program is (programs/dos16/dos16.ld).

set(FOREVER95_DOS16_DIR "${CMAKE_SOURCE_DIR}/programs/dos16")
set(FOREVER95_DOS16_SOURCES start.S dos16.c text.c libc.c)

# forever95_build_dos16_program(NAME <file> DIRECTORY <dir under programs/>
#                               TARGET <target> SOURCES <file>... [EXE]
#                               OUT_VARIABLE <var>)
# builds programs/<dir>/SOURCES with the runtime into <file>, a .COM image,
# and names the ELF it came from for the i386 audit, which reads its 16-bit
# code as 16-bit code (tools/audit_i386.py --elf16). EXE wraps the image in
# an MZ header that starts it as DOS starts a .COM program
# (tools/make_dos_exe.py). OUT_VARIABLE is set to the program's path; TARGET
# builds it.
function(forever95_build_dos16_program)
    cmake_parse_arguments(DOS16 "EXE" "NAME;DIRECTORY;TARGET;OUT_VARIABLE" "SOURCES" ${ARGN})

    set(source_dir "${CMAKE_SOURCE_DIR}/programs/${DOS16_DIRECTORY}")
    set(build_dir "${CMAKE_BINARY_DIR}/programs/${DOS16_DIRECTORY}")
    get_filename_component(stem "${DOS16_NAME}" NAME_WE)
    file(GLOB headers "${source_dir}/*.h" "${FOREVER95_DOS16_DIR}/*.h")
    set(flags
        -m16 -march=i386 -Os -std=c11 -ffreestanding -fno-pic -fno-pie -fno-stack-protector
        -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-builtin -fno-common
        -ffunction-sections -fdata-sections
        -Wall -Wextra -Werror -I "${source_dir}" -I "${FOREVER95_DOS16_DIR}")

    set(sources "")
    foreach(source IN LISTS DOS16_SOURCES)
        list(APPEND sources "${source_dir}/${source}")
    endforeach()
    foreach(source IN LISTS FOREVER95_DOS16_SOURCES)
        list(APPEND sources "${FOREVER95_DOS16_DIR}/${source}")
    endforeach()

    set(objects "")
    foreach(source IN LISTS sources)
        get_filename_component(source_stem "${source}" NAME_WE)
        get_filename_component(source_parent "${source}" DIRECTORY)
        get_filename_component(source_folder "${source_parent}" NAME)
        set(object "${build_dir}/${source_folder}_${source_stem}.o")
        add_custom_command(
            OUTPUT "${object}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${build_dir}"
            COMMAND "${CMAKE_C_COMPILER}" ${flags} -c "${source}" -o "${object}"
            DEPENDS "${source}" ${headers}
            COMMENT "Building ${DOS16_NAME}'s ${source_folder}/${source_stem}"
            VERBATIM)
        list(APPEND objects "${object}")
    endforeach()

    # No libgcc: its helpers are 32-bit code, which a real-mode program
    # cannot call, so a link that needs one fails here rather than at run
    # time. What of the runtime a program never calls is left out.
    set(elf "${build_dir}/${stem}.ELF")
    set(image "${build_dir}/${DOS16_NAME}")
    set(program "${image}")
    if(DOS16_EXE)
        set(image "${build_dir}/${stem}.BIN")
    endif()
    add_custom_command(
        OUTPUT "${elf}"
        COMMAND "${CMAKE_C_COMPILER}" -m16 -nostdlib -Wl,--no-warn-rwx-segments -Wl,--gc-sections
                "-Wl,-T,${FOREVER95_DOS16_DIR}/dos16.ld" -o "${elf}" ${objects}
        DEPENDS ${objects} "${FOREVER95_DOS16_DIR}/dos16.ld"
        COMMENT "Linking ${DOS16_NAME}"
        VERBATIM)
    add_custom_command(
        OUTPUT "${image}"
        COMMAND "${CMAKE_OBJCOPY}" -O binary "${elf}" "${image}"
        DEPENDS "${elf}"
        COMMENT "Making ${DOS16_NAME}"
        VERBATIM)
    if(DOS16_EXE)
        add_custom_command(
            OUTPUT "${program}"
            COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/make_dos_exe.py"
                    "${image}" "${program}"
            DEPENDS "${image}" "${CMAKE_SOURCE_DIR}/tools/make_dos_exe.py"
            COMMENT "Wrapping ${DOS16_NAME} in its MZ header"
            VERBATIM)
    endif()
    add_custom_target(${DOS16_TARGET} ALL DEPENDS "${program}")

    set_property(GLOBAL APPEND PROPERTY FOREVER95_AUDIT_ELF16_FILES "${elf}")
    set(${DOS16_OUT_VARIABLE} "${program}" PARENT_SCOPE)
endfunction()
