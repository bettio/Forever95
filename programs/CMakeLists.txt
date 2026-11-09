# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# Our own Win32 programs, which the boot image carries beside the programs it
# runs. Each is a windowed program, so only a build with a window system has
# them.

forever95_build_program(
    NAME CONSOLE.EXE
    DIRECTORY console
    SOURCES console.c view.c
    IMPORTS kernel32.def user32.def gdi32.def
    OUT_VARIABLE program)
set(FOREVER95_CONSOLE_PROGRAM "${program}" PARENT_SCOPE)
