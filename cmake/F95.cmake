# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Disks that start DOS, and Forever95 from DOS through F95 (ADR-450), and the
# tests and images that boot them: the BIOS starts the disk's DOS, DOS starts
# F95, and F95 loads the kernel and its boot modules from
# C:\WINDOWS\SYSTEM\F95. tools/dos_disk.py makes each disk from an IDE disk
# forever95_build_disk made, so it holds the same C: a hand image's does.
#
# A FreeDOS disk needs opt/freedos, which tools/bootstrap-tools.sh fetches;
# an MS-DOS 7.1 disk needs local/msdos, which tools/msdos-files.sh takes from
# a Windows 95 disk image, and never leaves this machine. Without them, their
# disks, tests and images are left out with a status line.

find_program(FOREVER95_GRUB_MKIMAGE grub-mkimage HINTS "${FOREVER95_TOOLS_BIN_DIR}")
set(FOREVER95_FREEDOS_DIR "${CMAKE_SOURCE_DIR}/opt/freedos")
set(FOREVER95_MSDOS_DIR "${CMAKE_SOURCE_DIR}/local/msdos")

if(EXISTS "${FOREVER95_FREEDOS_DIR}/KERNEL.SYS" AND EXISTS "${FOREVER95_FREEDOS_DIR}/COMMAND.COM" AND
   FOREVER95_GRUB_MKIMAGE AND EXISTS "${FOREVER95_GRUB_MODULE_DIR}/boot.img")
    set(FOREVER95_CAN_BUILD_FREEDOS_DISK TRUE)
else()
    set(FOREVER95_CAN_BUILD_FREEDOS_DISK FALSE)
    message(STATUS "F95's FreeDOS disks: left out, run tools/bootstrap-tools.sh for opt/freedos")
endif()
if(EXISTS "${FOREVER95_MSDOS_DIR}/MANIFEST")
    set(FOREVER95_CAN_BUILD_MSDOS_DISK TRUE)
else()
    set(FOREVER95_CAN_BUILD_MSDOS_DISK FALSE)
endif()

# The kernel without its debug sections, made once a tree: F95 loads only its
# segments, and every disk keeps 5 MB less.
function(forever95_f95_kernel out_variable)
    set(kernel "${CMAKE_BINARY_DIR}/disks/f95/KERNEL.ELF")
    get_property(made GLOBAL PROPERTY FOREVER95_F95_KERNEL_MADE)
    if(NOT made)
        add_custom_command(
            OUTPUT "${kernel}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/disks/f95"
            COMMAND "${CMAKE_OBJCOPY}" --strip-debug $<TARGET_FILE:forever95.elf> "${kernel}"
            DEPENDS forever95.elf
            COMMENT "Stripping the runtime kernel for F95's disks"
            VERBATIM)
        add_custom_target(f95_kernel DEPENDS "${kernel}")
        set_property(GLOBAL PROPERTY FOREVER95_F95_KERNEL_MADE TRUE)
    endif()
    set(${out_variable} "${kernel}" PARENT_SCOPE)
endfunction()

# GRUB's core image for a FreeDOS disk, made once a tree. Its embedded
# commands start FreeDOS's kernel straight away, as FreeDOS's own boot sector
# would: no menu, nothing on the screen.
function(forever95_f95_grub_core out_variable)
    set(directory "${CMAKE_BINARY_DIR}/disks/f95")
    set(core "${directory}/core.img")
    get_property(made GLOBAL PROPERTY FOREVER95_F95_GRUB_CORE_MADE)
    if(NOT made)
        file(CONFIGURE OUTPUT "${directory}/early.cfg"
             CONTENT "set root=(hd0,msdos1)\nfreedos /KERNEL.SYS\nboot\n")
        add_custom_command(
            OUTPUT "${core}"
            COMMAND ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV} "${FOREVER95_GRUB_MKIMAGE}"
                    -O i386-pc -d "${FOREVER95_GRUB_MODULE_DIR}" -p "(hd0,msdos1)/"
                    -c "${directory}/early.cfg" -o "${core}"
                    biosdisk part_msdos fat freedos boot
            DEPENDS "${directory}/early.cfg"
            COMMENT "Making GRUB's core image for F95's FreeDOS disks"
            VERBATIM)
        add_custom_target(f95_grub_core DEPENDS "${core}")
        set_property(GLOBAL PROPERTY FOREVER95_F95_GRUB_CORE_MADE TRUE)
    endif()
    set(${out_variable} "${core}" PARENT_SCOPE)
