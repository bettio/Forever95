/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _MODEL_H_
#define _MODEL_H_

#include <stdbool.h>
#include <stdint.h>

/*
 * What a disk is to hold, as a test knows it: files and folders, each with the
 * one it lies in, and of a file its bytes. It is written apart from the code
 * that is tested, and keeps no path: where something is, is who it lies in. The
 * ways to write a name are made here too, out of what is meant, so that what is
 * meant is known without reading the name.
 */

#define MODEL_ENTRIES 120
#define MODEL_NAME 48
#define MODEL_PATH 400

/* Not an entry's number: the root, and nothing. */
#define MODEL_ROOT (-1)
#define MODEL_NONE (-2)

typedef struct
{
    bool there;
    bool folder;
    bool read_only;
    int in;
    char name[MODEL_NAME];
    /* Its short name as the disk gave it; empty when its name is that. */
    char alias[16];
    /* A file's bytes: how many, and what they are made of; or whatever the disk had there. */
    uint32_t size;
    uint32_t made_of;
    bool any_bytes;
} ModelEntry;

typedef struct
{
    ModelEntry entries[MODEL_ENTRIES];
    int count;
} Model;

/** @brief A file's byte */
uint8_t model_byte(const ModelEntry *entry, uint32_t at);

/**
 * @brief The entry in a folder with this name or this short name, whatever its
 *        letters' case, or MODEL_NONE
 */
int model_in(const Model *model, int folder, const char *name);

/** @brief Whether an entry lies in a folder, or in one that does; itself does too */
bool model_lies_in(const Model *model, int entry, int folder);

/** @brief How many lie in a folder itself */
int model_children(const Model *model, int folder);

/** @brief Any entry by chance, a file or a folder or either; MODEL_NONE without one */
int model_any(const Model *model, bool files, bool folders);

/** @brief A new one; MODEL_NONE when there are enough */
int model_add(Model *model, int folder, const char *name, bool is_folder);

/** @brief An entry and all that lies in it are no more */
void model_take(Model *model, int entry);

/** @brief "\Folder\File.txt", each by its own name */
void model_path(const Model *model, int entry, char out[MODEL_PATH]);

/** @brief A name that nothing in the folder has, neither as its name nor as its short one */
void model_new_name(const Model *model, int folder, bool is_folder, char out[MODEL_NAME]);

/**
 * @brief Files and folders by chance, on the disk and in the model alike
 *
 * @return false when the disk would not take one
 */
bool model_grow(Model *model, int files, int folders);

/** @brief An entry's short name asked of the disk, after it got its name */
void model_learn(Model *model, int entry);

/**
 * @brief The one difference between the model and the disk that is found first,
 *        said on a line; false when there is none
 *
 * Every entry is where the model has it, by its very letters, each file with its
 * bytes, and there is nothing else.
 */
bool model_differs(const Model *model);

/* Ways to write one name. */
typedef enum
{
    /* The server's: a full path from "\" on, without "." and "..". */
    ModelSpellServed,
    /* A program's: with a drive or without, from where it is, through "." and "..", '/' too. */
    ModelSpellProgram
} model_spell_t;

/**
 * @brief One of the many ways to write an entry's name, that all mean it
 *
 * @param entry The entry, or MODEL_ROOT
 * @param here The folder the program is in, for ModelSpellProgram
 */
void model_spell(const Model *model, int entry, model_spell_t how, int here, char out[MODEL_PATH]);

/**
 * @brief What a full path means, read by the model itself: for names made of
 *        letters by chance
 *
 * @return The entry, MODEL_ROOT, or MODEL_NONE for what is not there
 */
int model_read(const Model *model, const char *full);

#endif /* _MODEL_H_ */
