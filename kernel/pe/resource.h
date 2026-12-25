/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _RESOURCE_H_
#define _RESOURCE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "format.h"

#define IMAGE_DIRECTORY_ENTRY_RESOURCE 2

/* The resource types a program asks for by number (MAKEINTRESOURCE). */
#define PE_RESOURCE_CURSOR 1
#define PE_RESOURCE_BITMAP 2
#define PE_RESOURCE_ICON 3
#define PE_RESOURCE_MENU 4
#define PE_RESOURCE_DIALOG 5
#define PE_RESOURCE_STRING 6
#define PE_RESOURCE_ACCELERATOR 9
#define PE_RESOURCE_GROUP_CURSOR 12
#define PE_RESOURCE_GROUP_ICON 14

/* The longest resource name looked up; longer ones are never found. */
#define PE_RESOURCE_NAME_MAX 64

/**
 * @brief Read bytes of the image at an RVA
 *
 * The resource walk never follows a pointer into the image itself: a
 * program's image is program memory, which the kernel copies and never
 * follows (ADR-065), and a host test reads a file the same way.
 *
 * @return false when any of the bytes cannot be read
 */
typedef bool (*pe_resource_read_t)(void *context, uint32_t rva, void *out, uint32_t size);

typedef struct
{
    pe_resource_read_t read;
    void *context;
    uint32_t directory_rva;
    uint32_t directory_size;
} PeResourceSource;

/*
 * How a program names a type or a resource: a number, or a string that is
 * compared without regard to ASCII case, as FindResource does.
 */
typedef struct
{
    bool by_id;
    uint16_t id;
    char name[PE_RESOURCE_NAME_MAX + 1];
} PeResourceName;

typedef struct
{
    uint32_t rva;
    uint32_t size;
    /* Where the data entry naming them lies, which FindResource answers. */
    uint32_t entry_rva;
} PeResourceData;

typedef enum
{
    PeResourceFound,
    PeResourceMissing,
    PeResourceBroken
} pe_resource_lookup_t;

/**
 * @brief Name a resource by number
 */
PeResourceName pe_resource_id(uint16_t id);

/**
 * @brief Name a resource by a NUL-terminated string
 *
 * "#123" names resource 123, as the Win32 resource calls read it. A name
 * too long to be stored names nothing.
 */
PeResourceName pe_resource_named(const char *name);

/**
 * @brief Find a resource's data by type and name, in the language Windows 95 takes
 *
 * Of a resource's languages, the neutral one comes first, then the user's and
 * the system's defaults, US English and English, and failing those the first
 * numbered language, as Windows 95's FindResourceA takes them for a request of
 * no language on a US English system (Q62SVC, rl).
 *
 * Every directory, entry and name is read through the source and checked
 * against the resource directory's bounds before it is used; the tree has
 * exactly three levels, so a directory that points back at itself is simply
 * read as the wrong level and refused.
 *
 * @param source The image's resource directory and how to read it
 * @param type The resource type
 * @param name The resource
 * @param[out] out Where the data lies, valid only on PeResourceFound
 * @return PeResourceFound, PeResourceMissing, or PeResourceBroken when the
 * directory cannot be read or does not hold together
 */
pe_resource_lookup_t pe_resource_find(const PeResourceSource *source, const PeResourceName *type,
                                      const PeResourceName *name, PeResourceData *out);

/**
 * @brief Find a resource's data in a language, as Windows 95's FindResourceExA does
 *
 * The language asked for comes first, then its primary language, then
 * pe_resource_find's languages. Only a language whose primary language is
 * neutral goes on to the first numbered one, so a request for a language the
 * resource lacks, outside that list, finds nothing. Windows 95 looks for US
 * English and English too only when no language in particular is asked for
 * (Q62SVC, rlx). pe_resource_find is a request for language 0.
 *
 * @param source The image's resource directory and how to read it
 * @param type The resource type
 * @param name The resource
 * @param language The language asked for, as FindResourceExA's wLanguage
 * @param[out] out Where the data lies, valid only on PeResourceFound
 * @return PeResourceFound, PeResourceMissing, or PeResourceBroken
 */
pe_resource_lookup_t pe_resource_find_language(const PeResourceSource *source,
                                               const PeResourceName *type,
                                               const PeResourceName *name, uint16_t language,
                                               PeResourceData *out);

/**
 * @brief Read the data entry at @p entry_rva back, as pe_resource_find found it
 *
 * @return PeResourceBroken when the entry does not lie inside the directory
 */
pe_resource_lookup_t pe_resource_entry(const PeResourceSource *source, uint32_t entry_rva,
                                       PeResourceData *out);

/**
 * @brief Find string @p id of the string table
 *
 * Strings are stored sixteen to a block, block @c id/16+1, each as a length
 * and that many UTF-16 characters with no terminator. An empty entry is a
 * string of length 0, which is how a missing one reads.
 *
 * @param[out] text_rva Where the characters start
 * @param[out] length How many UTF-16 characters there are
 */
pe_resource_lookup_t pe_resource_string(const PeResourceSource *source, uint16_t id,
                                        uint32_t *text_rva, uint16_t *length);

/**
 * @brief How many resources of a type there are, named and numbered
 */
uint32_t pe_resource_count(const PeResourceSource *source, const PeResourceName *type);

/**
 * @brief The name of the resource of a type at @p index, in the directory's
 * order: named ones first, then numbered ones from the lowest
 *
 * @return PeResourceMissing past the last one
 */
pe_resource_lookup_t pe_resource_nth(const PeResourceSource *source, const PeResourceName *type,
                                     uint32_t index, PeResourceName *name_out);

/*
 * An image as a file, not loaded: its bytes and its parsed headers, read by
 * RVA through its sections, as a resource source reads.
 */
typedef struct
{
    const uint8_t *bytes;
    uint32_t size;
    const PeHeaders *headers;
} PeResourceFile;

/**
 * @brief A resource source over an image's file bytes
 *
 * An RVA inside the headers is the same offset in the file; one inside a
 * section is found among the section's file bytes, and the rest of the
 * section, which a loader zeroes, cannot be read.
 */
PeResourceSource pe_resource_file_source(PeResourceFile *file);

#ifdef __cplusplus
}
#endif

#endif /* _RESOURCE_H_ */
