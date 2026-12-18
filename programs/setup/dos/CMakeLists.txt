# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# SETUP.EXE, the Setup CD's DOS stage (ADR-454), one of our 16-bit DOS
# programs (cmake/Dos16.cmake). Its pure modules are the host tests' too
# (host.f95_setup).

forever95_build_dos16_program(
    NAME SETUP.EXE
    DIRECTORY setup/dos
    TARGET setup_dos_program
    EXE
    SOURCES main.c screen.c setup_text.c setup_ini.c setup_start.c setup_paths.c
    OUT_VARIABLE setup_dos_program)

set_property(GLOBAL PROPERTY FOREVER95_SETUP_DOS_PROGRAM "${setup_dos_program}")