endfunction()

# forever95_f95_boot_set(DIRECTORY <dir> [WORDS <the kernel's words>]
#                        OUT_VARIABLE <var>)
# writes <dir>/BOOT.TXT, the list F95 reads, for the kernel and the boot
# modules a hand image's GRUB menu names, with an installed system's start
# list (installed), and sets <var> to the files that go beside it in F95's
# folder, each SHORT=PATH: KERNEL.ELF, then each module under its short
# name. WORDS go on the kernel's command line, as exit=qemu for a test, and
# messages, which has init show them in place of its window (ADR-800).
function(forever95_f95_boot_set)
    cmake_parse_arguments(SET "" "DIRECTORY;WORDS;OUT_VARIABLE" "" ${ARGN})

    get_property(start_list GLOBAL PROPERTY FOREVER95_SYSTEM_installed_MODULES)
    if(NOT start_list)
        message(FATAL_ERROR "F95's boot set needs the start list installed")
    endif()
    forever95_f95_kernel(kernel)
    get_filename_component(set_name "${SET_DIRECTORY}" NAME)
    forever95_system_ini(system_ini "f95_${set_name}" "${FOREVER95_SHELL_PROGRAM}" "")

    # The modules in the order a hand image's GRUB menu gives them, each a
    # short name in F95's folder and the line the kernel finds it by.
    set(files "${FOREVER95_INIT_PROGRAM}" ${start_list} "${FOREVER95_SHELL_PROGRAM}"
              "${system_ini}" "${FOREVER95_CONSOLE_PROGRAM}" "${FOREVER95_COMDLG32_LIBRARY}")
    set(list_text "# What F95 starts (ADR-450).\r\nkernel KERNEL.ELF ${SET_WORDS}\r\n")
    set(pairs "KERNEL.ELF=${kernel}")
    foreach(file IN LISTS files)
        get_filename_component(name "${file}" NAME)
        string(TOUPPER "${name}" short)
        set(line "${name}")
        if(file STREQUAL "${FOREVER95_COMDLG32_LIBRARY}")
            set(short BUILTIN.DLL)
            set(line "BUILTIN COMDLG32.DLL")
        endif()
        string(APPEND list_text "module ${short} ${line}\r\n")
        list(APPEND pairs "${short}=${file}")
    endforeach()
    file(CONFIGURE OUTPUT "${SET_DIRECTORY}/BOOT.TXT" CONTENT "${list_text}")
    set(${SET_OUT_VARIABLE} "${pairs}" PARENT_SCOPE)
endfunction()

