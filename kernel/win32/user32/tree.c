/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1996 Alexandre Julliard (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

/*
 * SHELL32's folder tree (ADR-240): the one SysTreeView32 the window system
 * makes itself, in SHBrowseForFolderA's box, where Windows 95's box holds
 * COMCTL32's. Its items live in a pure core (gui_tree.c); here are the
 * messages a program reads it with, what it tells its parent, and how it is
 * drawn, as COMCTL32 4.70 draws its tree (BF02, BF03, BF04, R47):
 * - rows of 16, each level 19 further in; an item's button, 9 square, at
 *   its level's middle, 8 into the level; its picture where the next level
 *   starts, its label 3 past the picture, the text 2 into the label, which is
 *   4 wider than the text;
 * - the lines dotted in the shadow colour: across a row every other pixel
 *   from the level's middle to the picture, down every other row from the
 *   row's top, to the row's middle for the last of its siblings, on through
 *   the row for the others, and through every row under an item that has a
 *   sibling below;
 * - a button's frame in the shadow colour round the window colour, its sign
 *   in the text colour, + while collapsed and - while expanded;
 * - the caret's label, while the tree has the focus, in the highlight's
 *   colours, its focus rectangle's dots alternately the highlight inverted
 *   and black, as DrawFocusRect leaves them over text drawn in those colours.
 *
 * A selection, an expansion or a scroll is painted at once, before the
 * parent is told (BF04: a BFFM_SETSELECTIONA and the picture taken in one
 * WM_TIMER show the item selected and its folders under it).
 *
 * Its pictures are the system image list's numbers, which SHELL32 gives each
 * item (PROVISIONAL: drawn from the system's own pictures, by number, while
 * no image list is built).
 *
 * A tree's items live in frames of their own, taken when it is made and given
 * back when it goes (as a list box's do, ADR-138).
 */

#include "user32.h"

#include "gui_gdi.h"
#include "gui_paint.h"
#include "gui_scrollbar.h"
#include "gui_tree.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "text.h"
#include "user32_internal.h"

/* One tree a box, and boxes can open over boxes four deep. */
#define TREE_CAPACITY 4U

#define TREE_ROW_HEIGHT 16
#define TREE_INDENT 19
#define TREE_IMAGE 16
/* How far the text is into its label, and a button's half side. */
#define TREE_TEXT_MARGIN 2
#define TREE_BUTTON_HALF 4
#define TREE_SIGN_HALF 2
/* A label's text, at most, as TVM_INSERTITEMA keeps it. */
#define TREE_TEXT_MAX 260U

#define TVM_INSERTITEMA 0x1100U
#define TVM_DELETEITEM 0x1101U
#define TVM_EXPAND 0x1102U
#define TVM_GETITEMRECT 0x1104U
#define TVM_GETCOUNT 0x1105U
#define TVM_GETINDENT 0x1106U
#define TVM_SETINDENT 0x1107U
#define TVM_GETIMAGELIST 0x1108U
#define TVM_SETIMAGELIST 0x1109U
#define TVM_GETNEXTITEM 0x110AU
#define TVM_SELECTITEM 0x110BU
#define TVM_GETITEMA 0x110CU
#define TVM_SETITEMA 0x110DU
#define TVM_GETVISIBLECOUNT 0x1110U
#define TVM_HITTEST 0x1111U
#define TVM_ENSUREVISIBLE 0x1114U

#define TVIF_TEXT 0x0001U
#define TVIF_IMAGE 0x0002U
#define TVIF_PARAM 0x0004U
#define TVIF_STATE 0x0008U
#define TVIF_HANDLE 0x0010U
#define TVIF_SELECTEDIMAGE 0x0020U
#define TVIF_CHILDREN 0x0040U

#define TVSIL_NORMAL 0U
#define TVSIL_STATE 2U

/* How a selection came: TVC_. */
#define TVC_UNKNOWN 0U
#define TVC_BYMOUSE 1U
#define TVC_BYKEYBOARD 2U

/* What the tree tells its parent: TVN_ and NM_ codes, as WM_NOTIFY carries them. */
#define TVN_SELCHANGINGA 0xFFFFFE6FU
#define TVN_SELCHANGEDA 0xFFFFFE6EU
#define TVN_ITEMEXPANDINGA 0xFFFFFE6BU
#define TVN_ITEMEXPANDEDA 0xFFFFFE6AU
#define TVN_DELETEITEMA 0xFFFFFE67U
#define TVN_KEYDOWN 0xFFFFFE64U
#define NM_CLICK 0xFFFFFFFEU
#define NM_DBLCLK 0xFFFFFFFDU
#define NM_RETURN 0xFFFFFFFCU
#define NM_SETFOCUS 0xFFFFFFF9U
#define NM_KILLFOCUS 0xFFFFFFF8U

/* The system image list's numbers SHELL32 gives the box's items (85R:35-88; 98F:69). */
#define IMAGE_FOLDER 3
#define IMAGE_FOLDER_OPEN 4
#define IMAGE_DRIVE 8
#define IMAGE_CD 11
#define IMAGE_NETWORK 17
#define IMAGE_BIN 31
#define IMAGE_BIN_FULL 32
#define IMAGE_DESKTOP 34
#define IMAGE_COMPUTER 48

/* TVITEMA, as a program lays it out. */
typedef struct
{
    DWORD mask;
    DWORD hItem;
    DWORD state;
    DWORD stateMask;
    DWORD pszText;
    int32_t cchTextMax;
    int32_t iImage;
    int32_t iSelectedImage;
    int32_t cChildren;
    DWORD lParam;
} TreeItemA;

_Static_assert(sizeof(TreeItemA) == 40, "TVITEMA is 40 bytes");

/* TVINSERTSTRUCTA. */
typedef struct
{
    DWORD hParent;
    DWORD hInsertAfter;
    TreeItemA item;
} TreeInsertA;

_Static_assert(sizeof(TreeInsertA) == 48, "TVINSERTSTRUCTA is 48 bytes");

/* NMTREEVIEWA: its NMHDR, then the action and the two items. */
typedef struct
{
    DWORD hwndFrom;
    DWORD idFrom;
    DWORD code;
    DWORD action;
    TreeItemA itemOld;
    TreeItemA itemNew;
    POINT ptDrag;
} TreeNotice;

_Static_assert(sizeof(TreeNotice) == 104, "NMTREEVIEWA is 104 bytes");

/* TVHITTESTINFO. */
typedef struct
{
    POINT pt;
    DWORD flags;
    DWORD hItem;
} TreeHitA;

_Static_assert(sizeof(TreeHitA) == 16, "TVHITTESTINFO is 16 bytes");

typedef struct TreeView
{
    /* 0 while the slot is free. */
    uint32_t hwnd;
    uint32_t owner_pid;
    /* What TVM_SETIMAGELIST was given, normal and state, which TVM_GETIMAGELIST answers. */
    uint32_t images[2];
    int32_t indent;
    PhysAllocator *allocator;
    PhysRange range;
    GuiTree *tree;
} TreeView;

static TreeView trees[TREE_CAPACITY];

static TreeView *tree_of(uint32_t hwnd)
{
    for (uint32_t index = 0; index < TREE_CAPACITY; index++) {
        if (hwnd != 0 && trees[index].hwnd == hwnd) {
            return &trees[index];
        }
    }

    return NULL;
}

static void release(TreeView *view)
{
    phys_release_range(view->allocator, view->range);
    memset(view, 0, sizeof(*view));
}

void user32_tree_forget(uint32_t hwnd)
{
    TreeView *view = tree_of(hwnd);

    if (view != NULL) {
        release(view);
    }
}

void user32_tree_release_owner(uint32_t pid)
{
    for (uint32_t index = 0; index < TREE_CAPACITY; index++) {
        if (trees[index].hwnd != 0 && trees[index].owner_pid == pid) {
            release(&trees[index]);
        }
    }
}

uint32_t user32_tree_live(void)
{
    uint32_t live = 0;

    for (uint32_t index = 0; index < TREE_CAPACITY; index++) {
        live += trees[index].hwnd != 0 ? 1U : 0U;
    }

    return live;
}

static GuiTreeMetrics metrics_of(const TreeView *view)
{
    return (GuiTreeMetrics) {TREE_ROW_HEIGHT, view->indent, TREE_IMAGE};
}

static int32_t visible_rows(const GuiWindow *window)
{
    int32_t height = window->client.bottom - window->client.top;

    return height > 0 ? height / TREE_ROW_HEIGHT : 0;
}

static bool focused(uint32_t hwnd)
{
    return user32_desktop()->focus == hwnd;
}

static void invalidate(uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window != NULL) {
        user32_invalidate(window, window->client, true, false);
    }
}

