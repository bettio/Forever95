# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# forever95_build_cd(NAME <name> MANIFEST <manifest> LABEL <label> [LEVEL <n>]
#                    [JOLIET] [FILES <file>...] OUT_VARIABLE <var>)
# makes cds/<name>.ISO, a data CD for a test's CD drive (ADR-468), from a
# manifest of tools/disk_image.py's kind: ISO 9660 at LEVEL (1 unless given),
# with Joliet's long names when JOLIET says so, labelled LABEL. FILES are the
# files the manifest's file lines copy. tools/cd_image.py writes the image only
# when its bytes change. <var> is empty when the build has no xorriso.
function(forever95_build_cd)
    cmake_parse_arguments(CD "JOLIET" "NAME;MANIFEST;LABEL;LEVEL;OUT_VARIABLE" "FILES" ${ARGN})

    set(${CD_OUT_VARIABLE} "" PARENT_SCOPE)
    if(NOT FOREVER95_XORRISO)
        return()
    endif()
    set(image "${CMAKE_BINARY_DIR}/cds/${CD_NAME}.ISO")
    set(options --xorriso "${FOREVER95_XORRISO}" --label "${CD_LABEL}")
    if(CD_LEVEL)
        list(APPEND options --level "${CD_LEVEL}")
    endif()
    if(CD_JOLIET)
        list(APPEND options --joliet)
    endif()
    add_custom_command(
        OUTPUT "${image}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/cds"
        COMMAND ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV} ${Python3_EXECUTABLE} -I
                "${CMAKE_SOURCE_DIR}/tools/cd_image.py" ${options} "${CD_MANIFEST}" "${image}"
        DEPENDS "${CD_MANIFEST}" ${CD_FILES} "${CMAKE_SOURCE_DIR}/tools/cd_image.py"
                "${CMAKE_SOURCE_DIR}/tools/disk_image.py" "${CMAKE_SOURCE_DIR}/tools/media_files.py"
        COMMENT "Making the CD ${CD_NAME}"
        VERBATIM)
    add_custom_target(cd_${CD_NAME} ALL DEPENDS "${image}")
    set(${CD_OUT_VARIABLE} "${image}" PARENT_SCOPE)
endfunction()