# forever95_build_f95_disk(NAME <name> KIND msdos|freedos BASE <IDE disk>
#                          [WORDS <the kernel's words>] [BASE_ONLY] OUT_VARIABLE <var>)
# makes disks/f95/<name>/C.IMG from the IDE disk
# forever95_build_disk named BASE: that DOS, F95 as C:\WINDOWS\F95.COM, and in
# C:\WINDOWS\SYSTEM\F95 the kernel and its boot modules (forever95_f95_boot_set).
# WORDS go on the kernel's command line. BASE_ONLY leaves F95's files out: a
# test puts them on its own copy (forever95_f95_test_files), so the disk is not
# made again with every kernel. FOREVER95_IDE_DISK_<name> names it, for
# forever95_add_f95_test. The variable is empty when the disk's DOS is
# missing.
function(forever95_build_f95_disk)
    cmake_parse_arguments(F95 "BASE_ONLY" "NAME;KIND;BASE;WORDS;OUT_VARIABLE" "" ${ARGN})

    set(${F95_OUT_VARIABLE} "" PARENT_SCOPE)
    if(F95_KIND STREQUAL "freedos" AND NOT FOREVER95_CAN_BUILD_FREEDOS_DISK)
        return()
    endif()
    if(F95_KIND STREQUAL "msdos" AND NOT FOREVER95_CAN_BUILD_MSDOS_DISK)
        return()
    endif()
    get_property(base GLOBAL PROPERTY FOREVER95_IDE_DISK_${F95_BASE})
    get_property(f95 GLOBAL PROPERTY FOREVER95_F95_PROGRAM)
    if(NOT base OR NOT f95)
        message(FATAL_ERROR "${F95_NAME}: needs the IDE disk ${F95_BASE} and F95.COM")
    endif()

    set(directory "${CMAKE_BINARY_DIR}/disks/f95/${F95_NAME}")
    set(disk "${directory}/C.IMG")
    set(file_arguments "")
    set(files "")
    if(NOT F95_BASE_ONLY)
        forever95_f95_boot_set(DIRECTORY "${directory}" WORDS "${F95_WORDS}" OUT_VARIABLE pairs)
        list(APPEND file_arguments --f95 "${f95}" --boot-list "${directory}/BOOT.TXT")
        list(APPEND files "${f95}" "${directory}/BOOT.TXT")
        foreach(pair IN LISTS pairs)
            string(REGEX REPLACE "^[^=]*=" "" file "${pair}")
            list(APPEND file_arguments --file "${pair}")
            list(APPEND files "${file}")
        endforeach()
    endif()

    set(kind_arguments "")
    set(kind_inputs "")
    if(F95_KIND STREQUAL "freedos")
        forever95_f95_grub_core(core)
        set(kind_arguments --freedos "${FOREVER95_FREEDOS_DIR}"
                           --grub-boot "${FOREVER95_GRUB_MODULE_DIR}/boot.img" --grub-core "${core}")
        set(kind_inputs "${FOREVER95_FREEDOS_DIR}/KERNEL.SYS" "${FOREVER95_FREEDOS_DIR}/COMMAND.COM"
                        "${core}")
    else()
        set(kind_arguments --msdos "${FOREVER95_MSDOS_DIR}")
        set(kind_inputs "${FOREVER95_MSDOS_DIR}/MANIFEST")
    endif()

    add_custom_command(
        OUTPUT "${disk}"
        COMMAND ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV} ${Python3_EXECUTABLE} -I
                "${CMAKE_SOURCE_DIR}/tools/dos_disk.py" --kind ${F95_KIND} ${kind_arguments}
                --base "${base}" --out "${disk}" ${file_arguments}
        DEPENDS "${base}" ${files} ${kind_inputs} "${CMAKE_SOURCE_DIR}/tools/dos_disk.py"
                "${CMAKE_SOURCE_DIR}/tools/media_files.py"
        COMMENT "Making F95's ${F95_KIND} disk ${F95_NAME}"
        VERBATIM)
    add_custom_target(f95_disk_${F95_NAME} ALL DEPENDS "${disk}")
    add_dependencies(f95_disk_${F95_NAME} disk_${F95_BASE} f95_program)

    set_property(GLOBAL PROPERTY FOREVER95_IDE_DISK_${F95_NAME} "${disk}")
    set(${F95_OUT_VARIABLE} "${disk}" PARENT_SCOPE)
endfunction()

# forever95_f95_test_files(KIND msdos|freedos OUT_VARIABLE <var>) sets <var>
# to F95's files as a test puts them on its copy of a BASE_ONLY disk, each
# C:\PATH=FILE for forever95_add_f95_test's FILE: F95.COM (and on MS-DOS
# WIN.COM, which F95 is), BOOT.TXT with a test's words, the kernel and the boot
# modules, straight from where the build leaves them.
function(forever95_f95_test_files)
    cmake_parse_arguments(TEST "" "KIND;OUT_VARIABLE" "" ${ARGN})

    get_property(f95 GLOBAL PROPERTY FOREVER95_F95_PROGRAM)
    set(directory "${CMAKE_BINARY_DIR}/disks/f95/test")
    forever95_f95_boot_set(DIRECTORY "${directory}" WORDS "exit=qemu messages" OUT_VARIABLE pairs)
    set(files "C:\\WINDOWS\\F95.COM=${f95}"
              "C:\\WINDOWS\\SYSTEM\\F95\\BOOT.TXT=${directory}/BOOT.TXT")
    if(TEST_KIND STREQUAL "msdos")
        list(APPEND files "C:\\WINDOWS\\WIN.COM=${f95}")
    endif()
    foreach(pair IN LISTS pairs)
        list(APPEND files "C:\\WINDOWS\\SYSTEM\\F95\\${pair}")
    endforeach()
    # The default build makes what the tests put: the stripped kernel and F95
    # (the modules are programs it makes anyway; BOOT.TXT is configure's).
    if(NOT TARGET f95_test_files)
        add_custom_target(f95_test_files ALL)
        add_dependencies(f95_test_files f95_kernel f95_program)
    endif()
    set(${TEST_OUT_VARIABLE} "${files}" PARENT_SCOPE)
