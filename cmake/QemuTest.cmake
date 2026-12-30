# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# forever95_add_qemu_test registers one booted test. Each test boots a machine of
# its own, from read-only inputs and a fresh copy of any disk, so that no test
# can observe state left behind by another.
#
# INPUT names a file the kernel serves as the program's standard input. It goes
# in as a second module called STDIN.TXT, and the application module is called
# APP.EXE, on both boot paths: the kernel finds modules by those names once
# there is more than one.
#
# ARGS is the application's arguments. They follow the separator word "--" on
# its module line on both boot paths (ADR-071), so they must not contain a
# comma, which QEMU's direct path takes as the end of the module.
#
# NEXT_APP names a second program for a suite that runs two in one boot. It
# goes in as a module called NEXT.EXE, with NEXT_ARGS as its arguments.
#
# LIBRARIES lists DLL files, each packaged as a further module named after its
# own file name (ADR-042), which is why those names must be the ones the
# program imports. MEMORY is the guest RAM in MiB; the default is the
# harness's 64. TIMEOUT is the harness's timeout in seconds, for a program
# that runs longer than the default by design; CTest's grows with it.
#
# REAL_TIME is the reason why a test keeps the host's time when the others skip
# what their guests only wait through (FOREVER95_SKIP_IDLE, ADR-633). GUEST_TIME
# always gives a test its guest's own time, which no busy host stretches: for
# one that measures time.
#
# VGA names QEMU's display card (std, cirrus, none), its default unless given.
# ALSO_CPU names a QEMU CPU model to run the same image on as a second test,
# <NAME>.<model>, labelled cpu<model>. CPU names the one the test itself runs
# on, for a test whose markers depend on it, and takes no ALSO_CPU; what QEMU
# lets a model lack or have follows it (pentium3,-hypervisor). QEMU's
# default model is otherwise the one every test runs on (ADR-053).
#
# KERNEL names the kernel target to boot; the default is kernel.elf, the one
# with the test controller. COMMAND_LINE replaces the suite name as the
# kernel's command line, and DONE_MARKER the line that says the guest
# finished well, for a kernel that has no suites and prints no verdict.
# ENGINE boots the same kernel's second one, in which the code of every Win32
# program runs on an engine (ADR-961, tests/engine/w32host.cmake), as every
# test does in a tree that is set up with FOREVER95_ENGINE. SLOW_CLOCK has such
# a kernel's clocks go so many times slower, for a program that has so many
# seconds for what it does and needs more on an engine (ADR-962). A test that
# waits for nothing outside its guest goes by its guest's own time then. Each
# W95T program does in that tree, ten times slower. No other kernel has a slower
# clock.
# A test boots through QEMU's own Multiboot loader (-kernel), its program and
# libraries passed as modules, unless it takes SHOTS dumps (SHOT_DUMPS) or says
# ISO, for a test of GRUB's own path (its command line, its framebuffer;
# TEXT_SCREEN beside it leaves the screen in text mode). The
# others get no image, so that a kernel change does not rewrite a copy of the
# kernel per test. A test with SCREENDUMP and no start list of its own carries
# the display driver's (display), which sets the screen's mode through the
# card's BIOS (ADR-403), and the word display on its command line, by which
# the test kernel starts that list before the suite. DIRECT, which predates
# the default, stays on the tests that chose QEMU's loader for its command line.
#
# STDOUT_EXACT names a file of the program's output lines, which the output
# has to match in order and with nothing else ("=" and a line, or "^" and a
# prefix); STDOUT_SKIP gives patterns of program lines it leaves out, and
# STDOUT_UNINDEX drops a probe's order lines and each traced message's index
# from the program's lines, as W95tTests.cmake's UNINDEX does to the file;
# STDOUT_MASK gives pairs of a pattern and the text that replaces what it
# matches in the program's lines, as MASK does to the file. STDOUT_UNTIL ends
# the run once a program line holds its text, and holds the program's lines
# only up to that one, as W95tTests.cmake's UNTIL_LINE cuts the file; the
# guest's own end is not looked for. STDOUT_INTERLEAVED gives the expressions
# of streams whose runs of lines are compared stream by stream on both sides,
# as W95tTests.cmake's INTERLEAVED says. ALLOW_FAULTS gives texts, each of
# which lets exactly one USER_EXCEPTION line that holds it through, and must.
#
# SCREENDUMP gives the SHA-256 a QEMU screenshot's pixels must have. The
# harness takes it when the guest prints GUI_FRAME_READY, saves it next to the
# log as a PPM and a PNG, and also holds it to the guest's own GUI_FRAME_HASH
# (ADR-070); any holds it to that alone, where the picture is held elsewhere
# and the question is whether the screen shows it. GOLDEN_MISMATCH expects the screenshot to differ from that hash
# and nothing else to fail. A test with SCREENDUMP takes no ALSO_CPU twin,
# which would write the same file. SCREENDUMP_AT takes it at a text the guest
# prints instead, ends the guest there and holds it to the SHA-256 alone: what
# stays on the screen of a guest that has stopped and hashed nothing.
#
# FOREVER95_SCENES_UNPINNED, set by a local build that draws text in Windows
# 95's own fonts, keeps every scene but scene A from its pinned value: a frame
# still has to be hashed, and a screenshot to be what the guest hashed, but
# those frames are for comparing with the reference machine's own screens.
# Scene A has no text in a font a program chooses, so it stays held.
#
# INPUT_SCRIPT names a file of keys, moves and clicks. The harness injects it
# through QMP when the guest prints INPUT_READY, then sends a byte on the
# serial line (ADR-081); INPUT_READY names another line to wait for, for a
# kernel with no test controller. EVENTS_EXACT holds the guest's INPUT_EVENT
# lines to a file of them, in order, as STDOUT_EXACT does for program output.
#
# SHOT_DUMPS names a directory where the harness keeps a screendump at each
# shot a SHOTS probe says it took, as <log's name>.<shot>.ppm (ADR-231).

