/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

#ifndef W95T_PROBEPX_H
#define W95T_PROBEPX_H

#include "PROBE.H"

/**
 * @file
 * @brief Pixel strips on any screen depth, ink boxes, a CRC and the
 * environment line, for the probes written from Q34 on.
 *
 * Q20 to Q33 each carried a copy of a writer that knew the 16 VGA colours and
 * printed '?' for anything else. On a true-colour screen most colours are new,
 * so this writer keeps those 16 letters and '.' (CLR_INVALID) and gives every
 * other colour a letter of its own, per strip, in the order it is first seen.
 * A "pxk" line defines each new letter just before the first "px" row that
 * uses it, so a strip reads on its own:
 *   <id>|pxk|f=<strip>|A=C0C0C0|B=808080
 *   <id>|px|f=<strip>|y=<row>|x=<first column>|r0=...|r1=...|r2=...
 * Rows are cut into 72-pixel chunks of three 24-character values, as before.
 * Past 46 new colours a pixel is '?' and the chunk's first such colour is
 * printed on a "pxq" line.
 *
 * Only names this kernel already exports are used, so a probe linked with this
 * object still runs here.
 */

/** @brief Pixels of @p dc's rectangle, read with GetPixel. */
void probe_px_dc(const char *name, HDC dc, long left, long top, long width, long height);

/** @brief Pixels of a screen rectangle. */
void probe_px_screen(const char *name, long left, long top, long width, long height);

/** @brief Every pixel of a window, frame included; nothing if it is gone. */
void probe_px_window(const char *name, HWND window);

/** @brief Pixels of a rectangle of @p window's client, in client coordinates. */
void probe_px_client(const char *name, HWND window, long left, long top, long width,
                     long height);

/**
 * @brief Where @p dc's rectangle differs from @p background: the box of those
 * pixels, how many there are and a CRC of their positions.
 *
 * Writes "<id>|ink|f=<name>|box=l,t,r,b|n=<count>|crc=0x...". It places text
 * without copying the font's glyphs into the trace.
 */
void probe_px_ink(const char *name, HDC dc, const RECT *rect, COLORREF background);

/** @brief The CRC-32 of zlib and PNG, continued from @p crc (0 to start). */
DWORD probe_crc32(DWORD crc, const void *data, DWORD size);

/**
 * @brief The environment the probe runs in, on two lines.
 *
 * "env": the screen's depth, planes, colours, raster caps, size, dpi and work
 * area. "env2": whether a taskbar or a Program Manager window exists (and
 * whether that is an icon), whose window is in front, the lock keys, the
 * double-click and blink times and a CRC of the 25 system colours. A probe
 * writes it first and last, so drift between probes shows.
 */
void probe_env(const char *when);

#endif /* W95T_PROBEPX_H */
