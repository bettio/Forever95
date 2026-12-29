# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# forever95_refuse_release (cmake/Release.cmake), held in a project of its own
# with one release and that one refused: the default build does not meet it;
# release-part and releases fail and say why; release/ is not there after. And
# forever95_add_release in a tree with Windows 95's assets, which stops CMake
# at a release meant to be shared and lets a LOCAL one be; and in a tree where
# 16-bit programs run on an engine, which makes neither, whatever is asked of it.
#
#   cmake -DMODULE=<cmake/Release.cmake> -DWORK=<folder> -DGENERATOR=<generator>
#         -DMAKE_PROGRAM=<ninja> -P test_release_refused.cmake

set(reason "a part of it is missing")
set(failures 0)

function(expect what)
    if(NOT (${ARGN}))
        message("FAIL ${what}")
        math(EXPR count "${failures} + 1")
        set(failures ${count} PARENT_SCOPE)
    endif()
endfunction()

file(REMOVE_RECURSE "${WORK}")
file(WRITE "${WORK}/CMakeLists.txt"
     "cmake_minimum_required(VERSION 3.21)\n"
     "project(refused LANGUAGES NONE)\n"
     "include(\"${MODULE}\")\n"
     "forever95_refuse_release(part \"${reason}\")\n")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -S "${WORK}" -B "${WORK}/build" -G "${GENERATOR}"
            "-DCMAKE_MAKE_PROGRAM=${MAKE_PROGRAM}"
    RESULT_VARIABLE result OUTPUT_VARIABLE said ERROR_VARIABLE said)
expect("the project is configured: ${said}" result EQUAL 0)

execute_process(COMMAND "${CMAKE_COMMAND}" --build "${WORK}/build"
                RESULT_VARIABLE result OUTPUT_VARIABLE said ERROR_VARIABLE said)
string(FIND "${said}" "${reason}" at)
expect("the default build does not meet it: ${said}" result EQUAL 0 AND at EQUAL -1)
foreach(target IN ITEMS release-part releases)
    execute_process(COMMAND "${CMAKE_COMMAND}" --build "${WORK}/build" --target ${target}
                    RESULT_VARIABLE result OUTPUT_VARIABLE said ERROR_VARIABLE said)
    string(FIND "${said}" "release-part is not made: ${reason}" at)
    expect("${target} says why and fails: ${said}" NOT result EQUAL 0 AND at GREATER -1)
endforeach()
expect("nothing is written for it" NOT EXISTS "${WORK}/build/release")

foreach(release IN ITEMS "shared" "own LOCAL")
    file(REMOVE_RECURSE "${WORK}")
    file(WRITE "${WORK}/CMakeLists.txt"
         "cmake_minimum_required(VERSION 3.21)\n"
         "project(assets LANGUAGES NONE)\n"
         "include(\"${MODULE}\")\n"
         "forever95_add_release(${release})\n")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -S "${WORK}" -B "${WORK}/build" -G "${GENERATOR}"
                "-DCMAKE_MAKE_PROGRAM=${MAKE_PROGRAM}" "-DFOREVER95_WIN95_ASSETS=${WORK}"
        RESULT_VARIABLE result OUTPUT_VARIABLE said ERROR_VARIABLE said)
    # CMake breaks a message's lines where it likes.
    string(REGEX REPLACE "[ \n]+" " " said "${said}")
    string(FIND "${said}" "release-shared may not be made: this tree is built with Windows 95's" at)
    if(release STREQUAL "shared")
        expect("a release to be shared stops CMake: ${said}" NOT result EQUAL 0 AND at GREATER -1)
    else()
        expect("a local release does not: ${said}" result EQUAL 0 AND at EQUAL -1)
    endif()
endforeach()

file(REMOVE_RECURSE "${WORK}")
file(WRITE "${WORK}/CMakeLists.txt"
     "cmake_minimum_required(VERSION 3.21)\n"
     "project(engine LANGUAGES NONE)\n"
     "include(\"${MODULE}\")\n"
     "forever95_add_release(own LOCAL)\n")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -S "${WORK}" -B "${WORK}/build" -G "${GENERATOR}"
            "-DCMAKE_MAKE_PROGRAM=${MAKE_PROGRAM}" "-DFOREVER95_ENGINE=tiny386"
    RESULT_VARIABLE result OUTPUT_VARIABLE said ERROR_VARIABLE said)
expect("a tree with an engine is configured: ${said}" result EQUAL 0)
foreach(unchecked IN ITEMS 0 1)
    foreach(target IN ITEMS release-own releases)
        execute_process(
            COMMAND "${CMAKE_COMMAND}" -E env FOREVER95_RELEASE_UNCHECKED=${unchecked}
                    "${CMAKE_COMMAND}" --build "${WORK}/build" --target ${target}
            RESULT_VARIABLE result OUTPUT_VARIABLE said ERROR_VARIABLE said)
        string(FIND "${said}" "no release: in this tree 16-bit programs run on tiny386" at)
        expect("${target} says why and fails: ${said}" NOT result EQUAL 0 AND at GREATER -1)
    endforeach()
endforeach()
expect("nothing is written for it" NOT EXISTS "${WORK}/build/release" AND
       NOT EXISTS "${WORK}/build/release_commit.txt")

if(failures EQUAL 0)
    file(REMOVE_RECURSE "${WORK}")
    message("release_refused: PASS")
else()
    message("release_refused: FAIL")
endif()
