/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime, so it may not call memcpy, memset or
 * anything that makes the compiler emit a helper.
 */

#ifndef W95T_PROBE_H
#define W95T_PROBE_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

/**
 * @file
 * @brief The CRT-free trace writer for the Q probes.
 *
 * A probe records what Windows 95 does rather than checking it, so unlike
 * RAWTEST it writes many lines, each through its own @c WriteFile, all of the
 * form
 *   <id>|<tag>|<fields>
 * and ends with the usual
 *   W95T|<id>|PASS
 * or a FAIL line if one of its few sanity checks did not hold.
 *
 * Message traces are grouped into phases. Every traced message carries its
 * index within the phase, and closing a phase writes the phase's message order
 * as compact "order" lines, so a line matcher that ignores order still pins the
 * sequence. Pointers are never printed: a window is null, one of the names the
 * probe gave it, or "other", and a pointer argument is "set" or "null".
 * Mouse messages depend on where the pointer happens to be, so they are left
 * out of traces and only counted, unless a probe that places the pointer
 * itself asks for them with probe_trace_mouse().
 *
 * No line exceeds 120 characters and none contains ';'.
 */

/** @brief Private messages; the VC++ 2.0 headers predate WM_APP. */
#define PROBE_STEP (WM_USER + 0x100)
#define PROBE_MARK (WM_USER + 0x101)
#define PROBE_READY (WM_USER + 0x102)

/** @brief Start the probe with the given stable id. */
void probe_begin(const char *id);

/** @brief Start a line "<id>|<tag>". */
void probe_start(const char *tag);

/** @brief Append "|<key>=<value>". */
void probe_str(const char *key, const char *value);

/** @brief Append "|<key>=<decimal>". */
void probe_u32(const char *key, DWORD value);

/** @brief Append "|<key>=<signed decimal>". */
void probe_s32(const char *key, long value);

/** @brief Append "|<key>=0x<8 hex digits>". */
void probe_hex(const char *key, DWORD value);

/** @brief Append "|<key>=<left>,<top>,<right>,<bottom>". */
void probe_rect(const char *key, const RECT *rect);

/** @brief Append "|<key>=<x>,<y>". */
void probe_point(const char *key, long x, long y);

/** @brief Append "|<key>=" and a window's name, "null" or "other". */
void probe_window(const char *key, HWND window);

/** @brief Append "|<key>=set" or "|<key>=null". */
void probe_set(const char *key, const void *pointer);

/** @brief End the current line and write it. */
void probe_end(void);

/** @brief Give a window a name for every later line; up to 8 names. */
void probe_name_window(HWND window, const char *name);

/**
 * @brief Forget every window name after the first @p keep, so that a probe
 * going through more than eight windows can name each phase's own.
 *
 * Added for the probes from Q48 on. No older probe calls it, so what they
 * print is unchanged.
 */
void probe_forget_windows(DWORD keep);

/**
 * @brief SetErrorMode(SEM_NOGPFAULTERRORBOX), taken by name: a fault then ends
 * the probe at once instead of waiting in a dialog for TSTRUN's timeout, and a
 * system without SetErrorMode still runs the probe.
 */
void probe_no_fault_box(void);

/** @brief Close the current phase (writing its order) and open a new one. */
void probe_phase(const char *name);

/**
 * @brief Trace one message.
 *
 * @p kind is 'S' for a message the probe's WndProc received as a send, 'D' for
 * one it received from its own DispatchMessageA, 'G' for one GetMessageA
 * returned and 'P' for one PeekMessageA removed. Known messages have their
 * arguments decoded; the rest are printed in hex.
 */
void probe_trace(char kind, HWND window, UINT message, WPARAM wparam, LPARAM lparam);

/**
 * @brief Trace mouse messages too, from now on, instead of only counting them.
 *
 * Only a probe that puts the pointer where it wants it with mouse_event can
 * expect the same mouse messages on every run.
 */
void probe_trace_mouse(int enabled);

/** @brief Trace a WndProc's return value for the message just handled. */
void probe_result(UINT message, LRESULT result);

/** @brief The message's name without "WM_", or NULL if the probe has none. */
const char *probe_message_name(UINT message);

/** @brief Record a sanity check; the first failing one decides the verdict. */
void probe_check(int condition, const char *label);

/** @brief Fill @p size bytes at @p memory with zeros, without memset. */
void probe_zero(void *memory, DWORD size);

/** @brief True when @p word appears on the command line. */
int probe_has_argument(const char *word);

/**
 * @brief Parse the hexadecimal number after @p word on the command line.
 *
 * Returns 0 if the word is absent or not followed by a number.
 */
DWORD probe_argument_hex(const char *word);

/**
 * @brief Start this program again with @p arguments, sharing its standard
 * handles, and fill @p process.
 *
 * It lives in its own object (PROBESP), so that a probe which never spawns
 * never imports CreateProcessA.
 */
BOOL probe_spawn_self(const char *arguments, PROCESS_INFORMATION *process);

/** @brief Append the 8 hex digits of @p value to @p text at @p length. */
DWORD probe_format_hex(char *text, DWORD length, DWORD value);

/** @brief Close the phase, write the mouse count and end the process quietly. */
void probe_exit(UINT status);

/** @brief Close the phase, write the verdict line and end the process. */
void probe_finish(void);

#endif /* W95T_PROBE_H */