# SYSTEM names a start list forever95_build_system made (ADR-177): its
# START.LST and the component images go in as further modules, each named
# after its file.

# forever95_system_ini writes the SYSTEM.INI a boot carries for INIT.EXE,
# whose [boot] shell= starts SHELL's file by its name, with ARGS (ADR-174).
function(forever95_system_ini out_variable name shell shell_args)
    get_filename_component(shell_name "${shell}" NAME)
    set(command_line "${shell_name}")
    if(NOT shell_args STREQUAL "")
        string(APPEND command_line " ${shell_args}")
    endif()
    set(file "${CMAKE_BINARY_DIR}/tests/init/${name}/SYSTEM.INI")
    forever95_write_if_changed("${file}" "[boot]\r\nshell=${command_line}\r\n")
    set(${out_variable} "${file}" PARENT_SCOPE)
endfunction()

# forever95_release_menu(<title> <kernel>) sets, for the GRUB menu its caller
# is about to write, what a release's has and a test's has not (ADR-800): in
# FOREVER95_MENU_SECONDS how long it waits for a key, and in
# FOREVER95_MESSAGES_ENTRY its last entry, which starts <kernel>, a path and
# its words, with the caller's FOREVER95_MODULE_LINE as the entry <title>
# does, and has init show Forever95's messages in place of its window.
function(forever95_release_menu title kernel)
    string(STRIP "${kernel}" kernel)
    string(CONCAT entry "\n\nmenuentry \"${title} and show its messages\" {\n"
                        "    multiboot ${kernel} messages\n"
                        "${FOREVER95_MODULE_LINE}    boot\n}")
    set(FOREVER95_MENU_SECONDS 3 PARENT_SCOPE)
    set(FOREVER95_MESSAGES_ENTRY "${entry}" PARENT_SCOPE)
endfunction()

