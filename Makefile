# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Forever95's releases (ADR-418), from the repository's root: `make releases`
# makes every one and `make release-<name>` one, each in the tree's
# release/<name>/. The tree is build-test-gui when there is one, else
# build-dev-gui; BUILD=<tree> names another. A release is made only from
# master's tip with nothing uncommitted. Everything else is built with cmake.

BUILD ?= $(firstword $(wildcard build-test-gui) build-dev-gui)
RELEASES := releases release-setup release-qemu release-live \
	release-preinstalled-assets

.PHONY: $(RELEASES)
$(RELEASES):
	cmake --build $(BUILD) --target $@
