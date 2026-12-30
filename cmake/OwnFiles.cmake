# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Forever95's own files, where a system has them on its C: (ADR-604): the
# ring-3 DLLs, the hosts of DOS and 16-bit programs, the Control Panel, the
# programs for the network, and the system sounds. Every disk and CD that
# Forever95 runs from or is installed from takes them from this one list, so
# that none lacks what another has.

# forever95_glass_sounds(<sounds> <folder>) makes our Glass sound scheme
# (ADR-393), the seven files of tools/make_sounds.py, in <folder>, and sets
# <sounds> to them, each PATH=FILE: where the registry's defaults name it on
# C:, and the file the build makes.
function(forever95_glass_sounds sounds_variable folder_variable)
    set(folder "${CMAKE_CURRENT_BINARY_DIR}/sounds/glass")
    set(sounds "")
    set(files "")
    foreach(sound IN ITEMS "START=Start" "DEFAULT=Default" "ASTERISK=Asterisk"
            "EXCLAMATION=Exclamation" "CRITICAL=Critical Stop" "QUESTION=Question" "EXIT=Exit")
        string(REGEX MATCH "^[^=]*" event "${sound}")
        string(REGEX REPLACE "^[^=]*=" "" name "${sound}")
        list(APPEND files "${folder}/GLASS_${event}.WAV")
        list(APPEND sounds "WINDOWS\\MEDIA\\Glass ${name}.wav=${folder}/GLASS_${event}.WAV")
    endforeach()
    get_property(made GLOBAL PROPERTY FOREVER95_GLASS_SOUNDS_MADE)
    if(NOT made)
        add_custom_command(
            OUTPUT ${files}
            COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_SOURCE_DIR}/tools/make_sounds.py" "${folder}"
            DEPENDS "${CMAKE_SOURCE_DIR}/tools/make_sounds.py"
            COMMENT "Making the Glass sound scheme"
            VERBATIM)
        set_property(GLOBAL PROPERTY FOREVER95_GLASS_SOUNDS_MADE TRUE)
    endif()
    set(${sounds_variable} "${sounds}" PARENT_SCOPE)
    set(${folder_variable} "${folder}" PARENT_SCOPE)
endfunction()

# forever95_freecom(<program> <package>) sets <program> to FreeDOS's command
# interpreter, FreeCOM, taken out of its package, and <package> to that
# package (ADR-712). It has the sources, so it goes on each CD that is meant
# to be shared, as FREECOM.ZIP. Both are empty where bootstrap has
# not fetched FreeDOS 1.4: then no batch file runs without Windows 95's
# COMMAND.COM.
function(forever95_freecom program_variable package_variable)
    set(program "")
    set(package "")
    list(FILTER FOREVER95_FREEDOS_PACKAGES INCLUDE REGEX "^freecom=")
    string(REGEX REPLACE "^freecom=" "" archive "${FOREVER95_FREEDOS_PACKAGES}")
    if(EXISTS "${archive}")
        set(folder "${CMAKE_BINARY_DIR}/freedos")
        set(program "${folder}/COMMAND.COM")
        set(package "${folder}/FREECOM.ZIP")
        get_property(made GLOBAL PROPERTY FOREVER95_FREECOM_MADE)
        if(NOT made)
            file(MAKE_DIRECTORY "${folder}")
            add_custom_command(
                OUTPUT "${program}" "${package}"
                COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/freedos_set.py"
                        --list "${FOREVER95_FREEDOS_LIST}" --cache "${FOREVER95_FREEDOS_CACHE}"
                        --take freecom BIN/COMMAND.COM "${program}"
                COMMAND ${CMAKE_COMMAND} -E copy "${archive}" "${package}"
                DEPENDS "${archive}" "${FOREVER95_FREEDOS_LIST}"
                        "${CMAKE_SOURCE_DIR}/tools/freedos_set.py"
                COMMENT "Taking FreeDOS's COMMAND.COM out of its package"
                VERBATIM)
            set_property(GLOBAL PROPERTY FOREVER95_FREECOM_MADE TRUE)
        endif()
    endif()
    set(${program_variable} "${program}" PARENT_SCOPE)
    set(${package_variable} "${package}" PARENT_SCOPE)
endfunction()

