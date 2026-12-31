/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "system_sounds.h"
#include "user32.h"

#include "codepage.h"
#include "gui_atom.h"
#include "gui_gateway.h"
#include "kernel32.h"
#include "libk.h"
#include "process.h"
#include "syscall.h"
#include "thread.h"
#include "user32_code.h"
#include "user32_internal.h"
#include "wsprintf.h"

#define HELP_CONTEXT 0x0001U
#define HELP_QUIT 0x0002U
#define HELP_CONTENTS 0x0003U
#define HELP_HELPONHELP 0x0004U
#define HELP_CONTEXTPOPUP 0x0008U
#define HELP_FORCEFILE 0x0009U
#define HELP_CONTEXTMENU 0x000AU
#define HELP_FINDER 0x000BU
#define HELP_WM_HELP 0x000CU
#define HELP_KEY 0x0101U
#define HELP_COMMAND 0x0102U
#define HELP_PARTIALKEY 0x0105U
#define HELP_MULTIKEY 0x0201U

#define MB_ICONASTERISK 0x0040U

/* Enough of a help file's name to say which it was. */
#define HELP_FILE_SIZE 64U
#define HELP_TEXT_SIZE 160U

/* The longest string CharUpperA converts, so a string with no end stops somewhere. */
#define CHAR_UPPER_LIMIT 0x10000U
#define CHAR_UPPER_CHUNK 64U

/* Convert up to @p limit bytes of the string at @p text in place, stopping at its end. */
static void convert(char *text, uint32_t limit, uint8_t (*fold)(uint8_t))
{
    uint32_t done = 0;

    while (done < limit) {
        uint8_t chunk[CHAR_UPPER_CHUNK];
        uint32_t length = 0;
        uint32_t want = limit - done < CHAR_UPPER_CHUNK ? limit - done : CHAR_UPPER_CHUNK;

        /* One byte at a time up to the end, so a string at a page's edge still converts. */
        while (length < want && process_copy_in(&chunk[length], text + done + length, 1) &&
               chunk[length] != 0) {
            chunk[length] = fold(chunk[length]);
            length++;
        }
        if (length != 0 && !process_copy_out(text + done, chunk, length)) {
            break;
        }
        done += length;
        if (length < want) {
            break;
        }
    }
}

/*
 * A pointer whose upper sixteen bits are zero is one character, answered in
 * place of the pointer; any other is a string converted where it is and
 * answered as given (Q19DRAW), or NULL when it cannot be read at all
 * (Q29BASE lower_char_high). The case pairs are code page 1252's.
 */
static char *convert_one_or_string(char *lpsz, uint8_t (*fold)(uint8_t))
{
    uint32_t value = (uint32_t) (uintptr_t) lpsz;
    uint8_t first;

    if ((value & 0xFFFF0000U) == 0) {
        return (char *) (uintptr_t) fold((uint8_t) value);
    }
    if (!process_copy_in(&first, lpsz, 1)) {
        return NULL;
    }

    convert(lpsz, CHAR_UPPER_LIMIT, fold);

    return lpsz;
}

char *WINAPI u32_CharUpperA(char *lpsz)
{
    return convert_one_or_string(lpsz, codepage_upper_1252);
}

char *WINAPI u32_CharLowerA(char *lpsz)
{
    return convert_one_or_string(lpsz, codepage_lower_1252);
}

/*
 * CT_CTYPE1's bits, by which these characters are told: a letter of neither
 * case is not alphanumeric (PROVISIONAL).
 */
#define C1_UPPER 0x0001U
#define C1_LOWER 0x0002U
#define C1_DIGIT 0x0004U

BOOL WINAPI u32_IsCharLowerA(DWORD ch)
{
    return (k32_character_type((uint8_t) ch) & C1_LOWER) != 0 ? TRUE : FALSE;
}

BOOL WINAPI u32_IsCharAlphaNumericA(DWORD ch)
{
    return (k32_character_type((uint8_t) ch) & (C1_UPPER | C1_LOWER | C1_DIGIT)) != 0 ? TRUE
                                                                                      : FALSE;
}

BOOL WINAPI u32_IsCharAlphaA(DWORD ch)
{
    return (k32_character_type((uint8_t) ch) & (C1_UPPER | C1_LOWER)) != 0 ? TRUE : FALSE;
}

/*
 * Exactly @p cchLength bytes, a terminator among them converted like any
 * other byte; the answer is how many were (Q29BASE upperbuff).
 */
DWORD WINAPI u32_CharUpperBuffA(char *lpsz, DWORD cchLength)
{
    DWORD done = 0;
    uint8_t byte;

    while (done < cchLength && process_copy_in(&byte, lpsz + done, 1)) {
        byte = codepage_upper_1252(byte);
        if (!process_copy_out(lpsz + done, &byte, 1)) {
            break;
        }
        done++;
    }

    return done;
}

