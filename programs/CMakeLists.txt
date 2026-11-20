# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# Our own Win32 programs, which the boot image carries beside the programs it
# runs. A windowed one is built only where there is a window system to run it.

# INIT.EXE, the runtime kernel's first program when a boot holds it (ADR-174).
forever95_build_program(
    NAME INIT.EXE
    DIRECTORY init
    CONSOLE
    SOURCES init.c calls.c dialog.c hive.c keep.c keys.c log.c mount.c supervise.c text.c
    IMPORTS kernel32.def advapi32.def
    HEADERS "${CMAKE_SOURCE_DIR}/components/include/forever95/registry_records.h"
    OUT_VARIABLE init_program)
set(FOREVER95_INIT_PROGRAM "${init_program}" PARENT_SCOPE)

if(NOT FOREVER95_GUI)
    return()
endif()

# COMDLG32.DLL, ours, in ring 3 at Windows 95's base and with its ordinals
# (ADR-209). The kernel carries it in its image and puts it in every boot's
# catalog, as the system DLL it replaces was in every boot.
forever95_build_program(
    NAME COMDLG32.DLL
    DIRECTORY comdlg32
    LIBRARY
    EXPORTS comdlg32.def
    IMAGE_BASE 0x7FE90000
    ENTRY _DllMain@12
    SOURCES comdlg32.c
    OUT_VARIABLE comdlg32_library)
set(FOREVER95_COMDLG32_LIBRARY "${comdlg32_library}" PARENT_SCOPE)

# The console window draws its own glyphs: Spleen's through code page 437,
# and drawings of the bytes whose characters Spleen lacks.
set(console_glyphs "${CMAKE_CURRENT_BINARY_DIR}/console/console_glyphs.h")
add_custom_command(
    OUTPUT "${console_glyphs}"
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/console_font.py"
            --spleen "${CMAKE_SOURCE_DIR}/third_party/spleen/spleen-6x12.bdf"
            --record "${CMAKE_SOURCE_DIR}/third_party/spleen/SOURCE.txt"
            --glyphs "${CMAKE_CURRENT_SOURCE_DIR}/console/glyphs.txt"
            --output "${console_glyphs}"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/console_font.py"
            "${CMAKE_SOURCE_DIR}/tools/font_table.py"
            "${CMAKE_SOURCE_DIR}/third_party/spleen/spleen-6x12.bdf"
            "${CMAKE_SOURCE_DIR}/third_party/spleen/SOURCE.txt"
            "${CMAKE_CURRENT_SOURCE_DIR}/console/glyphs.txt"
    COMMENT "Making the console window's glyphs"
    VERBATIM)

# Its icon and its toolbar's pictures: drawn as character art, or, in a
# local build with Windows 95's assets, WINOLDAP's own (win95-assets.sh).
set(console_made "${CMAKE_CURRENT_BINARY_DIR}/console")
set(console_art "${CMAKE_CURRENT_SOURCE_DIR}/console/art")
if(FOREVER95_WIN95_ASSETS AND EXISTS "${FOREVER95_WIN95_ASSETS}/console/MANIFEST")
    set(console_icon "${FOREVER95_WIN95_ASSETS}/console/console.ico")
    set(console_toolbar "${FOREVER95_WIN95_ASSETS}/console/toolbar.bmp")
    message(STATUS "drawing the console window in WINOLDAP's pictures")
else()
    set(console_icon "${console_made}/console.ico")
    set(console_toolbar "${console_made}/toolbar.bmp")
    add_custom_command(
        OUTPUT "${console_icon}" "${console_toolbar}"
        COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/program_art.py" ico
                "${console_art}/console.txt" "${console_art}/console16.txt" "${console_icon}"
        COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/program_art.py" bmp
                "${console_art}/toolbar.txt" "${console_toolbar}"
        DEPENDS "${CMAKE_SOURCE_DIR}/tools/program_art.py" "${CMAKE_SOURCE_DIR}/tools/icon_gen.py"
                "${console_art}/console.txt" "${console_art}/console16.txt"
                "${console_art}/toolbar.txt"
        COMMENT "Drawing the console window's pictures"
        VERBATIM)
endif()
set(console_resources "${console_made}/console.rc")
file(WRITE "${console_resources}"
    "1 ICON \"${console_icon}\"\n"
    "1 BITMAP \"${console_toolbar}\"\n")

