# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# The images meant for release, in <tree>/release/ and nothing else there
# (ADR-461): Forever95's Setup CD today (forever95-setup.iso), and in time the
# live CD, the boot floppy and the USB stick. Only what we may publish goes
# in, so nothing made from local/. The default build leaves them out;
# `cmake --build <tree> --target release` makes them, each written straight
# into release/, and only when its bytes change. tools.release holds both
# from the build's own graph.

set(FOREVER95_RELEASE_DIR "${CMAKE_BINARY_DIR}/release")
add_custom_target(release)
