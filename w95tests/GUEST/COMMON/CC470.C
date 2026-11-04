/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

#include "CC470.H"

/* Never a CRT: the names are looked up one by one. */

ProbeCc probe_cc;

typedef struct CcName
{
    const char *name;
    FARPROC *slot;
} CcName;

static const CcName cc_names[] = {
    {"InitCommonControls", (FARPROC *) &probe_cc.InitCommonControls},
    {"InitCommonControlsEx", (FARPROC *) &probe_cc.InitCommonControlsEx},
    {"DllGetVersion", (FARPROC *) &probe_cc.DllGetVersion},
    {"CreateToolbarEx", (FARPROC *) &probe_cc.CreateToolbarEx},
    {"CreateStatusWindowA", (FARPROC *) &probe_cc.CreateStatusWindowA},
    {"CreateUpDownControl", (FARPROC *) &probe_cc.CreateUpDownControl},
    {"CreateMappedBitmap", (FARPROC *) &probe_cc.CreateMappedBitmap},
    {"DrawStatusTextA", (FARPROC *) &probe_cc.DrawStatusTextA},
    {"MenuHelp", (FARPROC *) &probe_cc.MenuHelp},
    {"ShowHideMenuCtl", (FARPROC *) &probe_cc.ShowHideMenuCtl},
    {"GetEffectiveClientRect", (FARPROC *) &probe_cc.GetEffectiveClientRect},
    {"_TrackMouseEvent", (FARPROC *) &probe_cc.TrackMouseEvent},
    {"ImageList_Create", (FARPROC *) &probe_cc.ImageList_Create},
    {"ImageList_Destroy", (FARPROC *) &probe_cc.ImageList_Destroy},
    {"ImageList_GetImageCount", (FARPROC *) &probe_cc.ImageList_GetImageCount},
    {"ImageList_SetImageCount", (FARPROC *) &probe_cc.ImageList_SetImageCount},
    {"ImageList_Add", (FARPROC *) &probe_cc.ImageList_Add},
    {"ImageList_AddMasked", (FARPROC *) &probe_cc.ImageList_AddMasked},
    {"ImageList_ReplaceIcon", (FARPROC *) &probe_cc.ImageList_ReplaceIcon},
    {"ImageList_Replace", (FARPROC *) &probe_cc.ImageList_Replace},
    {"ImageList_Remove", (FARPROC *) &probe_cc.ImageList_Remove},
    {"ImageList_SetBkColor", (FARPROC *) &probe_cc.ImageList_SetBkColor},
    {"ImageList_GetBkColor", (FARPROC *) &probe_cc.ImageList_GetBkColor},
    {"ImageList_SetOverlayImage", (FARPROC *) &probe_cc.ImageList_SetOverlayImage},
    {"ImageList_Draw", (FARPROC *) &probe_cc.ImageList_Draw},
    {"ImageList_DrawEx", (FARPROC *) &probe_cc.ImageList_DrawEx},
    {"ImageList_GetIcon", (FARPROC *) &probe_cc.ImageList_GetIcon},
    {"ImageList_LoadImageA", (FARPROC *) &probe_cc.ImageList_LoadImageA},
    {"ImageList_GetIconSize", (FARPROC *) &probe_cc.ImageList_GetIconSize},
    {"ImageList_SetIconSize", (FARPROC *) &probe_cc.ImageList_SetIconSize},
    {"ImageList_GetImageInfo", (FARPROC *) &probe_cc.ImageList_GetImageInfo},
    {"ImageList_Merge", (FARPROC *) &probe_cc.ImageList_Merge},
    {"ImageList_BeginDrag", (FARPROC *) &probe_cc.ImageList_BeginDrag},
    {"ImageList_EndDrag", (FARPROC *) &probe_cc.ImageList_EndDrag},
    {"ImageList_DragEnter", (FARPROC *) &probe_cc.ImageList_DragEnter},
    {"ImageList_DragLeave", (FARPROC *) &probe_cc.ImageList_DragLeave},
    {"ImageList_DragMove", (FARPROC *) &probe_cc.ImageList_DragMove},
    {"ImageList_DragShowNolock", (FARPROC *) &probe_cc.ImageList_DragShowNolock},
    {"PropertySheetA", (FARPROC *) &probe_cc.PropertySheetA},
    {"CreatePropertySheetPageA", (FARPROC *) &probe_cc.CreatePropertySheetPageA},
    {"DestroyPropertySheetPage", (FARPROC *) &probe_cc.DestroyPropertySheetPage},
};

