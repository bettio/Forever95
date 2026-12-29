# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# A second W16HOST.EXE, whose programs run on an engine (ADR-958), as
# doshost.cmake makes the second DOSHOST.EXE: the first one's object files,
# linked again, in a folder of its own where no disk, CD or release looks.
if(NOT FOREVER95_W16HOST_OBJECTS)
    return()
endif()

get_filename_component(engine_w16host_dir "${FOREVER95_ENGINE_W16HOST}" DIRECTORY)
forever95_build_program(
    NAME W16HOST.EXE
    DIRECTORY w16host
    PLACE "${engine_w16host_dir}"
    SOURCES ../vmhost/on_engine16.c ../vmhost/plain.c ../vmhost/emulated.c ../vmhost/real.c
            ../vmhost/protected.c
    OBJECTS ${FOREVER95_W16HOST_OBJECTS} ${tiny386_program_objects}
    LINK_OPTIONS --wrap=pm16_start
    LATER_PROCESSOR "the engine's numbers are SSE2's (cmake/Engine.cmake)"
    IMPORTS kernel32.def user32.def gdi32.def shell32.def advapi32.def
    HEADERS ${engine_doshost_headers}
    OUT_VARIABLE engine_w16host)
if(NOT FOREVER95_CAN_BUILD_NE_FIXTURES)
    return()
endif()

# engine_w16_test(NAME PROGRAM EXIT_CODE ...) boots one of tests/w16's programs
# with it, in every tree that has windows: a few, so that whoever changes the
# host sees at once that this one still works.
function(engine_w16_test name program exit_code)
    forever95_add_runtime_test(
        NAME run.engine_w16_${name}
        APP "${CMAKE_BINARY_DIR}/w16/${program}"
        LIBRARIES "${engine_w16host}"
        LABELS "runtime;engine;win16;gui"
        EXPECT "APP: entered" "RUN: exited" "APP_EXIT: ${exit_code}" "RUN: done"
        REJECT "DLL_STUB:" "PE_ERROR:" "PANIC:" "CPU_EXCEPTION:" "USER_EXCEPTION:"
        ${ARGN})
endfunction()

# CPU16.EXE finds no CPUID, for the engine is a 486 without it; the first host's
# programs have the PC's own processor, which has it. Enter closes its box.
forever95_build_ne_fixture(NAME CPU16 SOURCES cpu.c OUT_VARIABLE cpu16_program)
set(close_box INPUT_SCRIPT "${CMAKE_SOURCE_DIR}/tests/input_events/enter_box.script"
              INPUT_READY "RUN: waiting for input")
engine_w16_test(cpu CPU16.EXE 0 ${close_box} EXPECT "APP_STDOUT: CPU16:cpuid|there=0")
if(NOT FOREVER95_ENGINE)
    forever95_add_runtime_test(
        NAME run.w16_cpu
        APP "${cpu16_program}"
        LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
        ${close_box}
        LABELS "runtime;process;win32;win16;gui"
        EXPECT "APP: entered" "APP_STDOUT: CPU16:cpuid|there=1" "RUN: exited" "APP_EXIT: 1"
               "RUN: done"
        REJECT "DLL_STUB:" "PE_ERROR:" "PANIC:" "CPU_EXCEPTION:" "USER_EXCEPTION:")
endif()

# Each held to the lines that the first host is held to: the global heap's
# selectors with their limits, as the program itself reads them; ninety blocks
# at once and five thousand in turn; windows whose procedures USER32 calls in the
# middle of a call of theirs; and a throw out of several calls.
set(w16_expect "${CMAKE_SOURCE_DIR}/tests/w16/expect")
engine_w16_test(gmem W16GMEM.EXE 21 STDOUT_EXACT "${w16_expect}/W16GMEM.txt")
engine_w16_test(blocks W16BLKS.EXE 43 STDOUT_EXACT "${w16_expect}/W16BLKS.txt")
engine_w16_test(window W16WIN.EXE 16 STDOUT_EXACT "${w16_expect}/W16WIN.txt")
engine_w16_test(catch W16CATCH.EXE 28 STDOUT_EXACT "${w16_expect}/W16CATCH.txt")
