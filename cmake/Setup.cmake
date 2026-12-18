# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Forever95's Setup CD (ADR-454) and the machines Setup's tests install it on
# (ADR-459). The CD is a data CD: SETUP.EXE, its DOS stage, copies the CD's
# F95 folder onto C: and starts F95. It carries Forever95's own files and
# nothing of Microsoft's; Windows' programs come from a Windows source at
# Forever95's first start.
#
# The FreeDOS machine is FreeDOS, as bootstrap fetched it, with its CD
# driver, and nothing of Forever95's: what a person who installed FreeDOS
# has before running Setup from the CD.

if(FOREVER95_CAN_BUILD_FREEDOS_DISK AND EXISTS "${FOREVER95_FREEDOS_DIR}/UDVD2.SYS" AND
   EXISTS "${FOREVER95_FREEDOS_DIR}/SHSUCDX.COM" AND EXISTS "${FOREVER95_FREEDOS_DIR}/HIMEMX.EXE")
    set(FOREVER95_CAN_BUILD_SETUP_MACHINE TRUE)
else()
    set(FOREVER95_CAN_BUILD_SETUP_MACHINE FALSE)
    message(STATUS "Setup's FreeDOS machine: left out, run tools/bootstrap-tools.sh for "
                   "opt/freedos's CD driver")
endif()

# forever95_setup_files(DIRECTORY <dir> [WORDS <the kernel's words>]
#                       OUT_VARIABLE <var>)
# sets <var> to Forever95's own files as the Setup CD carries them, each
# ENTRY=PATH, ENTRY its path on C: and in the CD's F95 folder: F95 and what it
# starts, with START2.LST, the start list that mounts a second hard disk as D:
# (ADR-458), which SETUP.EXE puts in START.LST's place on a machine that has
# one; the DOS and Win16 hosts, the system sounds' helper and our ring-3 DLLs
# in C:\WINDOWS\SYSTEM, where they take the place of a taken-over Windows' own;
# our APPS.INF.
function(forever95_setup_files)
    cmake_parse_arguments(FILES "" "DIRECTORY;WORDS;OUT_VARIABLE" "" ${ARGN})

    get_property(f95 GLOBAL PROPERTY FOREVER95_F95_PROGRAM)
    get_property(two_disks GLOBAL PROPERTY FOREVER95_SYSTEM_c_ide_d_ide_MODULES)
    list(GET two_disks 0 two_disks_list)
    forever95_f95_boot_set(DIRECTORY "${FILES_DIRECTORY}" WORDS "${FILES_WORDS}"
                           OUT_VARIABLE boot_set)

    set(entries "WINDOWS\\F95.COM=${f95}")
    foreach(pair IN LISTS boot_set)
        list(APPEND entries "WINDOWS\\SYSTEM\\F95\\${pair}")
    endforeach()
    list(APPEND entries
        "WINDOWS\\SYSTEM\\F95\\BOOT.TXT=${FILES_DIRECTORY}/BOOT.TXT"
        "WINDOWS\\SYSTEM\\F95\\START2.LST=${two_disks_list}"
        "WINDOWS\\SYSTEM\\COMDLG32.DLL=${FOREVER95_COMDLG32_LIBRARY}"
        "WINDOWS\\SYSTEM\\OLE32.DLL=${FOREVER95_OLE32_LIBRARY}"
        "WINDOWS\\SYSTEM\\OLEAUT32.DLL=${FOREVER95_OLEAUT32_LIBRARY}"
        "WINDOWS\\SYSTEM\\WINSPOOL.DRV=${FOREVER95_WINSPOOL_LIBRARY}"
        "WINDOWS\\SYSTEM\\VERSION.DLL=${FOREVER95_VERSION_LIBRARY}"
        "WINDOWS\\SYSTEM\\DOSHOST.EXE=${FOREVER95_DOSHOST_PROGRAM}"
        "WINDOWS\\INF\\APPS.INF=${CMAKE_SOURCE_DIR}/programs/vmhost/APPS.INF")
    if(FOREVER95_W16HOST_PROGRAM)
        list(APPEND entries "WINDOWS\\SYSTEM\\W16HOST.EXE=${FOREVER95_W16HOST_PROGRAM}")
    endif()
    # WINMM, and MMTASK.EXE, which INIT starts for the system sounds (ADR-387,
    # ADR-390): GUI trees only, as they are.
    if(FOREVER95_WINMM_LIBRARY)
        list(APPEND entries "WINDOWS\\SYSTEM\\WINMM.DLL=${FOREVER95_WINMM_LIBRARY}"
                            "WINDOWS\\SYSTEM\\MMTASK.EXE=${FOREVER95_MMTASK_PROGRAM}")
    endif()
    set(${FILES_OUT_VARIABLE} "${entries}" PARENT_SCOPE)
endfunction()

