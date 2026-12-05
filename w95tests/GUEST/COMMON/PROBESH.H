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

/*
 * probe_shot2's lists, ORed together. Each answers a question the pixels alone
 * do not: which window is which, and where the shell put what.
 *   shotz  every visible top-level window, front to back: its class, whose it
 *          is (e the shell, p the driven program, s this program, o another),
 *          rectangle and CRC; shotzs its style, extended style and owner;
 *   shotc  the children of the shell's windows and of boxes (Shell_TrayWnd,
 *          Progman, CabinetWClass, ExploreWClass, #32770, #32771): class, id,
 *          rectangle, visibility; shotcs their style and text;
 *   shotl  each list view's view, count and focus, and for its first items
 *          their rectangles, state and text (shotli, shotlt);
 *   shott  the taskbar's buttons: count, current, each one's rectangle and
 *          text (shotti);
 *   shotm  each open menu, the first opened first: its window and items, each
 *          item's rectangle, state and text (shotmi).
 * Another process's list view, tab control and menu are asked with their own
 * messages, the structures they fill living in probe_shared()'s memory.
 */
#define PROBE_SHOT_TOPS 0x01UL
#define PROBE_SHOT_KIDS 0x02UL
#define PROBE_SHOT_LISTS 0x04UL
#define PROBE_SHOT_TABS 0x08UL
#define PROBE_SHOT_MENUS 0x10UL
#define PROBE_SHOT_EVERY 0x1FUL
/*
 * With PROBE_SHOT_KIDS, each control's text asked with WM_GETTEXT, which is carried between
 * processes, instead of GetWindowTextA, which answers another process's control with the text
 * it was made with: an edit's typed text read so is always empty. Run 12 on; not in
 * PROBE_SHOT_EVERY, so the modes before it print what they printed.
 */
#define PROBE_SHOT_KIDTEXT 0x20UL

/**
 * @brief Capture the screen as shot @p name, as probe_shot() does, and write
 * the lists @p flags asks for. @p shell_pid is the shell's process, @p
 * program_pid the driven program's (0 for none).
 */
int probe_shot2(const char *name, DWORD shell_pid, DWORD program_pid, DWORD flags);

/**
 * @brief 4 KiB that every process sees at the same address: a view of a
 * mapping backed by the paging file, which Windows 95 places in the arena all
 * processes share. NULL when the mapping cannot be made.
 */
BYTE *probe_shared(void);

/**
 * @brief Append "|<key>=" and a text cut to 24 characters, with '|', ';' and
 * control characters made '_'.
 */
void probe_short_text(const char *key, const char *text);

/** @brief The menu shown at depth @p level (0: the first opened), or NULL. */
HMENU probe_menu_handle(DWORD level);

/**
 * @brief The screen rectangle of item @p index of the open menu at depth
 * @p level (0: the first opened). Answers 0 when there is none.
 */
int probe_menu_item_rect(DWORD level, DWORD index, RECT *rect);

/**
 * @brief The screen rectangle of item @p index of the first list view inside
 * the frontmost visible top-level window of class @p top_class. Answers 0
 * when there is none.
 */
int probe_list_item_rect(const char *top_class, DWORD index, RECT *rect);

/** @brief The screen rectangle of taskbar button @p index; 0 when none. */
int probe_task_rect(DWORD index, RECT *rect);

/*
 * Run 11's readouts of the common controls inside another process's windows,
 * written only when asked for, so that no older trace changes:
 *   shoth  a header's item count; shothi each item's width, format and text;
 *   shotb  a toolbar's button count; shotbi each button's command, bitmap,
 *          state, style and rectangle;
 *   shotsb a status bar's parts; shotsbi each part's right edge, text length,
 *          drawing type and text;
 *   shotv  a tree view's item count; shotvi each visible item, top first: its
 *          state, children, whether it is the caret, rectangle and text;
 *   shottp each shown tooltip's rectangle and text (WM_GETTEXT), then shottps
 *          how many were found.
 * A control that is not there, or does not answer, says so in its first line.
 */

/**
 * @brief The first child of class @p kid_class inside the frontmost visible
 * top-level window of class @p top_class, or NULL.
 */
HWND probe_kid_of(const char *top_class, const char *kid_class);

/** @brief Write the shoth and shothi lines for @p header (NULL: not found). */
void probe_header_lines(const char *name, HWND header);

/** @brief Write the shotb and shotbi lines for @p toolbar (NULL: not found). */
void probe_toolbar_lines(const char *name, HWND toolbar);

/** @brief Write the shotsb and shotsbi lines for @p status (NULL: not found). */
void probe_status_lines(const char *name, HWND status);

/** @brief Write the shotv and shotvi lines for @p tree (NULL: not found). */
void probe_tree_lines(const char *name, HWND tree);

/** @brief Write a shottp line for each shown tooltip, then shottps. */
void probe_tip_lines(const char *name);

#endif /* W95T_PROBESH_H */
