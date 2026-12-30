/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _ENGINE_TEST_H_
#define _ENGINE_TEST_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * In the handler of a signal that leaves an engine, with the handler's context:
 * what the engine's calculations have raised so far the processor keeps for the
 * x87's status word. A signal puts that aside, and a refusal of our kernel's does
 * not.
 */
void keep_what_was_raised(const void *context);

void test_engine_tiny386(void);
void test_engine_interface(void);
void test_engine_real(void);
void test_engine_protected(void);
void test_engine_libc(void);
void test_engine_plain(void);
void test_engine_flat(void);
void test_engine_updates(void);
void test_engine_x87(void);
void test_engine_w32host(void);
/* @p path is guest/sums.c's program, its bytes alone. */
void test_engine_program(const char *path);

/* With no @p path to the recorded cases it has nothing to do. */
void test_engine_recorded(const char *path);

/* Both print the first @p examples of what comes out otherwise. */
void test_engine_native(uint32_t examples);
void test_engine_trust(uint32_t examples);
void test_engine_table(uint32_t examples);

#ifdef __cplusplus
}
#endif

#endif /* _ENGINE_TEST_H_ */
