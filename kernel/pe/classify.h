/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _CLASSIFY_H_
#define _CLASSIFY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/** What a file is to the loader, by its bytes and, for a .COM, its name (ADR-269). */
typedef enum
{
    /* Nothing that runs: a start answers ERROR_BAD_EXE_FORMAT. */
    PeFileOther,
    /* A PE image, ours to load. */
    PeFilePe,
    /* A 16-bit Windows module, the Win16 host's. */
    PeFileNe,
    /* An MZ program, or the MZ stub before an LE or LX header: the DOS host's. */
    PeFileDos,
    /* No MZ, named .COM: a DOS .COM image, the DOS host's. */
    PeFileCom,
    /* Named .BAT, whatever its bytes: a batch file, which the DOS host runs through COMSPEC. */
    PeFileBatch,
    /* Named .PIF, whatever its bytes: a program information file, its program the DOS host's. */
    PeFilePif
} pe_file_kind_t;

/**
 * @brief Sort a whole file by what would run it
 *
 * A name ending in .BAT, in any case, decides first, whatever the bytes: a
 * batch file (ADR-328; PROVISIONAL, B8: a .BAT that holds a program). Then
 * the MZ signature decides, whatever the name: then the new-format
 * header e_lfanew names, where there is one past the DOS header, says PE or
 * NE, and LE, LX or none leaves an MZ program DOS runs. Without MZ, only a
 * name ending in .COM, in any case, makes a program.
 *
 * @param file The file's bytes
 * @param size How many there are
 * @param name The file's name or path, or NULL when it does not matter
 */
pe_file_kind_t pe_classify(const uint8_t *file, uint32_t size, const char *name);

/**
 * @brief The Windows a 16-bit Windows module says it was made for, its major
 *        number in the high word, as GetProcessVersion gives it (ADR-829)
 *
 * @param file A file that pe_classify calls PeFileNe
 * @param size How many bytes it has
 *
 * @return 0x0003000A for Windows 3.10, for one; 0 where the header is cut short
 */
uint32_t pe_ne_made_for(const uint8_t *file, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /* _CLASSIFY_H_ */
