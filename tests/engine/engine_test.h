/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _ENGINE_TEST_H_
#define _ENGINE_TEST_H_

#ifdef __cplusplus
extern "C" {
#endif

void test_engine_tiny386(void);

/* With no @p path to the recorded cases it has nothing to do. */
void test_engine_recorded(const char *path);

#ifdef __cplusplus
}
#endif

#endif /* _ENGINE_TEST_H_ */
