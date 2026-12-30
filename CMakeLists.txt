# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

cmake_minimum_required(VERSION 3.21)

project(forever95 LANGUAGES C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

include(CTest)
include(cmake/WriteIfChanged.cmake)
include(cmake/Forever95Tools.cmake)
include(cmake/PeFixtures.cmake)
include(cmake/NeFixtures.cmake)
include(cmake/DosFixtures.cmake)
include(cmake/Programs.cmake)
include(cmake/OwnFiles.cmake)
include(cmake/Components.cmake)
include(cmake/NetBSD.cmake)
include(cmake/CdImages.cmake)
include(cmake/QemuTest.cmake)
include(cmake/Dos16.cmake)
include(cmake/F95.cmake)
include(cmake/Release.cmake)
include(cmake/Setup.cmake)
include(cmake/HistoricalBinaries.cmake)
include(cmake/W95tTests.cmake)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

# The harness gives up first so that a hung guest is reported as a timeout with
# its partial serial log, rather than being killed anonymously by CTest.
set(FOREVER95_TEST_TIMEOUT_SECONDS 10 CACHE STRING "Per-test QEMU timeout, seconds")
set(FOREVER95_CTEST_TIMEOUT_SECONDS 15 CACHE STRING "Outer CTest timeout, seconds")

forever95_report_tools()

# The GUI is optional from its first line of code: a serial build must never
# depend on it.
option(FOREVER95_GUI "Build the GUI subsystem into both kernels" OFF)
# The MFC programs' OLEDLG.DLL: Windows 95's from local/, or ours (ADR-256).
option(FOREVER95_OWN_OLEDLG "Give the MFC programs our own OLEDLG.DLL rather than Windows 95's"
       OFF)
message(STATUS "Forever95 GUI: ${FOREVER95_GUI}")
# A tree for tests alone, where DOS, 16-bit Windows and Win32 programs run on an
# engine and not on the PC's own processor (ADR-955, ADR-958, ADR-961). No release
# is made in it (cmake/Release.cmake).
set(FOREVER95_ENGINE "" CACHE STRING "The engine programs run on, for tests: tiny386, or none")
set_property(CACHE FOREVER95_ENGINE PROPERTY STRINGS "" tiny386)
if(FOREVER95_ENGINE STREQUAL "tiny386")
    message(STATUS "DOS and Windows programs run on ${FOREVER95_ENGINE}: a tree for tests, without "
                   "releases")
elseif(FOREVER95_ENGINE)
    message(FATAL_ERROR "FOREVER95_ENGINE: there is no engine called ${FOREVER95_ENGINE}")
endif()

# -march=i386 keeps the generated code inside the 80386 instruction set, and
# the stack boundary options restore the 4-byte alignment of the pre-SSE ABI
# that Windows 95 era binaries were built against. -mno-80387 keeps kernel C
# off the x87, which holds the running program's state between two thread
# switches (ADR-061). -O2 is kept from assuming that pointers of two types
# never alias and that a pointer once used cannot be NULL: kernel code reads
# the same bytes through several types, and page 0 is not to be trusted
# either way (ADR-255).
set(FOREVER95_KERNEL_FLAGS
    -O2
    -fno-strict-aliasing
    -fno-delete-null-pointer-checks
    -ffreestanding
    -fno-stack-protector
    -fno-pic
    -fno-pie
    -march=i386
    -m32
    -mno-80387
    -mno-mmx
    -mno-sse
    -mno-sse2
    -mpreferred-stack-boundary=2
    -mincoming-stack-boundary=2
    -Wall
    -Wextra
    -Wpedantic
    -Werror=implicit-function-declaration
    -g)

# A local build can draw Windows 95's own pictures and fonts instead of the
# project's: tools/win95-assets.sh takes them from a Windows 95 disk image
# into a directory git ignores, and FOREVER95_WIN95_ASSETS names it (the
# *-gui-win95 presets name local/win95). They are never part of the tree.
set(FOREVER95_WIN95_ASSETS "" CACHE PATH
    "Directory of Windows 95's icons and fonts from tools/win95-assets.sh; empty draws the project's own")

# The fonts are converted from their pinned sources at build time, so the
# kernel never parses a font file (ADR-068, ADR-144): the strikes
# kernel/gfx/fonts.txt lists, and the window system's own Spleen 6x12. The
# host tests draw with them whether or not the GUI is built. With Windows
# 95's own raster fonts in the assets directory (its fonts/, which one made
# before had not), every strike of theirs replaces the list's.
set(FOREVER95_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
set(FOREVER95_FONT_INC "${FOREVER95_GENERATED_DIR}/gfx_fonts.inc")
file(GLOB FOREVER95_FONT_SOURCES
    "${CMAKE_SOURCE_DIR}/third_party/wine-fonts/*.sfd"
    "${CMAKE_SOURCE_DIR}/third_party/wine-fonts/SOURCE.txt"
    "${CMAKE_SOURCE_DIR}/third_party/spleen/spleen-6x12.bdf"
    "${CMAKE_SOURCE_DIR}/third_party/spleen/SOURCE.txt")
set(FOREVER95_WIN95_FONTS OFF)
set(font_win95 "")
if(FOREVER95_WIN95_ASSETS AND EXISTS "${FOREVER95_WIN95_ASSETS}/fonts/MANIFEST")
    set(FOREVER95_WIN95_FONTS ON)
    set(font_win95 --win95 "${FOREVER95_WIN95_ASSETS}/fonts")
    file(GLOB font_win95_files "${FOREVER95_WIN95_ASSETS}/fonts/*")
    list(APPEND FOREVER95_FONT_SOURCES ${font_win95_files})
    message(STATUS "drawing text in Windows 95's fonts from ${FOREVER95_WIN95_ASSETS}/fonts")
endif()
add_custom_command(
    OUTPUT "${FOREVER95_FONT_INC}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${FOREVER95_GENERATED_DIR}"
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/font_table.py"
            --list "${CMAKE_SOURCE_DIR}/kernel/gfx/fonts.txt"
            --root "${CMAKE_SOURCE_DIR}/third_party"
            --spleen "${CMAKE_SOURCE_DIR}/third_party/spleen/spleen-6x12.bdf"
            ${font_win95}
            --output "${FOREVER95_FONT_INC}"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/font_table.py"
            "${CMAKE_SOURCE_DIR}/kernel/gfx/fonts.txt"
            ${FOREVER95_FONT_SOURCES}
    COMMENT "Converting the fonts"
    VERBATIM)
add_custom_target(gfx_font DEPENDS "${FOREVER95_FONT_INC}")

# The exports of Windows 95's 16-bit KERNEL, USER, GDI, KEYBOARD, SHELL and SOUND, committed
# as facts (programs/w16host/modules, ADR-275) and turned into C once, for
# W16HOST.EXE and the host tests alike.
set(FOREVER95_W16_MODULE_DATA "${FOREVER95_GENERATED_DIR}/w16_module_data.inc")
set(FOREVER95_W16_MODULE_TABLES
    "${CMAKE_SOURCE_DIR}/programs/w16host/modules/KERNEL.exp"
    "${CMAKE_SOURCE_DIR}/programs/w16host/modules/USER.exp"
    "${CMAKE_SOURCE_DIR}/programs/w16host/modules/GDI.exp"
    "${CMAKE_SOURCE_DIR}/programs/w16host/modules/KEYBOARD.exp"
    "${CMAKE_SOURCE_DIR}/programs/w16host/modules/SHELL.exp"
    "${CMAKE_SOURCE_DIR}/programs/w16host/modules/SOUND.exp")
add_custom_command(
    OUTPUT "${FOREVER95_W16_MODULE_DATA}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${FOREVER95_GENERATED_DIR}"
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/w16_modules.py"
            "${CMAKE_SOURCE_DIR}/programs/w16host/modules" "${FOREVER95_W16_MODULE_DATA}"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/w16_modules.py" ${FOREVER95_W16_MODULE_TABLES}
    COMMENT "Converting the Win16 system modules' exports"
    VERBATIM)
add_custom_target(w16_module_data DEPENDS "${FOREVER95_W16_MODULE_DATA}")

# The system's icons and cursors are the project's own pictures, drawn as
# character art and converted at build time like the font.
set(FOREVER95_ICONS_INC "${FOREVER95_GENERATED_DIR}/gfx_icons_system.inc")
set(FOREVER95_ICON_NAMES application hand question exclamation asterisk winlogo)
set(FOREVER95_CURSOR_NAMES
    arrow ibeam wait cross up sizenwse sizenesw sizewe sizens sizeall no appstart help)
set(FOREVER95_ICON_ART
    "${CMAKE_SOURCE_DIR}/kernel/gfx/icons/application16.txt"
    "${CMAKE_SOURCE_DIR}/kernel/gfx/icons/winlogo16.txt")
# The shell's pictures, which a local build takes from the assets' shell
# directory where it has them (tools/icon_gen.py).
foreach(name IN ITEMS folder folder_open drive document link computer bin desktop network binfull
                      cdrom batch dos_program win16_program pif)
    list(APPEND FOREVER95_ICON_ART "${CMAKE_SOURCE_DIR}/kernel/gfx/icons/${name}.txt"
         "${CMAKE_SOURCE_DIR}/kernel/gfx/icons/${name}16.txt")
endforeach()
foreach(name IN LISTS FOREVER95_ICON_NAMES)
    list(APPEND FOREVER95_ICON_ART "${CMAKE_SOURCE_DIR}/kernel/gfx/icons/${name}.txt")
endforeach()
foreach(name IN LISTS FOREVER95_CURSOR_NAMES)
    list(APPEND FOREVER95_ICON_ART "${CMAKE_SOURCE_DIR}/kernel/gfx/cursors/${name}.txt")
endforeach()
# A local build draws Windows 95's own icons and cursors instead, from the
# assets directory above.
set(icon_source --art "${CMAKE_SOURCE_DIR}/kernel/gfx")
set(icon_inputs ${FOREVER95_ICON_ART})
if(FOREVER95_WIN95_ASSETS)
    set(win95_pictures MANIFEST)
    foreach(name IN LISTS FOREVER95_ICON_NAMES)
        list(APPEND win95_pictures "${name}.ico")
    endforeach()
    foreach(name IN LISTS FOREVER95_CURSOR_NAMES)
        list(APPEND win95_pictures "cursors/${name}.cur")
    endforeach()
    foreach(file IN LISTS win95_pictures)
        if(NOT EXISTS "${FOREVER95_WIN95_ASSETS}/${file}")
            message(FATAL_ERROR "FOREVER95_WIN95_ASSETS: no ${file} in ${FOREVER95_WIN95_ASSETS}; "
                                "run tools/win95-assets.sh <image> first")
        endif()
        list(APPEND icon_inputs "${FOREVER95_WIN95_ASSETS}/${file}")
    endforeach()
    # The shell's, where they were taken: which of them there are is in their list.
    if(EXISTS "${FOREVER95_WIN95_ASSETS}/shell/MANIFEST")
        list(APPEND icon_inputs "${FOREVER95_WIN95_ASSETS}/shell/MANIFEST")
    endif()
    list(APPEND icon_source --win95 "${FOREVER95_WIN95_ASSETS}")
    list(APPEND icon_inputs ${FOREVER95_ICON_ART})
    message(STATUS "drawing Windows 95's icons and cursors from ${FOREVER95_WIN95_ASSETS}")
endif()
add_custom_command(
    OUTPUT "${FOREVER95_ICONS_INC}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${FOREVER95_GENERATED_DIR}"
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/icon_gen.py"
            ${icon_source}
            --output "${FOREVER95_ICONS_INC}"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/icon_gen.py" ${icon_inputs}
    COMMENT "Converting the system icons and cursors"
    VERBATIM)
add_custom_target(gfx_icons DEPENDS "${FOREVER95_ICONS_INC}")

# The registry a boot starts with, written as REGEDIT4 text and turned into a
# table at build time, so no parser of that text runs in the kernel.
set(FOREVER95_REGISTRY_INC "${FOREVER95_GENERATED_DIR}/registry_defaults.inc")
add_custom_command(
    OUTPUT "${FOREVER95_REGISTRY_INC}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${FOREVER95_GENERATED_DIR}"
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/reg_defaults.py"
            --input "${CMAKE_SOURCE_DIR}/kernel/win32/advapi32/defaults.reg"
            --source-name kernel/win32/advapi32/defaults.reg
            --output "${FOREVER95_REGISTRY_INC}"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/reg_defaults.py"
            "${CMAKE_SOURCE_DIR}/kernel/win32/advapi32/defaults.reg"
    COMMENT "Converting the registry's defaults"
    VERBATIM)
add_custom_target(registry_defaults DEPENDS "${FOREVER95_REGISTRY_INC}")

# A local build's about box says what Windows 95's does, from its SHELL32.DLL
# and registry where the assets directory has them (tools/shell32_about.py);
# one made before they were taken keeps the project's own words.
set(FOREVER95_WIN95_ABOUT OFF)
if(FOREVER95_WIN95_ASSETS AND EXISTS "${FOREVER95_WIN95_ASSETS}/shell32/MANIFEST")
    set(FOREVER95_WIN95_ABOUT ON)
    set(FOREVER95_ABOUT_INC "${FOREVER95_GENERATED_DIR}/shell32_about.inc")
    add_custom_command(
        OUTPUT "${FOREVER95_ABOUT_INC}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${FOREVER95_GENERATED_DIR}"
        COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/shell32_about.py" include
                "${FOREVER95_WIN95_ASSETS}/shell32/SHELL32.DLL"
                "${FOREVER95_WIN95_ASSETS}/shell32/REGISTRY"
                "${FOREVER95_ABOUT_INC}"
        DEPENDS "${CMAKE_SOURCE_DIR}/tools/shell32_about.py"
                "${FOREVER95_WIN95_ASSETS}/shell32/SHELL32.DLL"
                "${FOREVER95_WIN95_ASSETS}/shell32/REGISTRY"
        COMMENT "Taking the about box's words from Windows 95's SHELL32"
        VERBATIM)
    add_custom_target(shell32_about DEPENDS "${FOREVER95_ABOUT_INC}")
    message(STATUS "the about box says what Windows 95's does, from ${FOREVER95_WIN95_ASSETS}/shell32")
endif()

# A local build's COMDLG32 says what Windows 95's does, from its COMDLG32.DLL
# where the assets directory has it (programs/comdlg32/strings.txt).
set(FOREVER95_WIN95_COMDLG32 OFF)
if(FOREVER95_WIN95_ASSETS AND EXISTS "${FOREVER95_WIN95_ASSETS}/comdlg32/COMDLG32.DLL")
    set(FOREVER95_WIN95_COMDLG32 ON)
endif()

# Everything but an entry point. The test kernel adds the controller and its
# suites to it; the plain kernel adds only the code that runs APP.EXE once.
add_library(forever95_core OBJECT
    kernel/arch/i386/boot.S
    kernel/arch/i386/context.S
    kernel/arch/i386/cpu_sse.S
    kernel/arch/i386/cpu_tsc.S
    kernel/arch/i386/entropy.c
    kernel/arch/i386/cpu_vme.S
    kernel/arch/i386/exceptions.S
    kernel/arch/i386/fpu.c
    kernel/arch/i386/gdt.c
    kernel/arch/i386/ldt_check.c
    kernel/arch/i386/idt.c
    kernel/arch/i386/irq.c
    kernel/arch/i386/paging.c
    kernel/arch/i386/bios_disk.c
    kernel/arch/i386/pci_config.c
    kernel/arch/i386/pic.c
    kernel/arch/i386/pit.c
    kernel/arch/i386/fw_cfg.c
    kernel/arch/i386/rtc.c
    kernel/arch/i386/rtc_moment.c
    kernel/arch/i386/serial.c
    kernel/arch/i386/shutdown.c
    kernel/arch/i386/trap_return.S
    kernel/arch/i386/tss.c
    kernel/boot/app_load.c
    kernel/boot/boot_info.c
    kernel/boot/boot_objects.c
    kernel/boot/boot_memory.c
    kernel/boot/multiboot1.c
    kernel/component/component.c
    kernel/component/component_boot.c
    kernel/component/component_calls.c
    kernel/component/component_elf.c
    kernel/component/component_irq.c
    kernel/component/component_pci.c
    kernel/component/component_time.c
    kernel/component/pci.c
    kernel/component/start_list.c
    kernel/io/char_device.c
    kernel/io/kernel_log.c
    kernel/libk/memory.c
    kernel/libk/random_pool.c
    kernel/libk/string.c
    kernel/init.c
    kernel/mm/address_space.c
    kernel/mm/frames.c
    kernel/mm/kernel_stacks.c
    kernel/mm/phys.c
    kernel/mm/physmap.c
    kernel/mm/range.c
    kernel/mm/regions.c
    kernel/mm/vm.c
    kernel/mm/user_access.c
    kernel/panic.c
    kernel/pe/imports.c
    kernel/pe/map.c
    kernel/pe/reloc.c
    kernel/pe/exports.c
    kernel/pe/resource.c
    kernel/pe/ne_resource.c
    kernel/pe/validate.c
    kernel/pe/classify.c
    kernel/win32/calendar.c
    kernel/win32/console.c
    kernel/win32/console_input.c
    kernel/win32/console_screen.c
    kernel/win32/file_path.c
    kernel/win32/device_names.c
    kernel/win32/system_sounds.c
    kernel/win32/volume.c
    kernel/win32/wave.c
    kernel/win32/network_call.c
    kernel/win32/net_link.c
    kernel/win32/net_client.c
    kernel/win32/socket_table.c
    kernel/win32/sockets.c
    kernel/win32/socket_pending.c
    kernel/win32/fm.c
    kernel/win32/sound_buffers.c
    kernel/win32/file_object.c
    kernel/win32/module_resources.c
    kernel/win32/muldiv.c
    kernel/win32/locale.c
    kernel/win32/sort.c
    kernel/win32/codepage.c
    kernel/win32/profile.c
    kernel/win32/execution_context.c
    kernel/win32/exports.c
    kernel/win32/handle_table.c
    kernel/win32/handles.c
    kernel/win32/k32_image.c
    kernel/win32/k32_registry.c
    kernel/win32/sysdll_image.c
    kernel/win32/system_dlls.c
    kernel/win32/kernel32/exception.c
    kernel/win32/kernel32/heap.c
    kernel/win32/kernel32/global.c
    kernel/win32/kernel32/io.c
    kernel/win32/kernel32/math.c
    kernel/win32/kernel32/atom.c
    kernel/win32/kernel32/load_set.c
    kernel/win32/kernel32/mapping.c
    kernel/win32/kernel32/memory.c
    kernel/win32/kernel32/nls.c
    kernel/win32/kernel32/process.c
    kernel/win32/kernel32/computer.c
    kernel/win32/kernel32/format_message.c
    kernel/win32/kernel32/message.c
    kernel/win32/wsprintf.c
    kernel/win32/kernel32/processenv.c
    kernel/win32/kernel32/profile.c
    kernel/win32/kernel32/stubs.c
    kernel/win32/kernel32/loader.c
    kernel/win32/kernel32/sync.c
    kernel/win32/kernel32/thread.c
    kernel/win32/kernel32/wait_many.c
    kernel/win32/kernel32/change.c
    kernel/win32/kernel32/toolhelp.c
    kernel/win32/kernel32/vwin32.c
    kernel/win32/disk_shape.c
    kernel/win32/volume_lock.c
    kernel/win32/change_watch.c
    kernel/win32/kernel32/time.c
    kernel/win32/kernel32/disk.c
    kernel/win32/kernel32/search.c
    kernel/win32/kernel32/file.c
    kernel/win32/kernel32/resource.c
    kernel/win32/kernel32/console.c
    kernel/win32/kernel32/console_output.c
    kernel/win32/kernel32/thunk.c
    kernel/win32/process.c
    kernel/win32/user_frame.c
    kernel/win32/seh_fault.c
    kernel/win32/process_env.c
    kernel/win32/process_heap.c
    kernel/win32/heap.c
    kernel/win32/global_memory.c
    kernel/win32/process_pool.c
    kernel/win32/process_report.c
    kernel/win32/process_spawn.c
    kernel/win32/vm_host.c
    kernel/win32/deadlines.c
    kernel/win32/kernel_lock.c
    kernel/win32/ldt_table.c
    kernel/win32/run_queue.c
    kernel/win32/wait_queue.c
    kernel/win32/object_pool.c
    kernel/win32/shared_objects.c
    kernel/win32/shared_views.c
    kernel/win32/atoms.c
    kernel/win32/registry.c
    kernel/win32/registry_boot.c
    kernel/win32/advapi32/advapi32_registry.c
    kernel/win32/advapi32/registry_calls.c
    kernel/win32/advapi32/security.c
    kernel/win32/init_services.c
    kernel/win32/scheduler.c
    kernel/win32/syscall.c
    kernel/win32/syscall.S
    kernel/win32/modules.c
    kernel/win32/thread.c
    kernel/win32/thread_pool.c
    kernel/win32/tls.c
    kernel/win32/user_startup.S)

target_include_directories(forever95_core PUBLIC
    kernel
    kernel/arch/i386
    kernel/boot
    kernel/component
    components/include
    components/include/forever95
    kernel/io
    kernel/libk
    kernel/mm
    kernel/pe
    kernel/win32
    kernel/win32/advapi32
    kernel/win32/kernel32)

# The V86 monitor, isolated in its directory and built into every x86 kernel
# (ADR-270): a kernel for another processor runs real mode in an emulator.
target_include_directories(forever95_core PUBLIC kernel/arch/i386/vm86)
target_compile_definitions(forever95_core PUBLIC CONFIG_VM86=1)
target_sources(forever95_core PRIVATE
    kernel/arch/i386/vm86/decode.c
    kernel/arch/i386/vm86/low.c
    kernel/arch/i386/vm86/protected.c
    kernel/arch/i386/vm86/run.c
    kernel/arch/i386/vm86/video_window.c)

# Every build reads the registry's defaults, which are made before the kernel.
target_include_directories(forever95_core PRIVATE "${FOREVER95_GENERATED_DIR}")
add_dependencies(forever95_core registry_defaults)

target_compile_options(forever95_core PUBLIC ${FOREVER95_KERNEL_FLAGS} $<$<CONFIG:Debug>:-Og>)
# A serial build links none of the graphics code, and check-serial holds it
# to that (ADR-068).
if(FOREVER95_GUI)
    target_compile_definitions(forever95_core PUBLIC CONFIG_GUI=1)
    # The short loops over pixels start at a multiple of 32 bytes. Without KVM,
    # QEMU goes from one turn of a loop straight into the next only where the
    # whole loop lies in one page: with the fill's 12 bytes over a page's end, a
    # fill took five times as long and a window's repaint more than twice as
    # long. A loop of more than 32 bytes can still lie so, and so can one that
    # the compiler expects to turn seldom.
    set(FOREVER95_DRAWING
        kernel/gfx/draw.c
        kernel/gfx/shape.c
        kernel/gfx/bitmap.c
        kernel/gfx/font.c
        kernel/gfx/hash.c
        kernel/gfx/surface.c
        kernel/gfx/text.c
        kernel/gfx/cursor.c
        kernel/gfx/icon.c)
    set_source_files_properties(${FOREVER95_DRAWING} PROPERTIES
        COMPILE_OPTIONS -falign-loops=32)
    target_sources(forever95_core PRIVATE
        kernel/display/display.c
        kernel/display/lfb.c
        kernel/display/memfb.c
        kernel/display/served.c
        ${FOREVER95_DRAWING}
        kernel/libk/sha256.c
        kernel/mm/device_map.c
        kernel/gui/gui_class.c
        kernel/gui/gui_dc.c
        kernel/gui/gui_mapping.c
        kernel/gui/gui_dialog.c
        kernel/gui/gui_template.c
        kernel/gui/gui_edge.c
        kernel/gui/gui_gdi.c
        kernel/gui/gui_obm.c
        kernel/gui/gui_frame.c
        kernel/gui/gui_input.c
        kernel/gui/gui_keyboard.c
        kernel/gui/gui_menu.c
        kernel/gui/gui_menu_cascade.c
        kernel/gui/gui_metrics.c
        kernel/gui/gui_screen.c
        kernel/gui/gui_ops.c
        kernel/gui/gui_paint.c
        kernel/gui/gui_queue.c
        kernel/gui/gui_region.c
        kernel/gui/gui_rgn.c
        kernel/gui/gui_resource.c
        kernel/gui/gui_icon.c
        kernel/gui/gui_scrollbar.c
        kernel/gui/gui_shell_hook.c
        kernel/gui/gui_switch.c
        kernel/gui/gui_window.c
        kernel/gui/gui_text_store.c
        kernel/gui/gui_arrange.c
        kernel/gui/gui_mdi.c
        kernel/gui/gui_atom.c
        kernel/gui/gui_prop.c
        kernel/gui/gui_hook.c
        kernel/gui/gui_hot_key.c
        kernel/gui/gui_attach.c
        kernel/gui/gui_button.c
        kernel/gui/gui_table.c
        kernel/gui/gui_clipboard.c
        kernel/gui/gui_text.c
        kernel/gui/gui_listbox.c
        kernel/gui/gui_tree.c
        kernel/gui/gui_dde.c
        kernel/gui/gui_combo.c
        kernel/gui/gui_font.c
        kernel/gui/gui_caret.c
        kernel/gui/gui_defer.c
        kernel/gui/gui_draw_text.c
        kernel/input/input_gather.c
        kernel/input/input_ring.c
        kernel/input/ps2_keyboard.c
        kernel/input/ps2_mouse.c
        kernel/input/input_system.c
        kernel/arch/i386/card_memory.c
        kernel/arch/i386/cpu_wc.S
        kernel/arch/i386/i8042.c
        kernel/win32/gdi32/gdi32_registry.c
        kernel/win32/gdi32/text.c
        kernel/win32/gdi32/object.c
        kernel/win32/gdi32/mapping.c
        kernel/win32/gdi32/metafile.c
        kernel/win32/gdi32/enh_metafile.c
        kernel/win32/gdi32/stubs.c
        kernel/win32/gdi32/print.c
        kernel/win32/gdi32/draw.c
        kernel/win32/gdi32/bitmap.c
        kernel/win32/gdi32/palette.c
        kernel/win32/gdi32/region.c
        kernel/win32/gdi32/state.c
        kernel/win32/gdi32/clip.c
        kernel/win32/shell32/shell32_registry.c
        kernel/win32/shell32/about.c
        kernel/win32/shell32/shell.c
        kernel/win32/shell32/execute.c
        kernel/win32/shell32/extract.c
        kernel/win32/shell32/file_info.c
        kernel/win32/shell32/file_op.c
        kernel/win32/shell32/recycle.c
        kernel/win32/shell32/idlist.c
        kernel/win32/shell32/link_read.c
        programs/vmhost/pif.c
        kernel/win32/shell32/link_write.c
        kernel/win32/shell32/special.c
        kernel/win32/shell32/recent.c
        kernel/win32/shell32/item_link.c
        kernel/win32/shell32/arrange.c
        kernel/win32/shell32/path_compact.c
        kernel/win32/shell32/folder_object.c
        kernel/win32/shell32/unnamed.c
        kernel/win32/shell32/shell32_code.S
        kernel/win32/shell32/run.c
        kernel/win32/shell32/exit.c
        kernel/win32/shell32/browse.c
        kernel/win32/user32/bitmap.c
        kernel/win32/user32/region.c
        kernel/win32/user32/update.c
        kernel/win32/user32/clipboard.c
        kernel/win32/user32/console_view.c
        kernel/win32/user32/controls.c
        kernel/win32/user32/cursor.c
        kernel/win32/user32/draw.c
        kernel/win32/user32/defproc.c
        kernel/win32/user32/gui_gateway.c
        kernel/win32/user32/input.c
        kernel/win32/user32/keyboard.c
        kernel/win32/user32/hook.c
        kernel/win32/user32/hot_key.c
        kernel/win32/user32/attach.c
        kernel/win32/user32/track.c
        kernel/win32/user32/edit.c
        kernel/win32/user32/dialog.c
        kernel/win32/user32/dialog_box.c
        kernel/win32/user32/listbox.c
        kernel/win32/user32/tree.c
        kernel/win32/user32/owner_draw.c
        kernel/win32/user32/scrollbar.c
        kernel/win32/user32/combo.c
        kernel/win32/user32/menu_track.c
        kernel/win32/user32/menu_window.c
        kernel/win32/user32/menu_info.c
        kernel/win32/user32/edit_menu.c
        kernel/win32/user32/message_box.c
        kernel/win32/user32/message.c
        kernel/win32/user32/paint.c
        kernel/win32/user32/queue.c
        kernel/win32/user32/resource.c
        kernel/win32/user32/icon.c
        kernel/win32/user32/stubs.c
        kernel/win32/user32/exclusive.c
        kernel/win32/user32/system.c
        kernel/win32/user32/memo.c
        kernel/win32/user32/user32_code.S
        kernel/win32/user32/user32_registry.c
        kernel/win32/user32/metrics.c
        kernel/win32/user32/display_settings.c
        kernel/win32/user32/wallpaper.c
        kernel/win32/user32/scroll.c
        kernel/win32/user32/scroll_window.c
        kernel/win32/user32/shape.c
        kernel/win32/user32/defer.c
        kernel/win32/user32/scroll_track.c
        kernel/win32/user32/rect.c
        kernel/win32/user32/menu_edit.c
        kernel/win32/user32/window_info.c
        kernel/win32/user32/dir_list.c
        kernel/win32/user32/dde.c
        kernel/win32/user32/dde_carry.c
        kernel/win32/user32/dde_info.c
        kernel/win32/user32/dde_server.c
        kernel/win32/user32/window.c
        kernel/win32/user32/arrange.c
        kernel/win32/user32/mdi.c
        kernel/win32/user32/session.c
        kernel/win32/user32/shell_hook.c
        kernel/win32/user32/switch.c
        kernel/win32/shell_page.c
        kernel/win32/socket_watch.c
        kernel/win32/shell32/tray.c
        kernel/win32/shell32/shell_window.c
        kernel/win32/shell32/change_notify.c
        kernel/win32/user32/animate.c)
    # The DOS host's reader of a program information file, whose icon SHELL32 shows.
    set_source_files_properties(programs/vmhost/pif.c PROPERTIES
        INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/programs/vmhost/include")
    target_include_directories(forever95_core PUBLIC
        kernel/display
        kernel/gfx
        kernel/gui
        kernel/input
        kernel/win32/gdi32
        kernel/win32/shell32
        kernel/win32/user32
        "${FOREVER95_GENERATED_DIR}")
    add_dependencies(forever95_core gfx_font gfx_icons)
    if(FOREVER95_WIN95_ABOUT)
        target_compile_definitions(forever95_core PRIVATE FOREVER95_WIN95_ABOUT)
        add_dependencies(forever95_core shell32_about)
    endif()
endif()

function(forever95_add_kernel name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE forever95_core)
    get_filename_component(stem "${name}" NAME_WE)
    target_link_options(${name} PRIVATE
        -nostdlib
        -static
        ${FOREVER95_KERNEL_FLAGS}
        -T "${CMAKE_SOURCE_DIR}/linker/kernel.ld"
        -Wl,-Map,${stem}.map)
    set_target_properties(${name} PROPERTIES LINK_DEPENDS "${CMAKE_SOURCE_DIR}/linker/kernel.ld")
endfunction()

# test-serial: every suite, selected by the last word of the command line.
forever95_add_kernel(kernel.elf
    kernel/test/component_suites.c
    kernel/test/qemu_test.c
    kernel/test/context_probe.S
    kernel/test/cpu_tsc_probe.S
    kernel/test/cpu_vme_probe.S
    kernel/test/suites.c
    kernel/test/test_main.c)
target_include_directories(kernel.elf PRIVATE kernel/test)
# The components' suites read what the queue's test components leave in their region.
set_source_files_properties(kernel/test/component_suites.c PROPERTIES
    INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/components/tests")
if(FOREVER95_GUI)
    target_sources(kernel.elf PRIVATE
        kernel/test/cpu_wc_probe.S
        kernel/test/gfx_scene.c
        kernel/test/gfx_suites.c
        kernel/test/input_suites.c)
endif()

# dev-serial: no test controller linked at all (ADR-063).
forever95_add_kernel(forever95.elf
    kernel/run_main.c)

# A misplaced Multiboot header only shows up as a silent boot failure, so the
# image is checked before anything tries to run it.
if(FOREVER95_GRUB_FILE)
    add_custom_target(check-multiboot
        COMMAND "${FOREVER95_GRUB_FILE}" --is-x86-multiboot $<TARGET_FILE:kernel.elf>
        COMMAND "${FOREVER95_GRUB_FILE}" --is-x86-multiboot $<TARGET_FILE:forever95.elf>
        DEPENDS kernel.elf forever95.elf
        COMMENT "Checking Multiboot v1 header"
        VERBATIM)
else()
    add_custom_target(check-multiboot
        COMMAND ${CMAKE_COMMAND} -E echo "grub-file not available, skipping"
        VERBATIM)
endif()

# Any compiler helper routine the kernel pulls in has to be a deliberate
# decision, so unresolved symbols are surfaced rather than silently linked.
add_custom_target(check-undefined
    COMMAND "${CMAKE_NM}" -u $<TARGET_FILE:kernel.elf> $<TARGET_FILE:forever95.elf>
    DEPENDS kernel.elf forever95.elf
    COMMENT "Listing undefined symbols in both kernels"
    VERBATIM)

add_custom_target(images ALL)
add_dependencies(images kernel.elf forever95.elf)
# The hand images are for people, booted at a session's end: outside the
# default build, so that a change does not make again a set of ISOs no test
# boots (cmake --build <tree> --target hand-images).
add_custom_target(hand-images)

if(FOREVER95_CLANG_FORMAT)
    file(GLOB_RECURSE FOREVER95_FORMAT_SOURCES
        "${CMAKE_SOURCE_DIR}/kernel/*.c"
        "${CMAKE_SOURCE_DIR}/kernel/*.h"
        "${CMAKE_SOURCE_DIR}/components/*.c"
        "${CMAKE_SOURCE_DIR}/components/*.h"
        "${CMAKE_SOURCE_DIR}/tests/host/*.c"
        "${CMAKE_SOURCE_DIR}/tests/host/*.h")
    add_custom_target(format-check
        COMMAND "${FOREVER95_CLANG_FORMAT}" --dry-run --Werror ${FOREVER95_FORMAT_SOURCES}
        COMMENT "Checking formatting against .clang-format"
        VERBATIM)
endif()

if(FOREVER95_CAN_BUILD_PE_FIXTURES)
    add_subdirectory(programs)
endif()

# The DOSHOST.EXE, the W16HOST.EXE and the DDRAW.DLL that tests/engine links from
# the first ones' object files. In a tree that tries an engine they are the ones
# that every disk, CD and boot has.
set(FOREVER95_ENGINE_DOSHOST "${CMAKE_BINARY_DIR}/tests/engine/doshost/DOSHOST.EXE")
set(FOREVER95_ENGINE_W16HOST "${CMAKE_BINARY_DIR}/tests/engine/w16host/W16HOST.EXE")
set(FOREVER95_ENGINE_DDRAW "${CMAKE_BINARY_DIR}/tests/engine/ddraw/DDRAW.DLL")
set(FOREVER95_NATIVE_DOSHOST "${FOREVER95_DOSHOST_PROGRAM}")
set(FOREVER95_NATIVE_W16HOST "${FOREVER95_W16HOST_PROGRAM}")
set(FOREVER95_NATIVE_DDRAW "${FOREVER95_DDRAW_LIBRARY}")
if(FOREVER95_ENGINE)
    set(FOREVER95_DOSHOST_PROGRAM "${FOREVER95_ENGINE_DOSHOST}")
    if(FOREVER95_GUI)
        set(FOREVER95_W16HOST_PROGRAM "${FOREVER95_ENGINE_W16HOST}")
        set(FOREVER95_DDRAW_LIBRARY "${FOREVER95_ENGINE_DDRAW}")
    endif()
endif()

# Every GUI boot carries our COMDLG32.DLL, built above from programs/, as the
# catalog's built-in library: a module of its own that counts as none
# (ADR-209, ADR-252; QemuTest.cmake adds it).
if(FOREVER95_GUI AND NOT FOREVER95_COMDLG32_LIBRARY)
    message(FATAL_ERROR "a GUI build needs the PE toolchain, for COMDLG32.DLL")
endif()

# Native components are built by the kernel's own compiler, so every tree has them.
add_subdirectory(components)

# So are F95.COM, which starts a kernel from DOS (ADR-450), and SETUP.EXE,
# Setup's DOS stage (ADR-454).
add_subdirectory(programs/f95)
add_subdirectory(programs/setup/dos)

add_subdirectory(tests)

# The i386 audit reads what it checks once, in tests/. A program or fixture
# made after that read would never be audited, so the configuration stops.
foreach(kind ELF PE)
    get_property(made GLOBAL PROPERTY FOREVER95_AUDIT_${kind}_FILES)
    get_property(audited GLOBAL PROPERTY FOREVER95_AUDITED_${kind}_FILES)
    if(made AND audited)
        list(REMOVE_ITEM made ${audited})
    endif()
    if(made)
        list(JOIN made "\n  " late)
        message(FATAL_ERROR "made after the i386 audit read its list, so never audited:\n  ${late}")
    endif()
endforeach()
