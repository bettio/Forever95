# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# The x86 engines, which take a real processor's place under the hosts, tried
# on the machine that builds them: no kernel and no QEMU. A runner of its own,
# since an engine is somebody else's code, compiled as they mean it to be.
include("${CMAKE_SOURCE_DIR}/cmake/Engine.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/doshost.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/w16host.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/ddraw.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/w32host.cmake")
if(NOT FOREVER95_HOST_CC)
    return()
endif()

set(engine_test_binary "${CMAKE_CURRENT_BINARY_DIR}/engine_tests_runner")
set(engine_test_sources
    "${CMAKE_SOURCE_DIR}/programs/engine/tiny386.c"
    "${CMAKE_SOURCE_DIR}/programs/ddraw/ddraw_blit.c"
    "${CMAKE_SOURCE_DIR}/programs/ddraw/ddraw_clip.c"
    "${CMAKE_SOURCE_DIR}/programs/ddraw/ddraw_rows.c"
    "${CMAKE_SOURCE_DIR}/programs/w32host/native.c"
    "${CMAKE_SOURCE_DIR}/tests/host/host_test.c"
    "${CMAKE_SOURCE_DIR}/programs/vmhost/cpu.c"
    "${CMAKE_SOURCE_DIR}/programs/vmhost/decode16.c"
    "${CMAKE_SOURCE_DIR}/programs/vmhost/emulated.c"
    "${CMAKE_SOURCE_DIR}/programs/vmhost/protected.c"
    "${CMAKE_SOURCE_DIR}/programs/vmhost/real.c"
    "${CMAKE_SOURCE_DIR}/programs/vmhost/segments.c"
    "${CMAKE_SOURCE_DIR}/kernel/arch/i386/ldt_check.c"
    "${CMAKE_SOURCE_DIR}/tests/host/vmhost_fake.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/engine_main.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/libc_renamed.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/native.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_engine.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_flat.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_libc.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_trust.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_native.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_plain.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_program.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_protected.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_real.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_recorded.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_tiny386.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_updates.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_w32host.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_x87.c")
set(engine_test_suites tiny386 interface real protected libc plain flat updates x87 w32host native
    trust table)

# Compiled in one command with no dependency file, as tests/host is.
file(GLOB engine_test_headers CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/programs/ddraw/ddraw_*.h"
    "${CMAKE_SOURCE_DIR}/programs/engine/include/*.h"
    "${CMAKE_SOURCE_DIR}/programs/engine/libc/*.[ch]"
    "${CMAKE_SOURCE_DIR}/programs/include/*.h"
    "${CMAKE_SOURCE_DIR}/programs/vmhost/plain.[ch]"
    "${CMAKE_SOURCE_DIR}/programs/vmhost/on_engine*.c"
    "${CMAKE_SOURCE_DIR}/programs/vmhost/include/*.h"
    "${CMAKE_SOURCE_DIR}/programs/w32host/*.[ch]"
    "${CMAKE_SOURCE_DIR}/programs/w32host/include/*.h"
    "${CMAKE_SOURCE_DIR}/kernel/arch/i386/ldt_check.h"
    "${CMAKE_SOURCE_DIR}/tests/host/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.h")
add_custom_command(
    OUTPUT "${engine_test_binary}"
    COMMAND "${FOREVER95_HOST_CC}" -std=c11 -Wall -Wextra -O2 -g ${tiny386_table}
            -I "${tiny386_dir}"
            -I "${CMAKE_SOURCE_DIR}/programs/engine/include"
            -I "${CMAKE_SOURCE_DIR}/programs/vmhost/include"
            -I "${CMAKE_SOURCE_DIR}/programs/vmhost"
            -I "${CMAKE_SOURCE_DIR}/programs/w32host"
            -I "${CMAKE_SOURCE_DIR}/programs/w32host/include"
            -I "${CMAKE_SOURCE_DIR}/programs/ddraw"
            -I "${CMAKE_SOURCE_DIR}/programs/include"
            -I "${CMAKE_SOURCE_DIR}/kernel/arch/i386"
            -I "${CMAKE_SOURCE_DIR}/tests/host"
            -o "${engine_test_binary}" ${engine_test_sources} "${tiny386_host_object}" -lm
    DEPENDS ${engine_test_sources} ${engine_test_headers} "${tiny386_host_object}"
    COMMENT "Building the x86 engines' tests"
    VERBATIM)
