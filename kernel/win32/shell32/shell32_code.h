/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SHELL32_CODE_H_
#define _SHELL32_CODE_H_

/*
 * SHELL32's own code: the methods of the objects it hands programs, and their
 * tables. The code begins with every word that holds an address, written as
 * an offset into it and made an address where the image is laid out:
 *
 * - the allocator SHGetMalloc gives (ADR-241), one IMalloc that every process
 *   finds at one address, as on Windows 95 (85:573; Q80SHL shm), which is a
 *   pointer to its table;
 * - that table, then those of a folder's object and of its list's (ADR-663),
 *   which are made on the program's heap.
 */
#define SHELL32_CODE_MALLOC 0x00
#define SHELL32_CODE_MALLOC_TABLE 0x04
#define SHELL32_CODE_FOLDER_TABLE 0x28
#define SHELL32_CODE_LIST_TABLE 0x5C
#define SHELL32_CODE_RELOC_COUNT 30U

#define SHELL32_CODE_QUERY_INTERFACE 0x80
#define SHELL32_CODE_ADD_REF 0xA0
#define SHELL32_CODE_RELEASE 0xA8
#define SHELL32_CODE_ALLOC 0xB0
#define SHELL32_CODE_REALLOC 0xD0
#define SHELL32_CODE_FREE 0xF0
#define SHELL32_CODE_GET_SIZE 0x110
#define SHELL32_CODE_DID_ALLOC 0x130
#define SHELL32_CODE_HEAP_MINIMIZE 0x138

/*
 * A folder's methods, IShellFolder's, and its list's, IEnumIDList's, in their
 * tables' order: the name, and how many arguments, the object among them.
 */
#define SHELL32_FOLDER_METHODS(X)                                                                  \
    X(QueryInterface, 3)                                                                           \
    X(AddRef, 1)                                                                                   \
    X(Release, 1)                                                                                  \
    X(ParseDisplayName, 7)                                                                         \
    X(EnumObjects, 4)                                                                              \
    X(BindToObject, 5)                                                                             \
    X(BindToStorage, 5)                                                                            \
    X(CompareIDs, 4)                                                                               \
    X(CreateViewObject, 4)                                                                         \
    X(GetAttributesOf, 4)                                                                          \
    X(GetUIObjectOf, 7)                                                                            \
    X(GetDisplayNameOf, 4)                                                                         \
    X(SetNameOf, 6)

#define SHELL32_LIST_METHODS(X)                                                                    \
    X(QueryInterface, 3)                                                                           \
    X(AddRef, 1)                                                                                   \
    X(Release, 1)                                                                                  \
    X(Next, 4)                                                                                     \
    X(Skip, 2)                                                                                     \
    X(Reset, 1)                                                                                    \
    X(Clone, 2)

/* Their stubs, one every SHELL32_CODE_METHOD_SIZE bytes. */
#define SHELL32_CODE_METHOD_SIZE 0x14
#define SHELL32_CODE_FOLDER_METHODS 0x140
#define SHELL32_CODE_FOLDER_METHOD_COUNT 13
#define SHELL32_CODE_LIST_METHODS 0x244
#define SHELL32_CODE_LIST_METHOD_COUNT 7
/* Where the thread that asks whether the session may end starts (ADR-828). */
#define SHELL32_CODE_END_SESSION 0x2D0
#define SHELL32_CODE_SIZE 0x2E0

#endif /* _SHELL32_CODE_H_ */
