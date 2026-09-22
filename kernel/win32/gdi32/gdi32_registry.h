/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GDI32_REGISTRY_H_
#define _GDI32_REGISTRY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The GDI32 names a program may import, as USER32's are listed
 * (user32_registry.h): U02PAINT draws its text and nothing else (ADR-072).
 * Names are only ever appended.
 */
#define GDI32_EXPORTS(X) X(TextOutA, 20)

/* Windows 95's GDI32 lives here, as Q07HANDL measured. */
#define GDI32_IMAGE_BASE 0xBFF30000U

#define GDI32_INDEX(name, arg_bytes) Gdi32Index##name,

typedef enum
{
    GDI32_EXPORTS(GDI32_INDEX) Gdi32IndexCount
} gdi32_index_t;

/**
 * @brief Number of registered GDI32 names
 */
uint32_t gdi32_registry_count(void);

/**
 * @brief Name registered at an index, or NULL
 */
const char *gdi32_registry_name(uint32_t index);

/**
 * @brief Argument bytes the callee at an index removes
 */
uint32_t gdi32_registry_arg_bytes(uint32_t index);

#ifdef __cplusplus
}
#endif

#endif /* _GDI32_REGISTRY_H_ */
