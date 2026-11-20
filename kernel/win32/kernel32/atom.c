/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "atoms.h"
#include "libk.h"
#include "process.h"
#include "thread.h"
#include "user_access.h"

/* What InitAtomTable answered on Windows 95 for 37 entries (Q42SYS inittable, PROVISIONAL). */
#define INIT_ATOM_TABLE_ANSWER 80U

/* A value below this is MAKEINTATOM's, not a pointer. */
#define INTEGER_ATOM_LIMIT 0x10000U

static uint32_t local_owner(void)
{
    return process_id(process_current());
}

/*
 * MAKEINTATOM(n) is n itself, and "#n" spells it; 0 and anything from
 * 0xC000 up are refused (Q42SYS gnum: "#0" and "#49152" give 0). What the
 * refusal sets the last error to is PROVISIONAL.
 */
static bool integer_atom(const char *pointer, const char *copy, uint16_t *atom_out)
{
    uint32_t value = (uint32_t) (uintptr_t) pointer;

    if (value < INTEGER_ATOM_LIMIT) {
        *atom_out = value < ATOM_STRING_BASE ? (uint16_t) value : 0U;
    } else if (!atoms_integer(copy, atom_out)) {
        return false;
    }

    if (*atom_out == 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
    }

    return true;
}

static bool copy_name(const char *pointer, char copy[ATOM_NAME_SIZE])
{
    copy[0] = '\0';

    if ((uint32_t) (uintptr_t) pointer < INTEGER_ATOM_LIMIT) {
        return true;
    }

    switch (process_user_string(copy, ATOM_NAME_SIZE, pointer)) {
    case UserAccessOk:
        return true;
    case UserAccessTooLong:
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return false;
    case UserAccessFault:
    default:
        thread_set_last_error(ERROR_NOACCESS);
        return false;
    }
}

static DWORD add(uint32_t owner, const char *lpString)
{
    char name[ATOM_NAME_SIZE];
    uint16_t atom;

    if (!copy_name(lpString, name)) {
        return 0;
    }

    if (integer_atom(lpString, name, &atom)) {
        return atom;
    }

    atom = atoms_add(atoms_machine(), owner, name);
    if (atom == 0) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
    }

    return atom;
}

static DWORD find(uint32_t owner, const char *lpString)
{
    char name[ATOM_NAME_SIZE];
    uint16_t atom;

    if (!copy_name(lpString, name)) {
        return 0;
    }

    if (integer_atom(lpString, name, &atom)) {
        return atom;
    }

    return atoms_find(atoms_machine(), owner, name);
}

/* Windows 95 answers 0 for a delete that took, and the atom for one that did not. */
static DWORD delete_atom(uint32_t owner, DWORD nAtom)
{
    return atoms_delete(atoms_machine(), owner, (uint16_t) nAtom) ? 0 : nAtom;
}

/*
 * The name, cut to the buffer with room for its terminator; the answer is
 * what was copied. An ATOM is a WORD, and only its low half is read: VC2
 * pushes LOWORD(lParam) as the whole register, and Windows 95 still named
 * the atom (Q93DDE: the INITIATE's service atom read back).
 */
static UINT name_of(uint32_t owner, DWORD nAtom, char *lpBuffer, int nSize)
{
    char name[ATOM_NAME_SIZE];

    if (nSize <= 0 || !atoms_name(atoms_machine(), owner, (uint16_t) nAtom, name)) {
        return 0;
    }

    uint32_t length = (uint32_t) strlen(name);

    if (length > (uint32_t) nSize - 1U) {
        length = (uint32_t) nSize - 1U;
    }
    name[length] = '\0';

    if (!process_copy_out(lpBuffer, name, length + 1U)) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0;
    }

    return length;
}

DWORD WINAPI k32_GlobalAddAtomA(const char *lpString)
{
    return add(ATOMS_GLOBAL, lpString);
}

DWORD WINAPI k32_GlobalFindAtomA(const char *lpString)
{
    return find(ATOMS_GLOBAL, lpString);
}

DWORD WINAPI k32_GlobalDeleteAtom(DWORD nAtom)
{
    return delete_atom(ATOMS_GLOBAL, nAtom);
}

UINT WINAPI k32_GlobalGetAtomNameA(DWORD nAtom, char *lpBuffer, int nSize)
{
    return name_of(ATOMS_GLOBAL, nAtom, lpBuffer, nSize);
}

DWORD WINAPI k32_AddAtomA(const char *lpString)
{
    return add(local_owner(), lpString);
}

DWORD WINAPI k32_FindAtomA(const char *lpString)
{
    return find(local_owner(), lpString);
}

DWORD WINAPI k32_DeleteAtom(DWORD nAtom)
{
    return delete_atom(local_owner(), nAtom);
}

UINT WINAPI k32_GetAtomNameA(DWORD nAtom, char *lpBuffer, int nSize)
{
    return name_of(local_owner(), nAtom, lpBuffer, nSize);
}

/*
 * A process's local table holds as many atoms as the machine's pool has room
 * for, whatever size is asked for here, so there is nothing to make.
 */
BOOL WINAPI k32_InitAtomTable(DWORD nSize)
{
    (void) nSize;

    return INIT_ATOM_TABLE_ANSWER;
}
