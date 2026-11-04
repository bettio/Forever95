/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

#ifndef W95T_PROBESH_H
#define W95T_PROBESH_H

#include "PROBE.H"

/**
 * @file
 * @brief Screenshots for the pixel comparisons: the whole screen written as a
 * 24-bit BMP, and a CRC of every window that matters in it.
 *
 * probe_shot() copies the screen into a 24-bit DIB section, writes it to
 * C:\W95T\SHOTS\<name>.BMP (RUNAUTO.BAT makes the directory) and traces
 *   <id>|shot|f=<name>|file=<1 if written>|crc=0x<the whole screen>
 *   <id>|shotw|f=<name>|c=<class>|r=<l,t,r,b>|crc=0x<the window's pixels>
 * one shotw line per visible top-level window of the given process, front to
 * back. A window's CRC runs over its rectangle clipped to the screen, rows top
 * to bottom, each pixel as B,G,R, the way the BMP holds it.
 *
 * Those pictures hold Windows 95's own fonts, icons and cursors, so they stay
 * in the guest and in local/shots, never in REF; the traces hold only CRCs.
 * On this project's kernel the file cannot be written, but the lines are, so
 * the same program says there whether each window is pixel for pixel the same.
 *
 * Only names this kernel already exports are used.
 */

/** @brief At most this many windows are listed per shot. */
#define PROBE_SHOT_WINDOWS 16

/**
 * @brief Capture the screen as shot @p name (at most 8 characters) and list the
 * visible top-level windows of process @p pid (0: this process).
 *
 * Answers 1 when the BMP was written.
 */
int probe_shot(const char *name, DWORD pid);

#endif /* W95T_PROBESH_H */
