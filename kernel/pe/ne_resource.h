/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _NE_RESOURCE_H_
#define _NE_RESOURCE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "resource.h"

/*
 * A 16-bit Windows module's resources, read as a file the way a shell reads a
 * program's icons (ADR-515): its resource table, the one the NE header names,
 * through a PeResourceSource whose addresses are offsets in the file. The
 * pe_resource_ calls hand such a source to the walkers here, so a caller that
 * finds icon groups in a PE file finds them in an NE file the same way.
 */
typedef struct
{
    const uint8_t *bytes;
    uint32_t size;
} NeResourceFile;

/**
 * @brief A resource source over an NE file's resource table
 *
 * The file must start with MZ and name, at 3Ch, an NE header that lies in it.
 * A module with no resources gives a source with nothing in it.
 *
 * @param file The file's bytes, kept for as long as the source is used
 * @param[out] source_out The source, valid only on true
 * @return false for a file that is not an NE module
 */
bool ne_resource_file_source(NeResourceFile *file, PeResourceSource *source_out);

/** @brief Whether @p source reads an NE module's resource table. */
bool ne_resource_is_ne(const PeResourceSource *source);

/**
 * @brief Find a resource's data by type and name
 *
 * A number matches a type or a name stored with its 0x8000 bit; a name matches
 * a stored string without regard to ASCII case, as FindResource does. The data
 * lies at the entry's offset, and is its length long, both in units of the
 * table's alignment; entry_rva is the entry's own offset in the file. Every
 * read of the table is bounded by it.
 */
pe_resource_lookup_t ne_resource_find(const PeResourceSource *source, const PeResourceName *type,
                                      const PeResourceName *name, PeResourceData *out);

/** @brief The entry at @p entry_rva read back, as ne_resource_find found it. */
pe_resource_lookup_t ne_resource_entry(const PeResourceSource *source, uint32_t entry_rva,
                                       PeResourceData *out);

/** @brief How many resources of a type the table holds. */
uint32_t ne_resource_count(const PeResourceSource *source, const PeResourceName *type);

/**
 * @brief The name of the resource of a type at @p index, in the table's order
 *
 * The table's order is the order a linker wrote, and the one an icon's index
 * counts in: the PIF Windows 95 writes for EDIT names PIFMGR.DLL's icon 12,
 * and the window it opened wore the table's thirteenth, a keyboard (D2).
 *
 * @return PeResourceMissing past the last one
 */
pe_resource_lookup_t ne_resource_nth(const PeResourceSource *source, const PeResourceName *type,
                                     uint32_t index, PeResourceName *name_out);

#ifdef __cplusplus
}
#endif

#endif /* _NE_RESOURCE_H_ */
