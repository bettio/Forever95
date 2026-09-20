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

# forever95_build_pe_fixture builds the one real binary every other fixture is
# derived from, and verifies that it still has the shape the tests rely on.
function(forever95_build_pe_fixture)
    set(fixture_dir "${CMAKE_BINARY_DIR}/tests/fixtures")
    set(import_library "${fixture_dir}/libkernel32.a")
    set(object_file "${fixture_dir}/app.o")

    set(FOREVER95_APP_FIXTURE "${fixture_dir}/app.exe" PARENT_SCOPE)
    set(app_fixture "${fixture_dir}/app.exe")

    add_custom_command(
        OUTPUT "${import_library}"
        COMMAND "${FOREVER95_FIXTURE_DLLTOOL}" -m i386 -k
                -d "${CMAKE_SOURCE_DIR}/tests/fixtures/kernel32.def"
                -l "${import_library}"
        DEPENDS "${CMAKE_SOURCE_DIR}/tests/fixtures/kernel32.def"
        COMMENT "Building KERNEL32 import library for the PE fixture"
        VERBATIM)

    add_custom_command(
        OUTPUT "${object_file}"
        COMMAND "${FOREVER95_FIXTURE_CLANG}" --target=i386-pc-windows-gnu -ffreestanding
                -fno-stack-protector -O1
                -c "${CMAKE_SOURCE_DIR}/tests/fixtures/app.c" -o "${object_file}"
        DEPENDS "${CMAKE_SOURCE_DIR}/tests/fixtures/app.c"
        COMMENT "Compiling the PE fixture"
        VERBATIM)

    # --disable-reloc-section matters: the image is mapped at its preferred
    # base only, and relocations do not arrive until M17.
    add_custom_command(
        OUTPUT "${app_fixture}"
        COMMAND "${FOREVER95_FIXTURE_LD}" -m i386pe --subsystem console:4.0
                -e mainCRTStartup --image-base 0x400000 --disable-reloc-section
                "${object_file}" "${import_library}" -o "${app_fixture}"
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/make_pe_fixture.py"
                verify "${app_fixture}" --report "${app_fixture}.txt"
        DEPENDS "${object_file}" "${import_library}"
                "${CMAKE_SOURCE_DIR}/tools/make_pe_fixture.py"
        COMMENT "Linking and checking the PE fixture"
        VERBATIM)

    add_custom_target(pe_fixture ALL DEPENDS "${app_fixture}")
endfunction()

# forever95_add_pe_defect derives one malformed image from the linked fixture.
function(forever95_add_pe_defect name defect out_variable)
    set(defect_file "${CMAKE_BINARY_DIR}/tests/fixtures/app.${name}.exe")

    add_custom_command(
        OUTPUT "${defect_file}"
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/make_pe_fixture.py"
                mutate --input "${FOREVER95_APP_FIXTURE}" --defect "${defect}"
                --output "${defect_file}"
        DEPENDS "${FOREVER95_APP_FIXTURE}" "${CMAKE_SOURCE_DIR}/tools/make_pe_fixture.py"
        COMMENT "Deriving PE fixture ${name}"
        VERBATIM)

    add_custom_target(pe_fixture_${name} ALL DEPENDS "${defect_file}")

    set(${out_variable} "${defect_file}" PARENT_SCOPE)
endfunction()
