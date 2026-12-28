# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Forever95's Setup CD (ADR-454) and the machines Setup's tests install it on
# (ADR-459). On a PC with a DOS, SETUP.EXE, its DOS stage, copies the CD's
# F95 folder onto C: and starts F95. A PC may start from the CD too, and
# Setup's wizard then puts FreeDOS and Forever95 on its hard disk (ADR-603).
# The CD carries Forever95's own files, FreeDOS's packages as FreeDOS
# publishes them, and nothing of Microsoft's; Windows' programs come from a
# Windows source the wizard asks for.
#
# The FreeDOS machine is FreeDOS, as bootstrap fetched it, with its CD
# driver, and nothing of Forever95's: what a person who installed FreeDOS
# has before running Setup from the CD.

# F95SETUP.EXE's pictures, which programs/CMakeLists.txt makes its ICONs of:
# each NAME=ART at 16x16, or NAME=ART32=ART16, with =ART48 after them where
# there is one. APP, the first of them, is the program's own in folder windows:
# the ribbon, whose largest drawing Setup's screen shows. The others are rows'
# on the wizard's pages of parts: a group of FreeDOS's by the name FREEDOS.INI
# gives it (tools/freedos_set.py), and Windows' groups and components by those
# components.c does, which host.f95_components looks for here.
set(setup_art "${CMAKE_SOURCE_DIR}/programs/setup/art")
set(setup_system_art "${CMAKE_SOURCE_DIR}/kernel/gfx/icons")
set(FOREVER95_SETUP_PICTURES
    "APP=${setup_system_art}/winlogo.txt=${setup_system_art}/winlogo16.txt=${setup_art}/ribbon48.txt"
    "DISK=${setup_system_art}/drive16.txt" "FILES=${setup_system_art}/document16.txt"
    "MEMORY=${setup_art}/memory16.txt" "KEYBOARD=${setup_art}/keyboard16.txt"
    "EDITORS=${setup_art}/editors16.txt" "HELP=${setup_art}/help16.txt"
    "GAMES=${setup_art}/games16.txt" "EXTRA=${setup_art}/tools16.txt"
    "SOURCES=${setup_art}/sources16.txt"
    "CALC=${setup_art}/calculator16.txt" "NOTEPAD=${setup_art}/notepad16.txt"
    "PAINT=${setup_art}/paint16.txt" "WORDPAD=${setup_art}/wordpad16.txt"
    "FREECELL=${setup_art}/freecell16.txt" "MINES=${setup_art}/minesweeper16.txt"
    "SOLITAIR=${setup_art}/solitaire16.txt" "SOUND=${setup_art}/sound16.txt"
    "PICTURE=${setup_art}/wallpaper16.txt" "PROMPT=${setup_art}/prompt16.txt"
    "EDITOR=${setup_art}/dos_editor16.txt" "COMMAND=${setup_art}/dos_program16.txt"
    "REGEDIT=${setup_art}/registry16.txt" "TASKLIST=${setup_art}/task_list16.txt"
    "NETWORK=${setup_system_art}/network16.txt"
    "CONTROLS=${setup_art}/controls16.txt" "SHARED=${setup_art}/shared16.txt")

if(FOREVER95_CAN_BUILD_FREEDOS_DISK AND EXISTS "${FOREVER95_FREEDOS_DIR}/UDVD2.SYS" AND
   EXISTS "${FOREVER95_FREEDOS_DIR}/SHSUCDX.COM" AND EXISTS "${FOREVER95_FREEDOS_DIR}/HIMEMX.EXE")
    set(FOREVER95_CAN_BUILD_SETUP_MACHINE TRUE)
else()
    set(FOREVER95_CAN_BUILD_SETUP_MACHINE FALSE)
    message(STATUS "Setup's FreeDOS machine: left out, run tools/bootstrap-tools.sh for "
                   "opt/freedos's CD driver")
endif()

