# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# The W95T programs were built and run inside Windows 95 OSR2, and what they
# printed there, and the status they exited with, is kept beside the binaries.
# A W95T test is that program, run here, held to exactly that record
# (ADR-049). Nothing about what to expect is typed in by hand, unless a
# program's output depends on something Forever95 deliberately does
# differently, and then it has to be.

include("${CMAKE_CURRENT_LIST_DIR}/W95tSpans.cmake")

set(FOREVER95_W95T_ROOT "${CMAKE_SOURCE_DIR}/w95tests")
set(FOREVER95_W95T_REFERENCE "${FOREVER95_W95T_ROOT}/REF/OSR2")

# Whatever a preserved program prints, none of these may appear.
set(FOREVER95_W95T_REJECT
    "|FAIL|"
    "PE_ERROR:"
    "K32_UNIMPLEMENTED:"
    "APP: fault"
    "PANIC:"
    "CPU_EXCEPTION:"
    "USER_EXCEPTION:")

# forever95_add_w95t_test adds w95t.<id> for REF/OSR2/BIN/<ID>.EXE.
#
#   LINES  replaces the reference output, for a program that prints its own
#          path, which is C:\APP.EXE here. The arguments it was run with on
#          Windows 95 are passed as they were (ADR-071).
#   UNTIL  asserts the verdict line only up to and including this text, for a
#          value that is placement policy rather than behaviour.
#   REPLACE pairs of text: in every reference line, the first of each pair
#          becomes the second. For a probe's trace, where a value came from
#          what else was running on the reference machine rather than from
#          what the program did.
#   SKIP   regular expressions: reference lines that match are not asserted,
#          for a value that depends on the machine, such as how many mouse
#          messages a probe happened to see.
#   TOGGLED pairs of a virtual key, as the four hex digits a trace prints it
#          with, and the name a probe's key state lines give it, or - for
#          none: the reference machine had pressed that key an odd number of
#          times before the probe ran, so its toggle bit reads the other way
#          in every key state line, in its own field and in vk= after a
#          message for it.
#   MEMORY guest RAM in MiB, as for forever95_add_qemu_test.
#   ALSO_CPU a second CPU model to run on, as for forever95_add_qemu_test.
#   TIMEOUT seconds, as for forever95_add_qemu_test.
#   REAL_TIME why the probe keeps the host's time when others skip what their
#          guests only wait through, as for forever95_add_qemu_test.
#   RTC    the moment the guest's clock starts at, as for
#          forever95_add_qemu_test: the reference machine's date and time
#          when the probe ran, for what it reads of them.
#   CASCADE how many of CW_USEDEFAULT's places the windows of the session
#          before had used up when the probe ran on Windows 95: the shell
#          runner uses that many up first, so the probe's first window takes
#          the place it took there (ADR-231). Needs SHELL.
#   LIBRARIES pairs of a DLL's file name in REF's BIN and its SHA-256.
#   LOCAL_LIBRARIES pairs of a DLL's path under local/ and its SHA-256: a DLL
#          that is not ours to publish, which only a local copy holds.
#          Without it, or with other bytes, the test is not added
#          (forever95_local_binary).
#   LOCAL_WINDOWS pairs of a file's path under local/ and its SHA-256: a file
#          of Windows 95's that the probe reads from C:\WINDOWS, put there on
#          the DISK's C: (REGEDIT.EXE for Q82MEX's menus). Needs DISK; without
#          the file, or with other bytes, the test is not added.
#   LABELS more labels for the test, beside w95t and historical.
#   REGISTRY files of registry values the runner sets before the probe
#          starts, in order, each line "ROOT|KEY|NAME|TYPE|HEX" (ROOT CU, LM or
#          CR; '#' starts a comment): the state the reference machine's
#          registry was in, which the probe reads (RecentDocs' values for
#          Q98SHL4). Needs DISK.
#   ENVIRONMENT a file of variables the runner sets in its own environment
#          before the probe starts, each line "NAME=VALUE" ('#' starts a
#          comment), so the probe inherits them as it did TSTRUN's on the
#          guest: Windows 95's PATH for Q98REG's FindExecutableA. The file is
#          read whole, as a PATH's semicolons would split a CMake list. Needs
#          DISK.
#   PAGE_ZERO for a probe that reads page 0, which any program may on Windows
#          95: the program finds there what little of the reference machine's
#          interrupt table its traces show (kernel/test/suites.c), where a
#          program here faults.
#   MASK   pairs of a regular expression and text: on both sides, in every
#          line, what the expression matches becomes the text, after REPLACE.
#          For a value no rule decides, such as a field Windows 95 left as its
#          stack had it, where the rest of the line is still held.
#   DROP_SPANS pairs of a start and a stop expression: the reference lines
#          from one the start matches up to, not including, the next the stop
#          matches are dropped before anything else is done to them. For a
#          probe's child process, which cannot run here until processes can
#          be created: its lines are spans of the trace, and some read exactly
#          as the parent's do (W95tSpans.cmake).
#   UNTIL_LINE text where the part of a run that is held ends: the reference
#          is cut before its first line holding it, after DROP_SPANS; the
#          run ends once the program prints such a line; and nothing from
#          there on is held, the program's verdict and its end included. For
#          a program whose later part this kernel cannot run yet, such as
#          GALLERY's pages of the controls still to come.
#   UNINDEX for a probe whose traced messages include some that come at
#          points that depend on timing, such as the caret's WM_SYSTIMER:
#          both sides lose each traced message's index within its phase and
#          the phases' order lines, so that SKIP can leave those messages out
#          and the rest is still held in order.
#   DROP_AFTER pairs of an expression and a count: after the one reference
#          line the expression matches, which is kept, the count of lines
#          that follow are dropped, after DROP_SPANS. For a child's lines that
#          cannot be printed here yet and repeat other lines word for word,
#          so no DROP_SPANS stop can mark where they end (W95tSpans.cmake).
#   INTERLEAVED two or more expressions, each the lines of one stream: on
#          both sides, each run of lines the streams match is put in stream
#          order, each stream's lines keeping their own. A line no stream
#          matches stays where it is, and no line moves across it. For a
#          parent and its children, whose lines meet in one output in the
#          order the scheduler happened to run them, on Windows 95 too.
#   FAILED_CHECK a check's number and its reason: the verdict expected is the
#          probe's FAIL line for exactly that check, with exit status 1, in
#          place of its PASS. For a probe one of whose checks needs what this
#          kernel does not have yet, such as a file it creates, while every
#          other line it prints is still held. Once the probe passes here,
#          the test fails and says so.
#   FAULTS texts, each allowing exactly one USER_EXCEPTION line that holds
#          it, which must then appear: for a probe whose child faults on
#          purpose, as Windows 95 ended it silently with the fault box off.
#   CONSOLE_VIEW for a probe that makes itself a console: CONSOLE.EXE goes in
#          the boot, so that the console has its window (ADR-171).
#   SHOTS_RUNS the runs under local/shots whose pictures a PIXELS twin
#          compares with, run11-explorer when none is named: for a probe's
#          own shots, the run that took the reference's (ADR-234).
#   NETWORK a network for a probe of WSOCK32.DLL's (ADR-704) or ICMP.DLL's
#          (ADR-710), which go in the boot with the network process: alone, for
#          one that talks to itself at 127.0.0.1, or peer, for one that needs the small network
#          of tools/net_peer.py at the other end of the card's cable, as the
#          reference machine had it. With a DISK, which has the DLL then, it is
#          peer's.
#   SLOW_CLOCK how many times slower the clocks go where an engine runs the
#          program (forever95_add_qemu_test): for one that goes by the host's
#          time, and has no more than the seconds that it gives itself.
#   ABSENT_WINDOWS window classes the reference machine had on its screen and
#          this one has no program for, such as Program Manager's (Progman)
#          and the batch's console (tty): each SHOTS line that lists a
#          top-level window of one (shotz) is dropped from the reference with
#          the line of its styles after it (shotzs), and so is each line of
#          one of its children (shotc) with its own (shotcs). The lines of the
#          windows in front of it keep their places.