# forever95_own_files(<files>) sets <files> to Forever95's own files, each
# PATH=FILE, PATH its place on C: without the drive. Four of our programs are
# not among them: INIT.EXE, SHELL.EXE and CONSOLE.EXE, which a boot carries as
# its modules, and F95SETUP.EXE, which is Setup's. CMake stops here for any
# other that programs/ makes and this list does not name: no disk would have
# it. A tree that tries an engine has another DOSHOST.EXE and W16HOST.EXE on its
# disks than those programs/ makes.
function(forever95_own_files files_variable)
    set(system "WINDOWS\\SYSTEM")
    forever95_glass_sounds(sounds folder)
    set(files
        "WINDOWS\\ANSWER.EXE=${FOREVER95_ANSWER_PROGRAM}"
        "WINDOWS\\CONTROL.EXE=${FOREVER95_CONTROL_PROGRAM}"
        "WINDOWS\\CONTROL.INI=${CMAKE_SOURCE_DIR}/programs/desk/control.ini"
        "WINDOWS\\FETCH.EXE=${FOREVER95_FETCH_PROGRAM}"
        "WINDOWS\\INF\\APPS.INF=${CMAKE_SOURCE_DIR}/programs/vmhost/APPS.INF"
        "WINDOWS\\NETWORKS=${CMAKE_SOURCE_DIR}/programs/wsock32/NETWORKS"
        "WINDOWS\\PING.EXE=${FOREVER95_PING_PROGRAM}"
        "WINDOWS\\PROTOCOL=${CMAKE_SOURCE_DIR}/programs/wsock32/PROTOCOL"
        "WINDOWS\\SERVICES=${CMAKE_SOURCE_DIR}/programs/wsock32/SERVICES"
        "WINDOWS\\WINIPCFG.EXE=${FOREVER95_WINIPCFG_PROGRAM}"
        "${system}\\COMCTL32.DLL=${FOREVER95_COMCTL32_LIBRARY}"
        "${system}\\COMDLG32.DLL=${FOREVER95_COMDLG32_LIBRARY}"
        "${system}\\DDRAW.DLL=${FOREVER95_DDRAW_LIBRARY}"
        "${system}\\DESK.CPL=${FOREVER95_DESK_APPLET}"
        "${system}\\DINPUT.DLL=${FOREVER95_DINPUT_LIBRARY}"
        "${system}\\DOSHOST.EXE=${FOREVER95_DOSHOST_PROGRAM}"
        "${system}\\DOSVIEW.EXE=${FOREVER95_DOSVIEW_PROGRAM}"
        "${system}\\DPLAYX.DLL=${FOREVER95_DPLAYX_LIBRARY}"
        "${system}\\DSOUND.DLL=${FOREVER95_DSOUND_LIBRARY}"
        "${system}\\ICMP.DLL=${FOREVER95_ICMP_LIBRARY}"
        "${system}\\IMM32.DLL=${FOREVER95_IMM32_LIBRARY}"
        "${system}\\MMTASK.EXE=${FOREVER95_MMTASK_PROGRAM}"
        "${system}\\MSVFW32.DLL=${FOREVER95_MSVFW32_LIBRARY}"
        "${system}\\NETCPL.CPL=${FOREVER95_NETCPL_APPLET}"
        "${system}\\OLE32.DLL=${FOREVER95_OLE32_LIBRARY}"
        "${system}\\OLEAUT32.DLL=${FOREVER95_OLEAUT32_LIBRARY}"
        "${system}\\OLEDLG.DLL=${FOREVER95_OLEDLG_LIBRARY}"
        "${system}\\VERSION.DLL=${FOREVER95_VERSION_LIBRARY}"
        "${system}\\W16HOST.EXE=${FOREVER95_W16HOST_PROGRAM}"
        "${system}\\WINMM.DLL=${FOREVER95_WINMM_LIBRARY}"
        "${system}\\WINSPOOL.DRV=${FOREVER95_WINSPOOL_LIBRARY}"
        "${system}\\WSOCK32.DLL=${FOREVER95_WSOCK32_LIBRARY}"
        ${sounds})
    # For batch files and the MS-DOS Prompt, where Windows 95's is not there.
    forever95_freecom(command_com package)
    if(command_com)
        forever95_prompt_pif(prompt_pif)
        list(APPEND files "WINDOWS\\COMMAND.COM=${command_com}"
                          "WINDOWS\\COMMAND.PIF=${prompt_pif}")
    endif()

    set(named "${FOREVER95_INIT_PROGRAM}" "${FOREVER95_SHELL_PROGRAM}"
              "${FOREVER95_CONSOLE_PROGRAM}" "${FOREVER95_SETUP_PROGRAM}"
              "${FOREVER95_NATIVE_DOSHOST}" "${FOREVER95_NATIVE_W16HOST}"
              "${FOREVER95_NATIVE_DDRAW}")
    foreach(pair IN LISTS files)
        string(REGEX REPLACE "^[^=]*=" "" file "${pair}")
        list(APPEND named "${file}")
    endforeach()
    get_property(made GLOBAL PROPERTY FOREVER95_OWN_PROGRAMS)
    foreach(program IN LISTS made)
        if(NOT program IN_LIST named)
            get_filename_component(name "${program}" NAME)
            message(FATAL_ERROR "${name} would be on no disk: name it in forever95_own_files "
                                "(cmake/OwnFiles.cmake)")
        endif()
    endforeach()
    set(${files_variable} "${files}" PARENT_SCOPE)
endfunction()

# forever95_manifest_files(<entries> <inputs> <PATH=FILE>...) adds a line for
# each to the disk manifest's text in <entries> (tools/disk_image.py), and its
# file to the list <inputs>. Their folders are the manifest's to name.
function(forever95_manifest_files entries_variable inputs_variable)
    set(entries "${${entries_variable}}")
    set(inputs "${${inputs_variable}}")
    foreach(pair IN LISTS ARGN)
        string(REGEX MATCH "^[^=]*" path "${pair}")
        string(REGEX REPLACE "^[^=]*=" "" file "${pair}")
        string(APPEND entries "file \"${path}\" ${file}\n")
        list(APPEND inputs "${file}")
    endforeach()
    set(${entries_variable} "${entries}" PARENT_SCOPE)
    set(${inputs_variable} "${inputs}" PARENT_SCOPE)
endfunction()
