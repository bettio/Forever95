# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# A second DDRAW.DLL, for a program whose code an engine runs (ADR-964): the
# first one's object files, linked again, with W32HOST doing its functions over
# pixels as native code. As the second hosts have, it has a folder of its own
# here, where no disk, CD or release looks, and a tree that is set up with
# FOREVER95_ENGINE has it wherever the first one is.
if(NOT FOREVER95_DDRAW_OBJECTS)
    return()
endif()

get_filename_component(engine_ddraw_dir "${FOREVER95_ENGINE_DDRAW}" DIRECTORY)
set(engine_ddraw_wrapped ddraw_blit_fill ddraw_blit_copy ddraw_blit_stretch ddraw_clip_copy
    ddraw_rows_changed ddraw_rows_drawn)
list(TRANSFORM engine_ddraw_wrapped PREPEND --wrap=)
forever95_build_program(
    NAME DDRAW.DLL
    DIRECTORY ddraw
    PLACE "${engine_ddraw_dir}"
    LIBRARY
    EXPORTS ddraw.def
    IMAGE_BASE 0x7FD40000
    ENTRY _DllMain@12
    SOURCES on_engine.c
    OBJECTS ${FOREVER95_DDRAW_OBJECTS}
    LINK_OPTIONS ${engine_ddraw_wrapped}
    IMPORTS kernel32.def user32.def gdi32.def
    HEADERS "${CMAKE_SOURCE_DIR}/programs/w32host/include/native_call.h"
    OUT_VARIABLE engine_ddraw)
