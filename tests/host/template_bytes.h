/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _TEMPLATE_BYTES_H_
#define _TEMPLATE_BYTES_H_

#include <string.h>

#include "gui_template.h"

/* A template in an array, whose places are its offsets there. */
static inline bool template_bytes_read(void *context, uint32_t address, void *out, uint32_t size)
{
    memcpy(out, (const uint8_t *) context + address, size);

    return true;
}

static inline GuiTemplate template_bytes(const void *bytes, uint32_t start, uint32_t end)
{
    return (GuiTemplate) {template_bytes_read, (void *) (uintptr_t) bytes, start, end};
}

#endif /* _TEMPLATE_BYTES_H_ */
