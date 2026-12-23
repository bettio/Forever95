# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# The DOS test programs are built from source at build time by the Open
# Watcom that builds the 16-bit Windows ones (cmake/NeFixtures.cmake finds
# it), and are left out with them when it is missing. They are C and Watcom
# assembly over a kit of our own in tests/dos/kit, with no C runtime: the
# kit's startup is the entry, and its lines are what the tests hold.

# forever95_build_dos_fixture builds one DOS program from sources in
# tests/dos through tools/make_dos_fixture.py, which holds every flag. The
# tool's arguments are written to a file of their own, so that
# tools.dos_fixtures (tests/CMakeLists.txt, beside tools.ne_fixtures) builds
# the program again exactly as the build did and compares the bytes.
#
# The program is NAME.EXE in the tree's dos directory, an MZ program with the
# kit's MZ startup; with COM it is NAME.COM, a .COM image with the kit's .COM
# startup.
function(forever95_build_dos_fixture)
    cmake_parse_arguments(DOS "COM" "NAME;OUT_VARIABLE" "SOURCES" ${ARGN})

    set(kit "${CMAKE_SOURCE_DIR}/tests/dos/kit")
    set(directory "${CMAKE_BINARY_DIR}/dos")
    if(DOS_COM)
        set(output "${directory}/${DOS_NAME}.COM")
        set(sources "${kit}/startc.asm")
    else()
        set(output "${directory}/${DOS_NAME}.EXE")
        set(sources "${kit}/start.asm")
    endif()
    list(APPEND sources "${kit}/ints.asm" "${kit}/kit.c")
    foreach(source IN LISTS DOS_SOURCES)
        list(APPEND sources "${CMAKE_SOURCE_DIR}/tests/dos/${source}")
    endforeach()
    set(arguments_file "${directory}/${DOS_NAME}.args")

    set(arguments build --watcom "${FOREVER95_WATCOM_DIR}" --name "${DOS_NAME}" --include "${kit}")
    if(DOS_COM)
        list(APPEND arguments --com)
    endif()
    list(APPEND arguments ${sources})
    string(REPLACE ";" "\n" arguments_text "${arguments}")
    # Written only when it changes, so a configure alone rebuilds nothing.
    file(CONFIGURE OUTPUT "${arguments_file}" CONTENT "${arguments_text}\n" @ONLY)

    add_custom_command(
        OUTPUT "${output}"
        COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/make_dos_fixture.py"
                "@${arguments_file}" --out "${output}" --objdir "${directory}/${DOS_NAME}.obj"
        DEPENDS ${sources} "${kit}/kit.h" "${kit}/pm.h"
                "${CMAKE_SOURCE_DIR}/tools/make_dos_fixture.py" "${arguments_file}"
        COMMENT "Building the DOS program ${DOS_NAME}"
        VERBATIM)
    add_custom_target(dos_fixture_${DOS_NAME} ALL DEPENDS "${output}")
    set_property(GLOBAL APPEND PROPERTY FOREVER95_DOS_FIXTURE_PAIRS "${arguments_file}" "${output}")

    set(${DOS_OUT_VARIABLE} "${output}" PARENT_SCOPE)
endfunction()

# forever95_build_pif writes one program information file for the DOS tests
# through tools/make_pif.py, which knows the format. NAME is its path under
# the tree's dos/pif, without the extension: a program's PIFs for several
# places differ by their directories there. ARGS are the tool's own.
function(forever95_build_pif)
    cmake_parse_arguments(PIF "" "NAME;OUT_VARIABLE" "ARGS" ${ARGN})

    set(output "${CMAKE_BINARY_DIR}/dos/pif/${PIF_NAME}.PIF")
    get_filename_component(directory "${output}" DIRECTORY)
    add_custom_command(
        OUTPUT "${output}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${directory}"
        COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/make_pif.py" --out "${output}"
                ${PIF_ARGS}
        DEPENDS "${CMAKE_SOURCE_DIR}/tools/make_pif.py"
        COMMENT "Writing the program information file ${PIF_NAME}"
        VERBATIM)

    set(${PIF_OUT_VARIABLE} "${output}" PARENT_SCOPE)
endfunction()

# forever95_prompt_pif(<var>) makes the MS-DOS Prompt's program information file,
# C:\WINDOWS\COMMAND.PIF, as Windows 95 writes one at COMMAND.COM's first run:
# its title, and a window that closes at EXIT. Made once, for every disk that
# has COMMAND.COM and for Setup's CD.
function(forever95_prompt_pif out_variable)
    get_property(pif GLOBAL PROPERTY FOREVER95_PROMPT_PIF)
    if(NOT pif)
        forever95_build_pif(NAME prompt/COMMAND OUT_VARIABLE pif
            ARGS --title "MS-DOS Prompt" --program "C:\\WINDOWS\\COMMAND.COM" --close-on-exit)
        set_property(GLOBAL PROPERTY FOREVER95_PROMPT_PIF "${pif}")
    endif()
    set(${out_variable} "${pif}" PARENT_SCOPE)
endfunction()
