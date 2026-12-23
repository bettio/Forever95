# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# forever95_own_files (cmake/OwnFiles.cmake), held in a project of its own: the
# list names a place for each of our programs, and CMake stops, naming it, for
# one that would be on no disk.
#
#   cmake -DMODULE=<cmake/OwnFiles.cmake> -DWORK=<folder> -DGENERATOR=<generator>
#         -DMAKE_PROGRAM=<ninja> -P test_own_files.cmake

set(failures 0)

function(expect what)
    if(NOT (${ARGN}))
        message("FAIL ${what}")
        math(EXPR count "${failures} + 1")
        set(failures ${count} PARENT_SCOPE)
    endif()
endfunction()

# Every program's variable the module names, each standing for a file of its own.
file(STRINGS "${MODULE}" lines REGEX "FOREVER95_[A-Z0-9]+_(PROGRAM|LIBRARY|APPLET)}")
set(variables "")
foreach(line IN LISTS lines)
    string(REGEX MATCHALL "FOREVER95_[A-Z0-9]+_(PROGRAM|LIBRARY|APPLET)}" names "${line}")
    list(APPEND variables ${names})
endforeach()
string(REPLACE "}" "" variables "${variables}")
list(REMOVE_DUPLICATES variables)
list(LENGTH variables count)
expect("the module names our programs, ${count} of them" count GREATER 15)

list(JOIN variables " " variables)

function(configure folder extra)
    file(WRITE "${WORK}/${folder}/CMakeLists.txt"
         "cmake_minimum_required(VERSION 3.21)\nproject(own LANGUAGES NONE)\n"
         "include(\"${MODULE}\")\n"
         "foreach(name IN ITEMS ${variables})\n"
         "    set(\${name} \"/made/\${name}\")\n"
         "    set_property(GLOBAL APPEND PROPERTY FOREVER95_OWN_PROGRAMS \"/made/\${name}\")\n"
         "endforeach()\n"
         "${extra}\n"
         "forever95_own_files(files)\n"
         "message(STATUS \"files: \${files}\")\n")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -S "${WORK}/${folder}" -B "${WORK}/${folder}/build"
                -G "${GENERATOR}" "-DCMAKE_MAKE_PROGRAM=${MAKE_PROGRAM}"
        RESULT_VARIABLE result OUTPUT_VARIABLE said ERROR_VARIABLE said)
    set(result "${result}" PARENT_SCOPE)
    set(said "${said}" PARENT_SCOPE)
endfunction()

file(REMOVE_RECURSE "${WORK}")
configure(whole "")
expect("a list that names them all is taken: ${said}" result EQUAL 0)
foreach(wanted IN ITEMS "WINDOWS\\SYSTEM\\DDRAW.DLL=/made/FOREVER95_DDRAW_LIBRARY"
        "WINDOWS\\CONTROL.EXE=/made/FOREVER95_CONTROL_PROGRAM"
        "WINDOWS\\MEDIA\\Glass Critical Stop.wav=")
    string(FIND "${said}" "${wanted}" at)
    expect("it has ${wanted}: ${said}" at GREATER -1)
endforeach()
string(FIND "${said}" "FOREVER95_SHELL_PROGRAM" at)
expect("a boot's own program is not in it: ${said}" at EQUAL -1)

configure(missing "set_property(GLOBAL APPEND PROPERTY FOREVER95_OWN_PROGRAMS \"/made/NEW.DLL\")")
string(FIND "${said}" "NEW.DLL would be on no disk" at)
expect("one it does not name stops CMake: ${said}" NOT result EQUAL 0 AND at GREATER -1)

if(failures EQUAL 0)
    file(REMOVE_RECURSE "${WORK}")
    message("own_files: PASS")
else()
    message("own_files: FAIL")
endif()