/* The vertical bar shows while the rows do not all fit. */
static void update_bar(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    const TreeView *view = tree_of(hwnd);

    if (window == NULL || view == NULL) {
        return;
    }

    uint32_t count = gui_tree_rows(view->tree, NULL, 0);
    int32_t shown = visible_rows(window);
    GuiScrollChange change = {GUI_SIF_RANGE | GUI_SIF_PAGE | GUI_SIF_POS, 0,
                              count != 0 ? (int32_t) count - 1 : 0,
                              shown > 0 ? (uint32_t) shown : 1U, (int32_t) view->tree->top};

    user32_scroll_change(call, hwnd, GUI_SB_VERT, &change);
}

/* The view after its rows changed: drawn again, the bar following them. */
static void changed(const GuiCall *call, uint32_t hwnd)
{
    invalidate(hwnd);
    update_bar(call, hwnd);
}

/* An item's fields as a notice carries them: its handle, state and value. */
static void notice_item(const GuiTree *tree, uint32_t handle, TreeItemA *out)
{
    const GuiTreeItem *item = gui_tree_item(tree, handle);

    memset(out, 0, sizeof(*out));
    if (item == NULL) {
        return;
    }
    out->mask = TVIF_HANDLE | TVIF_STATE | TVIF_PARAM;
    out->hItem = handle;
    out->state = item->state;
    out->stateMask = 0xFFFFU;
    out->lParam = item->param;
}

/*
 * A TVN_ notice to the parent, as WM_NOTIFY with an NMTREEVIEWA; what the
 * parent answered, which for the -ING notices refuses with nonzero.
 */
static uint32_t tell(const GuiCall *call, uint32_t hwnd, uint32_t code, uint32_t action,
                     uint32_t old_item, uint32_t new_item)
{
    const GuiWindow *window = user32_window(hwnd);
    const TreeView *view = tree_of(hwnd);
    TreeNotice notice;
    uint32_t result = 0;

    if (window == NULL || view == NULL || window->parent == 0) {
        return 0;
    }
    memset(&notice, 0, sizeof(notice));
    notice.hwndFrom = hwnd;
    notice.idFrom = window->id;
    notice.code = code;
    notice.action = action;
    notice_item(view->tree, old_item, &notice.itemOld);
    notice_item(view->tree, new_item, &notice.itemNew);

    uint32_t parent = window->parent;

    (void) user32_send_with(call, parent, WM_NOTIFY, notice.idFrom, &notice, sizeof(notice), NULL,
                            &result);

    return result;
}

/* An NM_ notice, an NMHDR alone. */
static void tell_plain(const GuiCall *call, uint32_t hwnd, uint32_t code)
{
    const GuiWindow *window = user32_window(hwnd);
    DWORD header[3];

    if (window == NULL || window->parent == 0) {
        return;
    }
    header[0] = hwnd;
    header[1] = window->id;
    header[2] = code;

    uint32_t parent = window->parent;

    (void) user32_send_with(call, parent, WM_NOTIFY, window->id, header, sizeof(header), NULL,
                            NULL);
}

/* TVN_KEYDOWN's NMTVKEYDOWN, packed: the NMHDR, the key's WORD and the flags. */
static void tell_key(const GuiCall *call, uint32_t hwnd, uint32_t vk, uint32_t flags)
{
    const GuiWindow *window = user32_window(hwnd);
    uint8_t notice[18];
    DWORD header[3];
    uint16_t key = (uint16_t) vk;

    if (window == NULL || window->parent == 0) {
        return;
    }
    header[0] = hwnd;
    header[1] = window->id;
    header[2] = TVN_KEYDOWN;
    memcpy(notice, header, sizeof(header));
    memcpy(notice + 12, &key, sizeof(key));
    memcpy(notice + 14, &flags, sizeof(flags));

    uint32_t parent = window->parent;

    (void) user32_send_with(call, parent, WM_NOTIFY, window->id, notice, sizeof(notice), NULL,
                            NULL);
}

/* The view moved so @p top is its first row, kept within the rows there are. */
static void scroll_to(const GuiCall *call, uint32_t hwnd, int32_t top)
{
    TreeView *view = tree_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);

    if (view == NULL || window == NULL) {
        return;
    }

    int32_t count = (int32_t) gui_tree_rows(view->tree, NULL, 0);
    int32_t shown = visible_rows(window);
    int32_t last = count - (shown > 0 ? shown : 1);

    if (top > last) {
        top = last;
    }
    if (top < 0) {
        top = 0;
    }
    if ((uint32_t) top != view->tree->top) {
        view->tree->top = (uint32_t) top;
        changed(call, hwnd);
        user32_update_family(call, hwnd);
    }
}

