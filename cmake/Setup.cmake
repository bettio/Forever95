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

# forever95_setup_target(<target> <output> <kind>) makes <target> for
# <output>: part of the default build when <kind> is empty, and for RELEASE of
# release-setup (cmake/Release.cmake), what a person installs Forever95 from
# and a machine to try it on, which no test needs: made only from master's
# tip, after release_guard.
function(forever95_setup_target target output kind)
    if(kind STREQUAL "RELEASE")
        add_custom_target(${target} DEPENDS "${output}")
        add_dependencies(${target} release_guard)
        add_dependencies(release-setup ${target})
    else()
        add_custom_target(${target} ALL DEPENDS "${output}")
    endif()
endfunction()

# forever95_setup_files(DIRECTORY <dir> [WORDS <the kernel's words>]
#                       OUT_VARIABLE <var>)
# sets <var> to Forever95's own files as the Setup CD carries them, each
# ENTRY=PATH, ENTRY its path on C: and in the CD's F95 folder: F95 and what it
# starts, with START2.LST, the start list that mounts a second hard disk as D:
# (ADR-458) and the CD-ROM drives after it (ADR-467), which SETUP.EXE puts in
# START.LST's place on a machine that has
# one; F95SETUP.EXE, which Forever95's first start runs (ADR-455); the DOS and
# Win16 hosts, the system sounds' helper and our ring-3 DLLs in
# C:\WINDOWS\SYSTEM, where they take the place of a taken-over Windows' own; our
# APPS.INF.
function(forever95_setup_files)
    cmake_parse_arguments(FILES "" "DIRECTORY;WORDS;OUT_VARIABLE" "" ${ARGN})

    get_property(f95 GLOBAL PROPERTY FOREVER95_F95_PROGRAM)
    get_property(two_disks GLOBAL PROPERTY FOREVER95_SYSTEM_c_ide_d_ide_cd_MODULES)
    list(GET two_disks 0 two_disks_list)
    forever95_f95_boot_set(DIRECTORY "${FILES_DIRECTORY}" WORDS "${FILES_WORDS}"
                           OUT_VARIABLE boot_set)

    set(entries "WINDOWS\\F95.COM=${f95}" "WINDOWS\\F95SETUP.EXE=${FOREVER95_SETUP_PROGRAM}")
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
#                          [EXTRA "ENTRY=PATH"...] [TREE] [RELEASE <file>]
#                          OUT_VARIABLE <var>)
# makes disks/setup/<name>/F95SETUP.ISO: SETUP.EXE, INSTALL.TXT (how a person
# installs Forever95, on a PC with DOS or with none yet; ADR-463), Forever95's
# own files, and SETUP.INI, whose FirstStart= is what INIT starts at Forever95's first
# start. A test's CD gives WORDS for the kernel (exit=qemu) and its EXTRA
# files, a watcher and what it checks. FOREVER95_SETUP_CD_<name> names it.
# With TREE its files are in disks/setup/<name>/TREE too, which
# FOREVER95_SETUP_TREE_<name> names: what a Windows 95 machine carries as a
# person copies the CD onto C:. RELEASE makes it release/<file>, part of
# release-setup instead of the default build. setup_cd.py writes neither the
# CD nor the folder's files where they already hold the same bytes.
function(forever95_build_setup_cd)
    cmake_parse_arguments(CD "TREE" "NAME;FIRST_START;WORDS;RELEASE;OUT_VARIABLE" "EXTRA"
                          ${ARGN})

    get_property(setup_exe GLOBAL PROPERTY FOREVER95_SETUP_DOS_PROGRAM)
    set(directory "${CMAKE_BINARY_DIR}/disks/setup/${CD_NAME}")
    set(iso "${directory}/F95SETUP.ISO")
    set(kind "")
    if(CD_RELEASE)
        set(iso "${FOREVER95_RELEASE_DIR}/${CD_RELEASE}")
        set(kind RELEASE)
    endif()
    get_filename_component(iso_directory "${iso}" DIRECTORY)
    forever95_setup_files(DIRECTORY "${directory}" WORDS "${CD_WORDS}" OUT_VARIABLE entries)
    list(APPEND entries ${CD_EXTRA})

    set(file_arguments "")
    set(files "")
    foreach(entry IN LISTS entries)
        string(REGEX REPLACE "^[^=]*=" "" file "${entry}")
        list(APPEND file_arguments --file "${entry}")
        list(APPEND files "${file}")
    endforeach()
    set(tree_arguments "")
    if(CD_TREE)
        set(tree_arguments --tree "${directory}/TREE")
        set_property(GLOBAL PROPERTY FOREVER95_SETUP_TREE_${CD_NAME} "${directory}/TREE")
    endif()
    add_custom_command(
        OUTPUT "${iso}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${directory}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${iso_directory}"
        COMMAND ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV} ${Python3_EXECUTABLE} -I
                "${CMAKE_SOURCE_DIR}/tools/setup_cd.py" --xorriso "${FOREVER95_XORRISO}"
                --setup "${setup_exe}" --first-start "${CD_FIRST_START}" ${file_arguments}
                --text "INSTALL.TXT=${CMAKE_SOURCE_DIR}/programs/setup/INSTALL.TXT"
                --out "${iso}" ${tree_arguments}
        DEPENDS "${setup_exe}" ${files} "${CMAKE_SOURCE_DIR}/programs/setup/INSTALL.TXT"
                "${CMAKE_SOURCE_DIR}/tools/setup_cd.py" "${CMAKE_SOURCE_DIR}/tools/media_files.py"
        COMMENT "Making the Setup CD ${CD_NAME}"
        VERBATIM)
    forever95_setup_target(setup_cd_${CD_NAME} "${iso}" "${kind}")
    add_dependencies(setup_cd_${CD_NAME} setup_dos_program f95_program f95_kernel)

    set_property(GLOBAL PROPERTY FOREVER95_SETUP_CD_${CD_NAME} "${iso}")
    set(${CD_OUT_VARIABLE} "${iso}" PARENT_SCOPE)
