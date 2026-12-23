# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# forever95_build_netbsd compiles NetBSD's network stack (third_party/netbsd,
# ADR-696) and what of ours is code of its kernel's, components/tcpip/netbsd,
# into one object for a component (ADR-697). OUT_VARIABLE is that object, NAME
# its folder; DEFINES are more of NetBSD's options, for a variant.
#
# NetBSD's own build makes a library of each part and gives every name a prefix,
# so that they stay apart from its host's. Here all is one object whose names
# end inside it, but for the door's (components/tcpip/stack.h).

set(FOREVER95_NETBSD_DIR "${CMAKE_SOURCE_DIR}/third_party/netbsd")
set(FOREVER95_NETBSD_LAYER "${CMAKE_SOURCE_DIR}/components/tcpip/netbsd")

# Pinned, and compiled only as part of another file, or by another rule.
set(FOREVER95_NETBSD_NOT_ALONE
    sys/kern/syscalls_autoload.c
    sys/net/rtsock_shared.c)

# NetBSD builds its own with a compiler of its own choosing, whose warnings are its business.
set(FOREVER95_NETBSD_THEIR_WARNINGS -w)
set(FOREVER95_NETBSD_OUR_WARNINGS
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-sign-compare
    -Werror=implicit-function-declaration)

# What of ours is code of the kernel's, and sees its headers.
set(FOREVER95_NETBSD_OURS atomics.c config.c if_card.c log_bound.c pool_round.c rumpuser.c
    rumpuser_locks.c stack.c)

# The compiler's own names for two types are long's; NetBSD's functions are
# declared with int in one place and with the types in another.
set(FOREVER95_NETBSD_FLAGS
    -march=i386
    -m32
    -mpreferred-stack-boundary=2
    -mincoming-stack-boundary=2
    -O2
    -std=gnu99
    -nostdinc
    -ffreestanding
    -fno-strict-aliasing
    -fno-delete-null-pointer-checks
    -fno-common
    -fno-stack-protector
    -fno-pic
    -fno-pie
    -ffunction-sections
    -fdata-sections
    -U__INT32_TYPE__ -D__INT32_TYPE__=int
    -U__UINT32_TYPE__ -D__UINT32_TYPE__=unsigned
    -U__INTPTR_TYPE__ -D__INTPTR_TYPE__=int
    -U__UINTPTR_TYPE__ -D__UINTPTR_TYPE__=unsigned
    -imacros "${FOREVER95_NETBSD_LAYER}/include/opt_forever95.h")

