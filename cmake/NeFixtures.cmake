# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# The 16-bit Windows test programs are built from source at build time by Open
# Watcom, which tools/bootstrap-tools.sh unpacks into opt/watcom from a
# snapshot pinned by its digest. It builds the DOS ones too, and nothing else:
# the kernel, the VM hosts and the DLLs come from the cross compiler and
# clang. Without it the programs and the tests that run them are left out, as
# the PE fixtures are without clang.

set(FOREVER95_WATCOM_DIR "${CMAKE_SOURCE_DIR}/opt/watcom"
    CACHE PATH "Open Watcom 2.0, which builds the 16-bit Windows test programs")

set(FOREVER95_CAN_BUILD_NE_FIXTURES FALSE)
if(EXISTS "${FOREVER95_WATCOM_DIR}/binl64/wcc" AND EXISTS "${FOREVER95_WATCOM_DIR}/binl64/wasm"
   AND EXISTS "${FOREVER95_WATCOM_DIR}/binl64/wlink" AND EXISTS "${FOREVER95_WATCOM_DIR}/binl64/wrc")
    set(FOREVER95_CAN_BUILD_NE_FIXTURES TRUE)
endif()

# forever95_build_ne_fixture builds one 16-bit Windows program from C and
# Watcom assembly sources in tests/w16, and at most one resource script whose
# resources are bound into it, with the kit's startup, its DOS call
# and its lines (tests/w16/kit), through tools/make_ne_fixture.py, which holds
# every flag. The tool's arguments are written to a file of their own, so
# that tools.ne_fixtures (tests/CMakeLists.txt's last lines) builds the program
# again exactly as the build did and compares the bytes.
#
# The program is NAME.EXE in the tree's w16 directory, its module name and
# description NAME. STACK and HEAP are DGROUP's, in bytes. A LIBRARY is
# NAME.DLL, entered at the kit's LibEntry; IMPORTS are pairs of an entry and
# the test library it comes from. A NO_DATA library has no DGROUP and brings its
# own entry, and EXPORTS are its routines. MODULE gives a library's module a name
# of its own, MARKED says for which Windows a module is, 3.10 or 4.0 (3.10
# without it), and CUT takes bytes off a file's end. DEPENDS are the files a
# resource script reads (icons, bitmaps), so a changed one builds the module again.
function(forever95_build_ne_fixture)
    cmake_parse_arguments(NE "LIBRARY;NO_DATA" "NAME;MODULE;MARKED;OUT_VARIABLE;STACK;HEAP;CUT"
                          "SOURCES;IMPORTS;EXPORTS;DEPENDS" ${ARGN})

    set(kit "${CMAKE_SOURCE_DIR}/tests/w16/kit")
    set(directory "${CMAKE_BINARY_DIR}/w16")
    if(NE_LIBRARY)
        set(output "${directory}/${NE_NAME}.DLL")
    else()
        set(output "${directory}/${NE_NAME}.EXE")
    endif()
    set(arguments_file "${directory}/${NE_NAME}.args")

    if(NE_NO_DATA)
        set(sources "")
    elseif(NE_LIBRARY)
        set(sources "${kit}/libentry.asm")
    else()
        set(sources "${kit}/start.asm" "${kit}/dos.asm" "${kit}/out.c")
    endif()
    foreach(source IN LISTS NE_SOURCES)
        list(APPEND sources "${CMAKE_SOURCE_DIR}/tests/w16/${source}")
    endforeach()

    set(arguments build --watcom "${FOREVER95_WATCOM_DIR}" --name "${NE_NAME}" --include "${kit}")
    if(NE_MODULE)
        list(APPEND arguments --module "${NE_MODULE}")
    endif()
    if(NE_MARKED)
        list(APPEND arguments --marked "${NE_MARKED}")
    endif()
    if(NE_CUT)
        list(APPEND arguments --cut "${NE_CUT}")
    endif()
    if(NE_STACK)
        list(APPEND arguments --stack "${NE_STACK}")
    endif()
    if(NE_HEAP)
        list(APPEND arguments --heap "${NE_HEAP}")
    endif()
    if(NE_LIBRARY)
        list(APPEND arguments --library)
    endif()
    if(NE_NO_DATA)
        list(APPEND arguments --no-data)
    endif()
    foreach(entry IN LISTS NE_EXPORTS)
        list(APPEND arguments --export "${entry}")
    endforeach()
    # IMPORTS are pairs: an entry, and the test library it is imported from.
    while(NE_IMPORTS)
        list(POP_FRONT NE_IMPORTS entry module)
        list(APPEND arguments --import "${entry}" "${module}")
    endwhile()
    list(APPEND arguments ${sources})
    string(REPLACE ";" "\n" arguments_text "${arguments}")
    # Written only when it changes, so a configure alone rebuilds nothing.
    file(CONFIGURE OUTPUT "${arguments_file}" CONTENT "${arguments_text}\n" @ONLY)

    add_custom_command(
        OUTPUT "${output}"
        COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/make_ne_fixture.py"
                "@${arguments_file}" --out "${output}" --objdir "${directory}/${NE_NAME}.obj"
        DEPENDS ${sources} ${NE_DEPENDS} "${kit}/kit.h" "${CMAKE_SOURCE_DIR}/tools/make_ne_fixture.py"
                "${CMAKE_SOURCE_DIR}/tools/icon_gen.py"
                "${arguments_file}"
        COMMENT "Building the 16-bit module ${NE_NAME}"
        VERBATIM)
    add_custom_target(ne_fixture_${NE_NAME} ALL DEPENDS "${output}")
    set_property(GLOBAL APPEND PROPERTY FOREVER95_NE_FIXTURE_PAIRS "${arguments_file}" "${output}")

    set(${NE_OUT_VARIABLE} "${output}" PARENT_SCOPE)
endfunction()
