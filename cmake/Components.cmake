# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# forever95_build_component links one native component from components/
# (ADR-176): a static ELF32 executable, built with the kernel's own cross
# compiler for the 80386, against our Microkit personality and its runtime,
# laid out by components/component.ld. tools/component_image.py holds each
# image to the shape the kernel's loader takes, and the i386 audit reads it
# with the kernels.
#
# NAME is the file name a boot module and a start list find it by, such as
# hello.elf; DIRECTORY is its folder under components/, which SOURCES are
# relative to unless absolute, and which its includes search first, before
# the INCLUDES given. DEFINES are its compile definitions, for a variant of a
# component built from the same sources.

# -O2, as the kernel's (ADR-255) and for the same reasons kept from assuming
# that pointers of two types never alias and that a used pointer is not NULL:
# what is released is what the tests ran, at the speed it runs at (ADR-418).
set(FOREVER95_COMPONENT_FLAGS
    -ffreestanding
    -fno-stack-protector
    -fno-pic
    -fno-pie
    -march=i386
    -m32
    -mpreferred-stack-boundary=2
    -mincoming-stack-boundary=2
    -O2
    -fno-strict-aliasing
    -fno-delete-null-pointer-checks
    -Wall
    -Wextra
    -Werror=implicit-function-declaration
    -g)

set(FOREVER95_COMPONENT_LINKER_SCRIPT "${CMAKE_SOURCE_DIR}/components/component.ld")
set(FOREVER95_COMPONENT_DIR "${CMAKE_BINARY_DIR}/components")

# forever95_build_system makes a boot's start list (ADR-177) from a Microkit
# system description: tools/start_list.py writes START.LST under
# systems/NAME from SYSTEM and the images COMPONENTS names. SECTIONS gives
# configuration sections' bytes as PD:SECTION=FILE, sDDF's way of filling
# them. The modules a boot needs for it, START.LST and the images, become the
# global property FOREVER95_SYSTEM_<NAME>_MODULES, which
# forever95_add_qemu_test's SYSTEM reads.
function(forever95_build_system)
    cmake_parse_arguments(SYSTEM "" "NAME" "SYSTEM;COMPONENTS;SECTIONS" ${ARGN})

    set(dir "${CMAKE_BINARY_DIR}/systems/${SYSTEM_NAME}")
    set(start_list "${dir}/START.LST")
    set(images "")
    set(targets "")
    foreach(component IN LISTS SYSTEM_COMPONENTS)
        get_filename_component(file_name "${component}" NAME)
        string(MAKE_C_IDENTIFIER "${file_name}" stem)
        list(APPEND images --image "${component}")
        list(APPEND targets component_${stem})
    endforeach()
    # Several descriptions make one list, merged in order (ADR-403).
    set(descriptions "")
    foreach(description IN LISTS SYSTEM_SYSTEM)
        list(APPEND descriptions --system "${description}")
    endforeach()
    set(sections "")
    set(section_files "")
    foreach(section IN LISTS SYSTEM_SECTIONS)
        string(REGEX REPLACE "^[^=]*=" "" section_file "${section}")
        list(APPEND sections --section "${section}")
        list(APPEND section_files "${section_file}")
    endforeach()

    add_custom_command(
        OUTPUT "${start_list}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${dir}"
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/start_list.py"
                ${descriptions} ${images} ${sections}
                --output "${start_list}" --report "${dir}/START.txt"
        DEPENDS ${SYSTEM_SYSTEM} ${SYSTEM_COMPONENTS} ${targets} ${section_files}
                "${CMAKE_SOURCE_DIR}/tools/start_list.py"
                "${CMAKE_SOURCE_DIR}/tools/component_image.py"
                "${CMAKE_SOURCE_DIR}/tools/elf32.py"
        COMMENT "Making the start list of ${SYSTEM_NAME}"
        VERBATIM)
    add_custom_target(system_${SYSTEM_NAME} ALL DEPENDS "${start_list}")

    # A boot has the images as forever95_build_component strips them for it.
    set(modules "${start_list}")
    foreach(component IN LISTS SYSTEM_COMPONENTS)
        get_filename_component(file_name "${component}" NAME)
        list(APPEND modules "${FOREVER95_COMPONENT_DIR}/boot/${file_name}")
    endforeach()
    set_property(GLOBAL PROPERTY FOREVER95_SYSTEM_${SYSTEM_NAME}_MODULES ${modules})
endfunction()

