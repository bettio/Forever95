# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# The x86 engines, which take a real processor's place under the hosts, tried
# on the machine that builds them: no kernel and no QEMU. A runner of its own,
# since an engine is somebody else's code, compiled as they mean it to be.
if(NOT FOREVER95_HOST_CC)
    return()
endif()
include("${CMAKE_SOURCE_DIR}/cmake/Engine.cmake")

set(engine_test_binary "${CMAKE_CURRENT_BINARY_DIR}/engine_tests_runner")
set(engine_test_sources
    "${CMAKE_SOURCE_DIR}/tests/host/host_test.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/engine_main.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_tiny386.c")
set(engine_test_suites tiny386)

# Compiled in one command with no dependency file, as tests/host is.
file(GLOB engine_test_headers CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/tests/host/host_test.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.h")
add_custom_command(
    OUTPUT "${engine_test_binary}"
    COMMAND "${FOREVER95_HOST_CC}" -std=c11 -Wall -Wextra -O2 -g
            -I "${tiny386_dir}"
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
