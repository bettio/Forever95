# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# cmake/W95tSpans.cmake, held by cmake -P: a span is dropped up to its stop,
# which is kept; a child's lines that read like the parent's go with their
# span and the parent's stay; a span with no case_end still closes at its
# stop; and each kind of mistake stops the configuration.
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

foreach(mistake IN ITEMS odd nothing open nested)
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
