# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# Our own Win32 programs, which the boot image carries beside the programs it
# runs. Each is a windowed program, so only a build with a window system has
# them.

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

forever95_build_program(
    NAME CONSOLE.EXE
    DIRECTORY console
    SOURCES console.c view.c render.c keys.c menu.c
    IMPORTS kernel32.def user32.def gdi32.def
    HEADERS "${console_glyphs}"
    OUT_VARIABLE program)
set(FOREVER95_CONSOLE_PROGRAM "${program}" PARENT_SCOPE)
