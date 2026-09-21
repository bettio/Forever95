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

set(FOREVER95_CAN_BUILD_PE_FIXTURES FALSE)

if(FOREVER95_FIXTURE_CLANG AND FOREVER95_FIXTURE_DLLTOOL AND FOREVER95_FIXTURE_LD)
    # Both halves have to be present: a linker without the i386pe emulation
    # and a clang without the windows target each fail late and confusingly.
    execute_process(COMMAND "${FOREVER95_FIXTURE_LD}" -V
        OUTPUT_VARIABLE pe_fixture_emulations ERROR_QUIET)
    string(FIND "${pe_fixture_emulations}" "i386pe" pe_fixture_i386pe)

    set(pe_fixture_probe "${CMAKE_BINARY_DIR}/CMakeFiles/pe_fixture_probe.c")
    file(WRITE "${pe_fixture_probe}" "int probe(void) { return 0; }\n")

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
function(forever95_build_pe_fixture)
    cmake_parse_arguments(FIXTURE "RELOCATABLE"
        "NAME;SOURCE;DEF;PROFILE;EXIT_CODE;OUTPUT;OUT_VARIABLE;IMAGE_BASE" "" ${ARGN})

    if(NOT FIXTURE_IMAGE_BASE)
        set(FIXTURE_IMAGE_BASE 0x400000)
    endif()

    # --disable-dynamicbase because a Windows 95 era binary predates the flag,
    # and a relocatable image is not thereby one that asks to be moved.
    if(FIXTURE_RELOCATABLE)
        set(relocation_options --enable-reloc-section --disable-dynamicbase)
    else()
        set(relocation_options --disable-reloc-section)
    endif()

    set(fixture_dir "${CMAKE_BINARY_DIR}/tests/fixtures")
    set(source_dir "${CMAKE_SOURCE_DIR}/tests/fixtures")

    set(object_file "${fixture_dir}/${FIXTURE_NAME}.o")
    set(fixture_file "${fixture_dir}/${FIXTURE_NAME}.exe")

    # DEF is optional: a program that calls nothing has nothing to import, and
    # linking it against a library it never uses would put a name in its report
    # that its import table does not contain.
    set(import_library "")
    if(DEFINED FIXTURE_DEF)
        get_filename_component(def_stem "${FIXTURE_DEF}" NAME_WE)
        set(import_library "${fixture_dir}/lib${def_stem}.a")

        # Several fixtures may share one .def, so the import library is built
        # once.
        if(NOT TARGET pe_import_library_${def_stem})
            add_custom_command(
                OUTPUT "${import_library}"
                COMMAND "${FOREVER95_FIXTURE_DLLTOOL}" -m i386 -k
                        -d "${source_dir}/${FIXTURE_DEF}" -l "${import_library}"
                DEPENDS "${source_dir}/${FIXTURE_DEF}"
                COMMENT "Building ${def_stem} import library"
                VERBATIM)

            add_custom_target(pe_import_library_${def_stem} DEPENDS "${import_library}")
        endif()
    endif()

    # -march=i386 is not a preference. Left to itself clang assumes a modern
    # x86 and will pass four arguments with one movaps, which faults as #UD on
    # a kernel that enables no SSE -- and which no Visual C++ 2.0 binary could
    # ever contain. The fixture has to be code the historical target could emit.
    add_custom_command(
        OUTPUT "${object_file}"
        COMMAND "${FOREVER95_FIXTURE_CLANG}" --target=i386-pc-windows-gnu -ffreestanding
                -march=i386 -fno-stack-protector -O1
                -I "${CMAKE_SOURCE_DIR}/kernel/test"
                -c "${source_dir}/${FIXTURE_SOURCE}" -o "${object_file}"
        DEPENDS "${source_dir}/${FIXTURE_SOURCE}"
        COMMENT "Compiling PE fixture ${FIXTURE_NAME}"
        VERBATIM)

    set(verify_arguments verify "${fixture_file}" --profile "${FIXTURE_PROFILE}"
        --report "${fixture_file}.txt" --source "${FIXTURE_SOURCE}"
        --image-base "${FIXTURE_IMAGE_BASE}")

    if(FIXTURE_RELOCATABLE)
        list(APPEND verify_arguments --relocatable)
    endif()

    if(DEFINED FIXTURE_DEF)
        list(APPEND verify_arguments
            --def "${FIXTURE_DEF}" --def-path "${source_dir}/${FIXTURE_DEF}")
    endif()

    if(DEFINED FIXTURE_EXIT_CODE)
        list(APPEND verify_arguments --exit-code "${FIXTURE_EXIT_CODE}")
    endif()

    if(DEFINED FIXTURE_OUTPUT)
        list(APPEND verify_arguments --output-text "${FIXTURE_OUTPUT}")
    endif()

    add_custom_command(
        OUTPUT "${fixture_file}"
        COMMAND "${FOREVER95_FIXTURE_LD}" -m i386pe --subsystem console:4.0
                -e mainCRTStartup --image-base "${FIXTURE_IMAGE_BASE}" ${relocation_options}
                "${object_file}" ${import_library} -o "${fixture_file}"
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/make_pe_fixture.py"
                ${verify_arguments}
        DEPENDS "${object_file}" ${import_library}
                "${CMAKE_SOURCE_DIR}/tools/make_pe_fixture.py"
        COMMENT "Linking and checking PE fixture ${FIXTURE_NAME}"
        VERBATIM)

    add_custom_target(pe_fixture_build_${FIXTURE_NAME} ALL DEPENDS "${fixture_file}")

    set(${FIXTURE_OUT_VARIABLE} "${fixture_file}" PARENT_SCOPE)
endfunction()

# forever95_add_pe_defect derives one malformed image from a linked fixture:
# the mapping fixture unless a fourth argument names another.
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