# FreeDOS 1.4's packages (tools/freedos-set.txt), as bootstrap fetched
# them: with them, and GRUB's image for a CD, a Setup CD starts a PC. Without
# them it is the data CD SETUP.EXE is on, and says nothing of FreeDOS.
set(FOREVER95_FREEDOS_LIST "${CMAKE_SOURCE_DIR}/tools/freedos-set.txt")
set(FOREVER95_FREEDOS_NAMES "${CMAKE_SOURCE_DIR}/tools/freedos-names.txt")
set(FOREVER95_FREEDOS_CACHE "${CMAKE_SOURCE_DIR}/opt/.cache-tools")
set(FOREVER95_FREEDOS_PACKAGES "")
# Those the CD carries a part of, which freedos_set.py makes (its LEFT_OUT).
set(FOREVER95_FREEDOS_PARTS "")
set(freedos_missing "")
# The list is read here, so a change of it alone has to bring CMake back here.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${FOREVER95_FREEDOS_LIST}")
file(STRINGS "${FOREVER95_FREEDOS_LIST}" freedos_lines REGEX "^[^#]")
foreach(line IN LISTS freedos_lines)
    string(REPLACE " " ";" fields "${line}")
    list(GET fields 0 package)
    list(GET fields 1 digest)
    set(archive "${FOREVER95_FREEDOS_CACHE}/freedos-${package}-${digest}.zip")
    list(APPEND FOREVER95_FREEDOS_PACKAGES "${package}=${archive}")
    if("part" IN_LIST fields)
        list(APPEND FOREVER95_FREEDOS_PARTS "${package}")
    endif()
    if(NOT EXISTS "${archive}")
        list(APPEND freedos_missing "${package}")
    endif()
endforeach()
if(FOREVER95_GUI AND FOREVER95_GRUB_MKIMAGE AND NOT freedos_missing AND
   EXISTS "${FOREVER95_GRUB_MODULE_DIR}/cdboot.img")
    set(FOREVER95_CAN_BOOT_SETUP_CD TRUE)
else()
    set(FOREVER95_CAN_BOOT_SETUP_CD FALSE)
    if(FOREVER95_GUI)
        message(STATUS "Setup's CD: starts no PC and carries no FreeDOS, run "
                       "tools/bootstrap-tools.sh for FreeDOS 1.4's packages")
    endif()
endif()

# GRUB as a PC's BIOS loads it from a CD, made once a tree: it goes on with
# the CD's own \BOOT\GRUB.CFG.
function(forever95_setup_grub_image out_variable)
    set(directory "${CMAKE_BINARY_DIR}/disks/setup/grub")
    set(image "${directory}/BOOT.IMG")
    get_property(made GLOBAL PROPERTY FOREVER95_SETUP_GRUB_IMAGE_MADE)
    if(NOT made)
        file(CONFIGURE OUTPUT "${directory}/early.cfg" CONTENT "configfile $prefix/GRUB.CFG\n" @ONLY)
        add_custom_command(
            OUTPUT "${image}"
            COMMAND ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV} "${FOREVER95_GRUB_MKIMAGE}"
                    -O i386-pc-eltorito -d "${FOREVER95_GRUB_MODULE_DIR}" -p /BOOT
                    -c "${directory}/early.cfg" -o "${image}"
                    biosdisk iso9660 part_msdos fat normal configfile test multiboot vbe chain boot
            DEPENDS "${directory}/early.cfg"
            COMMENT "Making GRUB's image for the Setup CD"
            VERBATIM)
        add_custom_target(setup_grub_image DEPENDS "${image}")
        set_property(GLOBAL PROPERTY FOREVER95_SETUP_GRUB_IMAGE_MADE TRUE)
    endif()
    set(${out_variable} "${image}" PARENT_SCOPE)
endfunction()