/* CharUpperBuffA's rules, each byte to its small letter (PROVISIONAL: Q100USR). */
DWORD WINAPI u32_CharLowerBuffA(char *lpsz, DWORD cchLength)
{
    DWORD done = 0;
    uint8_t byte;

    while (done < cchLength && process_copy_in(&byte, lpsz + done, 1)) {
        byte = codepage_lower_1252(byte);
        if (!process_copy_out(lpsz + done, &byte, 1)) {
            break;
        }
        done++;
    }

    return done;
}

/* What a pass of CharToOemA reads and writes at once, within the kernel stack's budget. */
#define OEM_WINDOW_SIZE 128U

static BOOL convert_string(const char *lpszSrc, char *lpszDst, uint8_t (*table)(uint8_t),
                           const char *name);

/*
 * NULL for either string is FALSE with the last error left alone; a source
 * that is not a readable string, or a destination that cannot take its length,
 * is FALSE with ERROR_INVALID_PARAMETER; otherwise each byte goes through
 * Windows 95's table and the terminator follows (Q93OEM). A byte is read
 * before its place is written, so one string in place converts as two would.
 *
 * The destination is checked for the string's length alone, and a terminator
 * that does not fit is a fault (PROVISIONAL); this ends the program there as
 * the fault would. Q93OEM's source at 0x10 converts on Windows 95, whose first
 * megabyte is the MS-DOS arena any program can read; here it is no readable
 * string.
 */
BOOL WINAPI u32_CharToOemA(const char *lpszSrc, char *lpszDst)
{
    return convert_string(lpszSrc, lpszDst, codepage_ansi_to_oem, "CharToOemA");
}

/* CharToOemA's rules, the other way (PROVISIONAL: Q100USR). */
BOOL WINAPI u32_OemToCharA(const char *lpszSrc, char *lpszDst)
{
    return convert_string(lpszSrc, lpszDst, codepage_oem_to_ansi, "OemToCharA");
}

/*
 * The buffer calls convert exactly the count given, NULs and all, a byte
 * read before its place is written; a buffer either cannot reach answers
 * FALSE with ERROR_INVALID_PARAMETER, as the string calls answer (PROVISIONAL:
 * Q100NLS).
 */
