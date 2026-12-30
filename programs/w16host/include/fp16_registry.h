/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * WIN87EM's built entry, as KERNEL's are listed (k16_registry.h), the one
 * that programs call (ADR-890). The other three are a debugger's.
 */
#ifndef _W16HOST_FP16_REGISTRY_H_
#define _W16HOST_FP16_REGISTRY_H_

#define W16_WIN87EM_ENTRIES(X) X(1, __FPMATH, W16Register, 0, fp16_FPMath)

#endif /* _W16HOST_FP16_REGISTRY_H_ */