/* How many rows an expanded item's descendants take under it. */
static int32_t rows_under(const GuiTree *tree, uint32_t handle)
{
    int32_t row = gui_tree_row_of(tree, handle);
    uint32_t next = handle;

    /* The next row not under the item: its next sibling's, or an ancestor's. */
    while (next != 0 && gui_tree_next(tree, next, GUI_TVGN_NEXT) == 0) {
        next = gui_tree_next(tree, next, GUI_TVGN_PARENT);
    }

    int32_t end = next != 0 ? gui_tree_row_of(tree, gui_tree_next(tree, next, GUI_TVGN_NEXT))
                            : (int32_t) gui_tree_rows(tree, NULL, 0);

    return row >= 0 && end > row ? end - row - 1 : 0;
}

/*
 * An item just expanded shows as many of its children as fit, the view
 * going down until the last is on the last row, but never past the item
 * itself (BF03: W95t's eight under it on the last rows; BF04: Windows at the
 * top, its children more than fit).
 */
static void show_children(const GuiCall *call, uint32_t hwnd, uint32_t handle)
{
    const TreeView *view = tree_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);

    if (view == NULL || window == NULL) {
        return;
    }

    int32_t row = gui_tree_row_of(view->tree, handle);
    int32_t last = row + rows_under(view->tree, handle);
    int32_t shown = visible_rows(window);
    int32_t top = (int32_t) view->tree->top;

    if (row >= 0 && shown > 0 && last >= top + shown) {
        int32_t wanted = last - shown + 1;

        scroll_to(call, hwnd, wanted < row ? wanted : row);
    }
}

/*
 * The caret moved, the parent asked first (TVN_SELCHANGINGA, which may
 * refuse) and told after (TVN_SELCHANGEDA), the new caret made visible in
 * between. Selecting the caret again tells nothing.
 */
static bool select_as(const GuiCall *call, uint32_t hwnd, uint32_t handle, uint32_t action)
{
    TreeView *view = tree_of(hwnd);

    if (view == NULL || (handle != 0 && gui_tree_item(view->tree, handle) == NULL)) {
        return false;
    }

    uint32_t old = gui_tree_next(view->tree, 0, GUI_TVGN_CARET);

    if (old == handle) {
        return true;
    }
    if (tell(call, hwnd, TVN_SELCHANGINGA, action, old, handle) != 0) {
        return false;
    }

    view = tree_of(hwnd);
    if (view == NULL || (handle != 0 && gui_tree_item(view->tree, handle) == NULL)) {
        return false;
    }
    (void) gui_tree_select(view->tree, handle);
    if (handle != 0) {
        const GuiWindow *window = user32_window(hwnd);
        int32_t shown = window != NULL ? visible_rows(window) : 1;

        (void) gui_tree_ensure_visible(view->tree, handle, shown > 0 ? (uint32_t) shown : 1U);
    }
    changed(call, hwnd);
    user32_update_family(call, hwnd);
    (void) tell(call, hwnd, TVN_SELCHANGEDA, action, old, handle);

    return true;
}

/*
 * TVN_ITEMEXPANDINGA, which may refuse, then the change and
 * TVN_ITEMEXPANDEDA. A program's TVM_EXPAND tells nothing once the item has
 * been expanded before (TVIS_EXPANDEDONCE), as COMCTL32's does (Q81CCE);
 * the user's clicks and keys always tell. Only SHELL32's own boxes hear
 * this tree's notices, and fill an item once, so nothing a program sees
 * holds the quiet case here (PROVISIONAL).
 */
static bool expand_as(const GuiCall *call, uint32_t hwnd, uint32_t handle, uint32_t action,
                      bool always_tell)
{
    TreeView *view = tree_of(hwnd);
    const GuiTreeItem *item = view != NULL ? gui_tree_item(view->tree, handle) : NULL;

    if (item == NULL) {
        return false;
    }

    bool expanded = (item->state & GUI_TVIS_EXPANDED) != 0;
    uint32_t kind = action & 0x0003U;
    bool expanding = kind == GUI_TVE_EXPAND || (kind == GUI_TVE_TOGGLE && !expanded);
    bool quiet = !always_tell && (item->state & GUI_TVIS_EXPANDEDONCE) != 0;
    uint32_t told = expanding ? GUI_TVE_EXPAND : GUI_TVE_COLLAPSE;

    if (kind == 0 || (expanding == expanded && (action & GUI_TVE_COLLAPSERESET) == 0)) {
        return true;
    }
    if (!quiet && tell(call, hwnd, TVN_ITEMEXPANDINGA, told, 0, handle) != 0) {
        return false;
    }

    view = tree_of(hwnd);
    if (view == NULL || gui_tree_item(view->tree, handle) == NULL) {
        return false;
    }

    bool moved = gui_tree_expand(view->tree, handle, expanding ? GUI_TVE_EXPAND : action);

    changed(call, hwnd);
    if (moved && expanding) {
        show_children(call, hwnd, handle);
    }
    user32_update_family(call, hwnd);
    if (!quiet) {
        (void) tell(call, hwnd, TVN_ITEMEXPANDEDA, told, 0, handle);
    }

    return true;
}

/* TVM_ENSUREVISIBLE: each collapsed item above expanded as TVM_EXPAND would, then the scroll. */
static bool ensure_visible(const GuiCall *call, uint32_t hwnd, uint32_t handle)
{
    for (;;) {
        const TreeView *view = tree_of(hwnd);

        if (view == NULL || gui_tree_item(view->tree, handle) == NULL) {
            return false;
        }

        /* The highest collapsed item above it, expanded first. */
        uint32_t closed = 0;

        for (uint32_t up = gui_tree_next(view->tree, handle, GUI_TVGN_PARENT); up != 0;
             up = gui_tree_next(view->tree, up, GUI_TVGN_PARENT)) {
            if ((gui_tree_item(view->tree, up)->state & GUI_TVIS_EXPANDED) == 0) {
                closed = up;
            }
        }
        if (closed == 0) {
            break;
        }
        if (!expand_as(call, hwnd, closed, GUI_TVE_EXPAND, false)) {
            return false;
        }

        view = tree_of(hwnd);
        if (view != NULL && gui_tree_item(view->tree, closed) != NULL &&
            (gui_tree_item(view->tree, closed)->state & GUI_TVIS_EXPANDED) == 0) {
            /* Nothing under it to show: the item cannot be made visible. */
            return false;
        }
    }

    TreeView *view = tree_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);

    if (view == NULL || window == NULL) {
        return false;
    }

    int32_t shown = visible_rows(window);

    if (gui_tree_ensure_visible(view->tree, handle, shown > 0 ? (uint32_t) shown : 1U)) {
        changed(call, hwnd);
    }

    return true;
}

