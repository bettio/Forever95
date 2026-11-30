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
#include "shell32_code.h"
#include "system_dlls.h"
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
 * the process heap, as SHGetMalloc's IMalloc's (ADR-241): a block one gives
 * the other frees, and the next block of the size comes back at the same
 * place (Q80SHL shf, shr). NULL does nothing, and the last error is never
 * touched (Q80SHL shfree).
 */
void WINAPI sh32_SHFree(DWORD pv)
{
    shell32_malloc_free(pv);
}

/* The process heap, which the shell's allocator is. */
static Heap *malloc_heap(void)
{
    return process_heap_named(process_heap_handle());
}

uint32_t shell32_malloc_alloc(uint32_t size)
{
    Heap *heap = malloc_heap();
    uint32_t block = 0;

    if (heap == NULL || heap_alloc(heap, size, 0, &block) != HeapOk) {
        return 0;
    }

    return block;
}

/* As IMalloc's: no block is an Alloc, no size a Free that answers NULL. */
uint32_t shell32_malloc_realloc(uint32_t block, uint32_t size)
{
    Heap *heap = malloc_heap();
    uint32_t moved = 0;

    if (block == 0) {
        return shell32_malloc_alloc(size);
    }
    if (size == 0) {
        shell32_malloc_free(block);
        return 0;
    }
    if (heap == NULL || heap_realloc(heap, block, size, 0, &moved) != HeapOk) {
        return 0;
    }

    return moved;
}

void shell32_malloc_free(uint32_t block)
{
    Heap *heap = malloc_heap();

    if (block != 0 && heap != NULL) {
        (void) heap_free(heap, block);
    }
}

/* The block's size as asked for (Q80SHL sha: 64 for 64); -1 for none, as IMalloc's says. */
uint32_t shell32_malloc_size(uint32_t block)
{
    Heap *heap = malloc_heap();
    uint32_t size = 0;

    if (block == 0 || heap == NULL || heap_size(heap, block, &size) != HeapOk) {
        return 0xFFFFFFFFU;
    }

    return size;
}

/* The one object's address in SHELL32's image, alike in every process. */
static uint32_t malloc_object(void)
{
    const SysDllImage *shell32 = system_dll_named("SHELL32.dll");

    return shell32 != NULL ? sysdll_image_user_code_address(shell32, SHELL32_CODE_MALLOC) : 0;
}

#define S_OK 0x00000000U
#define E_NOINTERFACE 0x80004002U
#define E_INVALIDARG 0x80070057U

/*
 * IUnknown and IMalloc are the object; anything else is no interface of it,
 * the place written NULL (PROVISIONAL: never measured).
 */
uint32_t shell32_malloc_query(uint32_t riid, uint32_t ppv)
{
    static const uint8_t unknown[16] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                        0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46};
    static const uint8_t imalloc[16] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                        0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46};
    uint8_t asked[16];
    uint32_t object = 0;

    if (ppv == 0) {
        return E_INVALIDARG;
    }
    if (riid != 0 && process_copy_in(asked, (const void *) (uintptr_t) riid, sizeof(asked)) &&
        (memcmp(asked, unknown, sizeof(asked)) == 0 ||
         memcmp(asked, imalloc, sizeof(asked)) == 0)) {
        object = malloc_object();
    }
    if (!process_copy_out((void *) (uintptr_t) ppv, &object, sizeof(object))) {
        return E_INVALIDARG;
    }

    return object != 0 ? S_OK : E_NOINTERFACE;
}

/*
 * #220: the one IMalloc, every time, and S_OK (Q80SHL shm; 85:573, the same
 * object twice). NULL is E_INVALIDARG (PROVISIONAL).
 */
DWORD WINAPI sh32_SHGetMalloc(DWORD *ppMalloc)
{
    uint32_t object = malloc_object();

    if (ppMalloc == NULL || object == 0 || !process_copy_out(ppMalloc, &object, sizeof(object))) {
        return E_INVALIDARG;
    }

    return S_OK;
}
