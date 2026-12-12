/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FW_CFG_H_
#define _FW_CFG_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/**
 * @brief Read the start of a file QEMU's firmware configuration device holds
 *
 * What a test run hands the kernel beside its command line, which has no room
 * left (ADR-354). Without QEMU, or without the file, nothing is read.
 *
 * @param name The file's name, "opt/..." as QEMU's -fw_cfg gives it
 * @param out Where its bytes go
 * @param size At most this many
 * @return How many bytes were read
 */
uint32_t fw_cfg_read_file(const char *name, uint8_t *out, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /* _FW_CFG_H_ */