# forever95_build_boot_image makes the GRUB image a test boots, or one to
# boot by hand: the kernel, its command line and its modules, each module
# named as the kernel finds it. APP_ARGUMENTS and NEXT_ARGUMENTS are the
# module line's tail, " -- ..." or nothing; APP_NAME is the name the program
# goes by, APP.EXE unless it is INIT.EXE. PART_OF names the target that makes
# the image, images (the default build) unless another is named; a release's
# (release-<name>) waits for release_guard, and its menu offers Forever95's
# messages, where any other image starts at once. OUTPUT puts the image there, in
# tests/<NAME>.iso's place. The files are staged only where their bytes
# change, and the image is made beside the old one and renamed over it, so a
# machine booted from the old image keeps it. TEXT_SCREEN has GRUB hand over a
# text screen, as on a card with no mode it can set: said after the multiboot
# command, which puts the kernel's own wish in the same variable.
function(forever95_build_boot_image)
    cmake_parse_arguments(IMAGE "TEXT_SCREEN"
        "NAME;KERNEL;COMMAND_LINE;APP;APP_NAME;APP_ARGUMENTS;NEXT_APP;NEXT_ARGUMENTS;INPUT;OUT_VARIABLE;PART_OF;OUTPUT"
        "LIBRARIES;FILES" ${ARGN})

    if(NOT IMAGE_APP_NAME)
        set(IMAGE_APP_NAME APP.EXE)
    endif()
    if(NOT IMAGE_PART_OF)
        set(IMAGE_PART_OF images)
    endif()

    set(library_names "")
    foreach(library IN LISTS IMAGE_LIBRARIES)
        get_filename_component(library_name "${library}" NAME)
        list(APPEND library_names "${library_name}")
    endforeach()

    set(iso_root "${CMAKE_BINARY_DIR}/tests/iso/${IMAGE_NAME}")
    set(iso_file "${CMAKE_BINARY_DIR}/tests/${IMAGE_NAME}.iso")
    if(IMAGE_OUTPUT)
        set(iso_file "${IMAGE_OUTPUT}")
    endif()
    get_filename_component(iso_directory "${iso_file}" DIRECTORY)

    set(FOREVER95_KERNEL_FILE "${IMAGE_KERNEL}")
    set(FOREVER95_COMMAND_LINE "${IMAGE_COMMAND_LINE}")
    set(FOREVER95_MODULE_LINE "")
    if(IMAGE_APP)
        string(APPEND FOREVER95_MODULE_LINE
            "    module /boot/${IMAGE_APP_NAME} ${IMAGE_APP_NAME}${IMAGE_APP_ARGUMENTS}\n")
    endif()
    if(IMAGE_NEXT_APP)
        string(APPEND FOREVER95_MODULE_LINE
            "    module /boot/NEXT.EXE NEXT.EXE${IMAGE_NEXT_ARGUMENTS}\n")
    endif()
    if(IMAGE_INPUT)
        string(APPEND FOREVER95_MODULE_LINE "    module /boot/STDIN.TXT STDIN.TXT\n")
    endif()
    foreach(library_name IN LISTS library_names)
        string(APPEND FOREVER95_MODULE_LINE
            "    module /boot/${library_name} ${library_name}\n")
    endforeach()
    # A GUI boot's COMDLG32.DLL, the catalog's built-in library: the word
    # BUILTIN keeps its module apart from the boot's own (ADR-252).
    if(FOREVER95_COMDLG32_LIBRARY)
        string(APPEND FOREVER95_MODULE_LINE
            "    module /boot/builtin.dll BUILTIN COMDLG32.DLL\n")
    endif()
    if(IMAGE_TEXT_SCREEN)
        string(APPEND FOREVER95_MODULE_LINE "    set gfxpayload=text\n")
    endif()
    set(FOREVER95_MENU_TITLE "Forever95 kernel")
    set(FOREVER95_MENU_SECONDS 0)
    set(FOREVER95_MESSAGES_ENTRY "")
    if(IMAGE_PART_OF MATCHES "^release-")
        set(FOREVER95_MENU_TITLE "Start Forever95")
        forever95_release_menu("${FOREVER95_MENU_TITLE}"
                               "/boot/${IMAGE_KERNEL} ${IMAGE_COMMAND_LINE}")
    endif()
    configure_file("${CMAKE_SOURCE_DIR}/grub/grub.cfg.in"
        "${iso_root}/boot/grub/grub.cfg" @ONLY)

    set(iso_inputs ${IMAGE_KERNEL} "${iso_root}/boot/grub/grub.cfg")
    set(copy_app_command ${CMAKE_COMMAND} -E true)
    if(IMAGE_APP)
        set(copy_app_command
            ${CMAKE_COMMAND} -E copy_if_different "${IMAGE_APP}"
            "${iso_root}/boot/${IMAGE_APP_NAME}")
        list(APPEND iso_inputs "${IMAGE_APP}")
    endif()
    set(copy_next_command ${CMAKE_COMMAND} -E true)
    if(IMAGE_NEXT_APP)
        set(copy_next_command
            ${CMAKE_COMMAND} -E copy_if_different "${IMAGE_NEXT_APP}"
            "${iso_root}/boot/NEXT.EXE")
        list(APPEND iso_inputs "${IMAGE_NEXT_APP}")
    endif()
    set(copy_input_command ${CMAKE_COMMAND} -E true)
    if(IMAGE_INPUT)
        set(copy_input_command
            ${CMAKE_COMMAND} -E copy_if_different "${IMAGE_INPUT}"
            "${iso_root}/boot/STDIN.TXT")
        list(APPEND iso_inputs "${IMAGE_INPUT}")
    endif()
    set(copy_library_commands "")
    foreach(library library_name IN ZIP_LISTS IMAGE_LIBRARIES library_names)
        list(APPEND copy_library_commands
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${library}"
                    "${iso_root}/boot/${library_name}")
        list(APPEND iso_inputs "${library}")
    endforeach()
    if(FOREVER95_COMDLG32_LIBRARY)
        list(APPEND copy_library_commands
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${FOREVER95_COMDLG32_LIBRARY}"
                    "${iso_root}/boot/builtin.dll")
        list(APPEND iso_inputs "${FOREVER95_COMDLG32_LIBRARY}")
    endif()
    foreach(file IN LISTS IMAGE_FILES)
        list(APPEND copy_library_commands
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${file}" "${iso_root}/")
        list(APPEND iso_inputs "${file}")
    endforeach()

    # My Computer shows a disc by its label, which grub-mkrescue makes ISOIMAGE:
    # a release's has a name.
    set(label "")
    if(IMAGE_PART_OF MATCHES "^release-")
        set(label -- -volid FOREVER95)
    endif()
    add_custom_command(
        OUTPUT "${iso_file}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:${IMAGE_KERNEL}> "${iso_root}/boot/${IMAGE_KERNEL}"
        COMMAND ${copy_app_command}
        COMMAND ${copy_next_command}
        COMMAND ${copy_input_command}
        ${copy_library_commands}
        COMMAND ${CMAKE_COMMAND} -E make_directory "${iso_directory}"
        COMMAND ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV}
                "${FOREVER95_GRUB_MKRESCUE}" -d "${FOREVER95_GRUB_MODULE_DIR}"
                -o "${iso_file}.new" "${iso_root}" ${label}
        COMMAND ${CMAKE_COMMAND} -E rename "${iso_file}.new" "${iso_file}"
        DEPENDS ${iso_inputs}
        COMMENT "Building boot image for ${IMAGE_NAME}"
        VERBATIM)

    add_custom_target(${IMAGE_NAME}_image DEPENDS "${iso_file}")
    add_dependencies(${IMAGE_PART_OF} ${IMAGE_NAME}_image)
    if(IMAGE_PART_OF MATCHES "^release-")
        add_dependencies(${IMAGE_NAME}_image release_guard)
    endif()

    set(${IMAGE_OUT_VARIABLE} "${iso_file}" PARENT_SCOPE)
endfunction()