static uint32_t on_create(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    VmSpace *space = process_space();

    for (uint32_t index = 0; window != NULL && space != NULL && index < TREE_CAPACITY; index++) {
        TreeView *view = &trees[index];

        if (view->hwnd != 0) {
            continue;
        }

        memset(view, 0, sizeof(*view));
        if (phys_allocate_aligned_range(space->allocator, sizeof(GuiTree), PHYS_FRAME_SIZE,
                                        &view->range) != PhysOk) {
            return 0xFFFFFFFFU;
        }
        view->allocator = space->allocator;
        view->tree = phys_to_virt(view->range.base);
        view->hwnd = hwnd;
        view->owner_pid = window->owner_pid;
        view->indent = TREE_INDENT;
        gui_tree_init(view->tree);

        return 0;
    }

    return 0xFFFFFFFFU;
}

/* The system's picture for one of the system image list's numbers. */
static const GfxIconImage *picture_of(int32_t image)
{
    switch (image) {
    case IMAGE_FOLDER_OPEN:
        return gfx_icon_system(GfxIconFolderOpen, TREE_IMAGE);
    case IMAGE_DRIVE:
        return gfx_icon_system(GfxIconDrive, TREE_IMAGE);
    case IMAGE_CD:
        return gfx_icon_system(GfxIconCdrom, TREE_IMAGE);
    case IMAGE_NETWORK:
        return gfx_icon_system(GfxIconNetwork, TREE_IMAGE);
    case IMAGE_BIN:
        return gfx_icon_system(GfxIconBin, TREE_IMAGE);
    case IMAGE_BIN_FULL:
        return gfx_icon_system(GfxIconBinFull, TREE_IMAGE);
    case IMAGE_DESKTOP:
        return gfx_icon_system(GfxIconDesktop, TREE_IMAGE);
    case IMAGE_COMPUTER:
        return gfx_icon_system(GfxIconComputer, TREE_IMAGE);
    default:
        return gfx_icon_system(GfxIconFolder, TREE_IMAGE);
    }
}

/* A point drawn, in client coordinates. */
static void dot(GfxSurface *surface, const GuiRegion *clip, const GuiWindow *window, int32_t x,
                int32_t y, GfxColor color)
{
    int32_t left = window->client.left + x;
    int32_t top = window->client.top + y;

    gui_paint_fill(surface, clip, (RECT) {left, top, left + 1, top + 1}, color);
}

/* Every other pixel down from @p top, to @p bottom inclusive. */
static void line_down(GfxSurface *surface, const GuiRegion *clip, const GuiWindow *window,
                      int32_t x, int32_t top, int32_t bottom, GfxColor color)
{
    for (int32_t y = top; y <= bottom; y += 2) {
        dot(surface, clip, window, x, y, color);
    }
}

/* Where an item's level starts: a level further in while the roots have lines or buttons. */
static int32_t level_left(const TreeView *view, uint32_t style, int32_t depth)
{
    bool root_column = (style & GUI_TVS_LINESATROOT) != 0 &&
                       (style & (GUI_TVS_HASLINES | GUI_TVS_HASBUTTONS)) != 0;

    return (depth + (root_column ? 1 : 0)) * view->indent;
}

/* An item's row: its lines, its button, its picture and its label. */
static void draw_row(GfxSurface *surface, const GuiRegion *clip, const GuiWindow *window,
                     const TreeView *view, const GfxFace *face, const GuiTreeRow *row, int32_t top)
{
    const GuiTree *tree = view->tree;
    const GuiTreeItem *item = gui_tree_item(tree, row->item);
    uint32_t style = window->style;
    int32_t depth = (int32_t) row->depth;
    int32_t picture = level_left(view, style, depth);
    int32_t middle = picture - view->indent + 8;
    int32_t centre = top + TREE_ROW_HEIGHT / 2;
    bool lined = (style & GUI_TVS_HASLINES) != 0 && middle >= 0;
    GfxColor shadow = gui_system_color(GUI_COLOR_BTNSHADOW);
    GfxColor ink = gui_system_color(GUI_COLOR_WINDOWTEXT);

    if (item == NULL) {
        return;
    }

    if (lined) {
        bool first = gui_tree_next(tree, row->item, GUI_TVGN_PREVIOUS) == 0 && depth == 0;
        bool more = gui_tree_next(tree, row->item, GUI_TVGN_NEXT) != 0;
        uint32_t up = gui_tree_next(tree, row->item, GUI_TVGN_PARENT);

        line_down(surface, clip, window, middle, first ? centre : top,
                  more ? top + TREE_ROW_HEIGHT - 1 : centre, shadow);
        for (int32_t x = middle; x < picture; x += 2) {
            dot(surface, clip, window, x, centre, shadow);
        }
        /* An ancestor with a sibling below has its line through this row. */
        for (int32_t level = depth - 1; up != 0;
             level--, up = gui_tree_next(tree, up, GUI_TVGN_PARENT)) {
            int32_t across = level_left(view, style, level) - view->indent + 8;

            if (across >= 0 && gui_tree_next(tree, up, GUI_TVGN_NEXT) != 0) {
                line_down(surface, clip, window, across, top, top + TREE_ROW_HEIGHT - 1, shadow);
            }
        }
    }

    if ((style & GUI_TVS_HASBUTTONS) != 0 && middle >= 0 && gui_tree_has_button(tree, row->item)) {
        RECT box = {window->client.left + middle - TREE_BUTTON_HALF,
                    window->client.top + centre - TREE_BUTTON_HALF,
                    window->client.left + middle + TREE_BUTTON_HALF + 1,
                    window->client.top + centre + TREE_BUTTON_HALF + 1};
        RECT inside = {box.left + 1, box.top + 1, box.right - 1, box.bottom - 1};
        RECT across = {window->client.left + middle - TREE_SIGN_HALF, window->client.top + centre,
                       window->client.left + middle + TREE_SIGN_HALF + 1,
                       window->client.top + centre + 1};

        gui_paint_fill(surface, clip, box, shadow);
        gui_paint_fill(surface, clip, inside, gui_system_color(GUI_COLOR_WINDOW));
        gui_paint_fill(surface, clip, across, ink);
        if ((item->state & GUI_TVIS_EXPANDED) == 0) {
            RECT down = {window->client.left + middle, window->client.top + centre - TREE_SIGN_HALF,
                         window->client.left + middle + 1,
                         window->client.top + centre + TREE_SIGN_HALF + 1};

            gui_paint_fill(surface, clip, down, ink);
        }
    }

    bool selected = (item->state & GUI_TVIS_SELECTED) != 0;
    const GfxIconImage *image = picture_of(selected ? item->selected_image : item->image);

    if (image != NULL) {
        gui_paint_icon(surface, clip, window->client.left + picture, window->client.top + top,
                       image);
    }

    uint32_t length = 0;
    const char *text = gui_tree_text(tree, row->item, &length);
    int32_t width = text != NULL ? gfx_text_width(face, text, length, NULL) : 0;
    int32_t label = picture + TREE_IMAGE + 3;
    RECT area = {window->client.left + label, window->client.top + top,
                 window->client.left + label + width + 2 * TREE_TEXT_MARGIN,
                 window->client.top + top + TREE_ROW_HEIGHT};
    int32_t text_y = top + (TREE_ROW_HEIGHT - gfx_face_height(face)) / 2;
    bool shown_selected = selected && focused(window->hwnd);
    GfxColor highlight = gui_system_color(GUI_COLOR_HIGHLIGHT);
    GfxColor highlight_text = gui_system_color(GUI_COLOR_HIGHLIGHTTEXT);

    if (shown_selected) {
        gui_paint_fill(surface, clip, area, highlight);
    }
    if (text != NULL && length != 0) {
        gui_paint_text(surface, clip, area.left + TREE_TEXT_MARGIN, window->client.top + text_y,
                       face, text, length, shown_selected ? highlight_text : ink, NULL);
    }
    if (shown_selected) {
        /* DrawFocusRect over the highlight: inverted where its dots are, black between them. */
        for (int32_t y = area.top; y < area.bottom; y++) {
            for (int32_t x = area.left; x < area.right; x++) {
                bool edge =
                    y == area.top || y == area.bottom - 1 || x == area.left || x == area.right - 1;
                int32_t parity = (x - window->client.left) + (y - window->client.top);

                if (edge) {
                    GfxColor over =
                        (parity & 1) == 0 ? (highlight ^ highlight_text) & 0xFFFFFFU : 0x000000U;

                    gui_paint_fill(surface, clip, (RECT) {x, y, x + 1, y + 1}, over);
                }
            }
        }
    }
}

