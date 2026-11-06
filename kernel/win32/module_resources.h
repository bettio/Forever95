/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _MODULE_RESOURCES_H_
#define _MODULE_RESOURCES_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "resource.h"

/*
 * Where the running process's modules keep their resources. An HINSTANCE or
 * HMODULE is the base of the program's image or of one of its DLLs, and the
 * resources are read through the program's own addresses, a piece at a time
 * (ADR-065).
 */

/**
 * @brief The resource directory of the module whose base is @p instance
 *
 * @return false for 0 or a base that is no module of the running process
 */
bool module_resources(uint32_t instance, PeResourceSource *source_out);

/**
 * @brief Read a program's name for a type or a resource: a number when its
 *        high word is 0, else a string
 *
 * @return false when the string cannot be read
 */
bool module_resource_name(const char *pointer, PeResourceName *name_out);

#ifdef __cplusplus
}
#endif

#endif /* _MODULE_RESOURCES_H_ */
