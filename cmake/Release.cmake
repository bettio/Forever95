# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# The releases (ADR-418): each a folder of <tree>/release/, what a person runs
# and uses from the commit the tree was built at: release/setup/ today, the
# Setup CD and a machine to install it on. `cmake --build <tree> --target
# releases` makes them all, release-<name> one; the root Makefile passes
# `make releases` and `make release-<name>` on. The default build makes none
# of them.
#
# Only the release targets write there, and only from main's tip with
# nothing uncommitted (tools/release_guard.py), so a release stays as it was
# while other work rebuilds the tree around it. A release's own files are
# copies, each put in place by a rename and only when its bytes change
# (tools/release_files.py, tools/media_files.py): a machine running from the
# old file keeps it. Nothing a release holds outside its local/ comes from
# local/; tools.release holds both from the build's own graph.
#
# A release is meant to be shared, but for one that says LOCAL. A tree built
# with Windows 95's assets (FOREVER95_WIN95_ASSETS) has Microsoft's pictures,
# fonts and words in its kernel and its programs, so there every release meant
# to be shared is refused, with FOREVER95_RELEASE_NOT_SHARED for the reason.
# A tree where 16-bit programs run on an engine (FOREVER95_ENGINE, ADR-955) is
# for tests, so none is made there, and its guard says so.

string(CONCAT FOREVER95_RELEASE_NOT_SHARED
    "this tree is built with Windows 95's own pictures, fonts and words (FOREVER95_WIN95_ASSETS), "
    "which are not ours to share: make it in a tree without them")
set(FOREVER95_RELEASE_DIR "${CMAKE_BINARY_DIR}/release")
set(FOREVER95_RELEASE_COMMIT "${CMAKE_BINARY_DIR}/release_commit.txt")
add_custom_target(releases)

# Forever95's licence, and those of the parts that others made (third_party/),
# which go wherever Forever95 and those parts go: beside a release's README.txt,
# and, with DOS's line ends, on a CD that is the release itself.
set(FOREVER95_LICENSE "${CMAKE_BINARY_DIR}/notices/LICENSE.txt")
set(FOREVER95_LICENSE_ON_CD "${CMAKE_BINARY_DIR}/notices/cd/LICENSE.TXT")
set(FOREVER95_NOTICES "${CMAKE_BINARY_DIR}/notices/NOTICES.txt")
set(FOREVER95_NOTICES_ON_CD "${CMAKE_BINARY_DIR}/notices/cd/NOTICES.TXT")

# Called by the first release, for a rule serves the directory it is made in.
function(forever95_gather_notices)
    file(GLOB words CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/third_party/*/SOURCE.txt" "${CMAKE_SOURCE_DIR}/third_party/*/LICENSE*"
        "${CMAKE_SOURCE_DIR}/third_party/*/NOTICES.txt")
    add_custom_command(
        OUTPUT "${FOREVER95_NOTICES}" "${FOREVER95_NOTICES_ON_CD}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/notices/cd"
        COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/notices.py"
                "${CMAKE_SOURCE_DIR}/third_party" "${FOREVER95_NOTICES}"
        COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/notices.py"
                "${CMAKE_SOURCE_DIR}/third_party" "${FOREVER95_NOTICES_ON_CD}" --crlf
        DEPENDS ${words} "${CMAKE_SOURCE_DIR}/tools/notices.py"
        COMMENT "Gathering the licences of what others made"
        VERBATIM)
    set(words "${CMAKE_SOURCE_DIR}/LICENSE" "${CMAKE_SOURCE_DIR}/LICENSES/LGPL-2.1-or-later.txt")
    add_custom_command(
        OUTPUT "${FOREVER95_LICENSE}" "${FOREVER95_LICENSE_ON_CD}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/notices/cd"
        COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/license_text.py" file ${words}
                "${FOREVER95_LICENSE}"
        COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/license_text.py" file ${words}
                "${FOREVER95_LICENSE_ON_CD}" --crlf
        DEPENDS ${words} "${CMAKE_SOURCE_DIR}/tools/license_text.py"
        COMMENT "Making the licence's file"
        VERBATIM)
endfunction()

