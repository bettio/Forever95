# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# A probe that runs part of itself in a child process records the child's
# lines in its trace too. Until this system can start the child, those lines
# are not printed here, and some of them read exactly like lines the parent
# prints, so no expression can tell them apart one line at a time. A span is
# told apart by where it is: from a line its start expression matches to the
# next its stop expression matches, which is kept.

# Drops the spans of @p lines_variable that each pair of ARGN, a start and a
# stop expression, marks. A pair whose start matches nothing, a span that
# never closes, and a start inside an open span are the caller's mistakes.
function(forever95_w95t_drop_spans lines_variable id)
    set(spans ${ARGN})
    list(LENGTH spans spans_length)
    math(EXPR spans_odd "${spans_length} % 2")
    if(spans_odd OR spans_length EQUAL 0)
        message(FATAL_ERROR "W95T ${id}: DROP_SPANS takes pairs")
    endif()
    math(EXPR last_pair "${spans_length} / 2 - 1")

    set(kept)
    set(open_stop "")
    set(matched)
    foreach(line IN LISTS ${lines_variable})
        set(starts "")
        foreach(pair RANGE ${last_pair})
            math(EXPR start_index "${pair} * 2")
            list(GET spans ${start_index} start)
            if(line MATCHES "${start}")
                set(starts "${pair}")
                break()
            endif()
        endforeach()

        if(NOT open_stop STREQUAL "")
            if(line MATCHES "${open_stop}")
                set(open_stop "")
                list(APPEND kept "${line}")
            elseif(NOT starts STREQUAL "")
                message(FATAL_ERROR "W95T ${id}: a DROP_SPANS span starts inside another: ${line}")
            endif()
            continue()
        endif()

        if(starts STREQUAL "")
            list(APPEND kept "${line}")
            continue()
        endif()

        math(EXPR stop_index "${starts} * 2 + 1")
        list(GET spans ${stop_index} open_stop)
        list(APPEND matched "${starts}")
    endforeach()

    if(NOT open_stop STREQUAL "")
        message(FATAL_ERROR "W95T ${id}: a DROP_SPANS span never closes")
    endif()
    foreach(pair RANGE ${last_pair})
        if(NOT pair IN_LIST matched)
            math(EXPR start_index "${pair} * 2")
            list(GET spans ${start_index} start)
            message(FATAL_ERROR "W95T ${id}: DROP_SPANS start \"${start}\" matches nothing")
        endif()
    endforeach()

    set(${lines_variable} "${kept}" PARENT_SCOPE)
endfunction()
