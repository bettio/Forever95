/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program's, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The keys a window hands to a DOS program as the keyboard sends them
 * (ADR-308): each press and each release a whole record, with its scan code,
 * and which of them the program holds down. CONSOLE.EXE's window has them for
 * a program that writes text, DOSVIEW.EXE's for one that draws.
 */

#ifndef _VIEWS_HELD_KEYS_H_
#define _VIEWS_HELD_KEYS_H_

#include "win32.h"

/* What takes a record; FALSE when nobody does. */
typedef BOOL (*held_keys_taker_t)(const INPUT_RECORD *record);

/** @brief A console record's dwControlKeyState now: the keys held, the lights, the key's side */
DWORD held_keys_state(BOOL extended);

/**
 * @brief The key message @p message, handed over. A release of a key the
 *        program was never given, or was told of already, is not its.
 */
void held_keys_give(const MSG *message, held_keys_taker_t taker);

/** @brief Every key the program holds down, let go: the window loses the keyboard */
void held_keys_release(held_keys_taker_t taker);

#endif /* _VIEWS_HELD_KEYS_H_ */
