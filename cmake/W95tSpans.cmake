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

# Drops, after each line a pair of ARGN's expression matches, the count of
# lines that follow it, and keeps the line itself. For a span DROP_SPANS cannot
# mark, because a child's lines repeat the parent's word for word and no stop
# expression tells where it ends. Each expression must match exactly one line,
# and its count must stay inside the reference: anything else is the caller's
# mistake.
function(forever95_w95t_drop_after lines_variable id)
    set(pairs ${ARGN})
    list(LENGTH pairs pairs_length)
    math(EXPR pairs_odd "${pairs_length} % 2")
    if(pairs_odd OR pairs_length EQUAL 0)
        message(FATAL_ERROR "W95T ${id}: DROP_AFTER takes pairs")
    endif()
    math(EXPR last_pair "${pairs_length} / 2 - 1")

    set(lines ${${lines_variable}})
    list(LENGTH lines lines_length)
    set(dropped)
    foreach(pair RANGE ${last_pair})
        math(EXPR anchor_index "${pair} * 2")
        math(EXPR count_index "${pair} * 2 + 1")
        list(GET pairs ${anchor_index} anchor)
        list(GET pairs ${count_index} count)
        if(NOT count MATCHES "^[1-9][0-9]*$")
            message(FATAL_ERROR "W95T ${id}: DROP_AFTER \"${anchor}\" needs a count, not \"${count}\"")
        endif()

        set(found -1)
        set(index 0)
        foreach(line IN LISTS lines)
            if(line MATCHES "${anchor}")
                if(NOT found EQUAL -1)
                    message(FATAL_ERROR "W95T ${id}: DROP_AFTER \"${anchor}\" matches more than one line")
                endif()
                set(found ${index})
            endif()
            math(EXPR index "${index} + 1")
        endforeach()
        if(found EQUAL -1)
            message(FATAL_ERROR "W95T ${id}: DROP_AFTER \"${anchor}\" matches nothing")
        endif()

        math(EXPR last "${found} + ${count}")
        if(NOT last LESS lines_length)
            message(FATAL_ERROR "W95T ${id}: DROP_AFTER \"${anchor}\" runs past the end")
        endif()
        foreach(drop RANGE ${found} ${last})
            if(NOT drop EQUAL found)
                list(APPEND dropped ${drop})
            endif()
        endforeach()
    endforeach()

    set(kept)
    set(index 0)
    foreach(line IN LISTS lines)
        if(NOT index IN_LIST dropped)
            list(APPEND kept "${line}")
        endif()
        math(EXPR index "${index} + 1")
    endforeach()

    set(${lines_variable} "${kept}" PARENT_SCOPE)
endfunction()

# What a backslash that ends a reference line is while the line is in a CMake
# list, where it would escape the separator after it and join two lines.
set(FOREVER95_W95T_BACKSLASH "<F95-LINE-END-BACKSLASH>")

# Hides each line-final backslash of @p variable, one line or many.
function(forever95_w95t_hide_backslashes variable)
    set(text "${${variable}}")
    string(REGEX REPLACE "\\\\\n" "${FOREVER95_W95T_BACKSLASH}\n" text "${text}")
    string(REGEX REPLACE "\\\\$" "${FOREVER95_W95T_BACKSLASH}" text "${text}")
    set(${variable} "${text}" PARENT_SCOPE)
endfunction()

# INTERLEAVED's streams, against the lines a test will hold (each "=" or "^"
# and the line): every stream must hold some line, and no line two streams, or
# the order the comparison puts them in would depend on which came first.
function(forever95_w95t_check_streams id exact_lines)
    set(streams ${ARGN})
    list(LENGTH streams streams_length)
    if(streams_length LESS 2)
        message(FATAL_ERROR "W95T ${id}: INTERLEAVED takes two streams or more")
    endif()

    set(used)
    foreach(entry IN LISTS exact_lines)
        string(SUBSTRING "${entry}" 1 -1 line)
        set(hits 0)
        set(index 0)
        foreach(stream IN LISTS streams)
            if(line MATCHES "${stream}")
                math(EXPR hits "${hits} + 1")
                list(APPEND used ${index})
            endif()
            math(EXPR index "${index} + 1")
        endforeach()
        if(hits GREATER 1)
            message(FATAL_ERROR "W95T ${id}: two INTERLEAVED streams hold one line: ${line}")
        endif()
    endforeach()

    set(index 0)
    foreach(stream IN LISTS streams)
        if(NOT index IN_LIST used)
            message(FATAL_ERROR "W95T ${id}: INTERLEAVED stream \"${stream}\" holds no line")
        endif()
        math(EXPR index "${index} + 1")
    endforeach()
endfunction()