endfunction()

# forever95_build_setup_machine(NAME <name> [SIZE <MiB>] [BARE] [RELEASE <file>]
#                               OUT_VARIABLE <var>)
# makes disks/setup/<name>/C.IMG, the FreeDOS machine, on a fresh disk of
# SIZE MiB (64 when not given), which FOREVER95_IDE_DISK_<name> names for
# forever95_add_f95_test. The variable is empty when FreeDOS's files are
# missing. BARE makes it FreeDOS as FORMAT and SYS leave it, with no drivers
# and no FDCONFIG.SYS (ADR-463). RELEASE makes it release/<file> instead, a
# machine to try the Setup CD on, part of release-setup and not of the
# default build.
function(forever95_build_setup_machine)
    cmake_parse_arguments(MACHINE "BARE" "NAME;SIZE;RELEASE;OUT_VARIABLE" "" ${ARGN})

    set(${MACHINE_OUT_VARIABLE} "" PARENT_SCOPE)
    if(NOT FOREVER95_CAN_BUILD_SETUP_MACHINE)
        return()
    endif()
    if(NOT MACHINE_SIZE)
        set(MACHINE_SIZE 64)
    endif()
    set(bare "")
    if(MACHINE_BARE)
        set(bare --bare)
    endif()
    forever95_f95_grub_core(core)

    set(directory "${CMAKE_BINARY_DIR}/disks/setup/${MACHINE_NAME}")
    set(disk "${directory}/C.IMG")
    set(kind "")
    if(MACHINE_RELEASE)
        set(disk "${FOREVER95_RELEASE_DIR}/${MACHINE_RELEASE}")
        get_filename_component(directory "${disk}" DIRECTORY)
        set(kind RELEASE)
    endif()
    add_custom_command(
        OUTPUT "${disk}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${directory}"
        COMMAND ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV} ${Python3_EXECUTABLE} -I
                "${CMAKE_SOURCE_DIR}/tools/dos_disk.py" --kind freedos --machine ${bare}
                --size ${MACHINE_SIZE} --freedos "${FOREVER95_FREEDOS_DIR}"
                --grub-boot "${FOREVER95_GRUB_MODULE_DIR}/boot.img" --grub-core "${core}"
                --out "${disk}"
        DEPENDS "${core}" "${FOREVER95_FREEDOS_DIR}/KERNEL.SYS"
                "${FOREVER95_FREEDOS_DIR}/COMMAND.COM" "${FOREVER95_FREEDOS_DIR}/UDVD2.SYS"
                "${FOREVER95_FREEDOS_DIR}/SHSUCDX.COM" "${FOREVER95_FREEDOS_DIR}/HIMEMX.EXE"
                "${CMAKE_SOURCE_DIR}/tools/dos_disk.py"
                "${CMAKE_SOURCE_DIR}/tools/media_files.py"
        COMMENT "Making Setup's FreeDOS machine ${MACHINE_NAME}"
        VERBATIM)
    forever95_setup_target(setup_machine_${MACHINE_NAME} "${disk}" "${kind}")

    set_property(GLOBAL PROPERTY FOREVER95_IDE_DISK_${MACHINE_NAME} "${disk}")
    set(${MACHINE_OUT_VARIABLE} "${disk}" PARENT_SCOPE)