# forever95_add_release(<name> [LOCAL]) makes release-<name>, part of releases.
# Each target that writes into release/<name>/ is made after release_guard,
# which refuses a tree that is not main's tip and writes the commit's words
# into FOREVER95_RELEASE_COMMIT when they change. LOCAL is for a release made
# with local/'s programs on it, which nobody shares; any other must be refused
# in a tree with Windows 95's assets, and CMake stops where one is not.
function(forever95_add_release name)
    cmake_parse_arguments(RELEASE "LOCAL" "" "" ${ARGN})
    if(FOREVER95_WIN95_ASSETS AND NOT RELEASE_LOCAL)
        message(FATAL_ERROR "release-${name} may not be made: ${FOREVER95_RELEASE_NOT_SHARED}. "
                            "Refuse it there (forever95_refuse_release), or say that it is LOCAL")
    endif()
    if(NOT TARGET release_guard AND FOREVER95_ENGINE)
        add_custom_target(release_guard
            COMMAND ${CMAKE_COMMAND} -E echo "no release: in this tree 16-bit programs run on \
${FOREVER95_ENGINE}, for tests (FOREVER95_ENGINE). Make it in a tree without it."
            COMMAND ${CMAKE_COMMAND} -E false
            BYPRODUCTS "${FOREVER95_RELEASE_COMMIT}"
            VERBATIM)
        forever95_gather_notices()
    elseif(NOT TARGET release_guard)
        add_custom_target(release_guard
            COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/release_guard.py"
                    "${CMAKE_SOURCE_DIR}" "${FOREVER95_RELEASE_COMMIT}"
            BYPRODUCTS "${FOREVER95_RELEASE_COMMIT}"
            COMMENT "Checking that the tree is main's tip"
            VERBATIM)
        forever95_gather_notices()
    endif()
    add_custom_target(release-${name})
    add_dependencies(release-${name} release_guard)
    add_dependencies(releases release-${name})
endfunction()

# forever95_refuse_release(<name> <reason>) is for a tree that cannot make the
# release whole, or may not make it: release-<name> writes nothing, says why,
# and fails, and so does releases, which it is part of. A release with a part
# missing would look like one.
function(forever95_refuse_release name reason)
    add_custom_target(release-${name}
        COMMAND ${CMAKE_COMMAND} -E echo "release-${name} is not made: ${reason}"
        COMMAND ${CMAKE_COMMAND} -E false
        VERBATIM)
    add_dependencies(releases release-${name})
    set_property(GLOBAL APPEND PROPERTY FOREVER95_REFUSED_RELEASES "${name}")
endfunction()

# forever95_release_files(<name> [PROGRAMS NAME=PATH...] [FILES NAME=PATH...]
#                         [TEXTS NAME=PATH...] [TARGETS <target>...])
# puts a release's own files in release/<name>/: PROGRAMS executable, FILES
# as they are, TEXTS with @COMMIT@ replaced by the commit they were made at.
# Each NAME may name a folder below release/<name>/ too. TARGETS names the
# targets whose files a PATH's generator expression names.
function(forever95_release_files name)
    cmake_parse_arguments(RELEASE "" "" "PROGRAMS;FILES;TEXTS;TARGETS" ${ARGN})

    set(directory "${FOREVER95_RELEASE_DIR}/${name}")
    set(arguments "")
    set(outputs "")
    set(inputs "")
    foreach(kind IN ITEMS PROGRAMS FILES TEXTS)
        string(TOLOWER "${kind}" option)
        string(REGEX REPLACE "s$" "" option "${option}")
        foreach(entry IN LISTS RELEASE_${kind})
            string(REGEX MATCH "^[^=]*" file "${entry}")
            string(REGEX REPLACE "^[^=]*=" "" path "${entry}")
            list(APPEND arguments --${option} "${entry}")
            list(APPEND outputs "${directory}/${file}")
            list(APPEND inputs "${path}")
        endforeach()
    endforeach()
    set(commit "")
    if(RELEASE_TEXTS)
        set(commit "${FOREVER95_RELEASE_COMMIT}")
    endif()
    add_custom_command(
        OUTPUT ${outputs}
        COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/release_files.py"
                --dir "${directory}" --commit-file "${FOREVER95_RELEASE_COMMIT}" ${arguments}
        DEPENDS ${inputs} ${RELEASE_TARGETS} ${commit}
                "${CMAKE_SOURCE_DIR}/tools/release_files.py"
                "${CMAKE_SOURCE_DIR}/tools/media_files.py"
        COMMENT "Putting release/${name}'s own files in place"
        VERBATIM)
    add_custom_target(release_files_${name} DEPENDS ${outputs})
    add_dependencies(release_files_${name} release_guard)
    add_dependencies(release-${name} release_files_${name})
endfunction()
