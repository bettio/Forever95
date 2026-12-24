/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _NETTEXT_H_
#define _NETTEXT_H_

/*
 * What our network programs write: their own words, and lines that come from
 * somebody else, a page's or a caller's. Those begin with a bar, so that nobody
 * takes them for ours, and have no character in them that does something.
 */

#include "win32.h"

/** @brief Our words, each line as its end comes */
void say(const char *text);
void say_number(DWORD number);

/** @brief An IPv4 address, in the network's order of bytes */
void say_address(DWORD address);

/** @brief What a Winsock error comes to, with the end of the line */
void say_error(int error);

/* Somebody else's text as it comes, whose lines need not end where a piece of it does. */
typedef struct Shown
{
    DWORD lines;
    DWORD width;
} Shown;

/** @brief Show what comes next of it, as long as there are fewer lines than @p lines_max */
void show(Shown *shown, const char *text, DWORD length, DWORD lines_max);

/** @brief End the line it is in the middle of */
void show_end(Shown *shown);

/** @brief The command line behind the program's own name */
const char *arguments_of(const char *command_line);

/**
 * @brief The digits at *text, which moves past them
 *
 * @return FALSE for none, or a number above @p most
 */
BOOL read_number(const char **text, DWORD most, DWORD *number);

#endif /* _NETTEXT_H_ */