endfunction()

# forever95_add_f95_test(NAME <test> DISK <F95 disk> [SLAVE <disk>] [CD <ISO>...]
#                        [CD_FIRST] [CD_MEDIA <dir>] [SLAVE_SNAPSHOT] [PUT "DIR=FOLDER"...]
#                        [FILE "C:\\PATH=FILE"...]
#                        [BOOTS <n>]
#                        [BOOT_INPUT "N:SCRIPT:READY"...] [BOOT_DONE "N:TEXT"...]
#                        [BOOT_EXPECT "N:TEXT"...] [EXPECT ...] [REJECT ...]
#                        [SOUND <card> [SOUND_EXPECT <tune>]]
#                        [TIMEOUT <s>] [LABELS ...])
# boots the disk through the BIOS, its DOS and F95, once or BOOTS times on
# one copy of it. SLAVE names a second disk, the primary channel's slave,
# copied once for the test too, or with SLAVE_SNAPSHOT used as the build
# left it, its writes thrown away at each boot's end, for a test that only
# reads it; each CD is a data CD in a drive of the
# secondary channel, the master first (ADR-459). With CD_FIRST the BIOS
# starts the first CD before the disk, at every boot (ADR-603); CD_MEDIA is
# where a script's cd steps find the discs they name. Each PUT puts a folder's
# files into C:\FOLDER of the test's copy of its disk before the first boot,
# and each FILE a single file at its path: what the test runs, kept off a
# disk that is then made only when its own files change. Each BOOT_INPUT plays
# tests/input_events/SCRIPT in boot N once it prints READY; BOOT_DONE ends
# boot N once it prints TEXT, which is then its line for having finished
# well, and otherwise a boot finishes at the runtime kernel's RUN: done. The
# timeout is each boot's own. SOUND puts a sound card in the machine, FM an FM
# chip beside it, and SOUND_EXPECT holds what they play, as for
# forever95_add_qemu_test (ADR-382, ADR-729).
function(forever95_add_f95_test)
    cmake_parse_arguments(TEST "SLAVE_SNAPSHOT;CD_FIRST;FM"
                          "NAME;DISK;SLAVE;BOOTS;TIMEOUT;CD_MEDIA;SOUND;SOUND_EXPECT;NET"
                          "CD;PUT;FILE;BOOT_INPUT;BOOT_DONE;BOOT_EXPECT;EXPECT;REJECT;LABELS"
                          ${ARGN})

    get_property(disk GLOBAL PROPERTY FOREVER95_IDE_DISK_${TEST_DISK})
    if(NOT disk)
        message(FATAL_ERROR "${TEST_NAME}: no F95 disk called ${TEST_DISK}")
    endif()
    set(slave "")
    if(TEST_SLAVE)
        get_property(slave GLOBAL PROPERTY FOREVER95_IDE_DISK_${TEST_SLAVE})
        if(NOT slave)
            message(FATAL_ERROR "${TEST_NAME}: no disk called ${TEST_SLAVE}")
        endif()
    endif()
    if(NOT TEST_BOOTS)
        set(TEST_BOOTS 1)
    endif()
    set(timeout ${FOREVER95_TEST_TIMEOUT_SECONDS})
    if(TEST_TIMEOUT)
        set(timeout ${TEST_TIMEOUT})
    endif()
    math(EXPR ctest_timeout
         "${timeout} * ${TEST_BOOTS} + ${FOREVER95_CTEST_TIMEOUT_SECONDS} - ${FOREVER95_TEST_TIMEOUT_SECONDS}")

    set(harness_args --timeout ${timeout} --qemu "${FOREVER95_QEMU}" --disk-boot --drive "${disk}"
                     --done-marker "RUN: done" --reject "TEST_BEGIN:" --reject "CHECK:"
                     --reject "BOOT_FAILED:" --reject "F95: cannot"
                     --reject "MMTASK.EXE /exit had not ended in time")
    if(TEST_BOOTS GREATER 1)
        list(APPEND harness_args --boots ${TEST_BOOTS})
    endif()
    if(slave)
        list(APPEND harness_args --slave-drive "${slave}")
        if(TEST_SLAVE_SNAPSHOT)
            list(APPEND harness_args --slave-snapshot)
        endif()
    endif()
    foreach(cd IN LISTS TEST_CD)
        list(APPEND harness_args --cd "${cd}")
    endforeach()
    if(TEST_CD_FIRST)
        list(APPEND harness_args --cd-first)
    endif()
    if(TEST_CD_MEDIA)
        list(APPEND harness_args --cd-media "${TEST_CD_MEDIA}")
    endif()
    if(TEST_SOUND)
        list(APPEND harness_args --sound "${TEST_SOUND}")
    endif()
    if(TEST_FM)
        list(APPEND harness_args --fm)
    endif()
    if(TEST_SOUND_EXPECT)
        list(APPEND harness_args --sound-expect "${TEST_SOUND_EXPECT}")
    endif()
    if(TEST_NET)
        list(APPEND harness_args --net "${TEST_NET}")
    endif()
    # mtools puts the folders, from the tools bootstrap fetched.
    set(environment "")
    foreach(entry IN LISTS TEST_PUT)
        list(APPEND harness_args --disk-put "${entry}")
        set(environment ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV})
    endforeach()
    foreach(entry IN LISTS TEST_FILE)
        list(APPEND harness_args --disk-file "${entry}")
        set(environment ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV})
    endforeach()
    foreach(entry IN LISTS TEST_BOOT_INPUT)
        string(REGEX MATCH "^([0-9]+):([^:]+):(.+)$" matched "${entry}")
        if(NOT matched)
            message(FATAL_ERROR "${TEST_NAME}: BOOT_INPUT takes \"N:SCRIPT:READY\"")
        endif()
        list(APPEND harness_args --boot-input ${CMAKE_MATCH_1}
             "${CMAKE_SOURCE_DIR}/tests/input_events/${CMAKE_MATCH_2}" "${CMAKE_MATCH_3}")
    endforeach()
    foreach(entry IN LISTS TEST_BOOT_DONE)
        string(REGEX MATCH "^([0-9]+):(.+)$" matched "${entry}")
        if(NOT matched)
            message(FATAL_ERROR "${TEST_NAME}: BOOT_DONE takes \"N:TEXT\"")
        endif()
        list(APPEND harness_args --boot-done ${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
    endforeach()
    foreach(entry IN LISTS TEST_BOOT_EXPECT)
        string(REGEX MATCH "^([0-9]+):(.+)$" matched "${entry}")
        if(NOT matched)
            message(FATAL_ERROR "${TEST_NAME}: BOOT_EXPECT takes \"N:TEXT\"")
        endif()
        list(APPEND harness_args --expect-boot ${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
    endforeach()
    foreach(marker IN LISTS TEST_EXPECT)
        list(APPEND harness_args --expect "${marker}")
    endforeach()
    foreach(marker IN LISTS TEST_REJECT)
        list(APPEND harness_args --reject "${marker}")
    endforeach()

    add_test(NAME ${TEST_NAME}
        COMMAND ${environment} ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/run_qemu_test.py"
                --log "${CMAKE_BINARY_DIR}/tests/logs/${TEST_NAME}.log" ${harness_args})
    set_tests_properties(${TEST_NAME} PROPERTIES
        TIMEOUT ${ctest_timeout}
        LABELS "qemu;runtime;f95;${TEST_LABELS}")
endfunction()