function(forever95_add_qemu_test)
    cmake_parse_arguments(TEST "EXPECT_FAILURE;DIRECT;ISO;GOLDEN_MISMATCH;STDOUT_UNINDEX;CONSOLE_VIEW;INIT;BOOT_WINDOW;SLAVE_SNAPSHOT;GUEST_TIME;FM;TEXT_SCREEN;ENGINE" "NAME;SUITE;APP;SHELL;SHELL_ARGS;SYSTEM;ARGS;NEXT_APP;NEXT_ARGS;INPUT;MEMORY;CPU;ALSO_CPU;VGA;KERNEL;COMMAND_LINE;DONE_MARKER;SCREENDUMP;STDOUT_EXACT;STDOUT_UNTIL;INPUT_SCRIPT;INPUT_READY;EVENTS_EXACT;TIMEOUT;RTC;REAL_TIME;DRIVE;SLAVE_DRIVE;BOOTS;SHOT_DUMPS;SCREENDUMP_AT;SOUND;SOUND_EXPECT;CD_MEDIA;NET;SLOW_CLOCK"
        "EXPECT;REJECT;LABELS;LIBRARIES;STDOUT_SKIP;STDOUT_MASK;STDOUT_INTERLEAVED;ALLOW_FAULTS;BOOT_EXPECT;CD;PCI_CARDS" ${ARGN})

    if(NOT TEST_NAME)
        message(FATAL_ERROR "forever95_add_qemu_test requires NAME")
    endif()
    # CONSOLE_VIEW puts our console window program in the boot, beside the
    # program, for a console the kernel shows to get its window (ADR-171).
    if(TEST_CONSOLE_VIEW)
        list(APPEND TEST_LIBRARIES "${FOREVER95_CONSOLE_PROGRAM}")
    endif()
    # INIT boots APP, INIT.EXE unless named, as INIT.EXE (ADR-174); SHELL is
    # the program its SYSTEM.INI names, with SHELL_ARGS, a module under its
    # own file name.
    set(app_name APP.EXE)
    if(TEST_INIT)
        set(app_name INIT.EXE)
        if(NOT TEST_APP)
            set(TEST_APP "${FOREVER95_INIT_PROGRAM}")
        endif()
    endif()
    # Init shows its messages in every test of the runtime kernel with a window
    # system, but one with BOOT_WINDOW, which has the window a release has in
    # their place (ADR-800).
    if(TEST_INIT AND FOREVER95_GUI AND TEST_KERNEL STREQUAL "forever95.elf" AND NOT TEST_BOOT_WINDOW)
        string(APPEND TEST_COMMAND_LINE " messages")
    endif()
    if(TEST_SHELL)
        forever95_system_ini(system_ini "${TEST_NAME}" "${TEST_SHELL}" "${TEST_SHELL_ARGS}")
        list(APPEND TEST_LIBRARIES "${TEST_SHELL}" "${system_ini}")
    endif()
    # A screenshot is of a screen the display driver set up (ADR-403).
    set(display_first FALSE)
    if(TEST_SCREENDUMP AND NOT TEST_SYSTEM AND NOT TEST_ISO)
        set(TEST_SYSTEM display)
        set(display_first TRUE)
    endif()
    if(TEST_SYSTEM)
        get_property(system_modules GLOBAL PROPERTY FOREVER95_SYSTEM_${TEST_SYSTEM}_MODULES)
        if(NOT system_modules)
            message(FATAL_ERROR "${TEST_NAME}: no start list called ${TEST_SYSTEM}")
        endif()
        list(APPEND TEST_LIBRARIES ${system_modules})
    endif()
    if(NOT TEST_SUITE)
        set(TEST_SUITE "${TEST_NAME}")
    endif()
    if(NOT TEST_KERNEL)
        set(TEST_KERNEL kernel.elf)
    endif()
    if(NOT TEST_COMMAND_LINE)
        set(TEST_COMMAND_LINE "${TEST_SUITE}")
        if(display_first)
            set(TEST_COMMAND_LINE "display ${TEST_SUITE}")
        endif()
    endif()
    if(TEST_ENGINE OR FOREVER95_ENGINE)
        set(TEST_KERNEL "engine_${TEST_KERNEL}")
    endif()

    set(log_dir "${CMAKE_BINARY_DIR}/tests/logs")

    set(app_arguments "")
    if(TEST_ARGS)
        if(TEST_ARGS MATCHES ",")
            message(FATAL_ERROR "${TEST_NAME}: ARGS cannot contain a comma")
        endif()
        set(app_arguments " -- ${TEST_ARGS}")
    endif()
    set(next_arguments "")
    if(TEST_NEXT_ARGS)
        if(TEST_NEXT_ARGS MATCHES ",")
            message(FATAL_ERROR "${TEST_NAME}: NEXT_ARGS cannot contain a comma")
        endif()
        set(next_arguments " -- ${TEST_NEXT_ARGS}")
    endif()

    set(timeout ${FOREVER95_TEST_TIMEOUT_SECONDS})
    set(ctest_timeout ${FOREVER95_CTEST_TIMEOUT_SECONDS})
    if(TEST_TIMEOUT)
        set(timeout ${TEST_TIMEOUT})
        # What a test asks for itself was measured on a PC.
        if(FOREVER95_ENGINE)
            math(EXPR timeout "${timeout} * 2")
        endif()
        math(EXPR ctest_timeout "${timeout} + ${FOREVER95_CTEST_TIMEOUT_SECONDS} - ${FOREVER95_TEST_TIMEOUT_SECONDS}")
    endif()
    # The timeout is each boot's own.
    if(TEST_BOOTS)
        math(EXPR ctest_timeout "${timeout} * ${TEST_BOOTS} + ${FOREVER95_CTEST_TIMEOUT_SECONDS} - ${FOREVER95_TEST_TIMEOUT_SECONDS}")
    endif()

    set(harness_args
        --timeout ${timeout}
        --qemu "${FOREVER95_QEMU}")

    if(TEST_EXPECT_FAILURE)
        list(APPEND harness_args --expect-failure)
    endif()
    if(TEST_MEMORY)
        list(APPEND harness_args --memory ${TEST_MEMORY})
    endif()
    if(TEST_RTC)
        list(APPEND harness_args --rtc "${TEST_RTC}")
    endif()
    if(TEST_VGA)
        list(APPEND harness_args --vga "${TEST_VGA}")
    endif()
    if(TEST_SHOT_DUMPS)
        list(APPEND harness_args --shot-dumps "${TEST_SHOT_DUMPS}")
    endif()
    # DRIVE puts the IDE disk forever95_build_disk made under that name in the
    # primary master (ADR-194); the harness gives each run a fresh copy.
    if(TEST_DRIVE)
        get_property(drive GLOBAL PROPERTY FOREVER95_IDE_DISK_${TEST_DRIVE})
        if(NOT drive)
            message(FATAL_ERROR "${TEST_NAME}: no IDE disk called ${TEST_DRIVE}")
        endif()
        list(APPEND harness_args --drive "${drive}")
    endif()
    # SOUND puts a sound card in the machine (ADR-380): sb16, QEMU's Sound
    # Blaster 16 at its usual 220h, IRQ 5, DMA 1 and 5.
    if(TEST_SOUND)
        list(APPEND harness_args --sound "${TEST_SOUND}")
    endif()
    # FM puts an FM chip in the machine (ADR-729), a Sound Blaster's or an
    # AdLib's: QEMU's OPL2 at 388h, a device of its own beside its sb16.
    if(TEST_FM)
        list(APPEND harness_args --fm)
    endif()
    # PCI_CARDS puts network cards with no network behind them in the machine
    # (ADR-690), QEMU's rtl8139 and ne2k_pci, in the PCI slots from 3 on; the
    # firmware gives those in 3 and 4 one interrupt line. The card QEMU adds by
    # itself is left out.
    foreach(card IN LISTS TEST_PCI_CARDS)
        list(APPEND harness_args --pci-card "${card}")
    endforeach()
    # NET puts an RTL8139 on a network of its own in the machine (ADR-693), in
    # PCI slot 3: user, QEMU's, which offers an address and reaches nothing
    # outside; peer, the harness's, which sends frames back
    # (tools/net_peer.py); or busy, that one with others on it who talk all
    # the time. An INPUT_SCRIPT can pull its cable out.
    if(TEST_NET)
        list(APPEND harness_args --net "${TEST_NET}")
    endif()
    # SOUND_EXPECT records what the cards played beside the log and holds it to
    # that tune file: a wave's sample for sample (ADR-382), an FM chip's by its
    # pitches and their lengths (ADR-729).
    if(TEST_SOUND_EXPECT)
        list(APPEND harness_args --sound-expect "${TEST_SOUND_EXPECT}")
    endif()
    # SLAVE_DRIVE puts another such disk in the primary slave (ADR-195), or an
    # image forever95_disk_image registered. SLAVE_SNAPSHOT reads it in place
    # through QEMU's snapshot, never copied, its writes thrown away: the only
    # way to attach an image made outside the build, which a run never writes.
    if(TEST_SLAVE_SNAPSHOT AND NOT TEST_SLAVE_DRIVE)
        message(FATAL_ERROR "${TEST_NAME}: SLAVE_SNAPSHOT needs SLAVE_DRIVE")
    endif()
    if(TEST_SLAVE_DRIVE)
        get_property(slave GLOBAL PROPERTY FOREVER95_IDE_DISK_${TEST_SLAVE_DRIVE})
        if(NOT slave)
            message(FATAL_ERROR "${TEST_NAME}: no IDE disk called ${TEST_SLAVE_DRIVE}")
        endif()
        get_property(made_outside GLOBAL PROPERTY FOREVER95_DISK_IMAGE_${TEST_SLAVE_DRIVE})
        if(made_outside AND NOT TEST_SLAVE_SNAPSHOT)
            message(FATAL_ERROR "${TEST_NAME}: the disk image ${TEST_SLAVE_DRIVE} is attached "
                                "only with SLAVE_SNAPSHOT")
        endif()
        list(APPEND harness_args --slave-drive "${slave}")
        if(TEST_SLAVE_SNAPSHOT)
            list(APPEND harness_args --slave-snapshot)
        endif()
    endif()
    # CD puts discs in the secondary channel's CD drives, its master first, or its slave alone
    # beside an ISO (ADR-468): an image's path, or empty for a drive with no disc. CD_MEDIA is
    # the folder an input script's cd steps take their discs from.
    foreach(cd IN LISTS TEST_CD)
        list(APPEND harness_args --cd "${cd}")
    endforeach()
    if(TEST_CD_MEDIA)
        list(APPEND harness_args --cd-media "${TEST_CD_MEDIA}")
    endif()
    # BOOTS boots the guest that many times on that disk, one after the
    # other; each BOOT_EXPECT entry is "N:TEXT", TEXT looked for in boot N.
    if(TEST_BOOTS)
        list(APPEND harness_args --boots ${TEST_BOOTS})
    endif()
    foreach(entry IN LISTS TEST_BOOT_EXPECT)
        string(FIND "${entry}" ":" colon)
        if(colon LESS 1 OR NOT TEST_BOOTS)
            message(FATAL_ERROR "${TEST_NAME}: BOOT_EXPECT takes \"N:TEXT\", with BOOTS")
        endif()
        string(SUBSTRING "${entry}" 0 ${colon} boot)
        math(EXPR after "${colon} + 1")
        string(SUBSTRING "${entry}" ${after} -1 text)
        list(APPEND harness_args --expect-boot ${boot} "${text}")
    endforeach()
    if(TEST_DONE_MARKER)
        list(APPEND harness_args --done-marker "${TEST_DONE_MARKER}")
    endif()
    if(TEST_STDOUT_EXACT)
        list(APPEND harness_args --stdout-exact "${TEST_STDOUT_EXACT}")
        if(TEST_STDOUT_UNINDEX)
            list(APPEND harness_args --stdout-unindex)
        endif()
        if(DEFINED TEST_STDOUT_UNTIL)
            list(APPEND harness_args --stdout-until "${TEST_STDOUT_UNTIL}")
        endif()
        foreach(pattern IN LISTS TEST_STDOUT_SKIP)
            list(APPEND harness_args --stdout-skip "${pattern}")
        endforeach()
        list(LENGTH TEST_STDOUT_MASK mask_length)
        set(mask_index 0)
        while(mask_index LESS mask_length)
            list(GET TEST_STDOUT_MASK ${mask_index} mask_pattern)
            math(EXPR mask_index "${mask_index} + 1")
            list(GET TEST_STDOUT_MASK ${mask_index} mask_text)
            math(EXPR mask_index "${mask_index} + 1")
            list(APPEND harness_args --stdout-mask "${mask_pattern}" "${mask_text}")
        endwhile()
        foreach(pattern IN LISTS TEST_STDOUT_INTERLEAVED)
            list(APPEND harness_args --stdout-interleaved "${pattern}")
        endforeach()
    endif()
    foreach(fault IN LISTS TEST_ALLOW_FAULTS)
        list(APPEND harness_args --allow-fault "${fault}")
    endforeach()
    if(TEST_INPUT_SCRIPT)
        list(APPEND harness_args --input-script "${TEST_INPUT_SCRIPT}")
    endif()
    if(TEST_INPUT_READY)
        list(APPEND harness_args --input-ready "${TEST_INPUT_READY}")
    endif()
    if(TEST_EVENTS_EXACT)
        list(APPEND harness_args --events-exact "${TEST_EVENTS_EXACT}")
    endif()
    if(TEST_SCREENDUMP)
        set(golden "${TEST_SCREENDUMP}")
        if(FOREVER95_SCENES_UNPINNED AND NOT TEST_GOLDEN_MISMATCH AND
           NOT golden STREQUAL "${FOREVER95_SCENE_PRIMITIVES_SHA256}")
            set(golden any)
        endif()
        list(APPEND harness_args
            --screendump "${log_dir}/${TEST_NAME}.ppm"
            --golden "${golden}")
        if(TEST_SCREENDUMP_AT)
            list(APPEND harness_args --screendump-at "${TEST_SCREENDUMP_AT}")
        endif()
        if(TEST_GOLDEN_MISMATCH)
            list(APPEND harness_args --expect-golden-mismatch)
        endif()
    endif()

    # With FOREVER95_SKIP_IDLE in the environment, the time a guest only waits
    # through is skipped (ADR-633), where nothing outside the guest goes by
    # the host's time: injected input, a disk, a CD, a sound card, the other
    # end of a network and a screendump do, and would find the guest far ahead
    # of them. REAL_TIME keeps another test out, and is the reason.
    set(idle_label "")
    set(slow_clock "")
    if(TEST_ENGINE OR FOREVER95_ENGINE)
        set(slow_clock "${TEST_SLOW_CLOCK}")
    endif()
    if(TEST_REAL_TIME OR TEST_INPUT_SCRIPT OR TEST_DRIVE OR TEST_SLAVE_DRIVE OR TEST_CD OR
       TEST_SOUND OR TEST_FM OR TEST_NET OR TEST_BOOTS OR TEST_SCREENDUMP OR TEST_SHOT_DUMPS OR TEST_ISO)
        if(TEST_GUEST_TIME)
            message(FATAL_ERROR "${TEST_NAME}: GUEST_TIME, with something that needs the host's")
        endif()
    else()
        list(APPEND harness_args --may-skip-idle)
        set(idle_label "skips_idle;")
        # Most W95T programs end by themselves after so many seconds, done or not,
        # and an engine takes more than a hundred instructions for one of theirs.
        # What a guest only waits through costs nothing on its own time.
        if(FOREVER95_ENGINE AND NOT slow_clock AND TEST_NAME MATCHES "^w95t[.]")
            set(slow_clock 10)
        endif()
        if(slow_clock)
            set(TEST_GUEST_TIME TRUE)
        endif()
    endif()
    if(TEST_GUEST_TIME)
        list(APPEND harness_args --guest-time)
    endif()
    if(slow_clock)
        list(APPEND harness_args --slow-clock "${slow_clock}")
    endif()

    set(library_names "")
    foreach(library IN LISTS TEST_LIBRARIES)
        get_filename_component(library_name "${library}" NAME)
        list(APPEND library_names "${library_name}")
    endforeach()

    foreach(marker IN LISTS TEST_EXPECT)
        if(FOREVER95_SCENES_UNPINNED AND marker MATCHES "^GUI_FRAME_HASH: " AND
           NOT marker MATCHES "sha256=${FOREVER95_SCENE_PRIMITIVES_SHA256}$")
            string(REGEX REPLACE "sha256=[0-9a-f]+$" "sha256=" marker "${marker}")
        endif()
        list(APPEND harness_args --expect "${marker}")
    endforeach()
    foreach(marker IN LISTS TEST_REJECT)
        list(APPEND harness_args --reject "${marker}")
    endforeach()

    if(FOREVER95_CAN_BUILD_ISO AND NOT TEST_DIRECT AND (TEST_ISO OR TEST_SHOT_DUMPS))
        set(text_screen)
        if(TEST_TEXT_SCREEN)
            set(text_screen TEXT_SCREEN)
        endif()
        forever95_build_boot_image(
            ${text_screen}
            NAME "${TEST_NAME}"
            KERNEL "${TEST_KERNEL}"
            COMMAND_LINE "${TEST_COMMAND_LINE}"
            APP "${TEST_APP}"
            APP_NAME "${app_name}"
            APP_ARGUMENTS "${app_arguments}"
            NEXT_APP "${TEST_NEXT_APP}"
            NEXT_ARGUMENTS "${next_arguments}"
            INPUT "${TEST_INPUT}"
            LIBRARIES ${TEST_LIBRARIES}
            OUT_VARIABLE iso_file)

        list(APPEND harness_args --iso "${iso_file}")
    else()
        # QEMU loads the Multiboot kernel itself and passes the modules: the
        # default, and the only way without GRUB tooling.
        list(APPEND harness_args
            --kernel $<TARGET_FILE:${TEST_KERNEL}>
            --append "${TEST_COMMAND_LINE}")
        # QEMU takes several modules as one comma separated list, and passes
        # whatever follows a path as that module's command line.
        # A lone application keeps its bare path, the way it always has been
        # passed, since the kernel takes a single module as the program.
        set(initrd "")
        if(TEST_APP AND (TEST_ARGS OR TEST_NEXT_APP OR TEST_INPUT OR TEST_LIBRARIES OR TEST_INIT))
            set(initrd "${TEST_APP} ${app_name}${app_arguments}")
        elseif(TEST_APP)
            set(initrd "${TEST_APP}")
        endif()
        if(TEST_NEXT_APP)
            string(APPEND initrd ",${TEST_NEXT_APP} NEXT.EXE${next_arguments}")
        endif()
        if(TEST_INPUT)
            string(APPEND initrd ",${TEST_INPUT} STDIN.TXT")
        endif()
        foreach(library library_name IN ZIP_LISTS TEST_LIBRARIES library_names)
            string(APPEND initrd ",${library} ${library_name}")
        endforeach()
        # The built-in library's module, as forever95_build_boot_image adds it.
        if(FOREVER95_COMDLG32_LIBRARY)
            if(initrd)
                string(APPEND initrd ",")
            endif()
            string(APPEND initrd "${FOREVER95_COMDLG32_LIBRARY} BUILTIN COMDLG32.DLL")
        endif()
        if(initrd)
            list(APPEND harness_args --initrd "${initrd}")
        endif()
    endif()

    if(TEST_CPU AND TEST_ALSO_CPU)
        message(FATAL_ERROR "${TEST_NAME}: CPU and ALSO_CPU are two ways to choose")
    endif()
    if(TEST_CPU)
        list(APPEND harness_args --cpu "${TEST_CPU}")
    endif()

    add_test(NAME ${TEST_NAME}
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/run_qemu_test.py"
                --log "${log_dir}/${TEST_NAME}.log" ${harness_args})

    set_tests_properties(${TEST_NAME} PROPERTIES
        TIMEOUT ${ctest_timeout}
        LABELS "qemu;${idle_label}${TEST_LABELS}")

    if(TEST_CPU)
        string(REGEX REPLACE ",.*" "" cpu_model "${TEST_CPU}")
        set_property(TEST ${TEST_NAME} APPEND PROPERTY LABELS "cpu${cpu_model}")
    endif()

    if(TEST_ALSO_CPU)
        set(twin "${TEST_NAME}.${TEST_ALSO_CPU}")

        add_test(NAME ${twin}
            COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/run_qemu_test.py"
                    --log "${log_dir}/${twin}.log" --cpu "${TEST_ALSO_CPU}" ${harness_args})

        set_tests_properties(${twin} PROPERTIES
            TIMEOUT ${ctest_timeout}
            LABELS "qemu;cpu${TEST_ALSO_CPU};${idle_label}${TEST_LABELS}")
    endif()
