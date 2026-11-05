/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _MULDIV_H_
#define _MULDIV_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/**
 * @brief @p number times @p numerator over @p denominator, as MulDiv answers
 *
 * The product is kept in 64 bits and the quotient rounded half away from
 * zero. A zero denominator, or a quotient whose magnitude passes
 * 0x7FFFFFFF, -2^31 included, answers -1.
 */
int32_t muldiv(int32_t number, int32_t numerator, int32_t denominator);

#ifdef __cplusplus
}
#endif

#endif /* _MULDIV_H_ */
