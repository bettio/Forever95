# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# F95.COM, which starts Forever95 from DOS (ADR-450), one of our 16-bit DOS
# programs (cmake/Dos16.cmake).

forever95_build_dos16_program(
    NAME F95.COM
    DIRECTORY f95
    TARGET f95_program
    SOURCES go.S main.c real.c f95_list.c f95_elf.c f95_layout.c f95_info.c f95_vectors.c
    OUT_VARIABLE f95_program)

set_property(GLOBAL PROPERTY FOREVER95_F95_PROGRAM "${f95_program}")
