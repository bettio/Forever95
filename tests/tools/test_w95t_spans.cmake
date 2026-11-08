# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# cmake/W95tSpans.cmake, held by cmake -P: a span is dropped up to its stop,
# which is kept; a child's lines that read like the parent's go with their
# span and the parent's stay; a span with no case_end still closes at its
# stop; DROP_AFTER drops a count of lines after the one line its expression
# matches, even lines that repeat others word for word; and each kind of
# mistake stops the configuration.
#
#   cmake -DMODULE=<cmake/W95tSpans.cmake> -P test_w95t_spans.cmake

include("${MODULE}")

if(DEFINED MISTAKE)
    if(MISTAKE STREQUAL "odd")
        set(lines "a")
        forever95_w95t_drop_spans(lines T "x")
    elseif(MISTAKE STREQUAL "nothing")
        set(lines "a;b")
        forever95_w95t_drop_spans(lines T "\\|case\\|" "\\|ended\\|")
    elseif(MISTAKE STREQUAL "open")
        set(lines "P|case|n=1;P|x")
        forever95_w95t_drop_spans(lines T "\\|case\\|" "\\|ended\\|")
    elseif(MISTAKE STREQUAL "nested")
        set(lines "P|case|n=1;P|case|n=2;P|ended|n=1")
        forever95_w95t_drop_spans(lines T "\\|case\\|" "\\|ended\\|")
    elseif(MISTAKE STREQUAL "after_odd")
        set(lines "a;b")
        forever95_w95t_drop_after(lines T "^a")
    elseif(MISTAKE STREQUAL "after_nothing")
        set(lines "a;b")
        forever95_w95t_drop_after(lines T "^z" 1)
    elseif(MISTAKE STREQUAL "after_twice")
        set(lines "a;a;b")
        forever95_w95t_drop_after(lines T "^a" 1)
    elseif(MISTAKE STREQUAL "after_past")
        set(lines "a;b")
        forever95_w95t_drop_after(lines T "^a" 2)
    elseif(MISTAKE STREQUAL "after_count")
        set(lines "a;b")
        forever95_w95t_drop_after(lines T "^a" x)
    elseif(MISTAKE STREQUAL "streams_one")
        forever95_w95t_check_streams(T "=a;=b" "^a")
    elseif(MISTAKE STREQUAL "streams_unused")
        forever95_w95t_check_streams(T "=a;=b" "^a" "^z")
    elseif(MISTAKE STREQUAL "streams_both")
        forever95_w95t_check_streams(T "=ab;=b" "^a" "b")
    endif()
    return()
endif()

set(failures 0)

function(expect what got wanted)
    if(NOT got STREQUAL wanted)
        message("FAIL ${what}: got \"${got}\", wanted \"${wanted}\"")
        math(EXPR count "${failures} + 1")
        set(failures ${count} PARENT_SCOPE)
    endif()
endfunction()

# Q58REG's shape: the child's lines, one like a parent's, then mouse after case_end.
set(lines
    "P|open|f=createex|r=0"
    "P|case|n=1"
    "P|open|f=createex|r=0"
    "P|case_end|n=1"
    "P|mouse|n=0"
    "P|ended|n=1|stopped=0"
    "P|after|x=1")
forever95_w95t_drop_spans(lines T "\\|case\\|n=" "\\|ended\\|n=")
expect("a span goes up to its stop, which stays"
    "${lines}" "P|open|f=createex|r=0;P|ended|n=1|stopped=0;P|after|x=1")

# Q42SYS's third child died with no case_end: the span still closes at ended.
set(lines "P|case|n=3;P|ended|n=3|code=0xFFFFFFFF;P|env|when=end")
forever95_w95t_drop_spans(lines T "\\|case\\|n=" "\\|ended\\|n=")
expect("a span with no case_end" "${lines}" "P|ended|n=3|code=0xFFFFFFFF;P|env|when=end")

# Two pairs, each its own spans.
set(lines "a;<1;x;1>;b;<2;y;2>;c")
forever95_w95t_drop_spans(lines T "^<1" "^1>" "^<2" "^2>")
expect("two pairs" "${lines}" "a;1>;b;2>;c")

# Q54PROC's shape: a child's lines repeat a later child's word for word, so
# only where they sit tells them apart.
set(lines
    "P|reaped|case=one"
    "P|child|n=1"
    "P|c_env|count=9"
    "P|spawn|child=1"
    "P|reaped|case=two"
    "P|child|n=1"
    "P|c_env|count=9")
forever95_w95t_drop_after(lines T "\\|reaped\\|case=one" 2)
expect("the count after the one line, which stays"
    "${lines}" "P|reaped|case=one;P|spawn|child=1;P|reaped|case=two;P|child|n=1;P|c_env|count=9")

set(lines "a;x;b;y;z;c")
forever95_w95t_drop_after(lines T "^a" 1 "^b" 2)
expect("two pairs after" "${lines}" "a;b;c")

# A line that ends in a backslash, as Q54PROC's "dir=C:\\" does, would join
# the next line in a list; hidden, it stays one line, and comes back whole.
set(text "P|c_dir|dir=C:\\\nP|c_env|count=9\nP|end|C:\\")
forever95_w95t_hide_backslashes(text)
string(REPLACE "\n" ";" lines "${text}")
list(LENGTH lines count)
expect("three lines stay three" "${count}" "3")
list(GET lines 0 first)
string(REPLACE "${FOREVER95_W95T_BACKSLASH}" "\\" first "${first}")
expect("the backslash comes back" "${first}" "P|c_dir|dir=C:\\")

# Streams: one each line, every one used.
forever95_w95t_check_streams(T "=P|child|n=1;=P|spawn|child=1;=P|reaped" "\\|child\\|" "\\|spawn\\|")

foreach(mistake IN ITEMS odd nothing open nested after_odd after_nothing after_twice after_past
                         after_count streams_one streams_unused streams_both)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -DMODULE=${MODULE} -DMISTAKE=${mistake} -P
                "${CMAKE_CURRENT_LIST_FILE}"
        RESULT_VARIABLE result
        OUTPUT_QUIET ERROR_QUIET)
    if(result EQUAL 0)
        message("FAIL the ${mistake} mistake was not refused")
        math(EXPR failures "${failures} + 1")
    endif()
endforeach()

if(failures EQUAL 0)
    message("w95t_spans: PASS")
else()
    message("w95t_spans: FAIL")
endif()