int probe_cc_bind(HMODULE module)
{
    DWORD index;
    DWORD found = 0;
    DWORD missing = 0;
    const char *first = "-";

    if (module == NULL) {
        module = GetModuleHandleA("COMCTL32.DLL");
    }
    if (module == NULL) {
        module = LoadLibraryA("COMCTL32.DLL");
    }
    probe_cc.module = module;
    for (index = 0; index < sizeof(cc_names) / sizeof(cc_names[0]); index++) {
        FARPROC proc = module != NULL ? GetProcAddress(module, cc_names[index].name) : NULL;

        *cc_names[index].slot = proc;
        if (proc != NULL) {
            found++;
        } else {
            if (missing == 0) {
                first = cc_names[index].name;
            }
            missing++;
        }
    }
    probe_start("bind");
    probe_set("mod", module);
    probe_u32("found", found);
    probe_u32("miss", missing);
    probe_str("first", first);
    probe_end();
    return module != NULL ? (int) missing : -1;
}

/* ---- superclasses ------------------------------------------------------------- */

#define CC_SUPERCLASSES 8

typedef struct CcSuper
{
    char name[32];
    const char *window_name;
    WNDPROC base;
} CcSuper;

static CcSuper cc_supers[CC_SUPERCLASSES];
static DWORD cc_super_count;

static int cc_same(const char *left, const char *right)
{
    while (*left != '\0' && *left == *right) {
        left++;
        right++;
    }
    return *left == *right;
}

static const CcSuper *cc_super_of(HWND window)
{
    char name[32];
    DWORD index;

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    for (index = 0; index < cc_super_count; index++) {
        if (cc_same(cc_supers[index].name, name)) {
            return &cc_supers[index];
        }
    }
    return NULL;
}

