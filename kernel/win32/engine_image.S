/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * W32HOST's image inside the kernel that has it, W32HOST_IMAGE its file. Its
 * first pages are given to processes as they lie here, so nothing else of the
 * kernel's may be in them, nor in its last one.
 */
.section .rodata
.balign 4096
.globl w32host_image
.globl w32host_header
w32host_image:
w32host_header:
.incbin W32HOST_IMAGE
.globl w32host_image_end
w32host_image_end:
.balign 4096
