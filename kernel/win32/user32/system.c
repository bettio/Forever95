/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "codepage.h"
#include "process.h"

#define HELP_QUIT 0x0002U

/* The longest string CharUpperA converts, so a string with no end stops somewhere. */
#define CHAR_UPPER_LIMIT 0x10000U
#define CHAR_UPPER_CHUNK 64U

/*
 * A pointer whose upper sixteen bits are zero is one character, answered in
 * place of the pointer; any other is a string converted where it is and
 * answered as given (Q19DRAW). The case pairs are code page 1252's.
 */
char *WINAPI u32_CharUpperA(char *lpsz)
{
    uint32_t value = (uint32_t) (uintptr_t) lpsz;

    if ((value & 0xFFFF0000U) == 0) {
        return (char *) (uintptr_t) codepage_upper_1252((uint8_t) value);
    }

    for (uint32_t done = 0; done < CHAR_UPPER_LIMIT; done += CHAR_UPPER_CHUNK) {
        uint8_t chunk[CHAR_UPPER_CHUNK];
        uint32_t length = 0;

        /* One byte at a time up to the end, so a string at a page's edge still converts. */
        while (length < CHAR_UPPER_CHUNK &&
               process_copy_in(&chunk[length], lpsz + done + length, 1) && chunk[length] != 0) {
            chunk[length] = codepage_upper_1252(chunk[length]);
            length++;
        }
        if (length != 0 && !process_copy_out(lpsz + done, chunk, length)) {
            break;
        }
        if (length < CHAR_UPPER_CHUNK) {
            break;
        }
    }

    return lpsz;
}

/* There is no sound; Windows 95 answers TRUE for every kind it was asked for (Q19DRAW). */
BOOL WINAPI u32_MessageBeep(DWORD uType)
{
    (void) uType;

    return TRUE;
}

/*
 * There is no help engine (PROVISIONAL). Closing it is TRUE, as Windows 95
 * answers with none running (Q19DRAW), so a program that ends by quitting
 * its help still ends; asking it for anything else fails, and the program
 * says so its own way.
 */
BOOL WINAPI u32_WinHelpA(DWORD hWndMain, const char *lpszHelp, DWORD uCommand, DWORD dwData)
{
    (void) hWndMain;
    (void) lpszHelp;
    (void) dwData;

    return uCommand == HELP_QUIT;
}
