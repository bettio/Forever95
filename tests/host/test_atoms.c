/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "atoms.h"

#define SMALL_CAPACITY 4U
#define SOME_PROCESS 7U

static AtomEntry entries[SMALL_CAPACITY];
static Atoms atoms;

/* Q42SYS gatom, gdel1..3, gfind1 and gfind3: counted, folded, first spelling kept. */
static void test_strings(void)
{
    char name[ATOM_NAME_SIZE];
    uint16_t first;

    atoms_init(&atoms, entries, SMALL_CAPACITY);

    first = atoms_add(&atoms, ATOMS_GLOBAL, "W95T_Q42");
    host_expect("a string atom is 0xC000 or above", first >= ATOM_STRING_BASE);
    host_expect("the same name is the same atom",
                atoms_add(&atoms, ATOMS_GLOBAL, "W95T_Q42") == first);
    host_expect("in any case", atoms_add(&atoms, ATOMS_GLOBAL, "w95t_q42") == first);
    host_expect("found without being counted",
                atoms_find(&atoms, ATOMS_GLOBAL, "W95t_q42") == first);
    host_expect("keeping its first spelling",
                atoms_name(&atoms, ATOMS_GLOBAL, first, name) && strcmp(name, "W95T_Q42") == 0);

    host_expect("one delete of three", atoms_delete(&atoms, ATOMS_GLOBAL, first) &&
                                           atoms_find(&atoms, ATOMS_GLOBAL, "W95T_Q42") == first);
    host_expect("the other two", atoms_delete(&atoms, ATOMS_GLOBAL, first) &&
                                     atoms_delete(&atoms, ATOMS_GLOBAL, first));
    host_expect("and it is gone", atoms_find(&atoms, ATOMS_GLOBAL, "W95T_Q42") == 0 &&
                                      !atoms_delete(&atoms, ATOMS_GLOBAL, first) &&
                                      !atoms_name(&atoms, ATOMS_GLOBAL, first, name));
}

/* Q42SYS gnum: "#n" is n from 1 to 0xBFFF, and its name is "#n" again. */
static void test_integers(void)
{
    char name[ATOM_NAME_SIZE];
    uint16_t atom = 1;

    atoms_init(&atoms, entries, SMALL_CAPACITY);

    host_expect("#123", atoms_add(&atoms, ATOMS_GLOBAL, "#123") == 123 &&
                            atoms_name(&atoms, ATOMS_GLOBAL, 123, name) &&
                            strcmp(name, "#123") == 0);
    host_expect("#0 is refused", atoms_integer("#0", &atom) && atom == 0);
    host_expect("#49152 too", atoms_integer("#49152", &atom) && atom == 0);
    host_expect("#49151 is not", atoms_integer("#49151", &atom) && atom == 0xBFFF);
    host_expect("a long run of digits is refused, not wrapped",
                atoms_integer("#4294967419", &atom) && atom == 0);
    host_expect("# with letters is a string", !atoms_integer("#12a", &atom) &&
                                                  !atoms_integer("#", &atom) &&
                                                  !atoms_integer("123", &atom));
    host_expect("deleting one takes nothing away",
                atoms_delete(&atoms, ATOMS_GLOBAL, 123) && atoms_live(&atoms, ATOMS_GLOBAL) == 0);
}

/* A process's local atoms are its own, and go with it. */
static void test_owners(void)
{
    char long_name[ATOM_NAME_SIZE + 1];
    uint16_t global;
    uint16_t local;

    atoms_init(&atoms, entries, SMALL_CAPACITY);

    global = atoms_add(&atoms, ATOMS_GLOBAL, "SHARED");
    local = atoms_add(&atoms, SOME_PROCESS, "SHARED");
    host_expect("a local atom is not the global one", local >= ATOM_STRING_BASE && local != global);
    host_expect("nor found by another owner", atoms_find(&atoms, SOME_PROCESS + 1, "SHARED") == 0 &&
                                                  !atoms_delete(&atoms, SOME_PROCESS + 1, local));

    atoms_add(&atoms, SOME_PROCESS, "SECOND");
    atoms_release_owner(&atoms, SOME_PROCESS);
    host_expect("a reaped process's atoms go",
                atoms_live(&atoms, SOME_PROCESS) == 0 &&
                    atoms_find(&atoms, ATOMS_GLOBAL, "SHARED") == global);

    memset(long_name, 'n', ATOM_NAME_SIZE);
    long_name[ATOM_NAME_SIZE] = '\0';
    host_expect("a name with no room for its terminator is refused",
                atoms_add(&atoms, ATOMS_GLOBAL, long_name) == 0);

    atoms_add(&atoms, ATOMS_GLOBAL, "B");
    atoms_add(&atoms, ATOMS_GLOBAL, "C");
    atoms_add(&atoms, ATOMS_GLOBAL, "D");
    host_expect("a full table refuses a new name", atoms_add(&atoms, ATOMS_GLOBAL, "E") == 0);
    host_expect("but counts one it has", atoms_add(&atoms, ATOMS_GLOBAL, "b") != 0);
}

void test_atoms(void)
{
    test_strings();
    test_integers();
    test_owners();
}
