# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# forever95_build_program links one of our own Win32 programs from programs/,
# the way the boot image carries them beside the programs it runs: an
# executable with no C runtime, importing only from the system DLLs, each
# .def in IMPORTS naming what it takes from one of them. CONSOLE makes it a
# console program entered at mainCRTStartup; without it, it is a windowed
# one entered at WinMainCRTStartup. It is built with the same
# compiler and flags as the test fixtures, held to the same shape by
# make_pe_fixture.py, and audited for post-386 instructions with them.
#
# NAME is the file name a boot module and a program find it by, such as
# CONSOLE.EXE; DIRECTORY is its folder under programs/; RESOURCES a resource
# script, there or made by the build, and RESOURCE_INPUTS the files it
# names; HEADERS headers from elsewhere, some made by the build, which the
# sources include by name, or by a path below one of INCLUDES.
#
# LIBRARY makes it a DLL instead: EXPORTS is its .def of exports, with their
# ordinals, IMAGE_BASE where it asks to be loaded, ENTRY its DllMain's
# symbol; it keeps its relocations, as a DLL must, and is checked as one.
#
# A test can link one of them again with something in it changed (ADR-955):
# OUT_OBJECTS names the variable for a program's object files; OBJECTS are such
# files, linked beside what SOURCES makes; LINK_OPTIONS go to the linker. PLACE
# is then a folder of its own in the build, for the program and all it is made
# of, and LATER_PROCESSOR says why it need not run on a 386: the audit leaves
# it out.
function(forever95_build_program)
    cmake_parse_arguments(PROGRAM "CONSOLE;LIBRARY"
        "NAME;DIRECTORY;RESOURCES;OUT_VARIABLE;EXPORTS;IMAGE_BASE;ENTRY;OUT_OBJECTS;PLACE;LATER_PROCESSOR"
        "SOURCES;IMPORTS;INCLUDES;HEADERS;RESOURCE_INPUTS;OBJECTS;LINK_OPTIONS" ${ARGN})

    set(source_dir "${CMAKE_SOURCE_DIR}/programs/${PROGRAM_DIRECTORY}")
    set(build_dir "${CMAKE_BINARY_DIR}/programs/${PROGRAM_DIRECTORY}")
    set(program_file "${CMAKE_BINARY_DIR}/programs/${PROGRAM_NAME}")
    set(target_name "${PROGRAM_NAME}")
    if(PROGRAM_PLACE)
        set(build_dir "${PROGRAM_PLACE}")
        set(program_file "${PROGRAM_PLACE}/${PROGRAM_NAME}")
        get_filename_component(place_name "${PROGRAM_PLACE}" NAME)
        set(target_name "${place_name}/${PROGRAM_NAME}")
    endif()

    if(PROGRAM_LIBRARY)
        set(subsystem windows:4.0)
        set(entry "${PROGRAM_ENTRY}")
        set(verify_kind --library --image-base "${PROGRAM_IMAGE_BASE}"
            --exports-path "${source_dir}/${PROGRAM_EXPORTS}")
        set(link_shape --dll --kill-at --image-base "${PROGRAM_IMAGE_BASE}"
            --enable-reloc-section --disable-dynamicbase)
        set(link_exports "${source_dir}/${PROGRAM_EXPORTS}")
    elseif(PROGRAM_CONSOLE)
        set(subsystem console:4.0)
        set(entry mainCRTStartup)
        set(verify_kind "")
        set(link_shape --image-base 0x400000 --disable-reloc-section)
        set(link_exports "")
    else()
        set(subsystem windows:4.0)
        set(entry WinMainCRTStartup)
        set(verify_kind --gui)
        set(link_shape --image-base 0x400000 --disable-reloc-section)
        set(link_exports "")
    endif()

    # Linked beside its place, with no time stamp, and put there once checked,
    # if its bytes are new: a link that changes nothing leaves the disks and
    # CDs the program is on as they are.
    set(linked_file "${build_dir}/linked/${PROGRAM_NAME}")
    file(MAKE_DIRECTORY "${build_dir}/linked")

    # The sources are compiled with no dependency file, so every header they
    # could include is an input, or a changed declaration would leave a stale
    # object linked.
    file(GLOB program_headers CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/programs/include/*.h"
         "${source_dir}/*.h")
    list(APPEND program_headers ${PROGRAM_HEADERS})
    set(made_includes "")
    foreach(directory IN LISTS PROGRAM_INCLUDES)
        list(APPEND made_includes -I "${directory}")
    endforeach()
    foreach(header IN LISTS PROGRAM_HEADERS)
        get_filename_component(header_dir "${header}" DIRECTORY)
        list(APPEND made_includes -I "${header_dir}")
    endforeach()

    # -O2, as the kernel and the components are built and with the same two
    # guards (ADR-255): what is released is what the tests ran (ADR-418).
    set(objects "")
    foreach(source IN LISTS PROGRAM_SOURCES)
        get_filename_component(stem "${source}" NAME_WE)
        set(object "${build_dir}/${stem}.o")
        add_custom_command(
            OUTPUT "${object}"
            COMMAND "${FOREVER95_FIXTURE_CLANG}" --target=i386-pc-windows-gnu -ffreestanding
                    -march=i386 -fno-stack-protector -O2 -fno-strict-aliasing
                    -fno-delete-null-pointer-checks
                    -I "${CMAKE_SOURCE_DIR}/programs/include" -I "${source_dir}"
                    ${made_includes} -c "${source_dir}/${source}" -o "${object}"
            DEPENDS "${source_dir}/${source}" ${program_headers}
            COMMENT "Compiling ${PROGRAM_NAME}: ${source}"
            VERBATIM)
        list(APPEND objects "${object}")
    endforeach()
    if(PROGRAM_OUT_OBJECTS)
        set(${PROGRAM_OUT_OBJECTS} "${objects}" PARENT_SCOPE)
    endif()
    list(APPEND objects ${PROGRAM_OBJECTS})

    set(import_libraries "")
    set(verify_imports "")
    foreach(definition IN LISTS PROGRAM_IMPORTS)
        get_filename_component(def_stem "${definition}" NAME_WE)
        set(import_library "${build_dir}/lib${def_stem}.a")
        add_custom_command(
            OUTPUT "${import_library}"
            COMMAND "${FOREVER95_FIXTURE_DLLTOOL}" -m i386 -k
                    -d "${source_dir}/${definition}" -l "${import_library}"
            DEPENDS "${source_dir}/${definition}"
            COMMENT "Building ${PROGRAM_NAME}'s ${def_stem} import library"
            VERBATIM)
        list(APPEND import_libraries "${import_library}")
        list(APPEND verify_imports --def "${definition}" --def-path "${source_dir}/${definition}")
    endforeach()

    set(resource_inputs "")
    if(DEFINED PROGRAM_RESOURCES)
        set(script "${PROGRAM_RESOURCES}")
        if(NOT IS_ABSOLUTE "${script}")
            set(script "${source_dir}/${script}")
        endif()
        get_filename_component(resource_stem "${source_dir}" NAME)
        set(resource_file "${build_dir}/${resource_stem}.res")
        set(resource_object "${build_dir}/${resource_stem}.res.obj")
        add_custom_command(
            OUTPUT "${resource_object}"
            COMMAND "${FOREVER95_FIXTURE_RC}" /fo "${resource_file}" "${script}"
            COMMAND "${FOREVER95_FIXTURE_CVTRES}" /machine:x86 "/out:${resource_object}"
                    "${resource_file}"
            DEPENDS "${script}" ${PROGRAM_RESOURCE_INPUTS}
            COMMENT "Compiling ${PROGRAM_NAME}'s resources"
            VERBATIM)
        set(resource_inputs "${resource_object}")
    endif()

    set(report_sources "")
    foreach(source IN LISTS PROGRAM_SOURCES)
        list(APPEND report_sources --source "${source}")
    endforeach()
    add_custom_command(
        OUTPUT "${program_file}"
        COMMAND "${FOREVER95_FIXTURE_LD}" -m i386pe --no-insert-timestamp
                --subsystem ${subsystem} -e ${entry} ${link_shape} ${PROGRAM_LINK_OPTIONS}
                ${objects} ${link_exports} ${resource_inputs} ${import_libraries}
                -o "${linked_file}"
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/make_pe_fixture.py"
                verify "${linked_file}" --place "${program_file}" --profile minimal ${verify_kind}
                --report "${program_file}.txt" --entry ${entry} ${report_sources}
                ${verify_imports}
        DEPENDS ${objects} ${link_exports} ${resource_inputs} ${import_libraries}
                "${CMAKE_SOURCE_DIR}/tools/make_pe_fixture.py"
        COMMENT "Linking and checking ${PROGRAM_NAME}"
        VERBATIM)

    string(MAKE_C_IDENTIFIER "${target_name}" target_stem)
    add_custom_target(program_${target_stem} ALL DEPENDS "${program_file}")

    if(NOT PROGRAM_LATER_PROCESSOR)
        set_property(GLOBAL APPEND PROPERTY FOREVER95_AUDIT_PE_FILES "${program_file}")
    endif()
    # Those of programs/, not a test's, are for a system's disk (forever95_own_files).
    if(CMAKE_CURRENT_SOURCE_DIR STREQUAL "${CMAKE_SOURCE_DIR}/programs")
        set_property(GLOBAL APPEND PROPERTY FOREVER95_OWN_PROGRAMS "${program_file}")
    endif()

    set(${PROGRAM_OUT_VARIABLE} "${program_file}" PARENT_SCOPE)
endfunction()
