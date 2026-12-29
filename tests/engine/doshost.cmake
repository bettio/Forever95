# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# A second DOSHOST.EXE, whose guest runs on an engine and not on the PC's own
# processor (ADR-955): the first one's object files, linked again. It has a
# folder of its own here, where neither a disk nor a CD nor a release looks for
# programs of ours, and no release may have it. A tree that is set up with
# FOREVER95_ENGINE gives it to every test that starts a DOS program.
if(NOT FOREVER95_DOSHOST_OBJECTS)
    return()
endif()

# engine_lines(<variable> <file> [<from> <to>]...) sets <variable> to the lines
# a DOS test is held to: <file>, and in a tree with an engine (FOREVER95_ENGINE)
# a copy of it in which each <from>, which has to be there, is <to>. That is for
# what a PC's processor does and QEMU's own leaves out. The lines of our tests
# are what Windows 95 gave in QEMU, while an engine is held to a PC.
function(engine_lines lines_variable file)
    if(NOT FOREVER95_ENGINE OR NOT ARGN)
        set(${lines_variable} "${file}" PARENT_SCOPE)
        return()
    endif()
    file(READ "${file}" lines)
    set(changes ${ARGN})
    while(changes)
        list(POP_FRONT changes from to)
        string(FIND "${lines}" "${from}" at)
        if(at EQUAL -1)
            message(FATAL_ERROR "${file} does not have ${from}")
        endif()
        string(REPLACE "${from}" "${to}" lines "${lines}")
    endwhile()
    get_filename_component(name "${file}" NAME)
    set(copy "${CMAKE_BINARY_DIR}/tests/engine/expect/${name}")
    forever95_write_if_changed("${copy}" "${lines}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${file}")
    set(${lines_variable} "${copy}" PARENT_SCOPE)
endfunction()

set(vmhost_dir "${CMAKE_SOURCE_DIR}/programs/vmhost")
get_filename_component(engine_doshost_dir "${FOREVER95_ENGINE_DOSHOST}" DIRECTORY)
file(GLOB engine_doshost_headers CONFIGURE_DEPENDS "${vmhost_dir}/*.h" "${vmhost_dir}/include/*.h"
    "${CMAKE_SOURCE_DIR}/programs/engine/include/*.h"
    "${CMAKE_SOURCE_DIR}/programs/engine/libc/*.h")
forever95_build_program(
    NAME DOSHOST.EXE
    DIRECTORY vmhost
    PLACE "${engine_doshost_dir}"
    CONSOLE
    SOURCES on_engine.c plain.c emulated.c real.c ../wsock32/memory.c
    OBJECTS ${FOREVER95_DOSHOST_OBJECTS} ${tiny386_program_objects}
    LINK_OPTIONS --wrap=v86_start --wrap=viewer_window
    LATER_PROCESSOR "the engine's numbers are SSE2's (cmake/Engine.cmake)"
    IMPORTS kernel32.def
    HEADERS ${engine_doshost_headers}
    OUT_VARIABLE engine_doshost)

# engine_run_test(NAME PROGRAM ...) boots one of tests/dos's programs with it,
# in every tree: a few, so that whoever changes the host sees at once that this
# one still works. The rest is forever95_add_runtime_test's.
function(engine_run_test name program)
    forever95_add_runtime_test(
        NAME run.engine_${name}
        APP "${CMAKE_BINARY_DIR}/dos/${program}"
        LIBRARIES "${engine_doshost}"
        LABELS "runtime;engine"
        EXPECT "APP: entered" "RUN: exited" "RUN: done"
        REJECT "DLL_STUB:" "PE_ERROR:" "PANIC:" "CPU_EXCEPTION:" "USER_EXCEPTION:"
        ${ARGN})
endfunction()

# CPU.COM finds no CPUID, for the engine is a 486 without it; the first host's
# guest has the PC's own processor, which has it.
engine_run_test(cpu CPU.COM
    EXPECT "APP_STDOUT: This processor has no CPUID, as a 486." "APP_EXIT: 0")
if(NOT FOREVER95_ENGINE)
    forever95_add_runtime_test(
        NAME run.dos_cpu
        APP "${CMAKE_BINARY_DIR}/dos/CPU.COM"
        LIBRARIES "${FOREVER95_DOSHOST_PROGRAM}"
        LABELS "runtime;process;win32"
        EXPECT "APP: entered" "APP_STDOUT: This processor has CPUID." "RUN: exited" "APP_EXIT: 1"
               "RUN: done"
        REJECT "DLL_STUB:" "PE_ERROR:" "PANIC:" "CPU_EXCEPTION:" "USER_EXCEPTION:")
endif()
if(NOT FOREVER95_CAN_BUILD_NE_FIXTURES)
    return()
endif()

# The guest's memory, each part held to the lines that the first host is held to
# (tests/CMakeLists.txt says what each mask is for): what lies behind the
# megabyte, blocks of extended memory and copies between them, and a client's
# blocks that grow, shrink and go.
#
# HIGH waits for eight ticks in a loop that is over before them here: an engine
# reaches that memory as any other, while the V86 backend takes two calls of the
# kernel a round.
set(dos_expect "${CMAKE_SOURCE_DIR}/tests/dos/expect")
engine_run_test(high HIGH.EXE ARGS "/W" EXPECT "APP_EXIT: 0"
    STDOUT_EXACT "${dos_expect}/HIGH.txt"
    STDOUT_MASK "(:ticks[|]seen=)0" "\\g<1>1")
engine_run_test(xms D3XMS.EXE EXPECT "APP_EXIT: 0" STDOUT_EXACT "${dos_expect}/D3XMS.txt")
engine_run_test(memory D3MEM.EXE ARGS "/B:32 /T" EXPECT "APP_EXIT: 0"
    STDOUT_EXACT "${dos_expect}/D3MEM32.txt"
    STDOUT_MASK
        "(:dos_(smaller|larger)[|]of=[0-9a-f]+[|]cf=0[|])ax=[0-9A-F]+" "\\1ax=*"
        "(:block_.*zero)=[01]" "\\1=*"
        "fff0=[0-9A-F]+" "fff0=*"
        "(:physical[|]of=00200000[|])cf=[01]" "\\1cf=*")

# A card's memory in the window at A000h: each kind of instruction on its four
# planes, where the window is closed and opened for one instruction, for a
# client of 32 bits; and VESA's 640x480 in 256 colours, a part after another.
engine_run_test(planes PLANES.EXE ARGS "/B:32" EXPECT "APP_EXIT: 0"
    STDOUT_EXACT "${dos_expect}/PLANES32.txt")
engine_run_test(vesa D3VID.EXE ARGS "/M:101 /W:0 /T" EXPECT "APP_EXIT: 0"
    STDOUT_EXACT "${dos_expect}/D3VID101.txt"
    STDOUT_MASK
        "(:raw_mode.*A00000)[0-9A-F]+" "\\1*"
        "(:int10[|]of=4f07_get[|].*)cx=....[|]dx=...." "\\1cx=*|dx=*")
