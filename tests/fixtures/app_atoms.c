/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Global and local atoms, with the answers Q42SYS saw Windows 95 give: one
 * atom for a name in any case, counted by every add, integer atoms spelled
 * "#n", InitAtomTable's answer, and a local table apart from the global one.
 * It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned short __stdcall GlobalAddAtomA(const char *lpString);
__declspec(dllimport) unsigned short __stdcall GlobalFindAtomA(const char *lpString);
__declspec(dllimport) unsigned short __stdcall GlobalDeleteAtom(unsigned short nAtom);
__declspec(dllimport) unsigned int __stdcall GlobalGetAtomNameA(unsigned short nAtom,
                                                                char *lpBuffer, int nSize);
__declspec(dllimport) unsigned short __stdcall AddAtomA(const char *lpString);
__declspec(dllimport) unsigned short __stdcall FindAtomA(const char *lpString);
__declspec(dllimport) unsigned short __stdcall DeleteAtom(unsigned short nAtom);
__declspec(dllimport) unsigned int __stdcall GetAtomNameA(unsigned short nAtom, char *lpBuffer,
                                                          int nSize);
__declspec(dllimport) int __stdcall InitAtomTable(unsigned long nSize);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* Q42SYS gatom and the deletes after it. */
static int global_right(void)
{
    char name[32];
    unsigned short first;
    unsigned short second;
    unsigned short folded;
    unsigned short found;
    unsigned int length;
    int right;

    CALL(first = GlobalAddAtomA("W95T_Q42"));
    CALL(second = GlobalAddAtomA("W95T_Q42"));
    CALL(folded = GlobalAddAtomA("w95t_q42"));
    CALL(found = GlobalFindAtomA("W95T_q42"));
    CALL(length = GlobalGetAtomNameA(first, name, sizeof(name)));

    right = first >= 0xC000 && second == first && folded == first && found == first &&
            length == 8 && app_bytes_equal(name, "W95T_Q42", 9);
    right = right && GlobalDeleteAtom(first) == 0 && GlobalFindAtomA("W95T_Q42") == first &&
            GlobalDeleteAtom(first) == 0 && GlobalDeleteAtom(first) == 0 &&
            GlobalFindAtomA("W95T_Q42") == 0;

    /* A delete that does not take answers the atom it was given. */
    return right && GlobalDeleteAtom(first) == first;
}

/* Q42SYS gnum and gdelnum, and MAKEINTATOM. */
static int integer_right(void)
{
    char name[8];
    unsigned short number;
    unsigned int length;

    CALL(number = GlobalAddAtomA("#123"));
    CALL(length = GlobalGetAtomNameA(number, name, sizeof(name)));

    return number == 123 && length == 4 && app_bytes_equal(name, "#123", 5) &&
           GlobalAddAtomA("#0") == 0 && GlobalAddAtomA("#49152") == 0 &&
           GlobalAddAtomA((const char *) 77) == 77 && GlobalDeleteAtom(number) == 0;
}

/* Q42SYS inittable, latom, ldel and lfind; the local table is not the global one. */
static int local_right(void)
{
    char name[32];
    int initialised;
    unsigned short local;
    unsigned short global;
    unsigned int length;
    int right;

    CALL(initialised = InitAtomTable(37));
    CALL(local = AddAtomA("W95T_Q42"));
    CALL(length = GetAtomNameA(local, name, sizeof(name)));
    global = GlobalAddAtomA("W95T_GLOBAL");

    right = initialised == 80 && local >= 0xC000 && length == 8 &&
            app_bytes_equal(name, "W95T_Q42", 9) && FindAtomA("w95t_q42") == local &&
            FindAtomA("W95T_GLOBAL") == 0 && GlobalFindAtomA("W95T_Q42") == 0;
    right = right && DeleteAtom(local) == 0 && FindAtomA("W95T_Q42") == 0;

    return right && GlobalDeleteAtom(global) == 0;
}

/*
 * The atom given as a whole register, its high half not cleared, is named
 * all the same (Q93DDE: VC2 pushes LOWORD(lParam) so).
 */
static int wide_right(void)
{
    typedef unsigned int(__stdcall * WideName)(unsigned long, char *, int);
    WideName wide = (WideName) GlobalGetAtomNameA;
    char name[32];
    unsigned short atom = GlobalAddAtomA("W95T_WIDE");
    unsigned int length = wide(0x5A5A0000UL | atom, name, sizeof(name));

    return atom >= 0xC000 && length == 9 && app_bytes_equal(name, "W95T_WIDE", 10) &&
           GlobalDeleteAtom(atom) == 0;
}

/* A buffer too short for the name gets as much as fits, terminated. */
static int short_buffer_right(void)
{
    char name[4] = {'x', 'x', 'x', 'x'};
    unsigned short atom = GlobalAddAtomA("W95T_SHORT");
    unsigned int length;

    CALL(length = GlobalGetAtomNameA(atom, name, sizeof(name)));

    return length == 3 && app_bytes_equal(name, "W95", 4) && GlobalDeleteAtom(atom) == 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (global_right()) {
        checks |= APP_ATOMS_GLOBAL;
    }
    if (integer_right()) {
        checks |= APP_ATOMS_INTEGER;
    }
    if (local_right()) {
        checks |= APP_ATOMS_LOCAL;
    }
    if (short_buffer_right()) {
        checks |= APP_ATOMS_SHORT_BUFFER;
    }
    if (wide_right()) {
        checks |= APP_ATOMS_WIDE;
    }
    if (stack_balanced) {
        checks |= APP_ATOMS_STACK_BALANCE;
    }

    /* One local atom left, for the reap to give back. */
    AddAtomA("W95T_LEFT");

    ExitProcess(APP_CHECKS_STATUS(checks));
}
