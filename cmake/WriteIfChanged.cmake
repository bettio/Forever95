# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# forever95_write_if_changed(<path> <content>...) writes the contents, joined,
# to the file at path unless it holds them already. A configure runs again at
# every change to the build's own files, and a file written again, even with
# the same bytes, is newer than whatever is made from it: a resource script, a
# disk's manifest or a module would make its program, its disk or its image
# again for nothing. Like file(WRITE), and unlike file(CONFIGURE), it leaves @
# and ${} in the text as they are; tools.cmake_writes holds the build to it.
function(forever95_write_if_changed path)
    set(content "")
    if(ARGC GREATER 1)
        math(EXPR last "${ARGC} - 1")
        foreach(index RANGE 1 ${last})
            # ARGN would split an argument at its semicolons; ARGV<n> keeps it whole.
            string(APPEND content "${ARGV${index}}")
        endforeach()
    endif()
    if(EXISTS "${path}")
        # In hex, as the bytes are: a plain read gives a CR LF back as LF.
        file(READ "${path}" current HEX)
        string(HEX "${content}" wanted)
        if(current STREQUAL wanted)
            return()
        endif()
    endif()
    file(WRITE "${path}" "${content}")
endfunction()
