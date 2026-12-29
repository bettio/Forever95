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
# product and sum in one step, which some processors round differently.
set(tiny386_flags -std=gnu11 -O2 -g -w -fno-strict-aliasing -ffp-contract=off -DI386_ENABLE_FPU)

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
