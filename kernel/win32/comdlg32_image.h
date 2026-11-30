/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _COMDLG32_IMAGE_H_
#define _COMDLG32_IMAGE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/*
 * COMDLG32.DLL itself, ring 3 code built from programs/comdlg32 and carried
 * in the GUI kernel's image, which every boot's catalog holds (ADR-209). None
 * of its calls enters the kernel: the namespace its synthetic DLL had stays
 * empty (ADR-237).
 */
#define COMDLG32_LIBRARY_NAME "COMDLG32.DLL"

extern const uint8_t comdlg32_image[];
extern const uint8_t comdlg32_image_end[];

#ifdef __cplusplus
}
#endif

#endif /* _COMDLG32_IMAGE_H_ */