function(forever95_build_netbsd)
    cmake_parse_arguments(NETBSD "" "NAME;OUT_VARIABLE" "DEFINES" ${ARGN})

    set(dir "${CMAKE_BINARY_DIR}/netbsd")
    set(record "${FOREVER95_NETBSD_DIR}/SOURCE.txt")

    # The sources are those the record pins, so a file taken or left out with
    # tools/netbsd_sync.py is built or not without another list.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${record}")
    file(STRINGS "${record}" pins REGEX "^sha256 [0-9a-f]+ sys/|^sha256 [0-9a-f]+ common/")
    set(files "")
    set(sources "")
    foreach(pin IN LISTS pins)
        string(REGEX REPLACE "^sha256 [0-9a-f]+ " "" name "${pin}")
        list(APPEND files "${FOREVER95_NETBSD_DIR}/${name}")
        if(name MATCHES "\\.[cS]$" AND NOT name IN_LIST FOREVER95_NETBSD_NOT_ALONE)
            list(APPEND sources "${FOREVER95_NETBSD_DIR}/${name}")
        endif()
    endforeach()

    # The names NetBSD's headers know the machine's by.
    file(MAKE_DIRECTORY "${dir}/include")
    foreach(link IN ITEMS machine=i386 i386=i386 x86=x86)
        string(REGEX MATCH "^(.*)=(.*)$" matched "${link}")
        set(name "${CMAKE_MATCH_1}")
        set(headers "${FOREVER95_NETBSD_DIR}/sys/arch/${CMAKE_MATCH_2}/include")
        if(NOT EXISTS "${dir}/include/${name}")
            file(CREATE_LINK "${headers}" "${dir}/include/${name}" SYMBOLIC)
        endif()
    endforeach()

    # What config(1) writes for each device a kernel is built without.
    foreach(device IN ITEMS agr bridge carp gif lagg pppoe vlan wg)
        string(TOUPPER "${device}" count)
        forever95_write_if_changed("${dir}/include/${device}.h" "#define N${count} 0\n")
    endforeach()

    if(NOT TARGET netbsd_verified)
        add_custom_command(
            OUTPUT "${dir}/verified"
            COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_SOURCE_DIR}/tools/third_party.py" verify
                    "${record}"
            COMMAND ${CMAKE_COMMAND} -E touch "${dir}/verified"
            DEPENDS "${record}" ${files} "${CMAKE_SOURCE_DIR}/tools/third_party.py"
            COMMENT "Checking NetBSD's files against their pins"
            VERBATIM)
        add_custom_target(netbsd_verified DEPENDS "${dir}/verified")
    endif()

    set(target netbsd_${NETBSD_NAME})
    set(sys "${FOREVER95_NETBSD_DIR}/sys")
    set(libc "${FOREVER95_NETBSD_DIR}/common/lib/libc")
    list(TRANSFORM FOREVER95_NETBSD_OURS PREPEND "${FOREVER95_NETBSD_LAYER}/" OUTPUT_VARIABLE layer)
    set_source_files_properties(${sources} PROPERTIES
        COMPILE_OPTIONS "${FOREVER95_NETBSD_THEIR_WARNINGS}")
    set_source_files_properties(${layer} PROPERTIES
        COMPILE_OPTIONS "${FOREVER95_NETBSD_OUR_WARNINGS}")
    add_library(${target} OBJECT ${sources} ${layer})
    add_dependencies(${target} netbsd_verified)
    target_compile_options(${target} PRIVATE ${FOREVER95_NETBSD_FLAGS}
        "$<$<COMPILE_LANGUAGE:ASM>:-D_LOCORE>")
    target_compile_definitions(${target} PRIVATE _RUMPKERNEL ${NETBSD_DEFINES})
    # Only what is meant to stand in for a header of NetBSD's comes before
    # them: one of ours with the name of one of theirs would do so unasked, as
    # components/tcpip/arp.h would for the one that says there is ARP.
    target_include_directories(${target} PRIVATE
        "${FOREVER95_NETBSD_LAYER}/include"
        "${dir}/include"
        "${FOREVER95_NETBSD_DIR}/common/include"
        "${sys}/rump/include"
        "${sys}/rump/include/opt"
        "${sys}/arch"
        "${sys}"
        "${sys}/rump/librump/rumpkern"
        "${sys}/lib/libkern"
        "${libc}/stdlib"
        "${libc}/string"
        "${libc}/hash/sha3"
        "${FOREVER95_NETBSD_DIR}/common/lib/libprop"
        "${CMAKE_SOURCE_DIR}/components/include"
        "${FOREVER95_NETBSD_LAYER}"
        "${CMAKE_SOURCE_DIR}/components/tcpip")
    target_include_directories(${target} SYSTEM PRIVATE "${sys}/sys")

    set(all "${dir}/${NETBSD_NAME}_all.o")
    set(object "${dir}/${NETBSD_NAME}.o")
    add_custom_command(
        OUTPUT "${object}"
        COMMAND "${CMAKE_LINKER}" -m elf_i386 -r -o "${all}" "$<TARGET_OBJECTS:${target}>"
        COMMAND "${CMAKE_OBJCOPY}" --wildcard "--keep-global-symbol=stack_*" "${all}" "${object}"
        COMMAND ${CMAKE_COMMAND} -E rm -f "${all}"
        DEPENDS ${target} "$<TARGET_OBJECTS:${target}>"
        COMMENT "Making one object of NetBSD's network stack, ${NETBSD_NAME}"
        COMMAND_EXPAND_LISTS
        VERBATIM)
    set_source_files_properties("${object}" PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
    set(${NETBSD_OUT_VARIABLE} "${object}" PARENT_SCOPE)
endfunction()
