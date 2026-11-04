/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

#ifndef W95T_PROBEMS_H
#define W95T_PROBEMS_H

#include "PROBEIN.H"

/**
 * @file
 * @brief Message tracing for the probes written from Q34 on.
 *
 * PROBE.C traces a message's lParam as a number unless it decodes the
 * message, so a structure's address would land in the trace. probe_trace_x()
 * prints such an lParam as 1 or 0 and writes the structure's fields on a line
 * of its own after the message:
 *   mi   WM_MEASUREITEM   (and again from probe_result_x(), as filled in)
 *   di   WM_DRAWITEM
 *   de   WM_DELETEITEM
 *   ci   WM_COMPAREITEM
 *   nm   WM_NOTIFY        (the NMHDR; a probe adds the rest)
 *   mdi  WM_MDICREATE      (its place and size on an "mdi2" line)
 *   sty  WM_STYLECHANGING, WM_STYLECHANGED
 *   nf   WM_NOTIFYFORMAT   (the asking window, whose handle is wParam; the
 *                          message's own line then shows wParam as 0)
 * A probe names any other pointer argument itself, with probe_trace_ptr().
 *
 * The kinds S and D follow the rule every probe used: D for what the probe's
 * own message loop dispatched (probe_ms_dispatch()) and the procedure took at
 * depth 1, S for the rest. A procedure calls probe_ms_enter() first and
 * probe_ms_leave() last, so that subclassed controls and the probe's own
 * windows share one depth.
 *
 * Only names this kernel already exports are used, so a probe linked with this
 * object still runs here.
 */

/** @brief Up to this many subclassed windows. */
#define PROBE_MS_SUBCLASSES 16

/** @brief Count a procedure's entry; answers 'D' or 'S' for the message. */
char probe_ms_enter(void);

/** @brief Count a procedure's return. */
void probe_ms_leave(void);

/** @brief DispatchMessageA, marked so the procedure traces the message as D. */
LRESULT probe_ms_dispatch(const MSG *message);

/** @brief SendMessageA with probe_quiet raised: the probe's own question. */
LRESULT probe_ask(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

/** @brief Trace a message, a known structure in lParam on a line of its own. */
void probe_trace_x(char kind, HWND window, UINT message, WPARAM wparam, LPARAM lparam);

/** @brief Trace a message whose lParam the probe knows to be a pointer. */
void probe_trace_ptr(char kind, HWND window, UINT message, WPARAM wparam, LPARAM lparam);

/** @brief Trace a result, and a WM_MEASUREITEM's structure as it was filled in. */
void probe_result_x(UINT message, LRESULT result, LPARAM lparam);

/**
 * @brief Name a window and replace its procedure with one that traces every
 * message it is sent or dispatched (WM_TIMER and WM_SYSTIMER aside) while
 * probe_quiet is zero, then calls the old one.
 *
 * Answers 0 when the table is full or the window is already in it.
 */
int probe_subclass(HWND window, const char *name);

/**
 * @brief Give a subclassed window its own procedure back and drop it from the
 * table; call it before destroying the window.
 *
 * Windows 95 hands a new window the handle of one destroyed before it, and the
 * table would otherwise still hold the old window under that handle, so the
 * new one could not be subclassed. Answers 0 when the window is not in it.
 */
int probe_unsubclass(HWND window);

/** @brief The procedure probe_subclass() replaced, or NULL. */
WNDPROC probe_subclass_original(HWND window);

#endif /* W95T_PROBEMS_H */
