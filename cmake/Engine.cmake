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
# function but the one that is written, which a compiler may put another for.
set(tiny386_flags -std=gnu11 -O2 -g -w -fno-strict-aliasing -ffp-contract=off -fno-builtin-malloc
    -fno-builtin-pow -DI386_ENABLE_FPU)

# As one object, for the tests that run on this machine.
set(tiny386_host_object "${tiny386_dir}/tiny386.o")
if(FOREVER95_HOST_CC)
    add_custom_command(
        OUTPUT "${tiny386_host_object}"
        COMMAND "${FOREVER95_HOST_CC}" ${tiny386_flags} -r -o "${tiny386_host_object}"
                "${tiny386_dir}/i386.c" "${tiny386_dir}/fpu.c"
        DEPENDS ${tiny386_outputs}
        COMMENT "Building Tiny386's processor for this machine's tests"
        VERBATIM)
endif()

# For the machines that it is meant for: objects and no further, with whatever
# of ours goes with it, so that what a compiler refuses there is seen here.
# programs/engine/libc stands in for a C library, with all that they may use.
set(engine_machines thumbv7-none-eabihf riscv32-unknown-elf)
file(GLOB engine_machine_headers CONFIGURE_DEPENDS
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
        engine_machine_object("${tiny386_dir}/${file}" ${tiny386_flags})
    endforeach()
    foreach(file engine/tiny386.c vmhost/emulated.c vmhost/real.c)
        engine_machine_object("${CMAKE_SOURCE_DIR}/programs/${file}" -std=c11 -O2 -Wall -Wextra
                              -Werror)
    endforeach()
    add_custom_target(engine_machine_objects ALL DEPENDS ${engine_machine_objects})
endif()
