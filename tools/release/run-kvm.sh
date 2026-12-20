#!/usr/bin/env bash
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# The machine run-qemu.sh beside it starts, with KVM: the host's processor runs
# the machine's code itself, many times faster than QEMU's emulation. Every
# option run-qemu.sh takes works here too.
exec "$(dirname "$0")/run-qemu.sh" --kvm "$@"
