/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "classify.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "format.h"

/* DOS also runs a program whose signature is the two letters the other way round. */
#define DOS_SIGNATURE_REVERSED 0x4D5AU
#define NE_SIGNATURE 0x454EU

static uint32_t read16(const uint8_t *at)
{
    return (uint32_t) at[0] | ((uint32_t) at[1] << 8);
}

static uint32_t read32(const uint8_t *at)
{
    return read16(at) | (read16(at + 2) << 16);
}

static bool named_com(const char *name)
{
    if (name == NULL) {
        return false;
    }

    size_t length = 0;

    while (name[length] != '\0') {
        length++;
    }
    if (length < 4 || name[length - 4] != '.') {
        return false;
    }

    static const char com[] = "COM";

    for (size_t index = 0; index < 3; index++) {
        char c = name[length - 3 + index];

        if ((c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c) != com[index]) {
            return false;
        }
    }

    return true;
}

pe_file_kind_t pe_classify(const uint8_t *file, uint32_t size, const char *name)
{
    if (size >= 2 && read16(file) == DOS_SIGNATURE_REVERSED) {
        return PeFileDos;
    }
    if (size < 2 || read16(file) != IMAGE_DOS_SIGNATURE) {
        return named_com(name) ? PeFileCom : PeFileOther;
    }

    /* As pe_validate reads it: a new header lies past the DOS header, inside the file. */
    if (size < PE_DOS_HEADER_SIZE) {
        return PeFileDos;
    }

    uint32_t offset = read32(file + PE_DOS_LFANEW_OFFSET);

    if (offset < PE_DOS_HEADER_SIZE || offset > size - 2U) {
        return PeFileDos;
    }
    if (offset <= size - 4U && read32(file + offset) == IMAGE_NT_SIGNATURE) {
        return PeFilePe;
    }
    if (read16(file + offset) == NE_SIGNATURE) {
        return PeFileNe;
    }

    /* LE and LX programs start as DOS runs their stub, an extender's. */
    return PeFileDos;
}