endfunction()

# forever95_build_windows_cd(<var>) makes disks/setup/win95cd/WIN95CD.ISO, a
# Windows 95 CD as far as Setup reads one: its WIN95 folder's cabinets, which
# tools/win95-cabinets.sh --cd took from a Windows 95 disk image into
# local/f95/win95cd (ADR-459). Microsoft's, so local only, and never shared.
# <var> is empty when local/ does not have them.
set(FOREVER95_WIN95_CD_DIR "${CMAKE_SOURCE_DIR}/local/f95/win95cd")
function(forever95_build_windows_cd out_variable)
    set(${out_variable} "" PARENT_SCOPE)
    if(NOT EXISTS "${FOREVER95_WIN95_CD_DIR}/MANIFEST")
        return()
    endif()
    set(directory "${CMAKE_BINARY_DIR}/disks/setup/win95cd")
    set(iso "${directory}/WIN95CD.ISO")
    get_property(made GLOBAL PROPERTY FOREVER95_WINDOWS_CD_MADE)
    if(NOT made)
        add_custom_command(
            OUTPUT "${iso}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${directory}"
            COMMAND ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV} "${FOREVER95_XORRISO}" -as mkisofs
                    -quiet -iso-level 1 -V WIN95 -graft-points -o "${iso}"
                    "/WIN95=${FOREVER95_WIN95_CD_DIR}/WIN95"
            DEPENDS "${FOREVER95_WIN95_CD_DIR}/MANIFEST"
            COMMENT "Making a Windows 95 CD from local/f95/win95cd"
            VERBATIM)
        add_custom_target(setup_windows_cd ALL DEPENDS "${iso}")
        set_property(GLOBAL PROPERTY FOREVER95_WINDOWS_CD_MADE TRUE)
    endif()
    set(${out_variable} "${iso}" PARENT_SCOPE)
endfunction()