endfunction()

# forever95_add_runtime_test boots the kernel without the test controller
# (ADR-063). It takes forever95_add_qemu_test's arguments except SUITE, and
# the program's own output is the only evidence: a runtime kernel that
# printed a check marker would have linked test code.
function(forever95_add_runtime_test)
    forever95_add_qemu_test(${ARGN}
        KERNEL forever95.elf
        COMMAND_LINE exit=qemu
        DONE_MARKER "RUN: done"
        REJECT "TEST_BEGIN:" "CHECK:" "BOOT_FAILED:")
endfunction()

# forever95_add_hand_image makes an image nobody tests, for a person to boot
# and use: the runtime kernel and one program, which waits for them, with the
# DLLs LIBRARIES names, each a module named after its file. With INIT the
# image boots INIT.EXE in its console window, and the program is the shell
# its SYSTEM.INI starts, with ARGS (ADR-174). Every image carries C:: SYSTEM
# names the start list the runtime kernel starts first, and DISK the disk
# forever95_build_disk made that the list's RAM disk serves as C:, hand
# unless named (ADR-180, ADR-183). Unless SYSTEM names another list, it is
# hand_ide, c_drive_ide's drives with the display driver, which sets the
# screen's mode itself (ADR-403); with it, with hand_ide_sound, which adds the
# wave device (ADR-386), or with the two without the driver, the image comes
# with DISK's IDE disk too, as NAME.img
# beside NAME.iso: attached as the primary master, C: is that disk, and what
# is written to it is kept; without it, C: is the RAM disk's (ADR-194). The
# screenshot twins name c_drive, whose C: is always the RAM disk's. The image
# and its disk belong to hand-images, outside the default build; a test that
# boots one (forever95_add_shots_test) puts it into images. A release's image
# names its target in PART_OF and its file in ISO (ADR-418), and shows init's
# window as it starts, where the others show its messages (ADR-800); IDE_ONLY
# leaves DISK's RAM disk out, for a start list with no RAM disk.
function(forever95_add_hand_image)
    cmake_parse_arguments(HAND "CONSOLE_VIEW;INIT;IDE_ONLY" "NAME;APP;ARGS;SYSTEM;DISK;ISO;PART_OF"
                          "LIBRARIES;FILES" ${ARGN})

    if(NOT HAND_SYSTEM)
        set(HAND_SYSTEM hand_ide)
    endif()
    if(NOT HAND_DISK)
        set(HAND_DISK hand)
    endif()

    if(HAND_SYSTEM)
        get_property(system_modules GLOBAL PROPERTY FOREVER95_SYSTEM_${HAND_SYSTEM}_MODULES)
        if(NOT system_modules)
            message(FATAL_ERROR "${HAND_NAME}: no start list called ${HAND_SYSTEM}")
        endif()
        list(APPEND HAND_LIBRARIES ${system_modules})
    endif()
    if(HAND_DISK)
        get_property(disk GLOBAL PROPERTY FOREVER95_DISK_${HAND_DISK})
        if(disk STREQUAL "")
            message(FATAL_ERROR "${HAND_NAME}: no disk called ${HAND_DISK}")
        endif()
        if(NOT HAND_IDE_ONLY)
            list(APPEND HAND_LIBRARIES "${disk}")
        endif()
    endif()

    set(app_name APP.EXE)
    if(HAND_INIT)
        forever95_system_ini(system_ini "${HAND_NAME}" "${HAND_APP}" "${HAND_ARGS}")
        list(APPEND HAND_LIBRARIES "${HAND_APP}" "${system_ini}")
        set(HAND_APP "${FOREVER95_INIT_PROGRAM}")
        set(HAND_ARGS "")
        set(app_name INIT.EXE)
        set(HAND_CONSOLE_VIEW ON)
    endif()
    if(HAND_CONSOLE_VIEW)
        list(APPEND HAND_LIBRARIES "${FOREVER95_CONSOLE_PROGRAM}")
    endif()

    if(NOT FOREVER95_CAN_BUILD_ISO)
        return()
    endif()

    set(app_arguments "")
    if(HAND_ARGS)
        set(app_arguments " -- ${HAND_ARGS}")
    endif()

    set(command_line "")
    if(NOT HAND_PART_OF)
        set(HAND_PART_OF hand-images)
        if(HAND_INIT)
            set(command_line messages)
        endif()
    endif()
    forever95_build_boot_image(
        NAME "${HAND_NAME}"
        KERNEL forever95.elf
        COMMAND_LINE "${command_line}"
        APP "${HAND_APP}"
        APP_NAME "${app_name}"
        APP_ARGUMENTS "${app_arguments}"
        LIBRARIES ${HAND_LIBRARIES}
        FILES ${HAND_FILES}
        OUTPUT "${HAND_ISO}"
        OUT_VARIABLE iso_file
        PART_OF ${HAND_PART_OF})

    if(HAND_SYSTEM MATCHES "^(c_drive|hand)_ide(_sound)?$")
        get_property(ide_disk GLOBAL PROPERTY FOREVER95_IDE_DISK_${HAND_DISK})
        if(NOT ide_disk)
            message(FATAL_ERROR "${HAND_NAME}: the disk ${HAND_DISK} has no IDE disk")
        endif()
        # A copy the image's user keeps, holes and all: most of the disk is free.
        string(REGEX REPLACE "\\.iso$" ".img" disk_file "${iso_file}")
        add_custom_command(
            OUTPUT "${disk_file}"
            COMMAND cp --sparse=always "${ide_disk}" "${disk_file}"
            DEPENDS "${ide_disk}"
            COMMENT "Copying the IDE disk for ${HAND_NAME}"
            VERBATIM)
        add_custom_target(${HAND_NAME}_disk DEPENDS "${disk_file}")
        add_dependencies(hand-images ${HAND_NAME}_disk)
    endif()
