/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _RANDOM_TESTS_H_
#define _RANDOM_TESTS_H_

#include <stdbool.h>
#include <stdint.h>

/* The disk is looked at after every step, to find the one that did it. */
extern bool random_explains;

/* A round of each, by its number: the same round is the same again. */
bool random_operations(uint32_t seed);
bool random_cut(uint32_t seed);
bool random_copy(uint32_t seed);
bool random_full(uint32_t seed);

#endif /* _RANDOM_TESTS_H_ */
