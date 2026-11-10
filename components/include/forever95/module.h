/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_MODULE_H_
#define _FOREVER95_MODULE_H_

/*
 * The boot's modules, which a component may read (ADR-178): a call of
 * Forever95's own, since a Microkit image carries its data inside itself. A
 * RAM disk reads its disk image this way, and keeps its changes in its own
 * memory, since the modules are never written.
 */

#include <stdint.h>

#define FOREVER95_NO_MODULE 0xFFFFFFFFU

/* The size of the module called name, or FOREVER95_NO_MODULE when the boot has none. */
uint32_t forever95_module_size(const char *name);

/*
 * Up to size bytes of the module from offset into memory: how many were
 * copied, fewer only at the module's end, or FOREVER95_NO_MODULE.
 */
uint32_t forever95_module_read(const char *name, uint32_t offset, void *into, uint32_t size);

#endif /* _FOREVER95_MODULE_H_ */
