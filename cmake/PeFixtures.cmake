# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# The PE test fixtures are linked from source at build time rather than
# committed as binaries, and the malformed ones are mutations of that same
# binary. A rejection test is only worth anything if the image it is given
# differs from a working one in exactly the way the test names.

# Only version suffixed llvm binaries exist on some distributions, so the
# unsuffixed names are searched last rather than first.
find_program(FOREVER95_FIXTURE_CLANG NAMES clang-21 clang-20 clang-19 clang)
find_program(FOREVER95_FIXTURE_DLLTOOL
    NAMES llvm-dlltool-21 llvm-dlltool-20 llvm-dlltool-19 llvm-dlltool)
find_program(FOREVER95_FIXTURE_LD NAMES ld.bfd ld)
find_program(FOREVER95_FIXTURE_RC NAMES llvm-rc-21 llvm-rc-20 llvm-rc-19 llvm-rc)
find_program(FOREVER95_FIXTURE_CVTRES NAMES llvm-cvtres-21 llvm-cvtres-20 llvm-cvtres-19 llvm-cvtres)

# The cross binutils read ELF only, so the i386 audit (ADR-050) disassembles
# the fixtures with llvm's objdump instead.
find_program(FOREVER95_FIXTURE_OBJDUMP
    NAMES llvm-objdump-21 llvm-objdump-20 llvm-objdump-19 llvm-objdump)

set(FOREVER95_CAN_BUILD_PE_FIXTURES FALSE)

if(FOREVER95_FIXTURE_CLANG AND FOREVER95_FIXTURE_DLLTOOL AND FOREVER95_FIXTURE_LD)
    # Both halves have to be present: a linker without the i386pe emulation
    # and a clang without the windows target each fail late and confusingly.
    execute_process(COMMAND "${FOREVER95_FIXTURE_LD}" -V
        OUTPUT_VARIABLE pe_fixture_emulations ERROR_QUIET)
    string(FIND "${pe_fixture_emulations}" "i386pe" pe_fixture_i386pe)

    set(pe_fixture_probe "${CMAKE_BINARY_DIR}/CMakeFiles/pe_fixture_probe.c")
    forever95_write_if_changed("${pe_fixture_probe}" "int probe(void) { return 0; }\n")

    execute_process(
        COMMAND "${FOREVER95_FIXTURE_CLANG}" --target=i386-pc-windows-gnu -ffreestanding
                -c "${pe_fixture_probe}" -o "${pe_fixture_probe}.o"
        RESULT_VARIABLE pe_fixture_clang_probe OUTPUT_QUIET ERROR_QUIET)

    if(NOT pe_fixture_i386pe EQUAL -1 AND pe_fixture_clang_probe EQUAL 0)
        set(FOREVER95_CAN_BUILD_PE_FIXTURES TRUE)
    endif()
endif()

