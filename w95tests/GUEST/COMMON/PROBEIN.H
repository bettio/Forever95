/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

#ifndef W95T_PROBEIN_H
#define W95T_PROBEIN_H

#include "PROBE.H"

/**
 * @file
 * @brief Input for the probes written from Q34 on, with guards.
 *
 * The probes run one after another from TSTRUN's console, in one batch, on a
 * machine nobody watches. A key that reached the console (Alt+Enter turns it
 * full screen) or a click that reached Program Manager (Enter would start one
 * of its items) would spoil every probe after it. So:
 *   - a key goes out only while one of this process's windows is in front,
 *     otherwise an "fgmiss" line says it was dropped;
 *   - a click goes out only where one of this process's windows is under the
 *     point, otherwise an "inmiss" line says so (probe_in_click_any() is for
 *     the clicks meant to land elsewhere);
 *   - a helper thread lets go of a button held longer than asked, presses
 *     Escape when an armed watchdog expires, and at 50 s, ten before TSTRUN
 *     kills the probe, lets everything go and ends the process with exit
 *     code 4 after a "deadline" line.
 *
 * Coordinates are screen pixels on the 640x480 screen; keys are Windows
 * virtual keys, sent with the set-1 scan code a US keyboard would give, and
 * the navigation keys (arrows, Home, End, Page Up/Down, Insert, Delete) as the
 * extended keys of a 101-key keyboard.
 *
 * Only names this kernel already exports are used, so a probe linked with this
 * object still runs here.
 */

/** @brief The helper thread's deadline, below TSTRUN's 60 s. */
#define PROBE_IN_DEADLINE_MS 50000

/** @brief Start the helper thread; call once, after probe_begin(), with the same id. */
void probe_in_init(const char *id);

/**
 * @brief Raised round the probe's own bookkeeping calls; a probe's window
 * procedures trace nothing while it is above zero.
 *
 * The click guard asks WindowFromPoint, which sends WM_NCHITTEST to this
 * thread's windows, so it raises it too.
 */
extern volatile LONG probe_quiet;

/** @brief Move the pointer to a screen point. */
void probe_in_move(long x, long y);

/** @brief Move the pointer out of the way: the bottom-right corner. */
void probe_in_park(void);

/** @brief A left click where one of this process's windows is. */
int probe_in_click(long x, long y);

/** @brief A left click wherever the point is. */
void probe_in_click_any(long x, long y);

/** @brief A right click where one of this process's windows is. */
int probe_in_rclick(long x, long y);

/** @brief Two left clicks, as fast as the input queue takes them. */
int probe_in_dblclick(long x, long y);

/**
 * @brief Move there and hold the left button; the helper lets it go after
 * @p hold_ms if the probe has not.
 */
int probe_in_press(long x, long y, DWORD hold_ms);

/** @brief Let go of every held button, once. */
void probe_in_release(void);

/** @brief How many presses the helper had to let go of. */
DWORD probe_in_fired(void);

/** @brief Press and release a key. */
int probe_in_key(BYTE vk);

/** @brief Press a key and keep it down. */
int probe_in_key_down(BYTE vk);

/** @brief Release a key. */
int probe_in_key_up(BYTE vk);

/** @brief A key with a modifier (VK_SHIFT, VK_CONTROL or VK_MENU) held round it. */
int probe_in_chord(BYTE modifier, BYTE vk);

/** @brief Type letters, digits and spaces, as their keys. */
int probe_in_type(const char *text);

/** @brief Arm the watchdog: Escape and every key and button let go after @p ms. */
void probe_in_watch(DWORD ms);

/** @brief Disarm the watchdog. */
void probe_in_watch_off(void);

/** @brief How many times the watchdog fired. */
DWORD probe_in_watch_fired(void);

/** @brief True when one of this process's windows is in front. */
int probe_in_front(void);

#endif /* W95T_PROBEIN_H */