static void draw_in(uint32_t hwnd, uint32_t hdc)
{
    const GuiWindow *window = user32_window(hwnd);
    const TreeView *view = tree_of(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();
    GuiRegion visible;

    if (window == NULL || view == NULL || dc == NULL || surface == NULL) {
        return;
    }

    user32_dc_drawing(dc, window->client);
    if (!user32_dc_visible(dc, window->client, &visible)) {
        return;
    }

    GuiTreeRow rows[GUI_TREE_ITEMS];
    uint32_t count = gui_tree_rows(view->tree, rows, GUI_TREE_ITEMS);
    int32_t shown = visible_rows(window) + 1;
    GfxFace face = user32_window_face(window);

    user32_draw_begin(&visible);
    gui_paint_fill(surface, &visible, window->client, gui_system_color(GUI_COLOR_WINDOW));
    for (int32_t at = 0; at < shown; at++) {
        uint32_t index = view->tree->top + (uint32_t) at;

        if (index >= count || index >= GUI_TREE_ITEMS) {
            break;
        }
        draw_row(surface, &visible, window, view, &face, &rows[index], at * TREE_ROW_HEIGHT);
    }
    user32_draw_end();
}

static uint32_t on_paint(const GuiCall *call, uint32_t hwnd)
{
    PAINTSTRUCT paint;
    uint32_t hdc = user32_begin_paint(call, hwnd, &paint);

    if (hdc != 0) {
        draw_in(hwnd, hdc);
        user32_end_paint(call, hdc);
    }

    return 0;
}

/* The client erased in the window's colour; its paint draws over the whole of it. */
static uint32_t on_erase(uint32_t hwnd, uint32_t hdc)
{
    const GuiWindow *window = user32_window(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();
    GuiRegion visible;

    if (window != NULL && dc != NULL && surface != NULL) {
        user32_dc_drawing(dc, window->client);
        if (user32_dc_visible(dc, window->client, &visible)) {
            user32_draw_begin(&visible);
            gui_paint_fill(surface, &visible, window->client, gui_system_color(GUI_COLOR_WINDOW));
            user32_draw_end();
        }
    }

    return TRUE;
}

/* What a program's TVITEMA asks to set, the text read from its memory. */
static bool read_new(const TreeItemA *given, GuiTreeNew *item, char *text)
{
    memset(item, 0, sizeof(*item));
    text[0] = '\0';
    if ((given->mask & TVIF_TEXT) != 0 && given->pszText != 0 && given->pszText != 0xFFFFFFFFU &&
        process_user_string(text, TREE_TEXT_MAX, (const char *) (uintptr_t) given->pszText) !=
            UserAccessOk) {
        return false;
    }
    item->text = text;
    item->text_length = (uint32_t) strlen(text);
    item->state = (given->mask & TVIF_STATE) != 0 ? given->state & given->stateMask : 0U;
    item->image = (given->mask & TVIF_IMAGE) != 0 ? given->iImage : 0;
    item->selected_image = (given->mask & TVIF_SELECTEDIMAGE) != 0 ? given->iSelectedImage : 0;
    item->children = (given->mask & TVIF_CHILDREN) != 0 ? given->cChildren : 0;
    item->param = (given->mask & TVIF_PARAM) != 0 ? given->lParam : 0U;

    return true;
}

uint32_t user32_tree_insert(const GuiCall *call, uint32_t hwnd, uint32_t parent, uint32_t after,
                            const GuiTreeNew *item)
{
    TreeView *view = tree_of(hwnd);
    uint32_t handle = view != NULL ? gui_tree_insert(view->tree, parent, after, item) : 0U;

    if (handle != 0) {
        changed(call, hwnd);
    }

    return handle;
}

static uint32_t on_insert(const GuiCall *call, uint32_t hwnd, uint32_t address)
{
    TreeInsertA given;
    GuiTreeNew item;
    char text[TREE_TEXT_MAX];

    if (!process_copy_in(&given, (const void *) (uintptr_t) address, sizeof(given)) ||
        !read_new(&given.item, &item, text)) {
        return 0;
    }

    return user32_tree_insert(call, hwnd, given.hParent, given.hInsertAfter, &item);
}

/* Each item under @p handle, the deepest first, then the item; how many there were. */
static uint32_t collect(const GuiTree *tree, uint32_t handle, uint32_t *out, uint32_t capacity,
                        uint32_t count)
{
    for (uint32_t child = gui_tree_next(tree, handle, GUI_TVGN_CHILD); child != 0;
         child = gui_tree_next(tree, child, GUI_TVGN_NEXT)) {
        count = collect(tree, child, out, capacity, count);
    }
    if (count < capacity) {
        out[count] = handle;
    }

    return count + 1U;
}

/* TVM_DELETEITEM: the parent told of each item that goes (TVN_DELETEITEMA), then they go. */
static uint32_t on_delete(const GuiCall *call, uint32_t hwnd, uint32_t handle)
{
    uint32_t going[GUI_TREE_ITEMS];
    uint32_t count = 0;
    const TreeView *view = tree_of(hwnd);

    if (view == NULL) {
        return FALSE;
    }
    if (handle == 0 || handle == GUI_TVI_ROOT) {
        for (uint32_t root = gui_tree_next(view->tree, 0, GUI_TVGN_ROOT); root != 0;
             root = gui_tree_next(view->tree, root, GUI_TVGN_NEXT)) {
            count = collect(view->tree, root, going, GUI_TREE_ITEMS, count);
        }
    } else if (gui_tree_item(view->tree, handle) != NULL) {
        count = collect(view->tree, handle, going, GUI_TREE_ITEMS, 0);
    } else {
        return FALSE;
    }
    for (uint32_t index = 0; index < count && index < GUI_TREE_ITEMS; index++) {
        (void) tell(call, hwnd, TVN_DELETEITEMA, 0, going[index], 0);
    }

    TreeView *after = tree_of(hwnd);

    if (after == NULL || !gui_tree_delete(after->tree, handle)) {
        return FALSE;
    }
    scroll_to(call, hwnd, (int32_t) after->tree->top);
    changed(call, hwnd);

    return TRUE;
}

/* TVM_GETITEMA: the fields the mask names, written into the program's TVITEMA. */
static uint32_t on_get_item(uint32_t hwnd, uint32_t address)
{
    const TreeView *view = tree_of(hwnd);
    TreeItemA asked;

    if (view == NULL ||
        !process_copy_in(&asked, (const void *) (uintptr_t) address, sizeof(asked))) {
        return FALSE;
    }

    const GuiTreeItem *item = gui_tree_item(view->tree, asked.hItem);

    if (item == NULL) {
        return FALSE;
    }
    if ((asked.mask & TVIF_STATE) != 0) {
        asked.state = item->state & asked.stateMask;
    }
    if ((asked.mask & TVIF_IMAGE) != 0) {
        asked.iImage = item->image;
    }
    if ((asked.mask & TVIF_SELECTEDIMAGE) != 0) {
        asked.iSelectedImage = item->selected_image;
    }
    if ((asked.mask & TVIF_CHILDREN) != 0) {
        asked.cChildren = item->first_child != 0 && item->children == 0 ? 1 : item->children;
    }
    if ((asked.mask & TVIF_PARAM) != 0) {
        asked.lParam = item->param;
    }
    if ((asked.mask & TVIF_TEXT) != 0 && asked.pszText != 0 && asked.cchTextMax > 0) {
        char text[TREE_TEXT_MAX];
        uint32_t length = 0;
        const char *kept = gui_tree_text(view->tree, asked.hItem, &length);
        uint32_t room = (uint32_t) asked.cchTextMax - 1U;

        if (length > room) {
            length = room;
        }
        if (length > TREE_TEXT_MAX - 1U) {
            length = TREE_TEXT_MAX - 1U;
        }
        memcpy(text, kept, length);
        text[length] = '\0';
        if (!process_copy_out((void *) (uintptr_t) asked.pszText, text, length + 1U)) {
            return FALSE;
        }
    }

    return process_copy_out((void *) (uintptr_t) address, &asked, sizeof(asked)) ? TRUE : FALSE;
}

/* TVM_SETITEMA: the fields the mask names; the caret's bit stays the caret's. */
static uint32_t on_set_item(const GuiCall *call, uint32_t hwnd, uint32_t address)
{
    TreeView *view = tree_of(hwnd);
    TreeItemA given;
    GuiTreeNew item;
    char text[TREE_TEXT_MAX];

    if (view == NULL ||
        !process_copy_in(&given, (const void *) (uintptr_t) address, sizeof(given)) ||
        gui_tree_item(view->tree, given.hItem) == NULL || !read_new(&given, &item, text)) {
        return FALSE;
    }
    if ((given.mask & TVIF_TEXT) != 0 &&
        !gui_tree_set_text(view->tree, given.hItem, text, item.text_length)) {
        return FALSE;
    }
    if ((given.mask & TVIF_STATE) != 0) {
        (void) gui_tree_set_state(view->tree, given.hItem, given.state, given.stateMask);
    }
    (void) gui_tree_set_fields(
        view->tree, given.hItem, (given.mask & TVIF_IMAGE) != 0 ? &given.iImage : NULL,
        (given.mask & TVIF_SELECTEDIMAGE) != 0 ? &given.iSelectedImage : NULL,
        (given.mask & TVIF_CHILDREN) != 0 ? &given.cChildren : NULL,
        (given.mask & TVIF_PARAM) != 0 ? &given.lParam : NULL);
    changed(call, hwnd);

    return TRUE;
}

/* Each visible row's label width, from the view's top, for a hit test. */
static uint32_t label_widths(const TreeView *view, const GuiWindow *window, int32_t *widths,
                             uint32_t capacity)
{
    GuiTreeRow rows[GUI_TREE_ITEMS];
    uint32_t count = gui_tree_rows(view->tree, rows, GUI_TREE_ITEMS);
    GfxFace face = user32_window_face(window);
    uint32_t used = 0;

    for (uint32_t index = view->tree->top;
         index < count && index < GUI_TREE_ITEMS && used < capacity; index++) {
        uint32_t length = 0;
        const char *text = gui_tree_text(view->tree, rows[index].item, &length);

        widths[used++] = text != NULL ? gfx_text_width(&face, text, length, NULL) : 0;
    }

    return used;
}

/* The item under a client point, and what of it (TVHT_). */
static uint32_t hit(uint32_t hwnd, int32_t x, int32_t y, uint32_t *flags_out)
{
    const TreeView *view = tree_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);
    int32_t widths[GUI_TREE_ITEMS];

    *flags_out = GUI_TVHT_NOWHERE;
    if (view == NULL || window == NULL) {
        return 0;
    }

    uint32_t count = label_widths(view, window, widths, GUI_TREE_ITEMS);
    RECT client = {0, 0, window->client.right - window->client.left,
                   window->client.bottom - window->client.top};
    GuiTreeMetrics metrics = metrics_of(view);

    return gui_tree_hit(view->tree, &metrics, window->style, widths, count, x, y, client,
                        flags_out);
}

static uint32_t on_hit_test(uint32_t hwnd, uint32_t address)
{
    TreeHitA asked;

    if (!process_copy_in(&asked, (const void *) (uintptr_t) address, sizeof(asked))) {
        return 0;
    }
    asked.hItem = hit(hwnd, asked.pt.x, asked.pt.y, &asked.flags);

    return process_copy_out((void *) (uintptr_t) address, &asked, sizeof(asked)) ? asked.hItem : 0U;
}

/*
 * TVM_GETITEMRECT: the item named in the RECT's first DWORD, its label's
 * rectangle (wParam TRUE) or its row's across the client; FALSE for an item
 * not on a visible row.
 */
static uint32_t on_item_rect(uint32_t hwnd, uint32_t label_only, uint32_t address)
{
    const TreeView *view = tree_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);
    DWORD handle = 0;
    RECT rect;

    if (view == NULL || window == NULL ||
        !process_copy_in(&handle, (const void *) (uintptr_t) address, sizeof(handle))) {
        return FALSE;
    }

    uint32_t length = 0;
    const char *text = gui_tree_text(view->tree, handle, &length);
    GfxFace face = user32_window_face(window);
    GuiTreeMetrics metrics = metrics_of(view);

    if (text == NULL || !gui_tree_label_rect(view->tree, &metrics, window->style, handle,
                                             gfx_text_width(&face, text, length, NULL), &rect)) {
        return FALSE;
    }
    if (label_only == 0) {
        rect.left = 0;
        rect.right = window->client.right - window->client.left;
    }

    return process_copy_out((void *) (uintptr_t) address, &rect, sizeof(rect)) ? TRUE : FALSE;
}