# forever95_build_pe_fixture links one real binary from source and checks that
# it still has the shape its tests rely on. Every milestone from M7 onwards
# needs a differently shaped program, so the recipe is parameterised rather
# than describing the first fixture that happened to be needed.
#
# PROFILE names the shape verify enforces: "mapping" for the section layout the
# M5 tests depend on, "minimal" for a program that only has to load and run.
#
# IMAGE_BASE defaults to 0x400000, the base Visual C++ uses. RELOCATABLE keeps
# the base relocation table; without it the table is stripped, and verify holds
# each fixture to whichever of the two it was built as.
#
# LIBRARIES names the export .def of each fixture DLL the program imports from,
# on top of the KERNEL32 one in DEF.
#
# EXPORTS is a .def the program's own export table is written from, for a test
# controller that finds a function in the program by name. The names are
# undecorated, as in a library. ld writes a relocation table for any image
# with exports, so such a program keeps one, and verify holds it only to being
# movable, as it does a library.
function(forever95_build_pe_fixture)
    cmake_parse_arguments(FIXTURE "RELOCATABLE;GUI"
        "NAME;SOURCE;DEF;PROFILE;EXIT_CODE;OUTPUT;OUT_VARIABLE;IMAGE_BASE;EXPORTS;RESOURCES;MADE_FOR"
        "LIBRARIES;DEFINES;SOURCES;INCLUDES" ${ARGN})

    # DEFINES lets one source build several variants that differ in a constant.
    set(fixture_defines "")
    foreach(define IN LISTS FIXTURE_DEFINES)
        list(APPEND fixture_defines "-D${define}")
    endforeach()

    if(NOT FIXTURE_IMAGE_BASE)
        set(FIXTURE_IMAGE_BASE 0x400000)
    endif()

    # --disable-dynamicbase because a Windows 95 era binary predates the flag,
    # and a relocatable image is not thereby one that asks to be moved.
    if(FIXTURE_RELOCATABLE OR DEFINED FIXTURE_EXPORTS)
        set(relocation_options --enable-reloc-section --disable-dynamicbase)
    else()
        set(relocation_options --disable-reloc-section)
    endif()

    set(fixture_dir "${CMAKE_BINARY_DIR}/tests/fixtures")
    set(source_dir "${CMAKE_SOURCE_DIR}/tests/fixtures")

    set(object_file "${fixture_dir}/${FIXTURE_NAME}.o")
    set(fixture_file "${fixture_dir}/${FIXTURE_NAME}.exe")

    # Linked beside its place and put there once checked, if its bytes are new
    # (Programs.cmake).
    set(linked_file "${fixture_dir}/linked/${FIXTURE_NAME}.exe")
    file(MAKE_DIRECTORY "${fixture_dir}/linked")

    # INCLUDES and SOURCES build a fixture around a program's own sources under
    # test: each source is compiled as the fixture is, to an object of its own,
    # and the directories' headers are inputs of every object, since the
    # compiles leave no dependency file.
    set(fixture_includes "")
    set(fixture_headers "")
    foreach(directory IN LISTS FIXTURE_INCLUDES)
        list(APPEND fixture_includes -I "${directory}")
        file(GLOB directory_headers CONFIGURE_DEPENDS "${directory}/*.h")
        list(APPEND fixture_headers ${directory_headers})
    endforeach()
    set(extra_objects "")
    foreach(source IN LISTS FIXTURE_SOURCES)
        get_filename_component(stem "${source}" NAME_WE)
        set(extra_object "${fixture_dir}/${FIXTURE_NAME}_${stem}.o")
        add_custom_command(
            OUTPUT "${extra_object}"
            COMMAND "${FOREVER95_FIXTURE_CLANG}" --target=i386-pc-windows-gnu -ffreestanding
                    -march=i386 -fno-stack-protector -O1
                    -I "${CMAKE_SOURCE_DIR}/kernel/test" ${fixture_includes} ${fixture_defines}
                    -c "${source}" -o "${extra_object}"
            DEPENDS "${source}" ${fixture_headers}
            COMMENT "Compiling ${stem} for PE fixture ${FIXTURE_NAME}"
            VERBATIM)
        list(APPEND extra_objects "${extra_object}")
    endforeach()

    # DEF is optional: a program that calls nothing has nothing to import, and
    # linking it against a library it never uses would put a name in its report
    # that its import table does not contain.
    set(import_libraries "")
    set(definitions "")
    if(DEFINED FIXTURE_DEF)
        list(APPEND definitions "${FIXTURE_DEF}")
    endif()
    list(APPEND definitions ${FIXTURE_LIBRARIES})

    foreach(definition IN LISTS definitions)
        forever95_pe_import_library("${definition}" import_library)
        list(APPEND import_libraries "${import_library}")
    endforeach()

    # -march=i386 is not a preference. Left to itself clang assumes a modern
    # x86 and will pass four arguments with one movaps, which faults as #UD on
    # a kernel that enables no SSE -- and which no Visual C++ 2.0 binary could
    # ever contain. The fixture has to be code the historical target could emit.
    add_custom_command(
        OUTPUT "${object_file}"
        COMMAND "${FOREVER95_FIXTURE_CLANG}" --target=i386-pc-windows-gnu -ffreestanding
                -march=i386 -fno-stack-protector -O1
                -I "${CMAKE_SOURCE_DIR}/kernel/test" ${fixture_includes} ${fixture_defines}
                -c "${source_dir}/${FIXTURE_SOURCE}" -o "${object_file}"
        DEPENDS "${source_dir}/${FIXTURE_SOURCE}" ${fixture_headers}
        COMMENT "Compiling PE fixture ${FIXTURE_NAME}"
        VERBATIM)

    set(verify_arguments verify "${linked_file}" --place "${fixture_file}"
        --profile "${FIXTURE_PROFILE}"
        --report "${fixture_file}.txt" --source "${FIXTURE_SOURCE}"
        --image-base "${FIXTURE_IMAGE_BASE}")

    if(FIXTURE_RELOCATABLE OR DEFINED FIXTURE_EXPORTS)
        list(APPEND verify_arguments --relocatable)
    endif()

    # GUI links a program for the Windows subsystem, as a windowed program is
    # linked, rather than for the console: it then starts with no console.
    # MADE_FOR is the Windows it says it was made for, 4.0 where nothing else
    # is said: USER32 treats a window of an older one's another way (ADR-829).
    if(DEFINED FIXTURE_MADE_FOR)
        list(APPEND verify_arguments --made-for ${FIXTURE_MADE_FOR})
    else()
        set(FIXTURE_MADE_FOR 4.0)
    endif()
    set(subsystem console:${FIXTURE_MADE_FOR})
    if(FIXTURE_GUI)
        set(subsystem windows:${FIXTURE_MADE_FOR})
        list(APPEND verify_arguments --gui)
    endif()

    foreach(definition IN LISTS definitions)
        list(APPEND verify_arguments
            --def "${definition}" --def-path "${source_dir}/${definition}")
    endforeach()

    if(DEFINED FIXTURE_EXIT_CODE)
        list(APPEND verify_arguments --exit-code "${FIXTURE_EXIT_CODE}")
    endif()

    if(DEFINED FIXTURE_OUTPUT)
        list(APPEND verify_arguments --output-text "${FIXTURE_OUTPUT}")
    endif()

    # RESOURCES is a resource script, compiled and converted to an object the
    # way Visual C++ 2.0's RC and CVTRES do, for a program that reads its own.
    set(resource_inputs "")
    if(DEFINED FIXTURE_RESOURCES)
        set(resource_file "${fixture_dir}/${FIXTURE_NAME}.res")
        set(resource_object "${fixture_dir}/${FIXTURE_NAME}.res.obj")
        add_custom_command(
            OUTPUT "${resource_object}"
            COMMAND "${FOREVER95_FIXTURE_RC}" /fo "${resource_file}"
                    "${source_dir}/${FIXTURE_RESOURCES}"
            COMMAND "${FOREVER95_FIXTURE_CVTRES}" /machine:x86 "/out:${resource_object}"
                    "${resource_file}"
            DEPENDS "${source_dir}/${FIXTURE_RESOURCES}"
            COMMENT "Compiling resources of PE fixture ${FIXTURE_NAME}"
            VERBATIM)
        set(resource_inputs "${resource_object}")
    endif()

    set(export_options "")
    set(export_inputs "")
    if(DEFINED FIXTURE_EXPORTS)
        set(export_options --kill-at)
        set(export_inputs "${source_dir}/${FIXTURE_EXPORTS}")
        list(APPEND verify_arguments --exports-path "${source_dir}/${FIXTURE_EXPORTS}")
    endif()

    add_custom_command(
        OUTPUT "${fixture_file}"
        COMMAND "${FOREVER95_FIXTURE_LD}" -m i386pe --no-insert-timestamp
                --subsystem ${subsystem}
                -e mainCRTStartup --image-base "${FIXTURE_IMAGE_BASE}" ${relocation_options}
                ${export_options} "${object_file}" ${extra_objects} ${resource_inputs}
                ${export_inputs} ${import_libraries} -o "${linked_file}"
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/make_pe_fixture.py"
                ${verify_arguments}
        DEPENDS "${object_file}" ${extra_objects} ${resource_inputs} ${export_inputs}
                ${import_libraries} "${CMAKE_SOURCE_DIR}/tools/make_pe_fixture.py"
        COMMENT "Linking and checking PE fixture ${FIXTURE_NAME}"
        VERBATIM)

    add_custom_target(pe_fixture_build_${FIXTURE_NAME} ALL DEPENDS "${fixture_file}")

    # Only well-formed images are audited: a malformed copy decodes as junk.
    set_property(GLOBAL APPEND PROPERTY FOREVER95_AUDIT_PE_FILES "${fixture_file}")

    set(${FIXTURE_OUT_VARIABLE} "${fixture_file}" PARENT_SCOPE)
