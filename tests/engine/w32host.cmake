# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# W32HOST, which runs a Win32 program's code on an engine (ADR-960), and the
# kernels that have it: each is the tree's own, linked a second time from the
# same object files, with W32HOST's image and the kernel's side of it beside
# them (ADR-961). They are for tests alone, and lie in a folder of their own
# here, where no disk, CD or release looks.
if(NOT FOREVER95_CAN_BUILD_PE_FIXTURES)
    return()
endif()

set(w32host_source "${CMAKE_SOURCE_DIR}/programs/w32host")
set(w32host_dir "${CMAKE_CURRENT_BINARY_DIR}/w32host")
set(w32host_objects "")
file(MAKE_DIRECTORY "${w32host_dir}")
file(GLOB w32host_headers CONFIGURE_DEPENDS
    "${w32host_source}/*.h" "${w32host_source}/include/*.h"
    "${CMAKE_SOURCE_DIR}/programs/ddraw/ddraw_*.h"
    "${CMAKE_SOURCE_DIR}/programs/engine/include/*.h"
    "${CMAKE_SOURCE_DIR}/programs/engine/libc/*.h"
    "${CMAKE_SOURCE_DIR}/programs/vmhost/include/*.h")

# The engine as the second DOSHOST.EXE has it (Engine.cmake), its numbers SSE2's,
# but for no Windows: the image imports nothing and is at one address for good.
function(w32host_object source)
    file(RELATIVE_PATH name "${CMAKE_SOURCE_DIR}" "${source}")
    string(MAKE_C_IDENTIFIER "${name}" name)
    set(object "${w32host_dir}/${name}.o")
    add_custom_command(
        OUTPUT "${object}"
        COMMAND "${FOREVER95_FIXTURE_CLANG}" --target=i386-unknown-none-elf -ffreestanding
                -march=pentium4 -mfpmath=sse -fno-pic -fno-stack-protector
                -fno-asynchronous-unwind-tables -fno-delete-null-pointer-checks ${ARGN}
                -nostdlibinc -isystem "${CMAKE_SOURCE_DIR}/programs/engine/libc"
                -I "${tiny386_dir}" -I "${CMAKE_SOURCE_DIR}/programs/engine/include"
                -I "${CMAKE_SOURCE_DIR}/programs/vmhost/include" -I "${w32host_source}"
                -I "${w32host_source}/include" -I "${CMAKE_SOURCE_DIR}/programs/ddraw"
                -c -o "${object}" "${source}"
        DEPENDS "${source}" ${tiny386_outputs} ${w32host_headers}
        COMMENT "Compiling ${name} for W32HOST"
        VERBATIM)
    set(w32host_objects ${w32host_objects} "${object}" PARENT_SCOPE)
endfunction()

foreach(file i386.c fpu.c)
    w32host_object("${tiny386_dir}/${file}" ${tiny386_program_flags} ${tiny386_trust})
endforeach()
foreach(file engine/tiny386.c engine/libc/math.c engine/libc/divide.c wsock32/memory.c
        w32host/memory.c w32host/w32host.c w32host/i386.S w32host/native.c
        ddraw/ddraw_blit.c ddraw/ddraw_clip.c ddraw/ddraw_rows.c)
    w32host_object("${CMAKE_SOURCE_DIR}/programs/${file}" -std=c11 -O2 -fno-strict-aliasing
                   -Wall -Wextra -Werror ${tiny386_32_bits})
endforeach()

# Its place is taken only by new bytes, so that a kernel is not linked again for nothing.
set(w32host_image "${w32host_dir}/w32host.bin")
add_custom_command(
    OUTPUT "${w32host_dir}/w32host.elf"
    BYPRODUCTS "${w32host_image}"
    COMMAND "${CMAKE_C_COMPILER}" -march=i386 -nostdlib -static -Wl,--build-id=none
            -Wl,--no-warn-rwx-segments -Wl,-z,noexecstack -Wl,-T,${w32host_source}/w32host.ld
            -o "${w32host_dir}/w32host.elf" ${w32host_objects}
    COMMAND "${CMAKE_OBJCOPY}" -O binary "${w32host_dir}/w32host.elf" "${w32host_image}.new"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${w32host_image}.new" "${w32host_image}"
    DEPENDS ${w32host_objects} "${w32host_source}/w32host.ld"
    COMMENT "Linking W32HOST"
    VERBATIM)
add_custom_target(w32host DEPENDS "${w32host_dir}/w32host.elf")

# engine_kernel(<kernel>) makes engine_<kernel>, which starts as the tree's own
# <kernel> does. The functions that engine.c takes the place of, and slow_clock.c,
# are all that --wrap names, and each is called from another file than its own: a
# call within a file would go past this.
set(engine_wrapped trap_return syscall_dispatch process_fault thread_create kernel_stack_unmap
    address_space_destroy
    pit_init pit_set_rate pit_elapsed pit_divisor pit_reads rtc_read)
set_source_files_properties("${CMAKE_SOURCE_DIR}/kernel/win32/engine_image.S" PROPERTIES
    COMPILE_DEFINITIONS "W32HOST_IMAGE=\"${w32host_image}\""
    OBJECT_DEPENDS "${w32host_image}")