static uint32_t on_select(const GuiCall *call, uint32_t hwnd, uint32_t relation, uint32_t handle)
{
    TreeView *view = tree_of(hwnd);

    if (view == NULL) {
        return FALSE;
    }
    switch (relation) {
    case GUI_TVGN_CARET:
        return select_as(call, hwnd, handle, TVC_UNKNOWN) ? TRUE : FALSE;
    case GUI_TVGN_FIRSTVISIBLE: {
        int32_t row = gui_tree_row_of(view->tree, handle);

        if (row < 0) {
            return FALSE;
        }
        scroll_to(call, hwnd, row);
        return TRUE;
    }
    case GUI_TVGN_DROPHILITE:
        /* Nothing here drags, so nothing is shown as a drop target (PROVISIONAL). */
        return handle == 0 || gui_tree_item(view->tree, handle) != NULL ? TRUE : FALSE;
    default:
        return FALSE;
    }
}

/*
 * A press takes the focus; on a button it expands or collapses the item, on
 * its picture or label it selects it (TVC_BYMOUSE).
 */
static uint32_t on_press(const GuiCall *call, uint32_t hwnd, uint32_t lparam, bool twice)
{
    int32_t x = (int32_t) (int16_t) (lparam & 0xFFFFU);
    int32_t y = (int32_t) (int16_t) (lparam >> 16);
    uint32_t flags = 0;
    uint32_t handle;

    if (!focused(hwnd)) {
        user32_set_focus(call, hwnd);
    }
    handle = hit(hwnd, x, y, &flags);
    if (handle == 0) {
        return 0;
    }
    if (flags == GUI_TVHT_ONITEMBUTTON) {
        (void) expand_as(call, hwnd, handle, GUI_TVE_TOGGLE, true);
        return 0;
    }
    if ((flags & (GUI_TVHT_ONITEMICON | GUI_TVHT_ONITEMLABEL)) != 0) {
        if (twice) {
            tell_plain(call, hwnd, NM_DBLCLK);
            (void) expand_as(call, hwnd, handle, GUI_TVE_TOGGLE, true);
        } else {
            (void) select_as(call, hwnd, handle, TVC_BYMOUSE);
            tell_plain(call, hwnd, NM_CLICK);
        }
    }

    return 0;
}