forever95_build_program(
    NAME CONSOLE.EXE
    DIRECTORY console
    SOURCES console.c view.c render.c keys.c menu.c toolbar.c
    IMPORTS kernel32.def user32.def gdi32.def
    HEADERS "${console_glyphs}"
    RESOURCES "${console_resources}"
    RESOURCE_INPUTS "${console_icon}" "${console_toolbar}"
    OUT_VARIABLE program)
set(FOREVER95_CONSOLE_PROGRAM "${program}" PARENT_SCOPE)

# SHELL.EXE, the optional shell: a taskbar with a Start menu, a button for
# each program's window and a clock (ADR-186). Only the images that name it
# as their shell carry it. Its icon is drawn here, as character art.
set(shell_made "${CMAKE_CURRENT_BINARY_DIR}/shell")
set(shell_art "${CMAKE_CURRENT_SOURCE_DIR}/shell/art")
set(shell_icon "${shell_made}/shell.ico")
add_custom_command(
    OUTPUT "${shell_icon}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${shell_made}"
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/program_art.py" ico
            "${shell_art}/shell.txt" "${shell_art}/shell16.txt" "${shell_icon}"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/program_art.py" "${CMAKE_SOURCE_DIR}/tools/icon_gen.py"
            "${shell_art}/shell.txt" "${shell_art}/shell16.txt"
    COMMENT "Drawing the shell's icon"
    VERBATIM)
set(shell_resources "${shell_made}/shell.rc")
file(WRITE "${shell_resources}" "1 ICON \"${shell_icon}\"\n")

forever95_build_program(
    NAME SHELL.EXE
    DIRECTORY shell
    SOURCES shell.c start.c taskbar.c
    IMPORTS kernel32.def user32.def gdi32.def shell32.def
    RESOURCES "${shell_resources}"
    RESOURCE_INPUTS "${shell_icon}"
    OUT_VARIABLE program)
set(FOREVER95_SHELL_PROGRAM "${program}" PARENT_SCOPE)

# FILES.EXE, our file browser (ADR-190): the drives, then a folder at a
# time, opened with ShellExecuteA. Its icons, its own and those it shows
# for a folder, a document and a drive, are drawn here as character art;
# its dialog asks a folder's or a file's new name.
set(files_made "${CMAKE_CURRENT_BINARY_DIR}/files")
set(files_art "${CMAKE_CURRENT_SOURCE_DIR}/files/art")
set(files_icons)
foreach(picture IN ITEMS files folder document drive)
    set(icon "${files_made}/${picture}.ico")
    add_custom_command(
        OUTPUT "${icon}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${files_made}"
        COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/program_art.py" ico
                "${files_art}/${picture}.txt" "${files_art}/${picture}16.txt" "${icon}"
        DEPENDS "${CMAKE_SOURCE_DIR}/tools/program_art.py" "${CMAKE_SOURCE_DIR}/tools/icon_gen.py"
                "${files_art}/${picture}.txt" "${files_art}/${picture}16.txt"
        COMMENT "Drawing the file browser's ${picture} icon"
        VERBATIM)
    list(APPEND files_icons "${icon}")
endforeach()
set(files_resources "${files_made}/files.rc")
# The dialog's styles are numbers: WS_POPUP | WS_CAPTION | WS_SYSMENU |
# DS_MODALFRAME, and ES_AUTOHSCROLL for its edit.
file(WRITE "${files_resources}"
    "1 ICON \"${files_made}/files.ico\"\n"
    "2 ICON \"${files_made}/folder.ico\"\n"
    "3 ICON \"${files_made}/document.ico\"\n"
    "4 ICON \"${files_made}/drive.ico\"\n"
    "200 DIALOG 0, 0, 186, 50\n"
    "STYLE 0x80C80080\n"
    "CAPTION \"Name\"\n"
    "FONT 8, \"MS Sans Serif\"\n"
    "BEGIN\n"
    "    LTEXT \"&Name:\", -1, 7, 9, 26, 8\n"
    "    EDITTEXT 201, 36, 7, 143, 12, 0x0080\n"
    "    DEFPUSHBUTTON \"OK\", 1, 74, 29, 50, 14\n"
    "    PUSHBUTTON \"Cancel\", 2, 129, 29, 50, 14\n"
    "END\n")

forever95_build_program(
    NAME FILES.EXE
    DIRECTORY files
    SOURCES files.c view.c
    IMPORTS kernel32.def user32.def gdi32.def shell32.def
    RESOURCES "${files_resources}"
    RESOURCE_INPUTS ${files_icons}
    OUT_VARIABLE program)
set(FOREVER95_FILES_PROGRAM "${program}" PARENT_SCOPE)
