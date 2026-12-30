/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a program that means to print finds where there is no printer: a DC
 * of the display made by name, none of a printer's, the calls of a document
 * on a DC that is no printer's; and the fonts of one face walked, each shown
 * as 16-bit structures.
 */
#include "kit.h"

const char w16_name[] = "W16NOPRN";

static int shown;

HDC FAR PASCAL ResetPrinter(HDC hdc, const void FAR *settings);
#pragma aux ResetPrinter "RESETDC"

int FAR PASCAL __export W16NoPrnFont(const LOGFONT FAR *font, const TEXTMETRIC FAR *metrics,
                                     int type, LPARAM data)
{
    shown++;
    w16_line("font");
    w16_dec("height", font->lfHeight);
    w16_dec("weight", font->lfWeight);
    w16_hex("charset", font->lfCharSet, 2);
    w16_hex("pitch", font->lfPitchAndFamily, 2);
    w16_text("face", font->lfFaceName);
    w16_dec("type", type);
    w16_hex("data", (DWORD) data, 8);
    w16_flush();
    w16_line("metrics");
    w16_dec("height", metrics->tmHeight);
    w16_dec("ascent", metrics->tmAscent);
    w16_dec("width", metrics->tmAveCharWidth);
    w16_dec("most", metrics->tmMaxCharWidth);
    w16_hex("first", metrics->tmFirstChar, 2);
    w16_hex("last", metrics->tmLastChar, 2);
    w16_dec("aspect", metrics->tmDigitizedAspectX);
    w16_flush();

    return shown == (int) LOWORD(data) ? 0 : 100 + shown;
}

BOOL FAR PASCAL __export W16NoPrnAbort(HDC hdc, int code)
{
    (void) hdc;
    (void) code;

    return TRUE;
}

static void document(const char *tag, HDC hdc)
{
    DOCINFO info;

    info.cbSize = sizeof(info);
    info.lpszDocName = "A document";
    info.lpszOutput = NULL;
    w16_line(tag);
    w16_dec("abort", SetAbortProc(hdc, (ABORTPROC) W16NoPrnAbort));
    w16_dec("start", StartDoc(hdc, &info));
    if (hdc != NULL) {
        w16_dec("page", StartPage(hdc));
    }
    w16_dec("page_end", EndPage(hdc));
    w16_dec("end", EndDoc(hdc));
    w16_dec("given_up", AbortDoc(hdc));
    w16_flush();
}

int w16_main(void)
{
    HDC display = CreateDC("DISPLAY", NULL, NULL, NULL);
    HDC printer = CreateDC("NODRIVER", "No printer", "LPT1:", NULL);
    HDC screen = GetDC(NULL);
    HDC memory = CreateCompatibleDC(screen);
    int escape = NEWFRAME;
    int answer;

    w16_line("dc");
    w16_dec("display", display != NULL);
    w16_dec("width", GetDeviceCaps(display, HORZRES) == GetSystemMetrics(SM_CXSCREEN));
    w16_dec("printer", printer != NULL);
    w16_flush();

    w16_line("escape");
    w16_dec("frame", Escape(display, QUERYESCSUPPORT, sizeof(int), (LPCSTR) (int FAR *) &escape,
                            NULL));
    w16_dec("reset", ResetPrinter(display, NULL) != NULL);
    w16_flush();
    document("display", display);
    document("memory", memory);
    document("none", NULL);

    w16_line("mapper");
    w16_hex("first", SetMapperFlags(screen, 1L), 8);
    w16_hex("second", SetMapperFlags(screen, 0L), 8);
    w16_flush();

    answer = EnumFonts(screen, "MS Sans Serif", (FONTENUMPROC) W16NoPrnFont,
                       (LPSTR) 0x00010003L);
    w16_line("stopped");
    w16_dec("answer", answer);
    w16_dec("shown", shown);
    w16_flush();
    shown = 0;
    answer = EnumFonts(screen, "System", (FONTENUMPROC) W16NoPrnFont, (LPSTR) 0x00020009L);
    w16_line("whole");
    w16_dec("answer", answer);
    w16_dec("shown", shown);
    w16_flush();
    shown = 0;
    answer = EnumFonts(screen, "No Such Face", (FONTENUMPROC) W16NoPrnFont, NULL);
    w16_line("unknown");
    w16_dec("answer", answer);
    w16_dec("shown", shown);
    w16_flush();

    w16_line("end");
    w16_dec("deleted", DeleteDC(display));
    DeleteDC(memory);
    w16_flush();
    ReleaseDC(NULL, screen);

    return 0;
}