# forever95_setup_boot(DIRECTORY <dir> F95 <ENTRY=PATH>... [WORDS <words>]
#                      [RELEASE] OUT_VARIABLE <var>)
# sets <var> to what the Setup CD starts a PC with, each ENTRY=PATH for
# setup_cd.py's --at: GRUB, its menu, and in \BOOT the modules that are not
# among F95, the files of the CD's F95 folder: the menu names those where they
# are. The SYSTEM.INI there names the wizard as what INIT runs, whatever the
# PC's disk holds. RELEASE has the menu wait and offer Forever95's messages
# (forever95_release_menu).
function(forever95_setup_boot)
    cmake_parse_arguments(BOOT "RELEASE" "DIRECTORY;WORDS;OUT_VARIABLE" "F95" ${ARGN})

    get_property(start_list GLOBAL PROPERTY FOREVER95_SYSTEM_setup_cd_MODULES)
    set(system_ini "${BOOT_DIRECTORY}/SYSTEM.INI")
    forever95_write_if_changed("${system_ini}" "[boot]\r\nsetup=F95SETUP.EXE /CD\r\n")
    forever95_setup_grub_image(image)

    set(modules "")
    foreach(file IN ITEMS "${FOREVER95_INIT_PROGRAM}" ${start_list} "${system_ini}"
            "${FOREVER95_CONSOLE_PROGRAM}" "${FOREVER95_SETUP_PROGRAM}"
            "${FOREVER95_OLE32_LIBRARY}")
        get_filename_component(name "${file}" NAME)
        list(APPEND modules "${name}=${file}")
    endforeach()
    list(APPEND modules "BUILTIN COMDLG32.DLL=${FOREVER95_COMDLG32_LIBRARY}")

    set(at "BOOT\\BOOT.IMG=${image}" "BOOT\\GRUB.CFG=${BOOT_DIRECTORY}/GRUB.CFG")
    set(FOREVER95_MODULE_LINE "")
    foreach(module IN LISTS modules)
        string(REGEX REPLACE "=.*$" "" name "${module}")
        string(REGEX REPLACE "^[^=]*=" "" file "${module}")
        set(place "")
        foreach(pair IN LISTS BOOT_F95)
            string(REGEX REPLACE "^[^=]*=" "" theirs "${pair}")
            if(theirs STREQUAL file)
                string(REGEX REPLACE "=.*$" "" entry "${pair}")
                string(REPLACE "\\" "/" entry "${entry}")
                set(place "/F95/${entry}")
            endif()
        endforeach()
        if(NOT place)
            get_filename_component(short "${file}" NAME)
            string(TOUPPER "${short}" short)
            set(place "/BOOT/${short}")
            list(APPEND at "BOOT\\${short}=${file}")
        endif()
        string(APPEND FOREVER95_MODULE_LINE "    module ${place} ${name}\n")
    endforeach()
    set(FOREVER95_COMMAND_LINE "${BOOT_WORDS}")
    set(FOREVER95_MENU_SECONDS 0)
    set(FOREVER95_MESSAGES_ENTRY "")
    if(BOOT_RELEASE)
        forever95_release_menu("Set up Forever95 on this computer"
                               "/F95/WINDOWS/SYSTEM/F95/KERNEL.ELF ${BOOT_WORDS}")
    endif()
    configure_file("${CMAKE_SOURCE_DIR}/grub/setup.cfg.in" "${BOOT_DIRECTORY}/GRUB.CFG" @ONLY)
    set(${BOOT_OUT_VARIABLE} "${at}" PARENT_SCOPE)
endfunction()

# forever95_setup_target(<target> <output> <kind>) makes <target> for
# <output>: part of the default build when <kind> is empty, and for RELEASE of
# release-setup (cmake/Release.cmake), what a person installs Forever95 from
# and a machine to try it on, which no test needs: made only from main's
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
# START.LST's place on a machine that has one; F95SETUP.EXE, which Forever95's
# first start runs (ADR-455); and every file of forever95_own_files, where they
# take the place of a taken-over Windows' own, but for those
# FOREVER95_SETUP_IF_MISSING names. The CD and DOS know no long names: a file
# that has one goes by its first letters, and NAMES.INI, which F95SETUP.EXE
# reads, says what it is to be called. COMMAND.PIF is the MS-DOS Prompt's, for
# F95SETUP.EXE to put beside Windows 95's COMMAND.COM where it takes that.
set(FOREVER95_SETUP_IF_MISSING
    # Windows 95's has all that ours has, and more.
    "WINDOWS\\SYSTEM\\COMCTL32.DLL" "WINDOWS\\SYSTEM\\OLEDLG.DLL"
    # The desktop's patterns, a person's own among them.
    "WINDOWS\\CONTROL.INI"
    # Windows 95's lists some four hundred DOS programs, ours a few.
    "WINDOWS\\INF\\APPS.INF"
    # Windows 95's belongs to the DOS it starts from; ours is FreeDOS's (ADR-712).
    "WINDOWS\\COMMAND.COM" "WINDOWS\\COMMAND.PIF")
