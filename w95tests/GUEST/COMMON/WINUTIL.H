/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

#ifndef W95T_WINUTIL_H
#define W95T_WINUTIL_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

/**
 * @file
 * @brief CRT-free window scaffolding shared by the U and G fixtures.
 *
 * A fixture fills a @ref WinutilTest and calls @ref winutil_run. WINUTIL owns
 * the class, one fixed 320x240 window, and the message loop. It calls the
 * fixture's @c paint between @c BeginPaint and @c EndPaint, and forwards other
 * messages to the fixture's optional @c on_message. With @c /auto on the
 * command line it also starts a short timer and closes the window by itself, so
 * the same binary is both a human-checked visual fixture and an automatic one.
 */

/** @brief Paint callback, invoked between BeginPaint and EndPaint. */
typedef void (*WinutilPaint)(HWND window, HDC dc, const RECT *client);

/**
 * @brief Optional message hook.
 *
 * Called before WINUTIL's own handling. Set @c *handled to 1 and return the
 * result to consume the message; leave it 0 to fall through.
 */
typedef LRESULT (*WinutilMessage)(HWND window, UINT message, WPARAM wparam, LPARAM lparam,
                                  int *handled);

/** @brief What a U or G fixture hands to @ref winutil_run. */
typedef struct WinutilTest
{
    const char *class_name;
    const char *title;
    WinutilPaint paint;
    WinutilMessage on_message;
} WinutilTest;

/** @brief True when @c /auto appears on the command line. */
int winutil_is_auto(void);

/**
 * @brief Register the class, show the window, and run the message loop.
 *
 * Returns the quit code (@c msg.wParam), or a negative value if the window
 * could not be created.
 */
int winutil_run(const WinutilTest *test);

#endif /* W95T_WINUTIL_H */