# The value of @p field in @p line with its toggle bit, the lowest, flipped.
function(forever95_w95t_flip_toggle line_variable field)
    set(line "${${line_variable}}")
    if(line MATCHES "\\|${field}=0x([0-9A-F]+)([01])(\\||$)")
        set(digits "${CMAKE_MATCH_1}")
        set(bit "${CMAKE_MATCH_2}")
        if(bit STREQUAL "0")
            set(flipped "1")
        else()
            set(flipped "0")
        endif()
        string(REPLACE "|${field}=0x${digits}${bit}" "|${field}=0x${digits}${flipped}" line
            "${line}")
    endif()
    set(${line_variable} "${line}" PARENT_SCOPE)
endfunction()

# The reference's lines less each shotz line of a window whose class ARGN names, each
# shotc line of one of its children, and the line of styles right after each of them.
function(forever95_w95t_drop_windows lines_variable id)
    string(REPLACE ";" "|" classes "${ARGN}")
    set(kept)
    set(pending "")
    set(dropped)
    foreach(line IN LISTS ${lines_variable})
        if(NOT pending STREQUAL "")
            set(expected "${pending}")
            set(pending "")
            string(FIND "${line}" "${expected}" at)
            if(NOT at EQUAL -1)
                continue()
            endif()
        endif()
        if(line MATCHES "\\|shotz\\|f=([^|]*)\\|i=([0-9]+)\\|c=(${classes})\\|")
            set(pending "|shotzs|f=${CMAKE_MATCH_1}|i=${CMAKE_MATCH_2}|")
            list(APPEND dropped "${CMAKE_MATCH_1}:${CMAKE_MATCH_2}")
            continue()
        endif()
        if(line MATCHES "\\|shotc\\|f=([^|]*)\\|t=([0-9]+)\\|i=([0-9]+)\\|")
            list(FIND dropped "${CMAKE_MATCH_1}:${CMAKE_MATCH_2}" top)
            if(NOT top EQUAL -1)
                set(pending "|shotcs|f=${CMAKE_MATCH_1}|i=${CMAKE_MATCH_3}|")
                continue()
            endif()
        endif()
        list(APPEND kept "${line}")
    endforeach()
    set(${lines_variable} "${kept}" PARENT_SCOPE)
endfunction()

# What a bracket in a reference line is while the line is in a CMake list.
set(FOREVER95_W95T_OPEN_BRACKET "<F95-OPEN-BRACKET>")
set(FOREVER95_W95T_CLOSE_BRACKET "<F95-CLOSE-BRACKET>")

