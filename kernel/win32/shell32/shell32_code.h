/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SHELL32_CODE_H_
#define _SHELL32_CODE_H_

/*
 * SHELL32's own code (ADR-241): the allocator SHGetMalloc hands out, one
 * IMalloc that every process finds at one address in SHELL32's image, as on
 * Windows 95 (85:573; Q80SHL shm): the object, which is a pointer to its
 * table, the table's nine methods, and the methods. The object's pointer and
 * the table's entries are written as offsets into this code and made addresses
 * where the image is laid out.
 */
#define SHELL32_CODE_MALLOC 0x00
#define SHELL32_CODE_MALLOC_TABLE 0x04
#define SHELL32_CODE_QUERY_INTERFACE 0x30
#define SHELL32_CODE_ADD_REF 0x50
#define SHELL32_CODE_RELEASE 0x58
#define SHELL32_CODE_ALLOC 0x60
#define SHELL32_CODE_REALLOC 0x80
#define SHELL32_CODE_FREE 0xA0
#define SHELL32_CODE_GET_SIZE 0xC0
#define SHELL32_CODE_DID_ALLOC 0xE0
#define SHELL32_CODE_HEAP_MINIMIZE 0xE8
#define SHELL32_CODE_SIZE 0xF0

/* The words that hold offsets: the object's, then the table's nine entries. */
#define SHELL32_CODE_RELOC_COUNT 10U

#endif /* _SHELL32_CODE_H_ */
