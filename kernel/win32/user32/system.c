/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "codepage.h"
#include "gui_atom.h"
#include "process.h"
#include "syscall.h"
#include "thread.h"
#include "user32_code.h"
#include "wsprintf.h"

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

/* wsprintfA's code enters wvsprintfA by number, so the number has to be where the code says. */
_Static_assert(USER32_SYSCALL_WVSPRINTFA == SYSCALL_NAMESPACE_SIZE + User32IndexwvsprintfA,
               "wsprintfA's code names wvsprintfA's syscall");

/*
 * Code page 1252 has one byte to a character, so the next one is one on,
 * except at the end, which stays put (Q25NLS). A pointer the program cannot
 * read is answered as it was given (PROVISIONAL).
 */
char *WINAPI u32_CharNextA(const char *lpsz)
{
    char value;

    if (!process_copy_in(&value, lpsz, 1) || value == '\0') {
        return (char *) lpsz;
    }

    return (char *) lpsz + 1;
}

/* One back, but never before the start (Q25NLS). Nothing needs reading. */
char *WINAPI u32_CharPrevA(const char *lpszStart, const char *lpszCurrent)
{
    if (lpszCurrent <= lpszStart) {
        return (char *) lpszStart;
    }

    return (char *) lpszCurrent - 1;
}

static GuiAtomTable message_names;
static bool message_names_ready;

/*
 * A name's number is the same for every program and every call, whatever
 * its case; "" has none and leaves the last error as it was (Q25NLS). The
 * numbers are in Windows 95's range, above the class atoms, though which
 * number a name gets depends on what was registered before it.
 */
UINT WINAPI u32_RegisterWindowMessageA(const char *lpString)
{
    char name[GUI_ATOM_NAME_SIZE];

    if (lpString == NULL || process_user_string(name, sizeof(name), lpString) != UserAccessOk) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }
    if (!message_names_ready) {
        gui_atom_init(&message_names);
        message_names_ready = true;
    }

    return gui_atom_add(&message_names, name);
}

static bool read_argument(void *context, uint32_t index, uint32_t *value_out)
{
    const DWORD *arguments = context;

    return process_copy_in(value_out, &arguments[index], sizeof(*value_out));
}

static bool read_byte(void *context, uint32_t address, uint8_t *byte_out)
{
    (void) context;

    return process_copy_in(byte_out, (const void *) (uintptr_t) address, 1);
}

/* Built in one place for every call; a body is never entered twice at once. */
static char formatted[WSPRINTF_LIMIT + 1];

/*
 * The call has no way to fail, so a list or a buffer the program cannot have
 * is the fault it would be on Windows 95 (PROVISIONAL: an exception there,
 * which a handler could catch).
 */
int WINAPI u32_wvsprintfA(char *lpOutput, const char *lpFmt, const DWORD *arglist)
{
    WsprintfSource source = {read_argument, read_byte, (void *) arglist};
    uint32_t length;

    if (!wsprintf_format(&source, (uint32_t) (uintptr_t) lpFmt, formatted, &length) ||
        !process_copy_out(lpOutput, formatted, length + 1)) {
        process_abort("wvsprintfA");
    }

    return (int) length;
}