function(forever95_add_w95t_test id expected_sha256)
    cmake_parse_arguments(W95T "UNINDEX;CONSOLE_VIEW;SHELL;PIXELS;PAGE_ZERO" "UNTIL;UNTIL_LINE;MEMORY;ALSO_CPU;TIMEOUT;RTC;CASCADE;DISK;SLAVE_DRIVE;ENVIRONMENT;CD_MEDIA;INPUT_SCRIPT;INPUT_READY;REAL_TIME;NETWORK;SLOW_CLOCK"
        "LINES;REPLACE;SKIP;TOGGLED;MASK;LIBRARIES;LOCAL_LIBRARIES;LOCAL_WINDOWS;LABELS;DROP_SPANS;DROP_AFTER;INTERLEAVED;FAILED_CHECK;FAULTS;SHOTS_RUNS;REGISTRY;ABSENT_WINDOWS;CD"
        ${ARGN})

    if(DEFINED W95T_FAILED_CHECK)
        list(LENGTH W95T_FAILED_CHECK failed_length)
        if(NOT failed_length EQUAL 2)
            message(FATAL_ERROR "W95T ${id}: FAILED_CHECK takes a check's number and its reason")
        endif()
        list(GET W95T_FAILED_CHECK 0 failed_number)
        list(GET W95T_FAILED_CHECK 1 failed_reason)
        if(NOT failed_number MATCHES "^[1-9][0-9]*$")
            message(FATAL_ERROR "W95T ${id}: FAILED_CHECK's number is \"${failed_number}\"")
        endif()
        if(DEFINED W95T_UNTIL OR DEFINED W95T_UNTIL_LINE)
            message(FATAL_ERROR "W95T ${id}: FAILED_CHECK holds the whole verdict, so not with UNTIL")
        endif()
    endif()

    # A DLL only a local copy holds goes in as a module named after its file,
    # as REF's do; without it there is no test.
    set(local_libraries)
    list(LENGTH W95T_LOCAL_LIBRARIES local_length)
    set(local_index 0)
    while(local_index LESS local_length)
        list(GET W95T_LOCAL_LIBRARIES ${local_index} local_path)
        math(EXPR local_index "${local_index} + 1")
        list(GET W95T_LOCAL_LIBRARIES ${local_index} local_sha256)
        math(EXPR local_index "${local_index} + 1")
        forever95_local_binary(local_library "${local_path}" "${local_sha256}")
        if(local_library STREQUAL "")
            return()
        endif()
        list(APPEND local_libraries "${local_library}")
    endwhile()

    set(local_windows)
    list(LENGTH W95T_LOCAL_WINDOWS local_length)
    set(local_index 0)
    while(local_index LESS local_length)
        list(GET W95T_LOCAL_WINDOWS ${local_index} local_path)
        math(EXPR local_index "${local_index} + 1")
        list(GET W95T_LOCAL_WINDOWS ${local_index} local_sha256)
        math(EXPR local_index "${local_index} + 1")
        forever95_local_binary(local_file "${local_path}" "${local_sha256}")
        if(local_file STREQUAL "")
            return()
        endif()
        list(APPEND local_windows "${local_file}")
    endwhile()
    if(local_windows AND NOT DEFINED W95T_DISK)
        message(FATAL_ERROR "W95T ${id}: LOCAL_WINDOWS needs DISK, whose C: holds them")
    endif()

    set(list_file "${FOREVER95_W95T_ROOT}/GUEST/LISTS/AUTO.LST")
    set(summary_file "${FOREVER95_W95T_REFERENCE}/RESULTS/AUTO.TXT")
    set(output_file "${FOREVER95_W95T_REFERENCE}/RESULTS/AUTO/${id}.TXT")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${list_file}" "${summary_file}" "${output_file}")

    # "ID EXPECTED_EXIT MODE INPUT COMMAND [ARGUMENTS...]"
    file(STRINGS "${list_file}" entry REGEX "^${id} ")
    if(NOT entry MATCHES "^${id} ([0-9]+) (CODE|LINE) ([^ ]+) ([^ ]+)(.*)$")
        message(FATAL_ERROR "W95T ${id}: no usable entry in GUEST/LISTS/AUTO.LST")
    endif()
    set(exit_code "${CMAKE_MATCH_1}")
    set(mode "${CMAKE_MATCH_2}")
    set(input "${CMAKE_MATCH_3}")
    set(command "${CMAKE_MATCH_4}")
    set(arguments "${CMAKE_MATCH_5}")

    # The program AUTO.LST's command names, ID.EXE but for an entry that runs
    # another's with an argument (Q73NAME runs Q73LOAD.EXE /names), pinned by
    # expected_sha256.
    string(REPLACE "\\" "/" command_path "${command}")
    get_filename_component(program_name "${command_path}" NAME)
    get_filename_component(program_id "${program_name}" NAME_WE)
    if(program_id IN_LIST FOREVER95_W95T_UNPUBLISHED)
        forever95_local_binary(program "apps/w95t/${program_name}" "${expected_sha256}")
        if(NOT program)
            return()
        endif()
        list(APPEND W95T_LABELS local)
    else()
        forever95_historical_binary(program "w95tests/REF/OSR2/BIN/${program_name}"
            "${expected_sha256}")
    endif()

    file(STRINGS "${summary_file}" measured REGEX "^${id} ")
    if(NOT measured STREQUAL "${id} PASS exit=${exit_code}")
        message(FATAL_ERROR
            "W95T ${id}: RESULTS/AUTO.TXT says \"${measured}\", "
            "not a pass with exit ${exit_code}")
    endif()

    # The program gets the arguments it was run with on Windows 95 (ADR-071).
    string(STRIP "${arguments}" arguments)

    if(DEFINED W95T_LINES)
        set(lines ${W95T_LINES})
    else()
        file(READ "${output_file}" output)
        if(output MATCHES ";")
            message(FATAL_ERROR "W95T ${id}: a ';' in the reference output would split a line")
        endif()
        # A lone '[' or ']' would make a CMake list run that line into the
        # ones after it (Q25NLS compares "["), so brackets travel as
        # placeholders until the lines are written out.
        string(REPLACE "[" "${FOREVER95_W95T_OPEN_BRACKET}" output "${output}")
        string(REPLACE "]" "${FOREVER95_W95T_CLOSE_BRACKET}" output "${output}")
        string(REGEX REPLACE "\n$" "" output "${output}")
        forever95_w95t_hide_backslashes(output)
        string(REPLACE "\n" ";" lines "${output}")
    endif()

    if(DEFINED W95T_DROP_SPANS)
        if(DEFINED W95T_LINES)
            message(FATAL_ERROR "W95T ${id}: DROP_SPANS works on the reference, not on LINES")
        endif()
        forever95_w95t_drop_spans(lines "${id}" ${W95T_DROP_SPANS})
    endif()

    if(DEFINED W95T_DROP_AFTER)
        if(DEFINED W95T_LINES)
            message(FATAL_ERROR "W95T ${id}: DROP_AFTER works on the reference, not on LINES")
        endif()
        forever95_w95t_drop_after(lines "${id}" ${W95T_DROP_AFTER})
    endif()

    if(DEFINED W95T_ABSENT_WINDOWS)
        if(DEFINED W95T_LINES)
            message(FATAL_ERROR "W95T ${id}: ABSENT_WINDOWS works on the reference, not on LINES")
        endif()
        forever95_w95t_drop_windows(lines "${id}" ${W95T_ABSENT_WINDOWS})
    endif()

    if(DEFINED W95T_UNTIL_LINE)
        set(kept)
        set(cut_found FALSE)
        foreach(line IN LISTS lines)
            string(FIND "${line}" "${W95T_UNTIL_LINE}" at)
            if(NOT at EQUAL -1)
                set(cut_found TRUE)
                break()
            endif()
            list(APPEND kept "${line}")
        endforeach()
        if(NOT cut_found)
            message(FATAL_ERROR "W95T ${id}: no reference line holds \"${W95T_UNTIL_LINE}\"")
        endif()
        set(lines ${kept})
    endif()

    string(TOLOWER "${id}" name)
    set(name "w95t.${name}")

    # The programs end every line with CR LF. The references are kept with LF
    # alone, so the CR is put back here and pins the end of each line.
    set(expect "TEST_BEGIN: w95t.run" "APP: entered")
    set(exact_lines)
    set(verdict_found FALSE)

    list(LENGTH W95T_REPLACE replace_length)
    math(EXPR replace_odd "${replace_length} % 2")
    if(replace_odd)
        message(FATAL_ERROR "W95T ${id}: REPLACE takes pairs")
    endif()
    list(LENGTH W95T_TOGGLED toggled_length)
    math(EXPR toggled_odd "${toggled_length} % 2")
    if(toggled_odd)
        message(FATAL_ERROR "W95T ${id}: TOGGLED takes pairs")
    endif()
    list(LENGTH W95T_MASK mask_length)
    math(EXPR mask_odd "${mask_length} % 2")
    if(mask_odd)
        message(FATAL_ERROR "W95T ${id}: MASK takes pairs")
    endif()
    set(last_key "")

    foreach(line IN LISTS lines)
        string(REPLACE "${FOREVER95_W95T_BACKSLASH}" "\\" line "${line}")
        set(skipped FALSE)
        foreach(pattern IN LISTS W95T_SKIP)
            if(line MATCHES "${pattern}")
                set(skipped TRUE)
            endif()
        endforeach()
        if(skipped)
            continue()
        endif()
        if(W95T_UNINDEX)
            if(line MATCHES "\\|order\\|")
                continue()
            endif()
            string(REGEX REPLACE "^([^|]+\\|[^|]+\\|)[0-9]+\\|([SGDRPX]\\|)" "\\1\\2" line
                "${line}")
        endif()

        if(line MATCHES "\\|D\\|(SYS)?KEY(DOWN|UP)\\|[^|]*\\|w=([0-9A-F]+)\\|")
            set(last_key "${CMAKE_MATCH_3}")
        elseif(line MATCHES "\\|ks\\|")
            set(toggled_index 0)
            while(toggled_index LESS toggled_length)
                list(GET W95T_TOGGLED ${toggled_index} toggled_vk)
                math(EXPR toggled_index "${toggled_index} + 1")
                list(GET W95T_TOGGLED ${toggled_index} toggled_field)
                math(EXPR toggled_index "${toggled_index} + 1")
                if(NOT toggled_field STREQUAL "-")
                    forever95_w95t_flip_toggle(line "${toggled_field}")
                endif()
                if(last_key STREQUAL toggled_vk)
                    forever95_w95t_flip_toggle(line "vk")
                endif()
            endwhile()
        endif()

        set(replace_index 0)
        while(replace_index LESS replace_length)
            list(GET W95T_REPLACE ${replace_index} replace_from)
            math(EXPR replace_index "${replace_index} + 1")
            list(GET W95T_REPLACE ${replace_index} replace_to)
            math(EXPR replace_index "${replace_index} + 1")
            string(REPLACE "${replace_from}" "${replace_to}" line "${line}")
        endwhile()

        set(unmasked "${line}")
        set(mask_index 0)
        while(mask_index LESS mask_length)
            list(GET W95T_MASK ${mask_index} mask_pattern)
            math(EXPR mask_index "${mask_index} + 1")
            list(GET W95T_MASK ${mask_index} mask_text)
            math(EXPR mask_index "${mask_index} + 1")
            string(REGEX REPLACE "${mask_pattern}" "${mask_text}" line "${line}")
        endwhile()

        if(line MATCHES "^W95T\\|${id}\\|PASS")
            set(verdict_found TRUE)

            if(DEFINED W95T_FAILED_CHECK)
                if(NOT line STREQUAL "W95T|${id}|PASS")
                    message(FATAL_ERROR "W95T ${id}: FAILED_CHECK needs a plain PASS, not \"${line}\"")
                endif()
                set(line "W95T|${id}|FAIL|check=${failed_number}|reason=${failed_reason}")
                set(unmasked "${line}")
            endif()

            if(DEFINED W95T_UNTIL)
                string(FIND "${line}" "${W95T_UNTIL}" cut)
                if(cut EQUAL -1)
                    message(FATAL_ERROR "W95T ${id}: \"${W95T_UNTIL}\" is not in its verdict")
                endif()
                string(LENGTH "${W95T_UNTIL}" until_length)
                math(EXPR cut "${cut} + ${until_length}")
                string(SUBSTRING "${line}" 0 ${cut} line)
                list(APPEND expect "APP_STDOUT: ${line}")
                list(APPEND exact_lines "^${line}")
                continue()
            endif()
        endif()

        # An unindexed line, or a masked one, no longer appears as the program
        # prints it, so only the in-order check below holds it; so does a line
        # with a bracket, or one that ends in a backslash, which a marker
        # cannot carry.
        if(NOT W95T_UNINDEX AND line STREQUAL unmasked AND NOT line MATCHES
                                "${FOREVER95_W95T_OPEN_BRACKET}|${FOREVER95_W95T_CLOSE_BRACKET}|\\\\$")
            list(APPEND expect "APP_STDOUT: ${line}${FOREVER95_CR}")
        endif()
        forever95_w95t_hide_backslashes(line)
        list(APPEND exact_lines "=${line}")
    endforeach()

    if(DEFINED W95T_FAILED_CHECK AND NOT verdict_found)
        message(FATAL_ERROR "W95T ${id}: FAILED_CHECK found no PASS verdict to hold as failed")
    endif()
    if(DEFINED W95T_FAILED_CHECK)
        set(exit_code 1)
    endif()
    if(DEFINED W95T_INTERLEAVED)
        forever95_w95t_check_streams("${id}" "${exact_lines}" ${W95T_INTERLEAVED})
    endif()

    # The same lines once more, in order and with nothing between them: the
    # markers above cannot see a line printed twice where the reference had
    # it once, or out of its place.
    set(stdout_file "${CMAKE_BINARY_DIR}/tests/w95t/${id}/stdout.txt")
    string(JOIN "\n" stdout_text ${exact_lines})
    if(exact_lines)
        string(APPEND stdout_text "\n")
    endif()
    string(REPLACE "${FOREVER95_W95T_OPEN_BRACKET}" "[" stdout_text "${stdout_text}")
    string(REPLACE "${FOREVER95_W95T_CLOSE_BRACKET}" "]" stdout_text "${stdout_text}")
    string(REPLACE "${FOREVER95_W95T_BACKSLASH}" "\\" stdout_text "${stdout_text}")
    forever95_write_if_changed("${stdout_file}" "${stdout_text}")

    if(mode STREQUAL "LINE" AND NOT verdict_found AND NOT DEFINED W95T_UNTIL_LINE)
        message(FATAL_ERROR "W95T ${id}: no W95T|${id}|PASS line in its reference output")
    endif()

    if(NOT DEFINED W95T_UNTIL_LINE)
        list(APPEND expect
            "APP_EXIT: ${exit_code}${FOREVER95_LF}"
            "CHECK: process_exited PASS"
            "CHECK: iat_no_kernel_text PASS"
            "CHECK: via_syscall_gate PASS"
            "CHECK: boot_objects_intact PASS"
            "CHECK: process_space PASS"
            "CHECK: space_destroyed PASS"
            "TEST_RESULT: PASS")
    endif()

    set(reject ${FOREVER95_W95T_REJECT})
    if(NOT lines)
        list(APPEND reject "APP_STDOUT:")
    endif()
    if(DEFINED W95T_FAILED_CHECK)
        list(REMOVE_ITEM reject "|FAIL|")
    endif()
    if(DEFINED W95T_FAULTS)
        list(REMOVE_ITEM reject "USER_EXCEPTION:")
    endif()

    # The suite fed the programs its data files as SYNCIN.SH copies them into
    # the guest: with CR LF line ends. I02ECHO counts the bytes it read.
    set(test_arguments)
    if(DEFINED W95T_DISK AND NOT input STREQUAL "-")
        message(FATAL_ERROR "W95T ${id}: a probe on a disk takes no input file yet")
    endif()
    if(NOT input STREQUAL "-")
        string(REPLACE "\\" "/" input "${input}")
        file(READ "${FOREVER95_W95T_ROOT}/GUEST/${input}" input_text)
        string(REPLACE "\n" "\r\n" input_text "${input_text}")
        get_filename_component(input_name "${input}" NAME)
        set(input_file "${CMAKE_BINARY_DIR}/tests/w95t/${id}/${input_name}")
        forever95_write_if_changed("${input_file}" "${input_text}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
            "${FOREVER95_W95T_ROOT}/GUEST/${input}")
        list(APPEND test_arguments INPUT "${input_file}")
    endif()

    if(NOT arguments STREQUAL "" AND NOT DEFINED W95T_DISK)
        list(APPEND test_arguments ARGS "${arguments}")
    endif()
    if(DEFINED W95T_MEMORY)
        list(APPEND test_arguments MEMORY "${W95T_MEMORY}")
    endif()
    if(DEFINED W95T_ALSO_CPU)
        list(APPEND test_arguments ALSO_CPU "${W95T_ALSO_CPU}")
    endif()
    if(DEFINED W95T_TIMEOUT)
        list(APPEND test_arguments TIMEOUT "${W95T_TIMEOUT}")
    endif()
    if(DEFINED W95T_REAL_TIME)
        list(APPEND test_arguments REAL_TIME "${W95T_REAL_TIME}")
    endif()
    if(DEFINED W95T_SLOW_CLOCK)
        list(APPEND test_arguments SLOW_CLOCK "${W95T_SLOW_CLOCK}")
    endif()
    if(DEFINED W95T_RTC)
        list(APPEND test_arguments RTC "${W95T_RTC}")
    endif()

    set(probe_libraries)
    # LIBRARIES pairs a DLL's file name in REF's BIN with its SHA-256, pinned
    # as the program is; each goes in as a module named after its file.
    list(LENGTH W95T_LIBRARIES libraries_length)
    set(library_index 0)
    while(library_index LESS libraries_length)
        list(GET W95T_LIBRARIES ${library_index} library_name)
        math(EXPR library_index "${library_index} + 1")
        list(GET W95T_LIBRARIES ${library_index} library_sha256)
        math(EXPR library_index "${library_index} + 1")
        forever95_historical_binary(library "w95tests/REF/OSR2/BIN/${library_name}"
            "${library_sha256}")
        list(APPEND probe_libraries "${library}")
    endwhile()
    list(APPEND probe_libraries ${local_libraries})
    if(NOT DEFINED W95T_DISK)
        foreach(library IN LISTS probe_libraries)
            list(APPEND test_arguments LIBRARIES "${library}")
        endforeach()
    endif()

    # DISK runs the probe on a drive C:, served by the RAM disk and the FAT
    # server (ADR-178): a disk of the test's own, whose manifest includes the
    # one forever95_build_disk made under that name and adds the probe and its
    # DLLs in C:\W95T\OUT\BIN, where MAKEALL leaves them on the guest. APP.EXE
    # is then the runner, which starts the probe from there with AUTO.LST's
    # command as TSTRUN does (ADR-200), and ends with its exit code.
    # SLAVE_DRIVE adds D:, the IDE disk forever95_build_disk made under that
    # name in the primary slave, which the ATA component serves to a FAT
    # server of its own (ADR-195).
    if(DEFINED W95T_REGISTRY AND NOT DEFINED W95T_DISK)
        message(FATAL_ERROR "W95T ${id}: REGISTRY needs DISK, whose runner sets the values")
    endif()
    if(DEFINED W95T_ENVIRONMENT AND NOT DEFINED W95T_DISK)
        message(FATAL_ERROR "W95T ${id}: ENVIRONMENT needs DISK, whose runner sets the variables")
    endif()
    if(DEFINED W95T_SLAVE_DRIVE AND NOT DEFINED W95T_DISK)
        message(FATAL_ERROR "W95T ${id}: SLAVE_DRIVE needs DISK, the C: beside it")
    endif()
    # CD puts the CD-ROM drive in the machine where the reference machine had it, the letter
    # after its hard disks (ADR-468): D: beside C:, E: beside SLAVE_DRIVE's D:. Each disc is an
    # image's path, or empty for no disc; CD_MEDIA, INPUT_SCRIPT and INPUT_READY change it as
    # the probe runs, as its window asked whoever drove the reference machine.
    if(DEFINED W95T_CD AND NOT DEFINED W95T_DISK)
        message(FATAL_ERROR "W95T ${id}: CD needs DISK, the C: beside it")
    endif()
    # SHELL runs the probe under SHELL.EXE, as copy B's probes ran under
    # Explorer (ADR-222): the runner starts the shell first and ends it after.
    if(W95T_SHELL AND NOT DEFINED W95T_DISK)
        message(FATAL_ERROR "W95T ${id}: SHELL needs DISK, the folders the shell reads")
    endif()
    # Without the shell's windows the places start again at each first window (ADR-078).
    if(DEFINED W95T_CASCADE AND NOT W95T_SHELL)
        message(FATAL_ERROR "W95T ${id}: CASCADE needs SHELL, whose windows keep the places")
    endif()
    if(DEFINED W95T_DISK)
        get_property(base_disk GLOBAL PROPERTY FOREVER95_DISK_${W95T_DISK})
        if(base_disk STREQUAL "")
            message(FATAL_ERROR "W95T ${id}: no disk called ${W95T_DISK}")
        endif()
        get_property(base_manifest GLOBAL PROPERTY FOREVER95_DISK_MANIFEST_${W95T_DISK})
        get_property(base_files GLOBAL PROPERTY FOREVER95_DISK_FILES_${W95T_DISK})
        if(NOT command_path MATCHES "^OUT/BIN/[^/]+$")
            message(FATAL_ERROR "W95T ${id}: a probe on a disk starts from OUT\\BIN, not ${command}")
        endif()
        set(probe_directory "${CMAKE_BINARY_DIR}/tests/w95t/${id}")
        set(manifest_text "include ${base_manifest}\ndir W95T\\OUT\\BIN\n")
        string(APPEND manifest_text "file W95T\\${command} ${program}\n")
        foreach(library IN LISTS probe_libraries)
            get_filename_component(library_name "${library}" NAME)
            string(APPEND manifest_text "file W95T\\OUT\\BIN\\${library_name} ${library}\n")
        endforeach()
        foreach(windows_file IN LISTS local_windows)
            get_filename_component(windows_name "${windows_file}" NAME)
            string(APPEND manifest_text "file WINDOWS\\${windows_name} ${windows_file}\n")
        endforeach()
        file(CONFIGURE OUTPUT "${probe_directory}/disk.txt" CONTENT "${manifest_text}" @ONLY)
        string(STRIP "${input} ${command} ${arguments}" run_line)
        set(run_text "${run_line}\r\n")
        foreach(registry_file IN LISTS W95T_REGISTRY)
            file(STRINGS "${registry_file}" registry_lines)
            foreach(registry_line IN LISTS registry_lines)
                if(NOT registry_line STREQUAL "" AND NOT registry_line MATCHES "^#")
                    string(APPEND run_text "reg ${registry_line}\r\n")
                endif()
            endforeach()
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${registry_file}")
        endforeach()
        if(DEFINED W95T_CASCADE)
            string(APPEND run_text "cascade ${W95T_CASCADE}\r\n")
        endif()
        if(DEFINED W95T_ENVIRONMENT)
            file(READ "${W95T_ENVIRONMENT}" environment_text)
            string(REGEX REPLACE "\r" "" environment_text "${environment_text}")
            string(REGEX REPLACE "(^|\n)#[^\n]*" "\\1" environment_text "${environment_text}")
            string(REGEX REPLACE "\n\n+" "\n" environment_text "${environment_text}")
            string(REGEX REPLACE "^\n+|\n+$" "" environment_text "${environment_text}")
            if(NOT environment_text STREQUAL "")
                string(REPLACE "\n" "\r\nenv " environment_text "${environment_text}")
                string(APPEND run_text "env ${environment_text}\r\n")
            endif()
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${W95T_ENVIRONMENT}")
        endif()
        file(CONFIGURE OUTPUT "${probe_directory}/RUN.TXT" CONTENT "${run_text}" @ONLY)
        string(TOLOWER "w95t_${id}" disk_name)
        forever95_build_disk(
            NAME ${disk_name}
            MANIFEST "${probe_directory}/disk.txt"
            FILES "${base_manifest}" ${base_files} "${program}" ${probe_libraries} ${local_windows}
            OUT_VARIABLE disk)
        set(program "${FOREVER95_W95T_RUNNER}")
        if(W95T_SHELL)
            set(program "${FOREVER95_W95T_SHELL_RUNNER}")
            list(APPEND test_arguments LIBRARIES "${FOREVER95_SHELL_PROGRAM}")
        endif()
        list(APPEND test_arguments INPUT "${probe_directory}/RUN.TXT")
        set(system c_drive)
        if(DEFINED W95T_SLAVE_DRIVE)
            set(system c_drive_d_ide)
            list(APPEND test_arguments SLAVE_DRIVE "${W95T_SLAVE_DRIVE}")
        endif()
        if(DEFINED W95T_CD)
            string(APPEND system _cd)
            list(APPEND test_arguments CD ${W95T_CD})
        endif()
        if(DEFINED W95T_NETWORK)
            string(APPEND system _network)
        endif()
        foreach(option CD_MEDIA INPUT_SCRIPT INPUT_READY)
            if(DEFINED W95T_${option})
                list(APPEND test_arguments ${option} "${W95T_${option}}")
            endif()
        endforeach()
        list(APPEND test_arguments SYSTEM ${system} LIBRARIES "${disk}")
        list(APPEND expect "CHECK: volume_offered PASS")
    endif()

    if(DEFINED W95T_NETWORK)
        if(DEFINED W95T_DISK AND NOT W95T_NETWORK STREQUAL "peer")
            message(FATAL_ERROR "W95T ${id}: with a DISK the NETWORK is peer")
        endif()
        if(W95T_NETWORK STREQUAL "peer")
            list(APPEND test_arguments NET peer)
        endif()
        if(NOT DEFINED W95T_DISK)
            set(system network_alone)
            if(W95T_NETWORK STREQUAL "peer")
                set(system network)
            endif()
            list(APPEND test_arguments SYSTEM ${system} LIBRARIES "${FOREVER95_WSOCK32_LIBRARY}"
                 "${FOREVER95_ICMP_LIBRARY}")
        endif()
        list(APPEND W95T_LABELS net winsock)
        list(APPEND expect "CHECK: network_offered PASS")
    endif()

    set(twin_arguments ${test_arguments})
    list(APPEND test_arguments STDOUT_EXACT "${stdout_file}")
    if(DEFINED W95T_UNTIL_LINE)
        list(APPEND test_arguments STDOUT_UNTIL "${W95T_UNTIL_LINE}")
    endif()
    if(W95T_SKIP)
        list(APPEND test_arguments STDOUT_SKIP ${W95T_SKIP})
    endif()
    if(W95T_UNINDEX)
        list(APPEND test_arguments STDOUT_UNINDEX)
    endif()
    # CONSOLE_VIEW gives a probe that makes itself a console the console's
    # window, CONSOLE.EXE, as forever95_add_qemu_test's keyword does.
    if(W95T_CONSOLE_VIEW)
        list(APPEND test_arguments CONSOLE_VIEW)
    endif()
    if(W95T_MASK)
        list(APPEND test_arguments STDOUT_MASK ${W95T_MASK})
    endif()
    if(W95T_INTERLEAVED)
        list(APPEND test_arguments STDOUT_INTERLEAVED ${W95T_INTERLEAVED})
    endif()
    if(W95T_FAULTS)
        list(APPEND test_arguments ALLOW_FAULTS ${W95T_FAULTS})
    endif()

    set(suite w95t.run)
    if(W95T_PAGE_ZERO)
        set(suite w95t.run_page_zero)
        list(APPEND expect "CHECK: page_zero_given PASS")
    endif()

    forever95_add_qemu_test(
        NAME "${name}"
        SUITE ${suite}
        APP "${program}"
        ${test_arguments}
        LABELS w95t historical ${W95T_LABELS}
        EXPECT ${expect}
        REJECT ${reject})

    # PIXELS, in a build with Windows 95's pictures and the runs' shots at
    # hand (ADR-234): a twin of the run, held to no line, keeps a screendump
    # at each of the probe's shots, and shots.folders_<mode> compares them
    # with Windows 95's, window by window, within the budgets of
    # tests/shots/folders_<mode>.budgets, up to the UNTIL_LINE if there is
    # one. A red line hold so never hides the pixels' verdict. SHOTS' own
    # modes take run 11's shots of Explorer, its Registry Editor modes
    # (SHOTSR*) being shots.regedit_<mode> instead; a probe's own shots name
    # the runs that took theirs (SHOTS_RUNS), and are shots.<id> with
    # tests/shots/<id>.budgets.
    set(shots_runs run11-explorer)
    if(DEFINED W95T_SHOTS_RUNS)
        set(shots_runs ${W95T_SHOTS_RUNS})
    endif()
    set(shots_dirs)
    set(shots_there TRUE)
    foreach(run IN LISTS shots_runs)
        list(APPEND shots_dirs --shots "${FOREVER95_SHOTS_DIR}/${run}")
        if(NOT EXISTS "${FOREVER95_SHOTS_DIR}/${run}")
            set(shots_there FALSE)
        endif()
    endforeach()
    if(W95T_PIXELS AND FOREVER95_WIN95_FONTS AND shots_there)
        string(TOLOWER "${id}" mode)
        if(mode MATCHES "^shotsr[0-9]*$")
            string(REGEX REPLACE "^shots" "" mode "${mode}")
            set(pixels_name "regedit_${mode}")
        elseif(mode MATCHES "^shotspa[0-9]*$")
            string(REGEX REPLACE "^shots" "" mode "${mode}")
            set(pixels_name "paint_${mode}")
        elseif(mode MATCHES "^shotswp[0-9]*$")
            string(REGEX REPLACE "^shots" "" mode "${mode}")
            set(pixels_name "wordpad_${mode}")
        elseif(mode MATCHES "^shots")
            string(REGEX REPLACE "^shots" "" mode "${mode}")
            set(pixels_name "folders_${mode}")
        else()
            set(pixels_name "${mode}")
        endif()
        set(run_name "shots.${pixels_name}.run")
        set(logs "${CMAKE_BINARY_DIR}/tests/logs")
        set(twin_expect ${expect})
        list(FILTER twin_expect EXCLUDE REGEX "^APP_STDOUT: ")
        forever95_add_qemu_test(
            NAME "${run_name}"
            SUITE w95t.run
            APP "${program}"
            ${twin_arguments}
            SHOT_DUMPS "${logs}"
            LABELS shots local ${W95T_LABELS}
            EXPECT ${twin_expect}
            REJECT ${reject})
        set_tests_properties("${run_name}" PROPERTIES FIXTURES_SETUP "${pixels_name}")
        set(until)
        if(DEFINED W95T_UNTIL_LINE)
            set(until --until "${W95T_UNTIL_LINE}")
        endif()
        add_test(NAME "shots.${pixels_name}"
            COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/shots_compare.py"
                    --trace "${output_file}" --log "${logs}/${run_name}.log" --dumps "${logs}"
                    --stem "${run_name}" ${shots_dirs}
                    --budgets "${CMAKE_SOURCE_DIR}/tests/shots/${pixels_name}.budgets"
                    --out "${logs}/shots.${pixels_name}" ${until})
        set_tests_properties("shots.${pixels_name}" PROPERTIES
            FIXTURES_REQUIRED "${pixels_name}"
            LABELS "shots;local"
            PASS_REGULAR_EXPRESSION "SHOTS: PASS")
    endif()
endfunction()