# forever95_disk_image registers a disk image made outside the build as the
# IDE disk NAME, for a test's SLAVE_DRIVE with SLAVE_SNAPSHOT: QEMU reads it in
# place, raw or qcow2, and no run copies or writes it. A missing image leaves
# OUT_VARIABLE empty, so the tests that need it are left out.
function(forever95_disk_image)
    cmake_parse_arguments(IMAGE "" "NAME;IMAGE;OUT_VARIABLE" "" ${ARGN})

    set(${IMAGE_OUT_VARIABLE} "" PARENT_SCOPE)
    if(NOT IMAGE_IMAGE OR NOT EXISTS "${IMAGE_IMAGE}")
        message(STATUS "No disk image for ${IMAGE_NAME}: its tests are left out")
        return()
    endif()
    set_property(GLOBAL PROPERTY FOREVER95_IDE_DISK_${IMAGE_NAME} "${IMAGE_IMAGE}")
    set_property(GLOBAL PROPERTY FOREVER95_DISK_IMAGE_${IMAGE_NAME} TRUE)
    set(${IMAGE_OUT_VARIABLE} "${IMAGE_IMAGE}" PARENT_SCOPE)
endfunction()

# A disk the RAM disk serves (ADR-180), made at build time from a manifest by
# tools/disk_image.py with the bundled mtools, and written only where its
# bytes change (tools/media_files.py). Its file is always C.DSK, the
# module the RAM disk reads, in a directory of its own named after NAME; the
# global property FOREVER95_DISK_<NAME> names it for tests made elsewhere
# (forever95_add_w95t_test's DISK). With IDE, the same files also go on the
# 64 MiB raw disk an IDE drive serves (ADR-194), C.IMG beside it, which
# FOREVER95_IDE_DISK_<NAME> names. FOREVER95_DISK_MANIFEST_<NAME> and
# FOREVER95_DISK_FILES_<NAME> name what made it, for a disk whose manifest
# includes this one's. With FAT12, the disk is instead the second
# IDE disk Q72FLOP measured D: on (ADR-195), D.IMG, which only
# FOREVER95_IDE_DISK_<NAME> names: it has no C.DSK. PART_OF makes it part of
# that target alone instead of the default build: a release's disk (ADR-418).
function(forever95_build_disk)
    cmake_parse_arguments(DISK "IDE;FAT12" "NAME;MANIFEST;OUT_VARIABLE;IDE_MIB;PART_OF" "FILES"
                          ${ARGN})

    set(directory "${CMAKE_BINARY_DIR}/disks/${DISK_NAME}")
    if(DISK_FAT12)
        set(file "${directory}/D.IMG")
        add_custom_command(
            OUTPUT "${file}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${directory}"
            COMMAND ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV} ${Python3_EXECUTABLE}
                    "${CMAKE_SOURCE_DIR}/tools/disk_image.py" --fat12 "${DISK_MANIFEST}" "${file}"
            DEPENDS "${DISK_MANIFEST}" ${DISK_FILES} "${CMAKE_SOURCE_DIR}/tools/disk_image.py"
                    "${CMAKE_SOURCE_DIR}/tools/media_files.py"
            COMMENT "Making the disk ${DISK_NAME}"
            VERBATIM)
        add_custom_target(disk_${DISK_NAME} ALL DEPENDS "${file}")
        set_property(GLOBAL PROPERTY FOREVER95_IDE_DISK_${DISK_NAME} "${file}")
        set(${DISK_OUT_VARIABLE} "${file}" PARENT_SCOPE)
        return()
    endif()
    set(file "${directory}/C.DSK")
    set(outputs "${file}")
    set(ide_arguments "")
    if(DISK_IDE)
        list(APPEND outputs "${directory}/C.IMG")
        set(ide_arguments --ide "${directory}/C.IMG")
        # IDE_MIB: a disk of another size than 64 MiB (ADR-512), still sparse.
        if(DISK_IDE_MIB)
            list(APPEND ide_arguments --ide-mib "${DISK_IDE_MIB}")
        endif()
        set_property(GLOBAL PROPERTY FOREVER95_IDE_DISK_${DISK_NAME} "${directory}/C.IMG")
    endif()
    add_custom_command(
        OUTPUT ${outputs}
        COMMAND ${CMAKE_COMMAND} -E make_directory "${directory}"
        COMMAND ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV} ${Python3_EXECUTABLE}
                "${CMAKE_SOURCE_DIR}/tools/disk_image.py" "${DISK_MANIFEST}" "${file}"
                ${ide_arguments}
        DEPENDS "${DISK_MANIFEST}" ${DISK_FILES} "${CMAKE_SOURCE_DIR}/tools/disk_image.py"
                "${CMAKE_SOURCE_DIR}/tools/media_files.py"
        COMMENT "Making the disk ${DISK_NAME}"
        VERBATIM)
    if(DISK_PART_OF)
        add_custom_target(disk_${DISK_NAME} DEPENDS ${outputs})
        add_dependencies(${DISK_PART_OF} disk_${DISK_NAME})
    else()
        add_custom_target(disk_${DISK_NAME} ALL DEPENDS ${outputs})
    endif()

    set_property(GLOBAL PROPERTY FOREVER95_DISK_${DISK_NAME} "${file}")
    set_property(GLOBAL PROPERTY FOREVER95_DISK_MANIFEST_${DISK_NAME} "${DISK_MANIFEST}")
    set_property(GLOBAL PROPERTY FOREVER95_DISK_FILES_${DISK_NAME} "${DISK_FILES}")
    set(${DISK_OUT_VARIABLE} "${file}" PARENT_SCOPE)
