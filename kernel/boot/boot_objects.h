/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _BOOT_OBJECTS_H_
#define _BOOT_OBJECTS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "boot_info.h"
#include "phys.h"

/*
 * One object per boot module. The catalog is where every program and library
 * a boot can run comes from, for as long as the kernel runs (ADR-048).
 */
#define BOOT_OBJECTS_CAPACITY BOOT_INFO_MODULES_CAPACITY

_Static_assert(BOOT_OBJECTS_CAPACITY >= 128, "the protected runtime asks for 128 boot objects");

/* The module boot_info_find_application picked as the program. */
#define BOOT_OBJECT_APPLICATION 0x1U
/* The module named BOOT_INPUT_MODULE_NAME, which becomes standard input. */
#define BOOT_OBJECT_INPUT 0x2U

typedef enum
{
    BootObjectsOk,
    BootObjectsNoMemory,
    BootObjectsKernelOverlap
} boot_objects_error_t;

/*
 * A boot module as the kernel keeps it: its command line, so it can be found
 * by the same names the module could, and its bytes, copied into memory the
 * kernel owns and never written again.
 */
typedef struct
{
    char name[BOOT_MODULE_NAME_SIZE];
    PhysRange bytes;
    uint32_t checksum;
    uint32_t flags;
} BootObject;

typedef struct
{
    BootObject objects[BOOT_OBJECTS_CAPACITY];
    size_t objects_len;
    /* The single reservation every object's bytes lie in. */
    PhysRange storage;
    /*
     * A library the kernel carries in its own image, beside the modules and
     * in a reservation of its own: COMDLG32.DLL in a GUI build (ADR-209). It
     * is looked for after the modules, so that a boot's own copy wins.
     */
    BootObject builtin;
    bool has_builtin;
} BootObjectCatalog;

/**
 * @brief Copy every boot module into the catalog
 *
 * All objects share one highest-fit allocation, so that the catalog costs the
 * physical allocator one range however many modules there are. The modules
 * stay reserved while they are copied, so the copy cannot land on them, and
 * are released afterwards: the bootloader's placement then never stands in the
 * way of anything placed later (ADR-048).
 *
 * @param[out] catalog Receives one object per module, in module order
 * @param info Boot information holding the modules
 * @param allocator Physical ranges, updated to hold the catalog's storage and
 * to free the modules
 * @param kernel The kernel image; a module overlapping it is refused, since
 * releasing that module would release part of the kernel
 * @return BootObjectsOk, BootObjectsNoMemory or BootObjectsKernelOverlap
 */
boot_objects_error_t boot_objects_build(BootObjectCatalog *catalog, const BootInfo *info,
                                        PhysAllocator *allocator, PhysRange kernel);

/**
 * @brief Put a library the kernel carries in its own image into the catalog
 *
 * Its bytes are copied into a reservation of their own, held and checked as
 * the modules' are, once the catalog holds the modules.
 *
 * @param name The file name it is found by, such as COMDLG32.DLL
 * @return BootObjectsOk, or BootObjectsNoMemory
 */
boot_objects_error_t boot_objects_add_builtin(BootObjectCatalog *catalog, const char *name,
                                              const uint8_t *bytes, uint32_t size,
                                              PhysAllocator *allocator);

/**
 * @brief Locate an object by the file name its module was given
 *
 * The rule is boot_info_find_module's: any word of the command line, by its
 * file name, ignoring ASCII case.
 *
 * @param catalog Catalog to search
 * @param name File name to look for, without a directory
 * @return The first object called name, or NULL when there is none
 */
const BootObject *boot_objects_find(const BootObjectCatalog *catalog, const char *name);

/**
 * @brief The object holding the program, or NULL when there is none
 */
const BootObject *boot_objects_application(const BootObjectCatalog *catalog);

/**
 * @brief The file name an object's module was given
 *
 * @param object Object to name
 * @param[out] out Receives the name, cut to out_size - 1 characters
 * @param out_size Bytes available at out, at least 1
 * @return false when the command line has no words at all
 */
bool boot_object_file_name(const BootObject *object, char *out, size_t out_size);

/**
 * @brief The arguments an object's module gives its program
 *
 * @param object Object whose command line to read
 * @param[out] out Receives the arguments, or the empty string
 * @param out_size Bytes available at out, at least 1
 * @return false when the arguments do not fit
 */
bool boot_object_arguments(const BootObject *object, char *out, size_t out_size);

/**
 * @brief The object's bytes, for reading
 */
const uint8_t *boot_object_data(const BootObject *object);

/**
 * @brief FNV-1a over a run of bytes
 */
uint32_t boot_objects_checksum(const uint8_t *bytes, uint32_t size);

/**
 * @brief Whether every object still holds exactly what was copied into it
 */
bool boot_objects_intact(const BootObjectCatalog *catalog);

#ifdef __cplusplus
}
#endif

#endif /* _BOOT_OBJECTS_H_ */
