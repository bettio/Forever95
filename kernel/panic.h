/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PANIC_H_
#define _PANIC_H_

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Report a broken kernel invariant and stop
 *
 * Reserved for conditions no caller can recover from, such as corrupt
 * allocator metadata. Loader and Win32 errors are returned as typed results
 * instead, never panicked on.
 *
 * @param message Short description, emitted after the "PANIC: " prefix
 */
__attribute__((noreturn)) void panic(const char *message);

#ifdef __cplusplus
}
#endif

#endif /* _PANIC_H_ */
