/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _ATOMS_H_
#define _ATOMS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "phys.h"

/*
 * KERNEL32's atoms: the global table every process shares, and each
 * process's own local one, in one pool whose entries say whose they are.
 * Windows 95's answers (Q42SYS atoms): a string atom is 0xC000 or above, a
 * name is matched without regard to case and keeps its first spelling, each
 * add of a name counts once more and each delete once less, and "#n" is the
 * integer atom n for n from 1 to 0xBFFF.
 */

/* Global and local string atoms together, across every process. */
#define ATOMS_CAPACITY 256U

/* The longest atom name and its terminator. */
#define ATOM_NAME_SIZE 256U

/* The first string atom; integer atoms are below it. */
#define ATOM_STRING_BASE 0xC000U

/* Whose an entry is: the machine's global table, or a process's local one by its PID. */
#define ATOMS_GLOBAL 0U

typedef struct
{
    uint32_t owner;
    uint32_t references;
    char name[ATOM_NAME_SIZE];
} AtomEntry;

typedef struct
{
    AtomEntry *entries;
    uint32_t capacity;
} Atoms;

/**
 * @brief Make an empty table over entries the caller provides
 */
void atoms_init(Atoms *atoms, AtomEntry *entries, uint32_t capacity);

/**
 * @brief Make the machine's table in frames taken at boot
 *
 * @return false when the frames could not be had
 */
bool atoms_boot(PhysAllocator *allocator);

/**
 * @brief The machine's table
 */
Atoms *atoms_machine(void);

/**
 * @brief The integer atom a name spells as "#n", if it spells one
 *
 * @param[out] atom_out Receives n, or 0 when n is 0 or not below ATOM_STRING_BASE
 * @return false when the name is not "#" and decimal digits alone
 */
bool atoms_integer(const char *name, uint16_t *atom_out);

/**
 * @brief Add a name to an owner's table, or count it once more
 *
 * @return The atom, or 0 for an integer name out of range or a full table
 */
uint16_t atoms_add(Atoms *atoms, uint32_t owner, const char *name);

/**
 * @brief The atom a name has in an owner's table, without counting it
 *
 * @return The atom, or 0 when the name has none
 */
uint16_t atoms_find(const Atoms *atoms, uint32_t owner, const char *name);

/**
 * @brief Count an atom once less, freeing it at none; integer atoms stay
 *
 * @return false when the owner has no such string atom
 */
bool atoms_delete(Atoms *atoms, uint32_t owner, uint16_t atom);

/**
 * @brief The name an atom stands for
 *
 * An integer atom's is "#" and its number.
 *
 * @param[out] name_out Receives it, ATOM_NAME_SIZE bytes at most, terminated
 * @return false when the owner has no such atom
 */
bool atoms_name(const Atoms *atoms, uint32_t owner, uint16_t atom, char name_out[ATOM_NAME_SIZE]);

/**
 * @brief Free every atom an owner has, as a process's reap does for its local table
 */
void atoms_release_owner(Atoms *atoms, uint32_t owner);

/**
 * @brief How many string atoms an owner has
 */
uint32_t atoms_live(const Atoms *atoms, uint32_t owner);

/**
 * @brief How many string atoms every process's local table holds together
 */
uint32_t atoms_local_live(const Atoms *atoms);

#ifdef __cplusplus
}
#endif

#endif /* _ATOMS_H_ */