# forever95_build_cab(NAME <name> FILES <name in it>=<file>... OUT_VARIABLE <var>)
# makes cabs/<name>.CAB, a cabinet of our own for Setup's tests (ADR-469): one
# folder, stored without compression, holding each file under its name in it.
# tools/cab_image.py writes it only when its bytes change.
function(forever95_build_cab)
    cmake_parse_arguments(CAB "" "NAME;OUT_VARIABLE" "FILES" ${ARGN})

    set(cabinet "${CMAKE_BINARY_DIR}/cabs/${CAB_NAME}.CAB")
    set(inputs "")
    foreach(pair IN LISTS CAB_FILES)
        string(REGEX REPLACE "^[^=]*=" "" file "${pair}")
        list(APPEND inputs "${file}")
    endforeach()
    add_custom_command(
        OUTPUT "${cabinet}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/cabs"
        COMMAND ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV} ${Python3_EXECUTABLE} -I
                "${CMAKE_SOURCE_DIR}/tools/cab_image.py" "${cabinet}" ${CAB_FILES}
        DEPENDS ${inputs} "${CMAKE_SOURCE_DIR}/tools/cab_image.py"
                "${CMAKE_SOURCE_DIR}/tools/disk_image.py" "${CMAKE_SOURCE_DIR}/tools/media_files.py"
        COMMENT "Making the cabinet ${CAB_NAME}"
        VERBATIM)
    add_custom_target(cab_${CAB_NAME} ALL DEPENDS "${cabinet}")
    set(${CAB_OUT_VARIABLE} "${cabinet}" PARENT_SCOPE)
endfunction()

# forever95_build_win95_machine(NAME <name> [BARE] OUT_VARIABLE <var>)
# makes disks/setup/<name>/C.IMG, a Windows 95 machine at the prompt MS-DOS
# mode gives (ADR-459): MS-DOS 7.1 from local/msdos, the reference's
# C:\WINDOWS and C:\Program Files from local/f95/win95machine
# (tools/win95-machine.sh). A test puts the Setup CD's files into its own copy
# of the machine (forever95_add_f95_test's PUT), as a person copies them from
# Windows, which MS-DOS mode reads no CD for, and the machine is made again
# only when Windows' files change. BARE makes it no Windows at all, MS-DOS 7.1
# as Windows' own SYS leaves a disk a person prepared from a boot floppy
# (ADR-463). Microsoft's, so local only, never shared, and in no release
# (ADR-418). The variable is empty when local/ does not have them.
function(forever95_build_win95_machine)
    cmake_parse_arguments(MACHINE "BARE" "NAME;OUT_VARIABLE" "" ${ARGN})

    set(${MACHINE_OUT_VARIABLE} "" PARENT_SCOPE)
    set(windows "${CMAKE_SOURCE_DIR}/local/f95/win95machine")
    if(NOT FOREVER95_CAN_BUILD_MSDOS_DISK OR (NOT MACHINE_BARE AND NOT EXISTS "${windows}/MANIFEST"))
        return()
    endif()
    set(windows_arguments --windows "${windows}" --size 256)
    set(windows_inputs "${windows}/MANIFEST")
    if(MACHINE_BARE)
        set(windows_arguments --bare --size 64)
        set(windows_inputs "")
    endif()
    set(directory "${CMAKE_BINARY_DIR}/disks/setup/${MACHINE_NAME}")
    set(disk "${directory}/C.IMG")
    add_custom_command(
        OUTPUT "${disk}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${directory}"
        COMMAND ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV} ${Python3_EXECUTABLE} -I
                "${CMAKE_SOURCE_DIR}/tools/dos_disk.py" --kind msdos --machine ${windows_arguments}
                --msdos "${FOREVER95_MSDOS_DIR}" --out "${disk}"
        DEPENDS ${windows_inputs} "${FOREVER95_MSDOS_DIR}/MANIFEST"
                "${CMAKE_SOURCE_DIR}/tools/dos_disk.py"
                "${CMAKE_SOURCE_DIR}/tools/media_files.py"
        COMMENT "Making Setup's Windows 95 machine ${MACHINE_NAME}"
        VERBATIM)
    forever95_setup_target(setup_machine_${MACHINE_NAME} "${disk}" "")

    set_property(GLOBAL PROPERTY FOREVER95_IDE_DISK_${MACHINE_NAME} "${disk}")
    set(${MACHINE_OUT_VARIABLE} "${disk}" PARENT_SCOPE)
endfunction()
