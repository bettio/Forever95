# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# A few fixtures cannot be built here at all: they are what Visual C++ 2.0
# produced inside Windows 95, and a rebuild differs from them in its link
# timestamp. Those bytes are the thing under test, so they are pinned by hash
# rather than trusted by path.

# forever95_historical_binary checks one preserved binary and returns its path.
#
# The hash is required twice, here and in META/SHA256SUMS beside the reference
# build, and the file has to match both. Replacing a binary then means changing
# the bytes, the record that came with them and the test that uses them
# together, which is the point: none of the three should drift on its own.
function(forever95_historical_binary out_var path expected_sha256)
    set(binary "${CMAKE_SOURCE_DIR}/${path}")

    if(NOT EXISTS "${binary}")
        message(FATAL_ERROR "historical binary ${path} is missing")
    endif()

    file(SHA256 "${binary}" actual_sha256)

    if(NOT actual_sha256 STREQUAL expected_sha256)
        message(FATAL_ERROR
            "historical binary ${path} has SHA-256 ${actual_sha256}, "
            "expected ${expected_sha256}")
    endif()

    # BIN/X.EXE is listed in ../META/SHA256SUMS as "<hash>  BIN/X.EXE".
    get_filename_component(bin_dir "${binary}" DIRECTORY)
    get_filename_component(reference_dir "${bin_dir}" DIRECTORY)
    get_filename_component(bin_name "${bin_dir}" NAME)
    get_filename_component(file_name "${binary}" NAME)

    file(STRINGS "${reference_dir}/META/SHA256SUMS" recorded
        REGEX "^${expected_sha256}  ${bin_name}/${file_name}$")

    if(NOT recorded)
        message(FATAL_ERROR
            "historical binary ${path} is not recorded with SHA-256 "
            "${expected_sha256} in its reference build's META/SHA256SUMS")
    endif()

    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${binary}")

    set(${out_var} "${binary}" PARENT_SCOPE)
endfunction()

# The programs of the W95T suite that Visual C++ 2.0 linked with its C runtime.
# That runtime is Microsoft's, so they are not in the tree: a local copy has
# them, under local/apps/w95t, and without it whatever needs one is left out.
set(FOREVER95_W95T_UNPUBLISHED
    C01ML C02MT C03MD C04ARGV C05ENV C06STR C07HEAP C09FMT C11CPP C13EMPTY
    C14HELLO Q100CXX TSTRUN VISRUN)

# forever95_local_binary checks a binary that is not ours to publish, which
# only a local copy holds, under local/, and returns its path, or nothing.
#
# Without it, whatever needs it is left out quietly, as a fresh checkout has
# none of these. Other bytes than the ones pinned leave it out too, with a
# warning: they are not what its tests were held against.
function(forever95_local_binary out_var path expected_sha256)
    set(binary "${CMAKE_SOURCE_DIR}/local/${path}")
    set(${out_var} "" PARENT_SCOPE)

    if(NOT EXISTS "${binary}")
        return()
    endif()

    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${binary}")
    file(SHA256 "${binary}" actual_sha256)

    if(NOT actual_sha256 STREQUAL expected_sha256)
        message(WARNING
            "local/${path} has SHA-256 ${actual_sha256}, not the ${expected_sha256} "
            "its tests were held against, so they are left out")
        return()
    endif()

    set(${out_var} "${binary}" PARENT_SCOPE)
endfunction()
