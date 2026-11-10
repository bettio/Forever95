# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# Native components (ADR-176), in every tree: each links the runtime, which
# is Microkit's interface, sDDF's operating system layer and the event loop
# over the kernel's component calls.

add_library(forever95_component_runtime OBJECT
    runtime/crt0.S
    runtime/calls.c
    runtime/microkit.c
    runtime/sddf.c
    runtime/string.c)
target_include_directories(forever95_component_runtime PUBLIC include runtime)
target_compile_options(forever95_component_runtime PUBLIC ${FOREVER95_COMPONENT_FLAGS})
set_source_files_properties(runtime/string.c PROPERTIES
    COMPILE_OPTIONS -fno-tree-loop-distribute-patterns)

forever95_build_component(
    NAME hello.elf
    DIRECTORY hello
    SOURCES hello.c
    OUT_VARIABLE hello)
set(FOREVER95_COMPONENT_HELLO "${hello}" PARENT_SCOPE)

# Components the tests boot, each holding one rule of the component calls.
forever95_build_component(
    NAME win32_call.elf
    DIRECTORY tests
    SOURCES win32_call.c
    OUT_VARIABLE win32_call)
set(FOREVER95_COMPONENT_WIN32_CALL "${win32_call}" PARENT_SCOPE)
forever95_build_component(
    NAME scribble.elf
    DIRECTORY tests
    SOURCES scribble.c
    OUT_VARIABLE scribble)
set(FOREVER95_COMPONENT_SCRIBBLE "${scribble}" PARENT_SCOPE)
forever95_build_component(
    NAME modread.elf
    DIRECTORY tests
    SOURCES modread.c test_print.c
    OUT_VARIABLE modread)
set(FOREVER95_COMPONENT_MODREAD "${modread}" PARENT_SCOPE)

foreach(component IN ITEMS ping pong late raw_notify server client kick raw_call writer reader
                          vandal queue_server queue_client doomed stuck toyfs)
    forever95_build_component(
        NAME ${component}.elf
        DIRECTORY tests
        SOURCES ${component}.c test_print.c
        OUT_VARIABLE ${component})
endforeach()

# The RAM disk (ADR-180), which serves the disk a boot carries.
forever95_build_component(
    NAME ramdisk.elf
    DIRECTORY ramdisk
    SOURCES ramdisk.c disk_image.c
    OUT_VARIABLE ramdisk)
set(FOREVER95_COMPONENT_RAMDISK "${ramdisk}" PARENT_SCOPE)
forever95_build_component(
    NAME blkclient.elf
    DIRECTORY tests
    SOURCES blkclient.c test_print.c
    OUT_VARIABLE blkclient)
forever95_build_disk(
    NAME blocks
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/blocks.txt"
    OUT_VARIABLE blocks_disk)
set(FOREVER95_DISK_BLOCKS "${blocks_disk}" PARENT_SCOPE)

# Start lists the tests boot (ADR-177).
forever95_build_system(
    NAME hello
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/hello.system"
    COMPONENTS "${hello}")
forever95_build_system(
    NAME order
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/order.system"
    COMPONENTS "${hello}" "${win32_call}")
forever95_build_system(
    NAME notify
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/notify.system"
    COMPONENTS "${ping}" "${pong}" "${late}" "${raw_notify}")
forever95_build_system(
    NAME ppc
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/ppc.system"
    COMPONENTS "${server}" "${client}" "${kick}" "${raw_call}")
forever95_build_system(
    NAME regions
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/regions.system"
    COMPONENTS "${writer}" "${reader}" "${vandal}"
    SECTIONS "reader:.test_config=${CMAKE_CURRENT_SOURCE_DIR}/tests/reader_config.txt")
forever95_build_system(
    NAME stuck
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/stuck.system"
    COMPONENTS "${doomed}" "${stuck}")
forever95_build_system(
    NAME queue
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/queue.system"
    COMPONENTS "${queue_server}" "${queue_client}")
forever95_build_system(
    NAME ramdisk
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/ramdisk.system"
    COMPONENTS "${ramdisk}" "${blkclient}")
forever95_build_system(
    NAME toyfs
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/toyfs.system"
    COMPONENTS "${toyfs}")