function(forever95_setup_files)
    cmake_parse_arguments(FILES "" "DIRECTORY;WORDS;OUT_VARIABLE" "" ${ARGN})

    get_property(f95 GLOBAL PROPERTY FOREVER95_F95_PROGRAM)
    get_property(two_disks GLOBAL PROPERTY FOREVER95_SYSTEM_installed_two_disks_MODULES)
    list(GET two_disks 0 two_disks_list)
    forever95_prompt_pif(prompt_pif)
    forever95_f95_boot_set(DIRECTORY "${FILES_DIRECTORY}" WORDS "${FILES_WORDS}"
                           OUT_VARIABLE boot_set)

    set(entries "WINDOWS\\F95.COM=${f95}" "WINDOWS\\F95SETUP.EXE=${FOREVER95_SETUP_PROGRAM}")
    foreach(pair IN LISTS boot_set)
        list(APPEND entries "WINDOWS\\SYSTEM\\F95\\${pair}")
    endforeach()
    list(APPEND entries
        "WINDOWS\\SYSTEM\\F95\\BOOT.TXT=${FILES_DIRECTORY}/BOOT.TXT"
        "WINDOWS\\SYSTEM\\F95\\START2.LST=${two_disks_list}"
        "WINDOWS\\SYSTEM\\F95\\NAMES.INI=${FILES_DIRECTORY}/NAMES.INI"
        "WINDOWS\\SYSTEM\\F95\\COMMAND.PIF=${prompt_pif}")
    forever95_own_files(own_files)
    set(names "[LongNames]\r\n")
    foreach(pair IN LISTS own_files)
        string(REGEX MATCH "^[^=]*" path "${pair}")
        string(REGEX REPLACE "^[^=]*=" "" file "${pair}")
        if(path MATCHES "^(.*[\\\\])([^\\\\]* [^\\\\]*)[.]([^.\\\\]*)$")
            set(folder "${CMAKE_MATCH_1}")
            set(long "${CMAKE_MATCH_2}.${CMAKE_MATCH_3}")
            string(REPLACE " " "" short "${CMAKE_MATCH_2}")
            string(SUBSTRING "${short}" 0 8 short)
            string(TOUPPER "${short}.${CMAKE_MATCH_3}" short)
            set(path "${folder}${short}")
            string(APPEND names "${path}=${long}\r\n")
        endif()
        list(APPEND entries "${path}=${file}")
    endforeach()
    forever95_write_if_changed("${FILES_DIRECTORY}/NAMES.INI" "${names}")
    set(${FILES_OUT_VARIABLE} "${entries}" PARENT_SCOPE)
endfunction()

# forever95_setup_packages(DIRECTORY <dir> [PACKAGES <name>...] OUT_VARIABLE <var>)
# sets <var> to \FREEDOS's files on a Setup CD, each ENTRY=PATH: each package's
# zip as it was fetched, but for those the CD carries a part of, and
# FREEDOS.INI and BOOT.BIN, which freedos_set.py makes in <dir> with these. No
# PACKAGES is every one.
function(forever95_setup_packages)
    cmake_parse_arguments(SET "" "DIRECTORY;OUT_VARIABLE" "PACKAGES" ${ARGN})

    set(entries "FREEDOS\\FREEDOS.INI=${SET_DIRECTORY}/FREEDOS.INI"
                "FREEDOS\\BOOT.BIN=${SET_DIRECTORY}/BOOT.BIN")
    set(arguments "")
    set(archives "")
    set(parts "")
    foreach(pair IN LISTS FOREVER95_FREEDOS_PACKAGES)
        string(REGEX REPLACE "=.*$" "" package "${pair}")
        string(REGEX REPLACE "^[^=]*=" "" archive "${pair}")
        # The boot code comes from kernel's and fdisk's, on the CD or not.
        list(APPEND archives "${archive}")
        if(SET_PACKAGES AND NOT package IN_LIST SET_PACKAGES)
            continue()
        endif()
        list(APPEND arguments --package "${package}")
        string(TOUPPER "${package}" name)
        if(package IN_LIST FOREVER95_FREEDOS_PARTS)
            set(archive "${SET_DIRECTORY}/${name}.ZIP")
            list(APPEND parts "${archive}")
        endif()
        list(APPEND entries "FREEDOS\\${name}.ZIP=${archive}")
    endforeach()
    add_custom_command(
        OUTPUT "${SET_DIRECTORY}/FREEDOS.INI" "${SET_DIRECTORY}/BOOT.BIN" ${parts}
        COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/freedos_set.py"
                --list "${FOREVER95_FREEDOS_LIST}" --names "${FOREVER95_FREEDOS_NAMES}"
                --cache "${FOREVER95_FREEDOS_CACHE}"
                --out "${SET_DIRECTORY}" ${arguments}
        DEPENDS "${CMAKE_SOURCE_DIR}/tools/freedos_set.py" "${FOREVER95_FREEDOS_LIST}"
                "${FOREVER95_FREEDOS_NAMES}" ${archives}
        COMMENT "Listing the FreeDOS packages of a Setup CD"
        VERBATIM)
    set(${SET_OUT_VARIABLE} "${entries}" PARENT_SCOPE)
