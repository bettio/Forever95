/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * EnumFontFamilies: a family of one font as it is shown, its names and sizes;
 * a family that is none; and how a callback ends it.
 */
#include "kit.h"

const char w16_name[] = "W16FAMIL";

typedef struct
{
    LOGFONT font;
    char full[64];
    char style[32];
} Shown;

typedef struct
{
    TEXTMETRIC metrics;
    DWORD flags;
    UINT sizes[3];
} Metrics;

static int calls;
static int most;

int FAR PASCAL __export W16Family(const LOGFONT FAR *font, const TEXTMETRIC FAR *metrics, int type,
                                  LPARAM lp)
{
    const Shown FAR *shown = (const Shown FAR *) font;
    const Metrics FAR *more = (const Metrics FAR *) metrics;

    calls++;
    if (most == 0) {
        w16_text("face", font->lfFaceName);
        w16_text("full", shown->full);
        w16_text("style", shown->style);
        w16_dec("type", type);
        w16_dec("height", font->lfHeight);
        w16_dec("tall", metrics->tmHeight);
        w16_dec("bold", metrics->tmWeight);
        w16_hex("flags", more->flags, 8);
        w16_hex("given", lp, 8);
    }

    return calls == most ? 0 : 5;
}

int w16_main(void)
{
    HDC dc = GetDC(NULL);
    int answer;

    w16_line("family");
    answer = EnumFontFamilies(dc, "System", (FONTENUMPROC) W16Family, (LPSTR) 0x12345678L);
    w16_dec("answer", answer);
    w16_dec("calls", calls);
    w16_flush();
    calls = 0;
    w16_line("none");
    w16_dec("answer", EnumFontFamilies(dc, "NoSuchFamily", (FONTENUMPROC) W16Family, NULL));
    w16_dec("calls", calls);
    w16_flush();
    calls = 0;
    most = 2;
    w16_line("ended");
    w16_dec("answer", EnumFontFamilies(dc, NULL, (FONTENUMPROC) W16Family, NULL));
    w16_dec("calls", calls);
    w16_flush();
    ReleaseDC(NULL, dc);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