static BOOL convert_buffer(const char *lpszSrc, char *lpszDst, DWORD count,
                           uint8_t (*table)(uint8_t))
{
    uint8_t window[OEM_WINDOW_SIZE];

    if (lpszSrc == NULL || lpszDst == NULL) {
        return FALSE;
    }
    if (count != 0 &&
        (!process_user_readable(lpszSrc, count) || !process_user_writable(lpszDst, count))) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    for (uint32_t done = 0; done < count;) {
        uint32_t chunk = count - done < OEM_WINDOW_SIZE ? count - done : OEM_WINDOW_SIZE;

        if (!process_copy_in(window, lpszSrc + done, chunk)) {
            thread_set_last_error(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
        for (uint32_t index = 0; index < chunk; index++) {
            window[index] = table(window[index]);
        }
        if (!process_copy_out(lpszDst + done, window, chunk)) {
            thread_set_last_error(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
        done += chunk;
    }

    return TRUE;
}

BOOL WINAPI u32_CharToOemBuffA(const char *lpszSrc, char *lpszDst, DWORD cchDstLength)
{
    return convert_buffer(lpszSrc, lpszDst, cchDstLength, codepage_ansi_to_oem);
}

BOOL WINAPI u32_OemToCharBuffA(const char *lpszSrc, char *lpszDst, DWORD cchDstLength)
{
    return convert_buffer(lpszSrc, lpszDst, cchDstLength, codepage_oem_to_ansi);
}

static BOOL convert_string(const char *lpszSrc, char *lpszDst, uint8_t (*table)(uint8_t),
                           const char *name)
{
    uint8_t window[OEM_WINDOW_SIZE];
    uint32_t length = 0;
    uint8_t byte = 0;

    if (lpszSrc == NULL || lpszDst == NULL) {
        return FALSE;
    }
    if (!process_user_string_readable(lpszSrc, 0xFFFFFFFFU)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    while (process_copy_in(&byte, lpszSrc + length, 1) && byte != 0) {
        length++;
    }
    if (length != 0 && !process_user_writable(lpszDst, length)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    for (uint32_t done = 0; done < length;) {
        uint32_t chunk = length - done < OEM_WINDOW_SIZE ? length - done : OEM_WINDOW_SIZE;

        if (!process_copy_in(window, lpszSrc + done, chunk)) {
            process_abort(name);
        }
        for (uint32_t index = 0; index < chunk; index++) {
            window[index] = table(window[index]);
        }
        if (!process_copy_out(lpszDst + done, window, chunk)) {
            process_abort(name);
        }
        done += chunk;
    }

    byte = 0;
    if (!process_copy_out(lpszDst + length, &byte, 1)) {
        process_abort(name);
    }

    return TRUE;
}

/* The kind of error is not kept: the code alone is the last error (Q43USER, ex5 and ex6). */
void WINAPI u32_SetLastErrorEx(DWORD dwErrCode, DWORD dwType)
{
    (void) dwType;

    thread_set_last_error(dwErrCode);
}

/*
 * The scheme's sound for the kind, played by MMTASK.EXE (ADR-390); with no
 * helper, nothing. Windows 95 answers TRUE for every kind it was asked for
 * (Q19DRAW), with no sound card too.
 */
BOOL WINAPI u32_MessageBeep(DWORD uType)
{
    (void) system_sound_request(uType);

    return TRUE;
}

/* Append @p more to the help box's text, cut to its size. */
static void append(char *text, const char *more)
{
    uint32_t length = (uint32_t) strlen(text);

    while (*more != '\0' && length + 1 < HELP_TEXT_SIZE) {
        text[length++] = *more++;
    }
    text[length] = '\0';
}

/* The commands that would show the person something: a topic, the contents, a search. */
static bool help_shows(DWORD uCommand)
{
    switch (uCommand) {
    case HELP_CONTEXT:
    case HELP_CONTENTS:
    case HELP_HELPONHELP:
    case HELP_CONTEXTPOPUP:
    case HELP_FORCEFILE:
    case HELP_CONTEXTMENU:
    case HELP_FINDER:
    case HELP_WM_HELP:
    case HELP_KEY:
    case HELP_COMMAND:
    case HELP_PARTIALKEY:
    case HELP_MULTIKEY:
        return true;
    default:
        return false;
    }
}

/*
 * There is no help engine (PROVISIONAL). A command that would show
 * something shows a box saying so instead, owned by the caller's window,
 * and is TRUE once it is closed, so the program carries on as if its help
 * had come up rather than reporting a failure of its own (Notepad said it
 * was out of memory). Every other command, closing the help (TRUE as
 * Windows 95 answers with none running, Q19DRAW) or placing its window,
 * has nothing to act on and is TRUE.
 */
BOOL WINAPI u32_WinHelpA(DWORD hWndMain, const char *lpszHelp, DWORD uCommand, DWORD dwData)
{
    GuiCall call;
    char file[HELP_FILE_SIZE];
    char text[HELP_TEXT_SIZE];

    (void) dwData;

    if (!help_shows(uCommand)) {
        return TRUE;
    }

    gui_gateway_enter(&call, GuiOpMessageBox);

    file[0] = '\0';
    /* A name too long is shown cut. */
    if (lpszHelp != NULL && process_user_string(file, sizeof(file), lpszHelp) == UserAccessFault) {
        file[0] = '\0';
    }

    text[0] = '\0';
    append(text, "Help is not available on this system");
    if (file[0] != '\0') {
        append(text, ", so ");
        append(text, file);
        append(text, " cannot be shown");
    }
    append(text, ".");

    (void) user32_message_box(&call, hWndMain, text, "Help", MB_ICONASTERISK);

    gui_gateway_leave(&call);

    return TRUE;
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

/* Taken at boot with the desktop's tables. */
static GuiAtomTable *message_names;
static bool message_names_ready;

bool user32_message_names_boot(PhysAllocator *allocator)
{
    message_names = user32_take_zeroed(allocator, sizeof(*message_names));

    return message_names != NULL;
}

/*
 * A name's number is the same for every program and every call, whatever
 * its case; "" has none and leaves the last error as it was (Q25NLS). The
 * numbers are in Windows 95's range, above the first class atoms, though which
 * number a name gets depends on what was registered before it.
 */
uint32_t user32_register_message(const char *name)
{
    if (!message_names_ready) {
        gui_atom_init(message_names);
        message_names_ready = true;
    }

    return gui_atom_add(message_names, name);
}

UINT WINAPI u32_RegisterWindowMessageA(const char *lpString)
{
    char name[GUI_ATOM_NAME_SIZE];

    if (lpString == NULL || process_user_string(name, sizeof(name), lpString) != UserAccessOk) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }

    return user32_register_message(name);
}

/*
 * A clipboard format's number comes from the same table as a message's, as
 * Windows keeps both in its global atoms: a name gets one number either way,
 * whatever its case (Q31DLGX, format). The clipboard still keeps only text
 * (PROVISIONAL).
 */
UINT WINAPI u32_RegisterClipboardFormatA(const char *lpszFormat)
{
    char name[GUI_ATOM_NAME_SIZE];

    if (lpszFormat == NULL || process_user_string(name, sizeof(name), lpszFormat) != UserAccessOk) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }

    return user32_register_message(name);
}

/*
 * A registered format's name as it was registered, cut to the room given
 * with its NUL; 0 for a format nobody registered, the predefined ones
 * included (PROVISIONAL: the last error).
 */
int WINAPI u32_GetClipboardFormatNameA(UINT format, char *lpszFormatName, int cchMaxCount)
{
    const char *name = message_names_ready ? gui_atom_name(message_names, format) : NULL;
    size_t length;

    if (name == NULL || cchMaxCount <= 0) {
        return 0;
    }
    length = strlen(name);
    if (length > (size_t) cchMaxCount - 1) {
        length = (size_t) cchMaxCount - 1;
    }

    char copy[GUI_ATOM_NAME_SIZE];

    memcpy(copy, name, length);
    copy[length] = '\0';
    if (!process_copy_out(lpszFormatName, copy, length + 1)) {
        return 0;
    }

    return (int) length;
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
