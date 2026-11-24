/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 */

/*
 * DrawAnimatedRects, which REGEDIT and Explorer show a window opening or
 * closing with. Q80SHL measured its answers and how long it takes (dar,
 * 80:492-496); its pixels were not seen.
 */

#include "user32.h"

#include "gui_gateway.h"
#include "thread.h"
#include "user32_internal.h"
#include "user_access.h"

#define IDANI_CAPTION 3

/*
 * IDANI_CAPTION's frames: a drag outline moved from one rectangle to the
 * other in eleven frames three ticks apart, 330 ms, where Windows 95's took
 * between 250 and 749 (80:495; PROVISIONAL: what it draws, a caption bar
 * moving, and its steps).
 */
#define ANIMATION_STEPS 10
#define ANIMATION_STEP_TICKS 3U

static LONG between(LONG from, LONG to, LONG step)
{
    return from + (to - from) * step / ANIMATION_STEPS;
}

static RECT frame(const RECT *from, const RECT *to, LONG step)
{
    return (RECT) {between(from->left, to->left, step), between(from->top, to->top, step),
                   between(from->right, to->right, step), between(from->bottom, to->bottom, step)};
}

static void outline_at(const RECT *from, const RECT *to, LONG step)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDraw);
    if (step > ANIMATION_STEPS) {
        user32_hide_outline();
    } else {
        user32_show_outline(frame(from, to, step));
    }
    gui_gateway_leave(&call);
}

/*
 * The zoom between a window and its button on a taskbar, at minimize and at
 * restore: IDANI_CAPTION's frames from inside the operation, which must be
 * one that may wait (PROVISIONAL: Windows 95's own frames are run 11's).
 */
void user32_zoom(const GuiCall *call, const RECT *from, const RECT *to)
{
    for (LONG step = 0; step <= ANIMATION_STEPS; step++) {
        user32_show_outline(frame(from, to, step));
        gui_gateway_sleep(call, ANIMATION_STEP_TICKS);
    }
    user32_hide_outline();
}

/*
 * 0, IDANI_OPEN and IDANI_CLOSE answer TRUE at once and draw nothing;
 * IDANI_CAPTION animates, then answers TRUE; anything else answers FALSE.
 * None of them touches the last error (80:492-496). The rectangles are the
 * screen's, and hwnd clips nothing (PROVISIONAL); ones that cannot be read
 * answer FALSE (PROVISIONAL).
 */
BOOL WINAPI u32_DrawAnimatedRects(DWORD hwnd, LONG idAni, const RECT *lprcFrom, const RECT *lprcTo)
{
    RECT from;
    RECT to;

    (void) hwnd;

    if (idAni < 0 || idAni > IDANI_CAPTION) {
        return FALSE;
    }
    if (idAni != IDANI_CAPTION) {
        return TRUE;
    }
    if (!process_copy_in(&from, lprcFrom, sizeof(from)) ||
        !process_copy_in(&to, lprcTo, sizeof(to))) {
        return FALSE;
    }

    for (LONG step = 0; step <= ANIMATION_STEPS; step++) {
        outline_at(&from, &to, step);
        thread_sleep(ANIMATION_STEP_TICKS);
    }
    outline_at(&from, &to, ANIMATION_STEPS + 1);

    return TRUE;
}