function(engine_kernel first)
    set(name "engine_${first}")
    forever95_add_kernel(${name} $<TARGET_OBJECTS:${first}>
        "${CMAKE_CURRENT_SOURCE_DIR}/slow_clock.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/engine.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/engine_entry.S"
        "${CMAKE_SOURCE_DIR}/kernel/win32/engine_image.S")
    target_include_directories(${name} PRIVATE "${w32host_source}/include")
    list(TRANSFORM engine_wrapped PREPEND -Wl,--wrap= OUTPUT_VARIABLE wraps)
    # Without debug records, for every change of the kernel writes it again.
    target_link_options(${name} PRIVATE ${wraps} -Wl,--strip-debug)
    set_target_properties(${name} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/kernel" OUTPUT_NAME "${first}")
    add_dependencies(${name} w32host)
endfunction()

# The tests that every tree has go by the runtime kernel. The test kernel's second
# one is for a tree with an engine, where every test boots one of the two.
engine_kernel(forever95.elf)
if(FOREVER95_ENGINE)
    engine_kernel(kernel.elf)
endif()

foreach(program IN ITEMS app_cpu32:kernel32 app_nested_calls:kernel32_nested_calls
        app_nested_fault:kernel32_nested_fault app_page_taken:kernel32_page_taken
        app_clocks:kernel32_clocks app_call_price:kernel32_call_price
        app_x87_status:kernel32_x87_status)
    string(REPLACE ":" ";" program "${program}")
    list(GET program 0 name)
    list(GET program 1 imports)
    forever95_build_pe_fixture(
        NAME ${name}
        SOURCE ${name}.c
        DEF ${imports}.def
        PROFILE minimal
        OUT_VARIABLE program_file)
endforeach()

forever95_build_pe_fixture(
    NAME app_native_call
    SOURCE app_native_call.c
    DEF kernel32_native_call.def
    PROFILE minimal
    INCLUDES "${w32host_source}/include"
    OUT_VARIABLE program_file)

# engine_w32_test(NAME FIXTURE EXIT_CODE ...) boots a Win32 test program with it,
# in every tree: a few, so that whoever changes what it is linked from sees at
# once that it still works. The rest is forever95_add_runtime_test's.
# engine_w32_pair() has the PC's own processor run the same program too, as
# run.<name>, for both have to come to the same.
set(engine_w32_wrong "DLL_STUB:" "PE_ERROR:" "PANIC:" "CPU_EXCEPTION:" "APP: fault")
function(engine_w32_test name program exit_code)
    forever95_add_runtime_test(
        NAME run.engine_w32_${name}
        ENGINE
        APP "${CMAKE_BINARY_DIR}/tests/fixtures/${program}.exe"
        LABELS "runtime;engine;process;win32"
        EXPECT "W32HOST: pid=1" "APP: entered" "RUN: exited" "APP_EXIT: ${exit_code}" "RUN: done"
        REJECT ${engine_w32_wrong} "W32HOST: fault"
        ${ARGN})
endfunction()
function(engine_w32_pair name program exit_code)
    engine_w32_test(${name} ${program} ${exit_code} ${ARGN})
    if(NOT FOREVER95_ENGINE)
        forever95_add_runtime_test(
            NAME run.${name}
            APP "${CMAKE_BINARY_DIR}/tests/fixtures/${program}.exe"
            LABELS "runtime;process;win32"
            EXPECT "APP: entered" "RUN: exited" "APP_EXIT: ${exit_code}" "RUN: done"
            REJECT ${engine_w32_wrong} "W32HOST:"
            ${ARGN})
    endif()
endfunction()

# The engine is a 486 without CPUID, and the PC's own processor has it.
engine_w32_test(cpu app_cpu32 0
    EXPECT "APP_STDOUT: This processor has no CPUID, as a 486." REJECT "USER_EXCEPTION:")
if(NOT FOREVER95_ENGINE)
    forever95_add_runtime_test(
        NAME run.cpu32
        APP "${CMAKE_BINARY_DIR}/tests/fixtures/app_cpu32.exe"
        LABELS "runtime;process;win32"
        EXPECT "APP: entered" "APP_STDOUT: This processor has CPUID." "RUN: exited" "APP_EXIT: 1"
               "RUN: done"
        REJECT ${engine_w32_wrong} "W32HOST:" "USER_EXCEPTION:")
endif()

# Each program says at its head what the bits of its exit code are.
engine_w32_pair(nested_calls app_nested_calls 63 REJECT "USER_EXCEPTION:")
engine_w32_pair(nested_fault app_nested_fault 63 ALLOW_FAULTS "vector=0E" "vector=0E")
string(REPEAT "vector=0E;" 13 each_fault)
engine_w32_pair(page_taken app_page_taken 511
    ALLOW_FAULTS "error=00000005 cr2=C0000000" "error=00000004 cr2=50000000"
        "error=00000004 cr2=FFFFFFFE"
        "error=00000004 cr2=A0000000" "error=00000004 cr2=A0405000" ${each_fault})
# QEMU's own processor says nothing of an x87 register that is empty, bit 8.
engine_w32_test(x87_status app_x87_status 511 ALLOW_FAULTS "vector=0E")
if(NOT FOREVER95_ENGINE)
    forever95_add_runtime_test(
        NAME run.x87_status
        APP "${CMAKE_BINARY_DIR}/tests/fixtures/app_x87_status.exe"
        LABELS "runtime;process;win32"
        ALLOW_FAULTS "vector=0E"
        EXPECT "APP: entered" "RUN: exited" "APP_EXIT: 255" "RUN: done"
        REJECT ${engine_w32_wrong} "W32HOST:")
endif()

# What a program pays on it, in instructions of the PC's: for one of its own, for a
# small call of the kernel, and for a page that the engine does not remember. The
# most that each may be is a tenth and more over what it is. Whoever goes past
# that has made every program slower.
engine_w32_test(price app_call_price 7
    GUEST_TIME
    ARGS "42 1850 10"
    EXPECT "APP_STDOUT: PRICE: instruction=" REJECT "USER_EXCEPTION:")

# What an emulated DLL of ours has done as native code (ADR-964), here for a
# program that asks for it itself: at the three pages that it may not reach, and
# at the two INTs that mean nothing, it has a fault.
engine_w32_test(native_call app_native_call 63
    ALLOW_FAULTS "error=000004AA" "error=000004AA" "error=00000006 cr2=50001000"
        "error=00000007 cr2=50001000" "error=00000004 cr2=50011000")

# Clocks slower than a PC's (ADR-962), and so slow that a tick has more than one
# interrupt: all of them have to agree. That they are slower, the tests show that
# need it, in a tree with an engine. Without a timestamp counter the kernel asks
# the timer itself.
set(engine_clock_2)
set(engine_clock_12 CPU "qemu32,-tsc")
foreach(slower IN ITEMS 2 12)
    engine_w32_test(clock_${slower} app_clocks 15 SLOW_CLOCK ${slower} ${engine_clock_${slower}}
        EXPECT "CLOCK: times slower=${slower}" REJECT "USER_EXCEPTION:")
endforeach()

# The drivers and servers that a drive needs stay the processor's: they are the
# first two processes, and the program the third.
forever95_build_disk(NAME engine_drive MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/empty.txt"
    OUT_VARIABLE engine_drive)
forever95_add_runtime_test(
    NAME run.engine_w32_drive
    ENGINE
    APP "${CMAKE_BINARY_DIR}/tests/fixtures/app_cpu32.exe"
    SYSTEM c_drive
    LIBRARIES "${engine_drive}"
    LABELS "runtime;engine;process;win32;component"
    EXPECT "COMPONENT: fat ready" "W32HOST: pid=3" "APP_EXIT: 0" "RUN: done"
        "APP_STDOUT: This processor has no CPUID, as a 486."
    REJECT ${engine_w32_wrong} "W32HOST: fault" "W32HOST: pid=1" "W32HOST: pid=2"
        "USER_EXCEPTION:")

# Programs that the test kernel has too (tests/CMakeLists.txt), where each bit
# is a check of its own; here the whole code is what the PC's processor gives.
# DLLs load each other in their start functions, exceptions are offered,
# continued and unwound, and windows' procedures call as deep as they can.
set(nested_libraries NESTM.DLL NESTN.DLL NESTP.DLL NESTF.DLL)
list(TRANSFORM nested_libraries PREPEND "${CMAKE_BINARY_DIR}/tests/fixtures/lib/")
engine_w32_test(dlls app_nest 0
    LIBRARIES ${nested_libraries}
    EXPECT "APP_STDOUT: SELF=f.f" "APP_STDOUT: ATTACH=n(p)m" "APP_STDOUT: DETACH=MNP"
    REJECT "USER_EXCEPTION:")
engine_w32_test(seh_dispatch app_seh_dispatch 4183425535)
engine_w32_test(seh_continue app_seh_continue 4183425031)
engine_w32_test(seh_unwind app_seh_unwind 4183426047)
if(FOREVER95_GUI)
    engine_w32_test(windows app_user_windows 4183429119 REJECT "USER_EXCEPTION:")

    # DirectDraw's blits with the DLL that a program on an engine has, whose
    # pixels W32HOST moves: every check of ddraw.blit's, and how little a copy
    # takes, which it does not where the program's own code moves them.
    forever95_build_pe_fixture(
        NAME app_ddraw_price
        SOURCE app_ddraw_price.c
        DEF kernel32_ddraw_price.def
        LIBRARIES ddraw_ddraw_price.def
        PROFILE minimal
        INCLUDES "${CMAKE_SOURCE_DIR}/programs/include"
        OUT_VARIABLE program_file)
    engine_w32_test(ddraw_blit app_ddraw_blit 4183427071
        LIBRARIES "${engine_ddraw}" REJECT "USER_EXCEPTION:")
    engine_w32_test(ddraw_price app_ddraw_price 1
        GUEST_TIME
        ARGS "400"
        LIBRARIES "${engine_ddraw}"
        EXPECT "APP_STDOUT: PRICE: pixels=" REJECT "USER_EXCEPTION:")
endif()
