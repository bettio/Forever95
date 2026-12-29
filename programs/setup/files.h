/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The file work Setup's parts share: folders made on the way to a file,
 * whole files read and written, and a file of the machine's own put aside in
 * C:\F95OLD before Setup's takes its place, by the rules the DOS stage keeps
 * (dos/setup_paths.h).
 */

#ifndef _FILES_H_
#define _FILES_H_

#include "win32.h"

#define SETUP_PATH_SIZE 260
#define INVALID_FILE_SIZE 0xFFFFFFFFUL

BOOL setup_file_exists(const char *path);

/**
 * @brief The folders @p path goes through, made where they are not there yet
 */
BOOL setup_file_make_folders(const char *path);

/**
 * @brief A whole file's bytes, a zero after them, to give back with
 *        setup_file_release; NULL when it cannot be read
 */
BYTE *setup_file_read(const char *path, DWORD *length);

void setup_file_release(BYTE *bytes);

/**
 * @brief Write a whole file, over one that is there
 */
BOOL setup_file_write(const char *path, const void *bytes, DWORD length);

/**
 * @brief Write behind what a file has, all of which stays
 */
BOOL setup_file_append(const char *path, const void *bytes, DWORD length);

/**
 * @brief Move the file at @p path, if there is one, to its place in C:\F95OLD,
 *        unless an earlier Setup kept one there
 */
BOOL setup_file_put_aside(const char *path);

#endif