static uint32_t on_key(const GuiCall *call, uint32_t hwnd, uint32_t vk, uint32_t lparam)
{
    tell_key(call, hwnd, vk, lparam);

    const TreeView *view = tree_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);

    if (view == NULL || window == NULL) {
        return 0;
    }
    if (vk == VK_RETURN) {
        tell_plain(call, hwnd, NM_RETURN);
        return 0;
    }

    uint32_t expand_item = 0;
    uint32_t expand_action = 0;
    int32_t shown = visible_rows(window);
    uint32_t target = gui_tree_key(view->tree, vk, shown > 0 ? (uint32_t) shown : 1U, &expand_item,
                                   &expand_action);

    if (expand_item != 0) {
        (void) expand_as(call, hwnd, expand_item, expand_action, true);
    }
    if (target != 0) {
        (void) select_as(call, hwnd, target, TVC_BYKEYBOARD);
    }

    return 0;
}

/* From Wine's LISTBOX_HandleVScroll (user32/listbox.c), changed November 2026. */
static uint32_t on_scroll(const GuiCall *call, uint32_t hwnd, uint32_t wparam)
{
    const TreeView *view = tree_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);

    if (view == NULL || window == NULL) {
        return 0;
    }

    int32_t top = (int32_t) view->tree->top;
    int32_t shown = visible_rows(window);
    int32_t page = shown > 1 ? shown - 1 : 1;

    switch (wparam & 0xFFFFU) {
    case GUI_SB_LINEUP:
        top--;
        break;
    case GUI_SB_LINEDOWN:
        top++;
        break;
    case GUI_SB_PAGEUP:
        top -= page;
        break;
    case GUI_SB_PAGEDOWN:
        top += page;
        break;
    case GUI_SB_THUMBTRACK:
    case GUI_SB_THUMBPOSITION:
        top = (int32_t) (int16_t) (wparam >> 16);
        break;
    case GUI_SB_TOP:
        top = 0;
        break;
    case GUI_SB_BOTTOM:
        top = (int32_t) gui_tree_rows(view->tree, NULL, 0);
        break;
    default:
        return 0;
    }
    scroll_to(call, hwnd, top);

    return 0;
}