add_custom_target(engine_tests ALL DEPENDS "${engine_test_binary}")

foreach(suite IN LISTS engine_test_suites)
    add_test(NAME host.engine_${suite} COMMAND "${engine_test_binary}" "${suite}")
    set_tests_properties(host.engine_${suite} PROPERTIES LABELS "host;engine")
endforeach()

# A program for a guest, by the kernel's own compiler: its bytes alone.
set(engine_guest "${CMAKE_CURRENT_BINARY_DIR}/sums.bin")
add_custom_command(
    OUTPUT "${engine_guest}"
    COMMAND "${CMAKE_C_COMPILER}" -march=i386 -mfpmath=387 -std=gnu11 -O2 -Wall -Wextra -Werror
            -ffreestanding -fno-pic -fno-tree-loop-distribute-patterns
            -fno-asynchronous-unwind-tables -nostdlib -static -Wl,--build-id=none
            -Wl,--no-warn-rwx-segments -Wl,-T,${CMAKE_CURRENT_SOURCE_DIR}/guest/flat.ld
            -o "${engine_guest}.elf" "${CMAKE_CURRENT_SOURCE_DIR}/guest/sums.c" -lgcc
    COMMAND "${CMAKE_OBJCOPY}" -O binary "${engine_guest}.elf" "${engine_guest}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/guest/sums.c" "${CMAKE_CURRENT_SOURCE_DIR}/guest/flat.ld"
    COMMENT "Building the engines' guest program"
    VERBATIM)
add_custom_target(engine_guest_program ALL DEPENDS "${engine_guest}")
add_test(NAME host.engine_program COMMAND "${engine_test_binary}" program "${engine_guest}")
set_tests_properties(host.engine_program PROPERTIES LABELS "host;engine")

# What an Intel 386 did with 106,776 single instructions: public data, but too
# large for git (tools/real386_cases.py fetches it).
forever95_local_binary(engine_recorded_cases "real386/cases.bin"
    "cb2e3f545d4fe768a9ac94e167c16ffee3fb8a8499ad915c6d1bb5fe5dbd0b70")
if(engine_recorded_cases)
    add_test(NAME host.engine_recorded
        COMMAND "${engine_test_binary}" recorded "${engine_recorded_cases}")
    set_tests_properties(host.engine_recorded PROPERTIES LABELS "host;engine;local")
else()
    message(STATUS "no results of a real 386 in local/real386, host.engine_recorded is left out")
endif()

# DOSHOST's own layers over an engine, in a process of this machine
# (dos_box.c), each file of theirs that asks nothing of Windows.
set(engine_box "${CMAKE_CURRENT_BINARY_DIR}/dos_box")
set(engine_box_sources "${CMAKE_CURRENT_SOURCE_DIR}/dos_box.c"
    "${CMAKE_SOURCE_DIR}/programs/engine/tiny386.c"
    "${CMAKE_SOURCE_DIR}/kernel/arch/i386/ldt_check.c")
foreach(part bios cmos cpu decode16 dma dos_dirs dos_files dos_memory dos_process dos_searches dpmi
        dpmi_calls dpmi_dos dpmi_exec dpmi_faults dpmi_interrupts dpmi_levels dpmi_memory dpmi_real
        dpmi_segments emulated keyboard load machine mouse multiplex packet pc protected real
        segments services soundblaster xms)
    list(APPEND engine_box_sources "${CMAKE_SOURCE_DIR}/programs/vmhost/${part}.c")