# forever95_build_setup_cd(NAME <name> FIRST_START <command> [WORDS <words>]
#                          [EXTRA "ENTRY=PATH"...] OUT_VARIABLE <var>)
# makes disks/setup/<name>/F95SETUP.ISO: SETUP.EXE, Forever95's own files,
# and SETUP.INI, whose FirstStart= is what INIT starts at Forever95's first
# start. A test's CD gives WORDS for the kernel (exit=qemu) and its EXTRA
# files, a watcher and what it checks. FOREVER95_SETUP_CD_<name> names it;
# its files are in disks/setup/<name>/TREE too, which a machine may carry
# as a person copies the CD onto C:.
function(forever95_build_setup_cd)
    cmake_parse_arguments(CD "" "NAME;FIRST_START;WORDS;OUT_VARIABLE" "EXTRA" ${ARGN})

    get_property(setup_exe GLOBAL PROPERTY FOREVER95_SETUP_DOS_PROGRAM)
    set(directory "${CMAKE_BINARY_DIR}/disks/setup/${CD_NAME}")
    set(iso "${directory}/F95SETUP.ISO")
    forever95_setup_files(DIRECTORY "${directory}" WORDS "${CD_WORDS}" OUT_VARIABLE entries)
    list(APPEND entries ${CD_EXTRA})

    set(file_arguments "")
    set(files "")
    foreach(entry IN LISTS entries)
        string(REGEX REPLACE "^[^=]*=" "" file "${entry}")
        list(APPEND file_arguments --file "${entry}")
        list(APPEND files "${file}")
    endforeach()
    add_custom_command(
        OUTPUT "${iso}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${directory}"
        COMMAND ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV} ${Python3_EXECUTABLE} -I
                "${CMAKE_SOURCE_DIR}/tools/setup_cd.py" --xorriso "${FOREVER95_XORRISO}"
                --setup "${setup_exe}" --first-start "${CD_FIRST_START}" ${file_arguments}
                --out "${iso}" --tree "${directory}/TREE"
        COMMAND ${CMAKE_COMMAND} -E touch "${directory}/TREE.stamp"
        BYPRODUCTS "${directory}/TREE.stamp"
        DEPENDS "${setup_exe}" ${files} "${CMAKE_SOURCE_DIR}/tools/setup_cd.py"
        COMMENT "Making the Setup CD ${CD_NAME}"
        VERBATIM)
    add_custom_target(setup_cd_${CD_NAME} ALL DEPENDS "${iso}")
    add_dependencies(setup_cd_${CD_NAME} setup_dos_program f95_program f95_kernel)

    set_property(GLOBAL PROPERTY FOREVER95_SETUP_CD_${CD_NAME} "${iso}")
    set(${CD_OUT_VARIABLE} "${iso}" PARENT_SCOPE)
endfunction()

# forever95_build_setup_machine(NAME <name> [SIZE <MiB>] OUT_VARIABLE <var>)
# makes disks/setup/<name>/C.IMG, the FreeDOS machine, on a fresh disk of
# SIZE MiB (64 when not given), which FOREVER95_IDE_DISK_<name> names for
# forever95_add_f95_test. The variable is empty when FreeDOS's files are
# missing.
function(forever95_build_setup_machine)
    cmake_parse_arguments(MACHINE "" "NAME;SIZE;OUT_VARIABLE" "" ${ARGN})

    set(${MACHINE_OUT_VARIABLE} "" PARENT_SCOPE)
    if(NOT FOREVER95_CAN_BUILD_SETUP_MACHINE)
        return()
    endif()
    if(NOT MACHINE_SIZE)
        set(MACHINE_SIZE 64)
    endif()
    forever95_f95_grub_core(core)

    set(directory "${CMAKE_BINARY_DIR}/disks/setup/${MACHINE_NAME}")
    set(disk "${directory}/C.IMG")
    add_custom_command(
        OUTPUT "${disk}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${directory}"
        COMMAND ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV} ${Python3_EXECUTABLE} -I
                "${CMAKE_SOURCE_DIR}/tools/dos_disk.py" --kind freedos --machine
                --size ${MACHINE_SIZE} --freedos "${FOREVER95_FREEDOS_DIR}"
                --grub-boot "${FOREVER95_GRUB_MODULE_DIR}/boot.img" --grub-core "${core}"
                --out "${disk}"
        DEPENDS "${core}" "${FOREVER95_FREEDOS_DIR}/KERNEL.SYS"
                "${FOREVER95_FREEDOS_DIR}/COMMAND.COM" "${FOREVER95_FREEDOS_DIR}/UDVD2.SYS"
                "${FOREVER95_FREEDOS_DIR}/SHSUCDX.COM" "${FOREVER95_FREEDOS_DIR}/HIMEMX.EXE"
                "${CMAKE_SOURCE_DIR}/tools/dos_disk.py"
        COMMENT "Making Setup's FreeDOS machine ${MACHINE_NAME}"
        VERBATIM)
    add_custom_target(setup_machine_${MACHINE_NAME} ALL DEPENDS "${disk}")

    set_property(GLOBAL PROPERTY FOREVER95_IDE_DISK_${MACHINE_NAME} "${disk}")
    set(${MACHINE_OUT_VARIABLE} "${disk}" PARENT_SCOPE)
endfunction()