/*
 * The wheel moves the view by items and leaves the caret, answering 1 whatever
 * moved (PROVISIONAL).
 * Introduced in Windows NT 4.0; not in Windows 95.
 */
static uint32_t on_wheel(const GuiCall *call, uint32_t hwnd, uint32_t wparam, uint32_t lparam)
{
    const TreeView *view = tree_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);
    int32_t steps;

    if (view == NULL || window == NULL) {
        return 0;
    }
    if (!user32_wheel_steps(wparam, visible_rows(window), &steps)) {
        return user32_def_window_proc(call, hwnd, WM_MOUSEWHEEL, wparam, lparam);
    }
    scroll_to(call, hwnd, (int32_t) view->tree->top + steps);

    return 1;
}

/*
 * The focus shows the caret's label highlighted; a tree with no caret
 * selects its first visible item as it gains the focus (85R:42, REGEDIT's
 * form: BFFM_SELCHANGED after BFFM_INITIALIZED).
 */
static uint32_t on_focus(const GuiCall *call, uint32_t hwnd, bool gained)
{
    const TreeView *view = tree_of(hwnd);

    invalidate(hwnd);
    if (gained && view != NULL && gui_tree_next(view->tree, 0, GUI_TVGN_CARET) == 0) {
        uint32_t first = gui_tree_next(view->tree, 0, GUI_TVGN_FIRSTVISIBLE);

        if (first != 0) {
            (void) select_as(call, hwnd, first, TVC_UNKNOWN);
        }
    }
    tell_plain(call, hwnd, gained ? NM_SETFOCUS : NM_KILLFOCUS);

    return 0;
}

bool user32_tree_select(const GuiCall *call, uint32_t hwnd, uint32_t item)
{
    return select_as(call, hwnd, item, TVC_UNKNOWN);
}

bool user32_tree_expand(const GuiCall *call, uint32_t hwnd, uint32_t item, uint32_t action)
{
    return expand_as(call, hwnd, item, action, false);
}

uint32_t user32_tree_next(uint32_t hwnd, uint32_t item, uint32_t relation)
{
    const TreeView *view = tree_of(hwnd);

    return view != NULL ? gui_tree_next(view->tree, item, relation) : 0U;
}

bool user32_tree_param(uint32_t hwnd, uint32_t item, uint32_t *param_out)
{
    const TreeView *view = tree_of(hwnd);
    const GuiTreeItem *found = view != NULL ? gui_tree_item(view->tree, item) : NULL;

    if (found == NULL) {
        return false;
    }
    *param_out = found->param;

    return true;
}

static uint32_t count_items(const GuiTree *tree)
{
    uint32_t count = 0;

    for (uint32_t index = 0; index < GUI_TREE_ITEMS; index++) {
        count += tree->items[index].used ? 1U : 0U;
    }

    return count;
}

/*
 * The messages nothing here sends answer as COMCTL32's would with nothing to
 * do (PROVISIONAL): sorting, label edits and drag images among them.
 */
uint32_t user32_tree_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                               uint32_t wparam, uint32_t lparam)
{
    TreeView *view = tree_of(hwnd);

    switch (message) {
    case WM_CREATE:
        return on_create(hwnd);
    case WM_PAINT:
        return on_paint(call, hwnd);
    case WM_ERASEBKGND:
        return on_erase(hwnd, wparam);
    case WM_SETFONT:
        user32_set_window_font(hwnd, wparam, lparam != 0);
        return 0;
    case WM_GETFONT:
        return user32_window_font(hwnd);
    case WM_SIZE:
        update_bar(call, hwnd);
        return 0;
    case WM_SETFOCUS:
        return on_focus(call, hwnd, true);
    case WM_KILLFOCUS:
        return on_focus(call, hwnd, false);
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_KEYDOWN:
        return on_key(call, hwnd, wparam, lparam);
    case WM_LBUTTONDOWN:
        return on_press(call, hwnd, lparam, false);
    case WM_LBUTTONDBLCLK:
        return on_press(call, hwnd, lparam, true);
    case WM_VSCROLL:
        return on_scroll(call, hwnd, wparam);
    case WM_MOUSEWHEEL:
        return on_wheel(call, hwnd, wparam, lparam);
    case TVM_INSERTITEMA:
        return on_insert(call, hwnd, lparam);
    case TVM_DELETEITEM:
        return on_delete(call, hwnd, lparam);
    case TVM_EXPAND:
        return expand_as(call, hwnd, lparam, wparam, false) ? TRUE : FALSE;
    case TVM_GETITEMRECT:
        return on_item_rect(hwnd, wparam, lparam);
    case TVM_GETCOUNT:
        return view != NULL ? count_items(view->tree) : 0U;
    case TVM_GETINDENT:
        return view != NULL ? (uint32_t) view->indent : 0U;
    case TVM_SETINDENT:
        if (view != NULL) {
            view->indent = (int32_t) wparam;
            changed(call, hwnd);
        }
        return 0;
    case TVM_GETIMAGELIST:
        return view != NULL && (wparam == TVSIL_NORMAL || wparam == TVSIL_STATE)
                   ? view->images[wparam / 2U]
                   : 0U;
    case TVM_SETIMAGELIST: {
        if (view == NULL || (wparam != TVSIL_NORMAL && wparam != TVSIL_STATE)) {
            return 0;
        }

        uint32_t before = view->images[wparam / 2U];

        view->images[wparam / 2U] = lparam;
        return before;
    }
    case TVM_GETNEXTITEM:
        return view != NULL ? gui_tree_next(view->tree, lparam, wparam) : 0U;
    case TVM_SELECTITEM:
        return on_select(call, hwnd, wparam, lparam);
    case TVM_GETITEMA:
        return on_get_item(hwnd, lparam);
    case TVM_SETITEMA:
        return on_set_item(call, hwnd, lparam);
    case TVM_GETVISIBLECOUNT: {
        const GuiWindow *window = user32_window(hwnd);

        return window != NULL ? (uint32_t) visible_rows(window) : 0U;
    }
    case TVM_HITTEST:
        return on_hit_test(hwnd, lparam);
    case TVM_ENSUREVISIBLE:
        return ensure_visible(call, hwnd, lparam) ? TRUE : FALSE;
    default:
        if (message >= 0x1100U && message < 0x1200U) {
            return 0;
        }
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}
