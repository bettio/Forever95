/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The shell of a session whose WIN.INI keeps a desktop pattern, its first row
 * set and the rest clear (ADR-406): init set it again before it started this,
 * so the screen's top row is black and the next the desktop's colour. It
 * answers 0 when it is so, 1 when it is not.
 */

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) unsigned long __stdcall GetSysColor(int nIndex);

#define COLOR_BACKGROUND 1
#define BLACK 0x00000000UL

void mainCRTStartup(void)
{
    void *screen = GetDC(0);
    unsigned long top = screen != 0 ? GetPixel(screen, 0, 0) : 1;
    unsigned long next = screen != 0 ? GetPixel(screen, 0, 1) : 1;

    ReleaseDC(0, screen);
    ExitProcess(top == BLACK && next == GetSysColor(COLOR_BACKGROUND) ? 0 : 1);
}