endforeach()
file(GLOB engine_box_headers CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/programs/vmhost/*.h")
add_custom_command(
    OUTPUT "${engine_box}"
    COMMAND "${FOREVER95_HOST_CC}" -std=c11 -Wall -Wextra -O2 -g ${tiny386_table}
            -I "${CMAKE_SOURCE_DIR}/programs/engine/include"
            -I "${CMAKE_SOURCE_DIR}/programs/vmhost/include"
            -I "${CMAKE_SOURCE_DIR}/programs/vmhost" -I "${tiny386_dir}"
            -I "${CMAKE_SOURCE_DIR}/kernel/arch/i386"
            -o "${engine_box}" ${engine_box_sources} "${tiny386_host_object}" -lm
    DEPENDS ${engine_box_sources} ${engine_box_headers} ${engine_test_headers}
            "${tiny386_host_object}"
    COMMENT "Building the DOS box over an engine"
    VERBATIM)
add_custom_target(engine_dos_box ALL DEPENDS "${engine_box}")

# engine_dos_test(NAME PROGRAM EXIT_CODE ...) runs one of tests/dos's programs in
# the box; tests/tools/test_engine_dos.py says what the rest means.
function(engine_dos_test name program exit_code)
    add_test(NAME host.engine_dos_${name}
        COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_engine_dos.py"
                "${engine_box}" "${CMAKE_BINARY_DIR}/dos/${program}" "${exit_code}" ${ARGN})
    set_tests_properties(host.engine_dos_${name} PROPERTIES LABELS "host;engine" TIMEOUT 30)
endfunction()

engine_dos_test(hello_com HELLO.COM 7 --line "Hello, world!")
engine_dos_test(hello_exe HELLO.EXE 8 --line "Hello, world!")
engine_dos_test(vectors VECTORS.COM 127 --stub "DOS!INT21.26" --stub "DOS!INT7A")
engine_dos_test(control CONTROL.COM 63)
engine_dos_test(capital CAPITAL.COM 15)

# What Windows 95's DOS box answered these in D1 and D3, with the masks of the
# same programs' runs under QEMU (tests/CMakeLists.txt says what each is). Two
# are the engine's own, for in both Windows 95 ran on QEMU and not on a
# processor: a CS that IRET loads has its descriptor marked; and an access past
# a segment's limit, or through a null selector, or a write to code, is a fault.
if(FOREVER95_CAN_BUILD_NE_FIXTURES)
    set(expect "${CMAKE_SOURCE_DIR}/tests/dos/expect")
    set(marked_cs --mask "(of=cs[|].*rights=[0-9A-F]+)[AB][|]" "\\1*|")

    engine_dos_test(memory D1MEM.EXE 0 --expect "${expect}/D1MEM.txt")
    engine_dos_test(environment D1ENV.EXE 0 --tail "a b c" --expect "${expect}/D1ENV.txt")
    engine_dos_test(entry_com D1ENTC.COM 0 --tail "a b c" --expect "${expect}/D1ENTC.txt")
    engine_dos_test(ticks D1TMR.EXE 0 --expect "${expect}/D1TMR.txt")
    engine_dos_test(xms D3XMS.EXE 0 --expect "${expect}/D3XMS.txt")
    engine_dos_test(dpmi_timer D3TMR.EXE 0 --tail "/B:32 /T" --expect "${expect}/D3TMR.txt")
    # These two are ours alone, and never ran on Windows 95: their lines are what
    # they have to find. HIGH's loop is over before the box's clock has made its
    # eight ticks.
    engine_dos_test(timer INSTEP.EXE 0 --expect "${expect}/INSTEP.txt")
    engine_dos_test(high HIGH.EXE 0 --tail /W --expect "${expect}/HIGH.txt"
        --mask "(:ticks[|]seen=)[01]" "\\1*")

    foreach(bits IN ITEMS 16 32)
        set(client --tail "/B:${bits} /T" --mask "bits=${bits}" "bits=*")

        engine_dos_test(dpmi_entry${bits} D3ENTRY.EXE 0 ${client}
            --expect "${expect}/D3ENTRY${bits}.txt" ${marked_cs}
            --mask "esp_high=[0-9A-F]+" "esp_high=*"
            --mask "(:environment.*)limit=[0-9A-F]+" "\\1limit=*")
        engine_dos_test(dpmi_sel${bits} D3SEL.EXE 0 ${client}
            --expect "${expect}/D3SEL${bits}.txt"
            --mask "(:alias.*)ax=[0-9A-F]+[4C]$" "\\1ax=rpl0"
            --mask "(:alias.*)ax=[0-9A-F]+[7F]$" "\\1ax=rpl3")
        engine_dos_test(dpmi_int${bits} D3INT.EXE 0 ${client}
            --expect "${expect}/D3INT${bits}.txt"
            --mask "(:frame.*[|]vif=[0-9A-F]+[|])if=[01]" "\\1if=*"
            --mask "(:state.*[|])if=[01]" "\\1if=*"
            --mask "(:held[|])clock=[01]" "\\1clock=*")
        engine_dos_test(dpmi_real${bits} D3REAL.EXE 0 ${client} --expect "${expect}/D3REAL.txt"
            --mask "reserved=[0-9A-F]+" "reserved=*"
            --mask "(:callback_ds.*rights=00F)[23](.*base=).*" "\\1*\\2*"
            --mask "(:callback_entered.*[|])if=[01]" "\\1if=*")
        engine_dos_test(dpmi_exc${bits} D3EXC.EXE 0 ${client} --expect "${expect}/D3EXC.txt"
            --stub "DOS!INT31.0B00" --leave-out "of=(stack|limit|null|code)"
            --mask "(vector=0[013456][|]error=)[0-9A-F]+" "\\1*"
            --mask "(of=absent[|]vector=0B[|]error=00B)[4C]" "\\1*"
            --mask "(:watching[|]).*" "\\1*")
        engine_dos_test(dpmi_info${bits} D3INFO.EXE 0 ${client} --expect "${expect}/D3INFO.txt"
            --stub "DOS!INT4B" --stub "DOS!INT31.0B00" --stub "DOS!INT31.0B01"
            --stub "DOS!INT31.0B02" --stub "DOS!INT31.0B03"
            --mask "(real[|]of=2f_4310[|]cf=0[|]ax=4310[|]bx=)[0-9A-F]+" "\\1*"
            --mask "(of=15_e801[|]).*" "\\1*" --mask "(int_4b[|]).*" "\\1*"
            --mask "(of=4b_8102[|]).*" "\\1*" --mask "(vendor_0100[|]by=168a[|]).*" "\\1*"
            --mask "(watch_set[|]).*" "\\1*")
        engine_dos_test(dpmi_mem${bits} D3MEM.EXE 0 ${client} --expect "${expect}/D3MEM${bits}.txt"
            --mask "(:dos_(?:smaller|larger)[|]of=[0-9a-f]+[|]cf=0[|])ax=[0-9A-F]+" "\\1ax=*"
            --mask "(:block_.*zero)=[01]" "\\1=*" --mask "fff0=[0-9A-F]+" "fff0=*"
            --mask "(:physical[|]of=00200000[|])cf=[01]" "\\1cf=*"
            --mask "(:int21_49[|]of=1[08]00[|]).*" "\\1*")
    endforeach()
endif()

# A 32-bit program behind DOS/32A, which has no file to write here and no VESA.
if(FOREVER95_DOS_EXTENDER)
    engine_dos_test(extender D3LE32A.EXE 55 --tail /T --session
        --expect "${CMAKE_SOURCE_DIR}/tests/dos/expect/SESSION_EXTENDER.txt" ${marked_cs}
        --stub "DOS!INT10" --stub "DOS!INT33" --leave-out ":(create|write|read|delete|vesa)[|]")
endif()
