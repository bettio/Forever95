/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SHELL32's functions Windows 95 exports by ordinal only, which TASKMAN and
 * REGEDIT import: #48 PathSetDlgItemPath, #181 RegisterShellHook and #195
 * SHFree, as Q80SHL measured them (Wine's numbering names them).
 */

#include "shell32.h"

#include "gui_gateway.h"
#include "heap.h"
#include "libk.h"
#include "path_compact.h"
#include "process.h"
#include "text.h"
#include "user32_internal.h"
#include "user_access.h"

/* A path, and the five bytes "...\" and its terminator may add. */
#define PATH_SIZE 260U
#define SHOWN_SIZE (PATH_SIZE + 5U)

static int32_t face_width(const char *text, uint32_t length, void *context)
{
    return gfx_text_width((const GfxFace *) context, text, length, NULL);
}

/*
 * #48: the dialog's control shows the path cut to its client's width in the
 * control's own font (path_compact), or whole whatever its width when it has
 * no font: Q80SHL measured a static of WM_GETFONT NULL keeping it whole. The
 * widths are the font's pixels: "8, MS Shell Dlg" here is Wine's metric
 * clone of MS Sans Serif.
 */
void WINAPI sh32_PathSetDlgItemPath(DWORD hDlg, DWORD id, const char *pszPath)
{
    char path[PATH_SIZE];
    char shown[SHOWN_SIZE];
    GuiCall call;

    switch (process_user_string(path, sizeof(path), pszPath)) {
    case UserAccessOk:
        break;
    case UserAccessTooLong:
        path[sizeof(path) - 1] = '\0';
        break;
    default:
        return;
    }

    gui_gateway_enter(&call, GuiOpDialogItem);

    uint32_t control = user32_dialog_item(hDlg, id);
    const GuiWindow *window = user32_window(control);

    if (window != NULL) {
        uint32_t font = user32_window_font(control);

        if (font == 0) {
            memcpy(shown, path, strlen(path) + 1);
        } else {
            GfxFace face = user32_font_face(font);

            path_compact(path, window->client.right - window->client.left, face_width, &face, shown,
                         sizeof(shown));
        }
        (void) user32_send_with(&call, control, WM_SETTEXT, 0, shown, (uint32_t) strlen(shown) + 1,
                                NULL, NULL);
    }

    gui_gateway_leave(&call);
}

/*
 * #181 gives a window a role that the window system keeps (ADR-216): type 1
 * hears what happens to the windows, type 2 is the shell's desktop, type 3 its
 * task list, type 0 forgets the window (Q84HOOK, Q83TRAY). The last error is
 * never touched.
 */
DWORD WINAPI sh32_RegisterShellHook(DWORD hwnd, DWORD fn)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpHook);

    DWORD answer = user32_shell_register(hwnd, fn);

    gui_gateway_leave(&call);

    return answer;
}

/*
 * #195: a block the shell's allocator gave goes back to it. That allocator is
 * the process heap here (PROVISIONAL: SHGetMalloc's own, which SHBrowseForFolderA
 * hands its folders from, comes with REGEDIT, C3); NULL does nothing, and the
 * last error is never touched (Q80SHL shfree).
 */
void WINAPI sh32_SHFree(DWORD pv)
{
    Heap *heap = process_heap_named(process_heap_handle());

    if (pv != 0 && heap != NULL) {
        (void) heap_free(heap, pv);
    }
}