endfunction()

# forever95_pe_import_library builds the import library for one .def, once,
# however many fixtures link against it. -k keeps the @N decoration on the
# symbols a program links to while importing the undecorated name, which is
# what a __stdcall export is called in the DLL.
function(forever95_pe_import_library definition out_variable)
    set(fixture_dir "${CMAKE_BINARY_DIR}/tests/fixtures")
    set(source_dir "${CMAKE_SOURCE_DIR}/tests/fixtures")

    get_filename_component(def_stem "${definition}" NAME_WE)
    set(import_library "${fixture_dir}/lib${def_stem}.a")

    if(NOT TARGET pe_import_library_${def_stem})
        add_custom_command(
            OUTPUT "${import_library}"
            COMMAND "${FOREVER95_FIXTURE_DLLTOOL}" -m i386 -k
                    -d "${source_dir}/${definition}" -l "${import_library}"
            DEPENDS "${source_dir}/${definition}"
            COMMENT "Building ${def_stem} import library"
            VERBATIM)

        add_custom_target(pe_import_library_${def_stem} DEPENDS "${import_library}")
    endif()

    set(${out_variable} "${import_library}" PARENT_SCOPE)
endfunction()

# forever95_build_pe_library links a fixture DLL the way Visual C++ 2.0 links
# one: /DLL, /SUBSYSTEM:WINDOWS, based at 0x10000000 and keeping its
# relocations, with undecorated __stdcall exports. NAME is the file name the
# program imports, such as LIBA.DLL, because it doubles as the boot module name
# (ADR-042). EXPORTS is the .def that both writes the export table and, through
# forever95_pe_import_library, gives programs something to link against.
#
# ENTRY is the entry symbol, _DllMain@12 for a DLL with one; without it the DLL
# has no entry point. DEF and LIBRARIES are what the DLL itself imports, as for
# a program, and DEFINES lets one source build several DLLs.
function(forever95_build_pe_library)
    cmake_parse_arguments(LIBRARY ""
        "NAME;SOURCE;EXPORTS;DEF;ENTRY;IMAGE_BASE;OUT_VARIABLE" "LIBRARIES;DEFINES" ${ARGN})

    set(library_defines "")
    foreach(define IN LISTS LIBRARY_DEFINES)
        list(APPEND library_defines "-D${define}")
    endforeach()

    if(NOT LIBRARY_IMAGE_BASE)
        set(LIBRARY_IMAGE_BASE 0x10000000)
    endif()
    if(LIBRARY_ENTRY)
        set(entry "${LIBRARY_ENTRY}")
    else()
        set(entry 0)
    endif()

    set(fixture_dir "${CMAKE_BINARY_DIR}/tests/fixtures")
    set(source_dir "${CMAKE_SOURCE_DIR}/tests/fixtures")

    string(MAKE_C_IDENTIFIER "${LIBRARY_NAME}" target_stem)
    set(object_file "${fixture_dir}/${target_stem}.o")
    set(library_file "${fixture_dir}/lib/${LIBRARY_NAME}")
    set(linked_file "${fixture_dir}/lib/linked/${LIBRARY_NAME}")
    file(MAKE_DIRECTORY "${fixture_dir}/lib/linked")

    set(import_libraries "")
    set(definitions "")
    if(DEFINED LIBRARY_DEF)
        list(APPEND definitions "${LIBRARY_DEF}")
    endif()
    list(APPEND definitions ${LIBRARY_LIBRARIES})

    foreach(definition IN LISTS definitions)
        forever95_pe_import_library("${definition}" import_library)
        list(APPEND import_libraries "${import_library}")
    endforeach()

    add_custom_command(
        OUTPUT "${object_file}"
        COMMAND "${FOREVER95_FIXTURE_CLANG}" --target=i386-pc-windows-gnu -ffreestanding
                -march=i386 -fno-stack-protector -O1
                -I "${CMAKE_SOURCE_DIR}/kernel/test" ${library_defines}
                -c "${source_dir}/${LIBRARY_SOURCE}" -o "${object_file}"
        DEPENDS "${source_dir}/${LIBRARY_SOURCE}"
        COMMENT "Compiling PE fixture library ${LIBRARY_NAME}"
        VERBATIM)

    set(verify_arguments verify "${linked_file}" --place "${library_file}"
        --profile minimal --library
        --report "${library_file}.txt" --source "${LIBRARY_SOURCE}"
        --image-base "${LIBRARY_IMAGE_BASE}"
        --exports-path "${source_dir}/${LIBRARY_EXPORTS}")
    if(LIBRARY_ENTRY)
        list(APPEND verify_arguments --entry "${LIBRARY_ENTRY}")
    endif()
    foreach(definition IN LISTS definitions)
        list(APPEND verify_arguments
            --def "${definition}" --def-path "${source_dir}/${definition}")
    endforeach()

    # --kill-at makes the export names undecorated, as a Visual C++ .def does.
    add_custom_command(
        OUTPUT "${library_file}"
        COMMAND "${FOREVER95_FIXTURE_LD}" -m i386pe --no-insert-timestamp
                --dll --kill-at --subsystem windows:4.0
                -e ${entry} --image-base "${LIBRARY_IMAGE_BASE}"
                --enable-reloc-section --disable-dynamicbase
                "${object_file}" "${source_dir}/${LIBRARY_EXPORTS}" ${import_libraries}
                -o "${linked_file}"
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/make_pe_fixture.py"
                ${verify_arguments}
        DEPENDS "${object_file}" "${source_dir}/${LIBRARY_EXPORTS}" ${import_libraries}
                "${CMAKE_SOURCE_DIR}/tools/make_pe_fixture.py"
        COMMENT "Linking and checking PE fixture library ${LIBRARY_NAME}"
        VERBATIM)

    add_custom_target(pe_library_build_${target_stem} ALL DEPENDS "${library_file}")

    set_property(GLOBAL APPEND PROPERTY FOREVER95_AUDIT_PE_FILES "${library_file}")

    set(${LIBRARY_OUT_VARIABLE} "${library_file}" PARENT_SCOPE)