endfunction()

function(forever95_build_component)
    cmake_parse_arguments(COMPONENT "" "NAME;DIRECTORY;OUT_VARIABLE" "SOURCES;INCLUDES;DEFINES"
                          ${ARGN})

    string(MAKE_C_IDENTIFIER "${COMPONENT_NAME}" stem)
    set(target component_${stem})
    set(file "${FOREVER95_COMPONENT_DIR}/${COMPONENT_NAME}")

    # A source is the component directory's, unless its path is absolute: a
    # file the build made, or one shared with the kernel.
    set(sources "")
    foreach(source IN LISTS COMPONENT_SOURCES)
        if(IS_ABSOLUTE "${source}")
            list(APPEND sources "${source}")
        else()
            list(APPEND sources "${CMAKE_SOURCE_DIR}/components/${COMPONENT_DIRECTORY}/${source}")
        endif()
    endforeach()

    add_executable(${target} ${sources})
    target_include_directories(${target} PRIVATE
        "${CMAKE_SOURCE_DIR}/components/${COMPONENT_DIRECTORY}" ${COMPONENT_INCLUDES})
    target_compile_definitions(${target} PRIVATE ${COMPONENT_DEFINES})
    target_link_libraries(${target} PRIVATE forever95_component_runtime gcc)
    target_link_options(${target} PRIVATE
        -nostdlib
        -static
        ${FOREVER95_COMPONENT_FLAGS}
        -T "${FOREVER95_COMPONENT_LINKER_SCRIPT}"
        -Wl,--build-id=none
        -Wl,-z,max-page-size=0x1000)
    set_target_properties(${target} PROPERTIES
        OUTPUT_NAME "${COMPONENT_NAME}"
        SUFFIX ""
        RUNTIME_OUTPUT_DIRECTORY "${FOREVER95_COMPONENT_DIR}"
        LINK_DEPENDS "${FOREVER95_COMPONENT_LINKER_SCRIPT}")

    add_custom_command(
        OUTPUT "${file}.txt"
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/component_image.py"
                verify "${file}" --report "${file}.txt"
        DEPENDS ${target} "${CMAKE_SOURCE_DIR}/tools/component_image.py"
                "${CMAKE_SOURCE_DIR}/tools/elf32.py"
        COMMENT "Checking ${COMPONENT_NAME}"
        VERBATIM)

    # What a boot carries of it, and keeps in its memory for a restart
    # (ADR-184): the same without symbols and debugging information, which are
    # four fifths of a driver's file. The whole one is for the start list, the
    # audits and gdb. The copy changes only when what is loaded does, and with
    # it the disks and CDs made of it.
    set(boot_file "${FOREVER95_COMPONENT_DIR}/boot/${COMPONENT_NAME}")
    add_custom_command(
        OUTPUT "${boot_file}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${FOREVER95_COMPONENT_DIR}/boot"
        COMMAND "${CMAKE_STRIP}" -o "${boot_file}.new" "${file}"
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/component_image.py"
                boot "${file}" "${boot_file}.new"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${boot_file}.new" "${boot_file}"
        COMMAND ${CMAKE_COMMAND} -E rm "${boot_file}.new"
        DEPENDS ${target} "${CMAKE_SOURCE_DIR}/tools/component_image.py"
                "${CMAKE_SOURCE_DIR}/tools/elf32.py"
        COMMENT "Stripping ${COMPONENT_NAME} for a boot"
        VERBATIM)
    add_custom_target(${target}_checked ALL DEPENDS "${file}.txt" "${boot_file}")

    set_property(GLOBAL APPEND PROPERTY FOREVER95_AUDIT_ELF_FILES "${file}")
    set_property(GLOBAL APPEND PROPERTY FOREVER95_COMPONENT_TARGETS ${target}_checked)

    if(COMPONENT_OUT_VARIABLE)
        set(${COMPONENT_OUT_VARIABLE} "${file}" PARENT_SCOPE)
    endif()
endfunction()
