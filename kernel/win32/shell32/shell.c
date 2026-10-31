/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 */

#include "shell32.h"

#include "gui_gateway.h"
#include "user32_internal.h"

#define SE_ERR_FNF 2U
#define WS_EX_ACCEPTFILES 0x00000010U

/*
 * Nothing can be started: there is no file system to find a program or a
 * document in, and no CreateProcessA (ADR-110, PROVISIONAL). The answer is
 * SE_ERR_FNF, a file not found, which a program reports its own way.
 */
DWORD WINAPI sh32_ShellExecuteA(DWORD hwnd, const char *lpOperation, const char *lpFile,
                                const char *lpParameters, const char *lpDirectory, LONG nShowCmd)
{
    (void) hwnd;
    (void) lpOperation;
    (void) lpFile;
    (void) lpParameters;
    (void) lpDirectory;
    (void) nShowCmd;

    return SE_ERR_FNF;
}

/*
 * The window says it takes dropped files, as Windows marks it, though nothing
 * can be dragged onto it yet. Only the caller's own windows are marked.
 */
void WINAPI sh32_DragAcceptFiles(DWORD hWnd, BOOL fAccept)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpWindowLong);

    GuiWindow *window = user32_window(hWnd);

    if (window != NULL && window->owner_pid == call.context.pid) {
        if (fAccept) {
            window->ex_style |= WS_EX_ACCEPTFILES;
        } else {
            window->ex_style &= ~WS_EX_ACCEPTFILES;
        }
    }

    gui_gateway_leave(&call);
}

/* Nothing was ever dropped, so no drop handle names any files. */
UINT WINAPI sh32_DragQueryFileA(DWORD hDrop, UINT iFile, char *lpszFile, UINT cch)
{
    (void) hDrop;
    (void) iFile;
    (void) lpszFile;
    (void) cch;

    return 0;
}

void WINAPI sh32_DragFinish(DWORD hDrop)
{
    (void) hDrop;
}
