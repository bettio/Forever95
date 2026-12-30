# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# Tiny386's processor (ADR-950), for a machine whose own cannot run a PC's
# programs. Its files are checked against their pins and copied into the build,
# with our patches applied to the copies in their numbered order, as FatFs's
# are (components/CMakeLists.txt), and the copies are what is compiled.
set(tiny386_dir "${CMAKE_CURRENT_BINARY_DIR}/tiny386")
set(tiny386_files i386.c i386.h i386ins.def fpu.c fpu.h)
set(tiny386_outputs "")
set(tiny386_inputs "")
foreach(file IN LISTS tiny386_files)
    list(APPEND tiny386_outputs "${tiny386_dir}/${file}")
    list(APPEND tiny386_inputs "${CMAKE_SOURCE_DIR}/third_party/tiny386/${file}")
endforeach()
file(GLOB tiny386_patches CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/third_party/tiny386/patches/*.patch")
list(SORT tiny386_patches)
set(tiny386_patch_arguments "")
foreach(patch IN LISTS tiny386_patches)
    list(APPEND tiny386_patch_arguments --patch "${patch}")
endforeach()
add_custom_command(
    OUTPUT ${tiny386_outputs}
    COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_SOURCE_DIR}/tools/third_party.py" copy
            "${CMAKE_SOURCE_DIR}/third_party/tiny386/SOURCE.txt" "${tiny386_dir}" ${tiny386_files}
            ${tiny386_patch_arguments}
    DEPENDS ${tiny386_inputs} ${tiny386_patches}
            "${CMAKE_SOURCE_DIR}/third_party/tiny386/SOURCE.txt"
            "${CMAKE_SOURCE_DIR}/tools/third_party.py"
    COMMENT "Copying Tiny386's processor, checked against its pins, with our patches"
    VERBATIM)

# Its x87 computes in double, and must give the same on every machine: no
# product and sum in one step, which some processors round differently, and no
# function but the one that is written, which a compiler may put another for. What
# goes wrong in a calculation is read from the processor behind it, so none may be
# made that the source does not have, or be left out for want of a use
# (-ftrapping-math).
set(tiny386_flags -std=gnu11 -g -w -fno-strict-aliasing -ffp-contract=off -ftrapping-math
    -fno-builtin-malloc -fno-builtin-pow -DI386_ENABLE_FPU)

# A flat program has a loop of its own there, and each host the one that suits it:
# where the host's processor refuses what the program may not do (W32HOST, by
# EngineHost.own_size), or by the host's table of the program's pages (DOSHOST's,
# EngineHost.pages). Whoever is compiled with i386.h has to be told the same.
set(tiny386_trust -DI386_FLAT_PROGRAM)
set(tiny386_table -DI386_PAGE_TABLE)

# A host with addresses of 32 bits has its guest's memory from address 0 on
# (EngineHost.base), and an engine that knows it has less to do at each access.
# On this machine, whose addresses have 64, the tests have it elsewhere.
set(tiny386_32_bits -DI386_MEMORY_FROM_0)

# As one object, for the tests that run on this machine. By the compiler that
# makes it for our programs, where there is one: GCC takes two minutes for the
# interpreter's one large function, and clang twenty seconds.
set(tiny386_host_object "${tiny386_dir}/tiny386.o")
if(FOREVER95_HOST_CC)
    set(tiny386_host_cc "${FOREVER95_HOST_CC}")
    if(FOREVER95_FIXTURE_CLANG)
        set(tiny386_host_cc "${FOREVER95_FIXTURE_CLANG}")
    endif()
    add_custom_command(
        OUTPUT "${tiny386_host_object}"
        COMMAND "${tiny386_host_cc}" ${tiny386_flags} ${tiny386_trust} ${tiny386_table} -O1 -r
                -nostdlib -o "${tiny386_host_object}"
                "${tiny386_dir}/i386.c" "${tiny386_dir}/fpu.c"
        DEPENDS ${tiny386_outputs}
        COMMENT "Building Tiny386's processor for this machine's tests"
        VERBATIM)
endif()

# For a program of ours (ADR-955): his two files, the one of ours that knows
# them, and what they take of a C library, as objects for
# forever95_build_program to link. Their numbers are SSE2's, so that a double is
# computed as on every other machine, with none of the x87's 80 bits in between.
# So whatever they are in needs a processor of 2001 or later: it is for tests.
set(tiny386_program_dir "${CMAKE_CURRENT_BINARY_DIR}/program")
set(tiny386_program_objects "")
file(GLOB tiny386_program_headers CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/programs/engine/include/*.h"
    "${CMAKE_SOURCE_DIR}/programs/engine/libc/*.h"
    "${CMAKE_SOURCE_DIR}/programs/include/*.h"
    "${CMAKE_SOURCE_DIR}/programs/vmhost/include/*.h")

function(tiny386_program_object source)
    get_filename_component(name "${source}" NAME_WE)
    set(object "${tiny386_program_dir}/${name}.o")
    add_custom_command(
        OUTPUT "${object}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${tiny386_program_dir}"
        COMMAND "${FOREVER95_FIXTURE_CLANG}" --target=i386-pc-windows-gnu -ffreestanding
                -march=pentium4 -mfpmath=sse -fno-stack-protector -fno-delete-null-pointer-checks
                ${ARGN} -nostdlibinc -isystem "${CMAKE_SOURCE_DIR}/programs/engine/libc"
                -I "${tiny386_dir}" -I "${CMAKE_SOURCE_DIR}/programs/engine/include"
                -I "${CMAKE_SOURCE_DIR}/programs/include"
                -I "${CMAKE_SOURCE_DIR}/programs/vmhost/include" -c -o "${object}" "${source}"
        DEPENDS "${source}" ${tiny386_outputs} ${tiny386_program_headers}
        COMMENT "Compiling ${name}.c for a program with an engine"
        VERBATIM)
    set(tiny386_program_objects ${tiny386_program_objects} "${object}" PARENT_SCOPE)
endfunction()

if(FOREVER95_CAN_BUILD_PE_FIXTURES)
    # Debug records would name the folder that they were made in. And the
    # interpreter's one large function has seven registers to itself: a frame
    # pointer would take one, for a thirtieth of its instructions.
    set(tiny386_program_flags ${tiny386_flags} ${tiny386_32_bits} -O2 -fomit-frame-pointer)
    list(REMOVE_ITEM tiny386_program_flags -g)
    foreach(file i386.c fpu.c)
        tiny386_program_object("${tiny386_dir}/${file}" ${tiny386_program_flags} ${tiny386_table})
    endforeach()
    foreach(file tiny386.c libc/math.c libc/divide.c libc/heap.c)
        tiny386_program_object("${CMAKE_SOURCE_DIR}/programs/engine/${file}" -std=c11 -O2
                               -fno-strict-aliasing -Wall -Wextra -Werror ${tiny386_32_bits}
                               ${tiny386_table})
    endforeach()
endif()

# For the machines that it is meant for: objects and no further, with whatever
# of ours goes with it, so that what a compiler refuses there is seen here.
# programs/engine/libc stands in for a C library, with all that they may use.
set(engine_machines thumbv7-none-eabihf riscv32-unknown-elf)
file(GLOB engine_machine_headers CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/programs/w32host/*.h"
    "${CMAKE_SOURCE_DIR}/programs/w32host/include/*.h"
    "${CMAKE_SOURCE_DIR}/programs/ddraw/ddraw_*.h"
    "${CMAKE_SOURCE_DIR}/programs/engine/include/*.h"
    "${CMAKE_SOURCE_DIR}/programs/engine/libc/*.h"
    "${CMAKE_SOURCE_DIR}/programs/vmhost/include/*.h")
set(engine_machine_objects "")

function(engine_machine_object source)
    set(objects "")
    get_filename_component(name "${source}" NAME_WE)
    foreach(machine IN LISTS engine_machines)
        set(object "${CMAKE_CURRENT_BINARY_DIR}/${machine}/${name}.o")
        add_custom_command(
            OUTPUT "${object}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/${machine}"
            COMMAND "${FOREVER95_FIXTURE_CLANG}" --target=${machine} -nostdlibinc
                    -isystem "${CMAKE_SOURCE_DIR}/programs/engine/libc" -I "${tiny386_dir}"
                    -I "${CMAKE_SOURCE_DIR}/programs/engine/include"
                    -I "${CMAKE_SOURCE_DIR}/programs/vmhost/include"
                    ${ARGN} -c -o "${object}" "${source}"
            DEPENDS "${source}" ${tiny386_outputs} ${engine_machine_headers}
            COMMENT "Compiling ${name}.c for ${machine}"
            VERBATIM)
        list(APPEND objects "${object}")
    endforeach()
    set(engine_machine_objects ${engine_machine_objects} ${objects} PARENT_SCOPE)
endfunction()

if(FOREVER95_FIXTURE_CLANG)
    foreach(file i386.c fpu.c)
        engine_machine_object("${tiny386_dir}/${file}" ${tiny386_flags} ${tiny386_32_bits}
                              ${tiny386_trust} ${tiny386_table} -O2)
    endforeach()
    foreach(file engine/tiny386.c vmhost/emulated.c vmhost/real.c)
        engine_machine_object("${CMAKE_SOURCE_DIR}/programs/${file}" -std=c11 -O2 -Wall -Wextra
                              -Werror ${tiny386_32_bits} ${tiny386_table})
    endforeach()
    # What asks something of Windows: how a PC's program imports a call and makes
    # it, which win32.h says, is nothing to these.
    foreach(file vmhost/plain.c vmhost/on_engine.c vmhost/on_engine16.c)
        engine_machine_object("${CMAKE_SOURCE_DIR}/programs/${file}" -std=c11 -O2 -Wall -Wextra
                              -Werror -fdeclspec -Wno-ignored-attributes
                              -I "${CMAKE_SOURCE_DIR}/programs/include")
    endforeach()
    foreach(file w32host/w32host.c w32host/memory.c w32host/native.c ddraw/ddraw_blit.c
            ddraw/ddraw_clip.c ddraw/ddraw_rows.c)
        engine_machine_object("${CMAKE_SOURCE_DIR}/programs/${file}" -std=c11 -O2 -Wall -Wextra
                              -Werror -I "${CMAKE_SOURCE_DIR}/programs/w32host"
                              -I "${CMAKE_SOURCE_DIR}/programs/w32host/include"
                              -I "${CMAKE_SOURCE_DIR}/programs/ddraw")
    endforeach()
    add_custom_target(engine_machine_objects ALL DEPENDS ${engine_machine_objects})
endif()