endfunction()

# forever95_add_shots_test(NAME <name> IMAGE <hand image> [DRIVE] [TIMEOUT <s>]
#                          [SHOTS <dir>...])
# replays tests/shots/<name>.steps on the runtime image <hand image>.iso and
# holds every state to Windows 95's screenshot of it, outside its masks, within
# tests/shots/<name>.budgets (tools/shots_compare.py). DRIVE boots it with a
# fresh copy of the image's own IDE disk, <hand image>.img, for a program that
# writes more than the RAM disk keeps; TIMEOUT gives the replay that long. The
# screenshots are Windows 95's own pixels and live only in local/, so the test
# exists only where they and the Windows 95 assets build do; the first
# directory holding a shot is used.
function(forever95_add_shots_test)
    cmake_parse_arguments(SHOT "DRIVE" "NAME;IMAGE;TIMEOUT" "SHOTS" ${ARGN})
    set(shot_dirs)
    foreach(dir IN LISTS SHOT_SHOTS)
        if(EXISTS "${dir}")
            list(APPEND shot_dirs --shots "${dir}")
        endif()
    endforeach()
    if(NOT shot_dirs)
        return()
    endif()
    # A hand image is outside the default build until a test boots it.
    if(TARGET ${SHOT_IMAGE}_image)
        add_dependencies(images ${SHOT_IMAGE}_image)
    endif()
    set(drive)
    if(SHOT_DRIVE)
        set(drive --drive "${CMAKE_CURRENT_BINARY_DIR}/${SHOT_IMAGE}.img")
        if(TARGET ${SHOT_IMAGE}_disk)
            add_dependencies(images ${SHOT_IMAGE}_disk)
        endif()
    endif()
    set(timeout_args)
    set(shot_ctest_timeout 600)
    if(SHOT_TIMEOUT)
        set(timeout_args --timeout ${SHOT_TIMEOUT})
        math(EXPR shot_ctest_timeout "${SHOT_TIMEOUT} + 120")
    endif()
    add_test(NAME shots.${SHOT_NAME}
        COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/shots_compare.py"
                --qemu "${FOREVER95_QEMU}"
                --iso "${CMAKE_CURRENT_BINARY_DIR}/${SHOT_IMAGE}.iso"
                --steps "${CMAKE_CURRENT_SOURCE_DIR}/shots/${SHOT_NAME}.steps"
                --budgets "${CMAKE_CURRENT_SOURCE_DIR}/shots/${SHOT_NAME}.budgets"
                --out "${CMAKE_CURRENT_BINARY_DIR}/logs/shots.${SHOT_NAME}"
                ${timeout_args}
                ${drive}
                ${shot_dirs})
    set_tests_properties(shots.${SHOT_NAME} PROPERTIES
        LABELS "qemu;gui;local;shots"
        TIMEOUT ${shot_ctest_timeout}
        PASS_REGULAR_EXPRESSION "SHOTS: PASS"
        FAIL_REGULAR_EXPRESSION "SHOTS: FAIL|SHOTS_ERROR")
endfunction()