static LRESULT CALLBACK cc_super_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    const CcSuper *super = cc_super_of(window);
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    if (super != NULL && message == WM_NCCREATE) {
        probe_name_window(window, super->window_name);
    }
    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (super != NULL) {
        result = CallWindowProcA((FARPROC) super->base, window, message, wparam, lparam);
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

int probe_cc_superclass(const char *base, const char *name, const char *window_name)
{
    WNDCLASSA wc;
    CcSuper *super;
    DWORD index;

    if (cc_super_count >= CC_SUPERCLASSES) {
        return 0;
    }
    probe_zero(&wc, sizeof(wc));
    if (!GetClassInfoA(NULL, base, &wc) &&
        (probe_cc.module == NULL || !GetClassInfoA((HINSTANCE) probe_cc.module, base, &wc))) {
        return 0;
    }
    super = &cc_supers[cc_super_count];
    for (index = 0; index + 1 < sizeof(super->name) && name[index] != '\0'; index++) {
        super->name[index] = name[index];
    }
    super->name[index] = '\0';
    super->window_name = window_name;
    super->base = wc.lpfnWndProc;
    wc.style &= ~CS_GLOBALCLASS;
    wc.lpfnWndProc = cc_super_proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = super->name;
    if (!RegisterClassA(&wc)) {
        return 0;
    }
    cc_super_count++;
    return 1;
}

/* ---- WM_NOTIFY's fields ------------------------------------------------------------- */

static void cc_text(const char *key, const char *text)
{
    if (text == NULL) {
        probe_str(key, "null");
    } else if (text == LPSTR_TEXTCALLBACKA) {
        probe_str(key, "cb");
    } else {
        probe_str(key, text);
    }
}

static void cc_key(const char *tag, LPARAM lparam)
{
    const BYTE *bytes = (const BYTE *) lparam;

    probe_start(tag);
    probe_u32("vk", (DWORD) bytes[PROBE_CC_KEY_OFFSET] |
                        ((DWORD) bytes[PROBE_CC_KEY_OFFSET + 1] << 8));
    probe_end();
}

static void cc_header(const NMHEADERA *header)
{
    probe_start("hd");
    probe_s32("i", header->iItem);
    probe_s32("btn", header->iButton);
    probe_set("it", header->pitem);
    if (header->pitem != NULL) {
        probe_hex("mask", header->pitem->mask);
        if ((header->pitem->mask & HDI_WIDTH) != 0) {
            probe_s32("cxy", header->pitem->cxy);
        }
        if ((header->pitem->mask & HDI_FORMAT) != 0) {
            probe_hex("fmt", (DWORD) header->pitem->fmt);
        }
    }
    probe_end();
}

static void cc_list(const NMLISTVIEW *list)
{
    probe_start("lv");
    probe_s32("i", list->iItem);
    probe_s32("s", list->iSubItem);
    probe_hex("new", list->uNewState);
    probe_hex("old", list->uOldState);
    probe_hex("ch", list->uChanged);
    probe_end();
    probe_start("lv2");
    probe_point("pt", list->ptAction.x, list->ptAction.y);
    probe_hex("l", (DWORD) list->lParam);
    probe_end();
}

static void cc_list_item(const char *tag, const LVITEMA *item)
{
    probe_start(tag);
    probe_hex("mask", item->mask);
    probe_s32("i", item->iItem);
    probe_s32("s", item->iSubItem);
    if ((item->mask & LVIF_TEXT) != 0) {
        cc_text("t", item->pszText);
    }
    probe_end();
}

static void cc_tree_item(const char *key_mask, const char *key_state, const char *key_l,
                         const TVITEMA *item)
{
    probe_hex(key_mask, item->mask);
    probe_hex(key_state, item->state);
    probe_hex(key_l, (DWORD) item->lParam);
}

static void cc_tree(const NMTREEVIEWA *tree)
{
    probe_start("tv");
    probe_u32("act", tree->action);
    probe_point("pt", tree->ptDrag.x, tree->ptDrag.y);
    probe_set("oi", tree->itemOld.hItem);
    probe_set("ni", tree->itemNew.hItem);
    probe_end();
    probe_start("tv2");
    cc_tree_item("om", "ost", "ol", &tree->itemOld);
    cc_tree_item("nm", "nst", "nl", &tree->itemNew);
    probe_end();
}

static void cc_tree_display(const NMTVDISPINFOA *display)
{
    probe_start("tvd");
    probe_hex("mask", display->item.mask);
    probe_hex("st", display->item.state);
    probe_hex("l", (DWORD) display->item.lParam);
    if ((display->item.mask & TVIF_TEXT) != 0) {
        cc_text("t", display->item.pszText);
    }
    probe_end();
}

static void cc_toolbar(const NMTOOLBARA *toolbar)
{
    probe_start("tb");
    probe_s32("i", toolbar->iItem);
    /* TBN_BEGINDRAG and TBN_ENDDRAG leave the button's fields as they were on the stack. */
    if (toolbar->hdr.code != TBN_BEGINDRAG && toolbar->hdr.code != TBN_ENDDRAG) {
        probe_s32("cmd", toolbar->tbButton.idCommand);
        probe_hex("st", toolbar->tbButton.fsState);
        probe_hex("sty", toolbar->tbButton.fsStyle);
        probe_s32("bmp", toolbar->tbButton.iBitmap);
    }
    probe_end();
}

static void cc_custom(const NMCUSTOMDRAW *draw)
{
    int item = (draw->dwDrawStage & CDDS_ITEM) != 0;

    probe_start("cd");
    probe_hex("st", draw->dwDrawStage);
    /* Outside an item's stages the item's fields are left as they were on the stack. */
    if (item && draw->dwItemSpec < 0x10000) {
        probe_u32("spec", draw->dwItemSpec);
    } else if (item) {
        probe_str("spec", "ptr");
    }
    if (item) {
        probe_hex("is", draw->uItemState);
    }
    probe_set("dc", draw->hdc);
    probe_end();
    probe_start("cd2");
    probe_rect("rc", &draw->rc);
    if (item) {
        probe_hex("l", (DWORD) draw->lItemlParam);
    }
    probe_end();
}

void probe_cc_notify(LPARAM lparam)
{
    const NMHDR *header = (const NMHDR *) lparam;
    UINT code;

    if (header == NULL) {
        return;
    }
    code = header->code;
    if (code == TTN_NEEDTEXTA) {
        const TOOLTIPTEXTA *text = (const TOOLTIPTEXTA *) lparam;

        /* hinst is left as it was on the stack; only the flags are COMCTL32's. */
        probe_start("tt");
        probe_hex("flags", text->uFlags);
        probe_end();
    } else if (code == TCN_KEYDOWN) {
        cc_key("tck", lparam);
    } else if (code == LVN_KEYDOWN) {
        cc_key("lvk", lparam);
    } else if (code == TVN_KEYDOWN) {
        cc_key("tvk", lparam);
    } else if (code <= HDN_FIRST && code >= HDN_ENDDRAG && code != HDN_GETDISPINFOA) {
        cc_header((const NMHEADERA *) lparam);
    } else if (code == LVN_ITEMCHANGING || code == LVN_ITEMCHANGED || code == LVN_INSERTITEM ||
               code == LVN_DELETEITEM || code == LVN_DELETEALLITEMS ||
               code == LVN_COLUMNCLICK || code == LVN_BEGINDRAG || code == LVN_BEGINRDRAG) {
        cc_list((const NMLISTVIEW *) lparam);
    } else if (code == LVN_BEGINLABELEDITA || code == LVN_ENDLABELEDITA ||
               code == LVN_GETDISPINFOA || code == LVN_SETDISPINFOA) {
        cc_list_item("lvd", &((const NMLVDISPINFOA *) lparam)->item);
    } else if (code == TVN_SELCHANGINGA || code == TVN_SELCHANGEDA ||
               code == TVN_ITEMEXPANDINGA || code == TVN_ITEMEXPANDEDA ||
               code == TVN_BEGINDRAGA || code == TVN_BEGINRDRAGA || code == TVN_DELETEITEMA) {
        cc_tree((const NMTREEVIEWA *) lparam);
    } else if (code == TVN_BEGINLABELEDITA || code == TVN_ENDLABELEDITA ||
               code == TVN_GETDISPINFOA || code == TVN_SETDISPINFOA) {
        cc_tree_display((const NMTVDISPINFOA *) lparam);
    } else if (code == UDN_DELTAPOS) {
        const NMUPDOWN *updown = (const NMUPDOWN *) lparam;

        probe_start("ud");
        probe_s32("pos", updown->iPos);
        probe_s32("d", updown->iDelta);
        probe_end();
    } else if (code <= TBN_FIRST && code >= TBN_DROPDOWN) {
        cc_toolbar((const NMTOOLBARA *) lparam);
    } else if (code == NM_CUSTOMDRAW) {
        cc_custom((const NMCUSTOMDRAW *) lparam);
    } else if (code <= PSN_FIRST && code >= PSN_QUERYCANCEL) {
        probe_start("ps");
        probe_hex("l", (DWORD) ((const PSHNOTIFY *) lparam)->lParam);
        probe_end();
    }
}
