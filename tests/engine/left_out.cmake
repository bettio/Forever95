# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# The tests that a tree with an engine (FOREVER95_ENGINE) does not run, each for
# a reason that no engine can mend. ctest names them as disabled, so whatever is
# red in that tree is news. Every other tree runs them all.
#
# engine_leaves_out(<test> <why>) leaves one out, with its twin on a 486. A test
# that there is not stops the configuration: under a new name it would be red.
function(engine_leaves_out test why)
    if(NOT TEST ${test})
        message(FATAL_ERROR "left_out.cmake: there is no test ${test}, which is left out: ${why}")
    endif()
    foreach(one IN ITEMS ${test} ${test}.486)
        if(TEST ${one})
            set_tests_properties(${one} PROPERTIES DISABLED TRUE)
        endif()
    endforeach()
    message(STATUS "Not run on an engine: ${test}, ${why}")
endfunction()

# Of all programs only DOSHOST.EXE and W16HOST.EXE have descriptors of their own,
# by private calls, and those two run their guests on an engine themselves
# (ADR-955, ADR-958). In a tree with an engine W32HOST would have to run 16-bit
# code that no Win32 program has.
set(own_descriptors "a program with a descriptor table of its own, as the VM hosts alone have")
engine_leaves_out(process.ldt "${own_descriptors}")
engine_leaves_out(process.ldt_fault "${own_descriptors}")
engine_leaves_out(process.ldt_fault_lost "${own_descriptors}")

# The engine is a 486 (ADR-950).
engine_leaves_out(sched.sse "a program with SSE's registers, which a 486 has not")

# It masks the timer, and goes by which of its threads is the first to call the
# kernel; W32HOST may have a question of its own before that.
engine_leaves_out(sched.kernel_lock "it counts on each thread's first call being the program's")

if(FOREVER95_GUI)
    engine_leaves_out(gui.vm_pm16 "${own_descriptors}")
    engine_leaves_out(gui.draw_speed "it holds drawing to a PC's speed")
endif()
