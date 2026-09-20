# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Source this file to put the project-local toolchains on PATH:
#
#     . ./tools/env.sh

_forever95_root=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]:-$0}")/.." && pwd)

PATH="$_forever95_root/opt/cross/bin:$_forever95_root/opt/tools/usr/bin:$_forever95_root/opt/tools/usr/sbin:$PATH"
LD_LIBRARY_PATH="$_forever95_root/opt/tools/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

# grub-mkrescue looks for its platform modules under a compiled-in prefix that
# does not exist in a relocated tree, so every invocation needs an explicit -d.
FOREVER95_GRUB_DIR="$_forever95_root/opt/tools/usr/lib/grub/i386-pc"
FOREVER95_ROOT="$_forever95_root"

export PATH LD_LIBRARY_PATH FOREVER95_GRUB_DIR FOREVER95_ROOT
unset _forever95_root
