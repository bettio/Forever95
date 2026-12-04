/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * INIT's shell on a disk whose kept registry names a wallpaper, all blue: the
 * desktop shows it where no window lies by the time the shell starts, and
 * the shell ends with 0 when it does, 1 otherwise (ADR-029, ADR-254).
 */

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);

#define BLUE 0x00FF0000UL

void mainCRTStartup(void)
{
    void *screen = GetDC(0);
    unsigned long seen = screen != 0 ? GetPixel(screen, 600, 450) : 0;

    ReleaseDC(0, screen);
    ExitProcess(seen == BLUE ? 0 : 1);
}