endfunction()

# forever95_build_setup_cd(NAME <name> FIRST_START <command> [WORDS <words>]
#                          [EXTRA "ENTRY=PATH"...] [BOOT] [PACKAGES <name>...]
#                          [TREE] [RELEASE <file>] OUT_VARIABLE <var>)
# makes disks/setup/<name>/F95SETUP.ISO: SETUP.EXE, INSTALL.TXT (how a person
# installs Forever95, on a PC with DOS or with none yet; ADR-463), Forever95's
# own files, and SETUP.INI, whose FirstStart= is what INIT starts at Forever95's first
# start. A test's CD gives WORDS for the kernel (exit=qemu) and its EXTRA
# files, a watcher and what it checks. FOREVER95_SETUP_CD_<name> names it.
# With BOOT a PC starts from it too, and it carries FreeDOS's packages in
# \FREEDOS, those PACKAGES names or all of them, with the list and the boot
# code tools/freedos_set.py makes of them; where they were not fetched it is
# the data CD alone.
# With TREE its files are in disks/setup/<name>/TREE too, which
# FOREVER95_SETUP_TREE_<name> names: what a Windows 95 machine carries as a
# person copies the CD onto C:. RELEASE makes it release/<file>, part of
# release-setup instead of the default build, with Forever95's licence in
# \LICENSE.TXT and those of the parts that others made in \NOTICES.TXT
# (cmake/Release.cmake).
# setup_cd.py writes neither the CD nor the folder's files where they already
# hold the same bytes.
function(forever95_build_setup_cd)
    cmake_parse_arguments(CD "TREE;BOOT" "NAME;FIRST_START;WORDS;RELEASE;OUT_VARIABLE"
                          "EXTRA;PACKAGES" ${ARGN})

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
    foreach(entry IN LISTS FOREVER95_SETUP_IF_MISSING)
        list(APPEND file_arguments --if-missing "${entry}")
    endforeach()
    set(boot_targets "")
    if(CD_BOOT AND FOREVER95_CAN_BOOT_SETUP_CD)
        forever95_setup_boot(DIRECTORY "${directory}/boot" F95 ${entries} WORDS "${CD_WORDS}"
                             ${kind} OUT_VARIABLE at)
        forever95_setup_packages(DIRECTORY "${directory}/freedos" PACKAGES ${CD_PACKAGES}
                                 OUT_VARIABLE packages)
        foreach(entry IN LISTS at packages)
            string(REGEX REPLACE "^[^=]*=" "" file "${entry}")
            list(APPEND file_arguments --at "${entry}")
            list(APPEND files "${file}")
        endforeach()
        list(APPEND file_arguments --boot "BOOT\\BOOT.IMG")
        set(boot_targets setup_grub_image)
    endif()
    if(CD_RELEASE)
        list(APPEND file_arguments --at "LICENSE.TXT=${FOREVER95_LICENSE_ON_CD}"
                                   --at "NOTICES.TXT=${FOREVER95_NOTICES_ON_CD}")
        list(APPEND files "${FOREVER95_LICENSE_ON_CD}" "${FOREVER95_NOTICES_ON_CD}")
    endif()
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
    add_dependencies(setup_cd_${CD_NAME} setup_dos_program f95_program f95_kernel ${boot_targets})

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
