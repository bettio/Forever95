# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# forever95_local_binary (cmake/HistoricalBinaries.cmake), held by cmake -P in
# a directory of its own: a file that is not there gives nothing, quietly; one
# with other bytes than those pinned gives nothing, with a warning; one with
# the pinned bytes gives its path.
#
#   cmake -DMODULE=<cmake/HistoricalBinaries.cmake> -DWORK=<empty dir> -P test_local_binary.cmake

include("${MODULE}")

# The function looks under local/ of the source directory, which here is WORK.
set(CMAKE_SOURCE_DIR "${WORK}")

if(DEFINED CASE)
    forever95_local_binary(found "${CASE}" "${PINNED}")
    message("found=[${found}]")
    return()
endif()

file(REMOVE_RECURSE "${WORK}/local")
file(WRITE "${WORK}/local/sys/A.DLL" "the pinned bytes")
file(SHA256 "${WORK}/local/sys/A.DLL" pinned)
file(WRITE "${WORK}/local/sys/B.DLL" "other bytes")

set(failures 0)

# Each case in a run of its own, so that what it prints can be read back.
function(expect what case wanted_found wanted_warning)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -DMODULE=${MODULE} -DWORK=${WORK} -DCASE=${case}
                -DPINNED=${pinned} -P "${CMAKE_CURRENT_LIST_FILE}"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE out
        ERROR_VARIABLE err)
    set(said "${out}${err}")
    string(FIND "${said}" "found=[${wanted_found}]" at_found)
    string(FIND "${said}" "CMake Warning" at_warning)
    if(NOT result EQUAL 0 OR at_found EQUAL -1 OR
       (wanted_warning AND at_warning EQUAL -1) OR (NOT wanted_warning AND NOT at_warning EQUAL -1))
        message("FAIL ${what}: ${said}")
        math(EXPR count "${failures} + 1")
        set(failures ${count} PARENT_SCOPE)
    endif()
endfunction()

expect("a missing file" "sys/C.DLL" "" FALSE)
expect("other bytes" "sys/B.DLL" "" TRUE)
expect("the pinned bytes" "sys/A.DLL" "${WORK}/local/sys/A.DLL" FALSE)

file(REMOVE_RECURSE "${WORK}/local")

if(failures EQUAL 0)
    message("local_binary: PASS")
else()
    message("local_binary: FAIL")
endif()