endfunction()

# forever95_add_pe_defect derives one malformed image from a linked fixture:
# the mapping fixture unless a fourth argument names another.
# forever95_add_library_defect derives one malformed DLL from a linked fixture
# DLL. The copy keeps the DLL's file name, in a directory of its own, because
# that name is what a program imports it by (ADR-042).
function(forever95_add_library_defect name defect source_library out_variable)
    get_filename_component(library_name "${source_library}" NAME)
    set(defect_dir "${CMAKE_BINARY_DIR}/tests/fixtures/defects/${name}")
    set(defect_file "${defect_dir}/${library_name}")

    add_custom_command(
        OUTPUT "${defect_file}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${defect_dir}"
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/make_pe_fixture.py"
                mutate --input "${source_library}" --defect "${defect}"
                --output "${defect_file}"
        DEPENDS "${source_library}" "${CMAKE_SOURCE_DIR}/tools/make_pe_fixture.py"
        COMMENT "Deriving PE fixture library ${name}"
        VERBATIM)

    add_custom_target(pe_library_defect_${name} ALL DEPENDS "${defect_file}")

    set(${out_variable} "${defect_file}" PARENT_SCOPE)
endfunction()

function(forever95_add_pe_defect name defect out_variable)
    set(defect_file "${CMAKE_BINARY_DIR}/tests/fixtures/app.${name}.exe")

    set(source_fixture "${FOREVER95_APP_FIXTURE}")
    if(ARGC GREATER 3)
        set(source_fixture "${ARGV3}")
    endif()

    add_custom_command(
        OUTPUT "${defect_file}"
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/make_pe_fixture.py"
                mutate --input "${source_fixture}" --defect "${defect}"
                --output "${defect_file}"
        DEPENDS "${source_fixture}" "${CMAKE_SOURCE_DIR}/tools/make_pe_fixture.py"
        COMMENT "Deriving PE fixture ${name}"
        VERBATIM)

    add_custom_target(pe_fixture_${name} ALL DEPENDS "${defect_file}")

    set(${out_variable} "${defect_file}" PARENT_SCOPE)
endfunction()
