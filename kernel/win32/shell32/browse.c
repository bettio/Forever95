/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* STYLE EXCEPTION: entry points keep the Windows spelling of the API they
 * implement, so the export table and the implementation read alike.
 */

/*
 * SHBrowseForFolderA (#209, and #208 under its name without the A; ADR-240): a
 * box with a title, a status line, a tree of the shell's namespace, OK and
 * Cancel, run as a system box over its owner. What run 11 measured of it (85R,
 * 98F, BF01-BF04, SR12) and this box keeps:
 * - "Browse for Folder", or "Browse for Computer" with BIF_BROWSEFORCOMPUTER;
 *   the status line hidden without BIF_STATUSTEXT, the tree then taking its
 *   place; the box at the owner's client corner as a template places it,
 *   pulled up and left to end inside the work area less 4 below;
 * - the folder form, rooted at the Desktop: the Desktop, My Computer with the
 *   drives under it, and the Recycle Bin, My Computer selected and expanded;
 *   two BFFM_SELCHANGED, then BFFM_INITIALIZED (98F:9);
 * - Network Neighborhood's form, REGEDIT's (pidlRoot CSIDL_NETWORK), as
 *   Windows 95 shows it under NoNetHood: one item with no label and nothing
 *   under it (R47), selected only as the tree takes the focus, after
 *   BFFM_INITIALIZED (85R:42);
 * - OK enabled only on an item the flags let it answer: a folder of the file
 *   system for BIF_RETURNONLYFSDIRS, a computer for BIF_BROWSEFORCOMPUTER;
 * - BFFM_SETSTATUSTEXTA sets the status line even while it is hidden,
 *   BFFM_ENABLEOK enables OK by lParam alone, BFFM_SETSELECTIONA selects what
 *   it names if it can; each answers 0 (98F:7-8, 46-60);
 * - OK answers the item's list in a block SHFree frees, its display name and
 *   its picture's number; Cancel answers NULL and writes nothing (85R:42-44).
 *
 * The shell's namespace is shown as hand.shell shows it: My Computer with the
 * drives there are, and the Recycle Bin; no Network Neighborhood, Control
 * Panel, Printers, Dial-Up Networking or CD-ROM drive.
 */

#include "shell32.h"

#include <stddef.h>

#include "gui_gateway.h"
#include "gui_tree.h"
#include "idlist.h"
#include "kernel32.h"
#include "libk.h"
#include "process.h"
#include "thread.h"
#include "user32_internal.h"
#include "user_access.h"

#define BIF_RETURNONLYFSDIRS 0x0001U
#define BIF_STATUSTEXT 0x0004U
#define BIF_RETURNFSANCESTORS 0x0008U
#define BIF_BROWSEFORCOMPUTER 0x1000U
#define BIF_BROWSEFORPRINTER 0x2000U

#define BFFM_INITIALIZED 1U
#define BFFM_SELCHANGED 2U
#define BFFM_SETSTATUSTEXTA (WM_USER + 100U)
#define BFFM_ENABLEOK (WM_USER + 101U)
#define BFFM_SETSELECTIONA (WM_USER + 102U)

#define CSIDL_DESKTOP 0x00U
#define CSIDL_BITBUCKET 0x0AU
#define CSIDL_DRIVES 0x11U
#define CSIDL_NETWORK 0x12U

#define TVN_SELCHANGEDA 0xFFFFFE6EU

/* The box's controls. */
#define ID_TREE 14145U
#define ID_TITLE 14146U
#define ID_STATUS 14147U

/* The box's styles, and its tree's (85R:17, 25). */
#define BROWSE_STYLE 0x04C820C4U
#define BROWSE_EX_STYLE 0x00010501U
#define WS_GROUP 0x00020000U
#define WS_TABSTOP 0x00010000U
#define BS_DEFPUSHBUTTON 0x00000001U
#define TREE_STYLE (WS_TABSTOP | GUI_TVS_HASBUTTONS | GUI_TVS_HASLINES | GUI_TVS_LINESATROOT)

/* The status line is hidden: the third of the box's items. */
#define STATUS_ITEM 1U

/* The work area's bottom the box keeps above (98F:30: 476 of 480). */
#define BROWSE_BOTTOM_GAP 4

#define BROWSE_NODES 32U
#define BROWSE_LIST_MAX 1024U
#define BROWSE_TEXT_MAX 260U

/* The system image list's numbers Windows 95 gives the items (85R:35-88). */
#define IMAGE_DRIVE 8
#define IMAGE_NETWORK 17
#define IMAGE_BIN 32
#define IMAGE_DESKTOP 34
#define IMAGE_COMPUTER 48

/* BROWSEINFOA, as a program lays it out. */
typedef struct
{
    DWORD hwndOwner;
    DWORD pidlRoot;
    DWORD pszDisplayName;
    DWORD lpszTitle;
    DWORD ulFlags;
    DWORD lpfn;
    DWORD lParam;
    int32_t iImage;
} BrowseInfoA;

_Static_assert(sizeof(BrowseInfoA) == 32, "BROWSEINFOA is 32 bytes");

typedef enum
{
    BrowseDesktop,
    BrowseComputer,
    BrowseDrive,
    BrowseBin,
    BrowseNetwork
} browse_kind_t;

/* An item the box put in its tree: what it names, and its handle there. */
typedef struct
{
    browse_kind_t kind;
    char drive;
    uint32_t item;
} BrowseNode;

typedef struct
{
    BrowseInfoA info;
    /* Where the program's BROWSEINFOA is, which OK writes iImage into. */
    uint32_t address;
    /* The root's kind, and its drive for a drive's; whether the program named it NULL. */
    browse_kind_t root;
    char root_drive;
    bool root_null;
    /* The form could be shown: a root this box knows. */
    bool known;
    BrowseNode nodes[BROWSE_NODES];
    uint32_t count;
    uint32_t box;
    uint32_t tree;
    /* The node OK took, its index + 1; 0 for none. */
    uint32_t chosen;
} Browse;

static const char *display_name(const BrowseNode *node, char *out)
{
    switch (node->kind) {
    case BrowseDesktop:
        return "Desktop";
    case BrowseComputer:
        return "My Computer";
    case BrowseBin:
        return "Recycle Bin";
    case BrowseNetwork:
        /* Under NoNetHood, NETWORK's display name is empty (85T:315-317). */
        return "";
    case BrowseDrive:
    default:
        /* No label is read: " (C:)" with its leading space (PROVISIONAL past C:). */
        out[0] = ' ';
        out[1] = '(';
        out[2] = node->drive;
        out[3] = ':';
        out[4] = ')';
        out[5] = '\0';
        return out;
    }
}

static int32_t image_of(browse_kind_t kind)
{
    switch (kind) {
    case BrowseDesktop:
        return IMAGE_DESKTOP;
    case BrowseComputer:
        return IMAGE_COMPUTER;
    case BrowseBin:
        return IMAGE_BIN;
    case BrowseNetwork:
        return IMAGE_NETWORK;
    case BrowseDrive:
    default:
        return IMAGE_DRIVE;
    }
}

/* A node's list: a CSIDL's for the shell's own items, My Computer's and the drive's for a drive. */
static uint32_t list_of(const BrowseNode *node, uint8_t *out, uint32_t capacity)
{
    uint32_t size = 0;

    switch (node->kind) {
    case BrowseDesktop:
        (void) shell32_special_list(CSIDL_DESKTOP, out, capacity, &size);
        return size;
    case BrowseComputer:
        (void) shell32_special_list(CSIDL_DRIVES, out, capacity, &size);
        return size;
    case BrowseBin:
        (void) shell32_special_list(CSIDL_BITBUCKET, out, capacity, &size);
        return size;
    case BrowseNetwork:
        (void) shell32_special_list(CSIDL_NETWORK, out, capacity, &size);
        return size;
    case BrowseDrive:
    default:
        return idlist_build(node->drive, NULL, 0, IdListNamesFound, out, capacity);
    }
}

/* Whether OK may answer the node, as the flags ask. */
static bool fits(const Browse *browse, const BrowseNode *node)
{
    uint32_t flags = browse->info.ulFlags;

    if (node == NULL) {
        return false;
    }
    if ((flags & (BIF_BROWSEFORCOMPUTER | BIF_BROWSEFORPRINTER)) != 0) {
        /* No computer and no printer is ever shown here. */
        return false;
    }
    if ((flags & BIF_RETURNONLYFSDIRS) != 0) {
        return node->kind == BrowseDesktop || node->kind == BrowseDrive;
    }
    if ((flags & BIF_RETURNFSANCESTORS) != 0) {
        /* PROVISIONAL: My Computer counts as an ancestor of the file system's folders. */
        return node->kind != BrowseBin && node->kind != BrowseNetwork;
    }

    return true;
}

static const BrowseNode *node_of_item(const Browse *browse, uint32_t item)
{
    uint32_t param = 0;

    if (item == 0 || !user32_tree_param(browse->tree, item, &param) || param == 0 ||
        param > browse->count) {
        return NULL;
    }

    return &browse->nodes[param - 1];
}

/* An item for a node, under @p parent, last of its siblings; its node, or NULL when full. */
static BrowseNode *add_node(const GuiCall *call, Browse *browse, uint32_t parent,
                            browse_kind_t kind, char drive, bool children)
{
    char name[8];

    if (browse->count == BROWSE_NODES) {
        return NULL;
    }

    BrowseNode *node = &browse->nodes[browse->count];

    node->kind = kind;
    node->drive = drive;

    const char *text = display_name(node, name);
    GuiTreeNew item = {
        .text = text,
        .text_length = (uint32_t) strlen(text),
        .image = image_of(kind),
        .selected_image = image_of(kind),
        .children = children ? 1 : 0,
        .param = browse->count + 1U,
    };

    node->item = user32_tree_insert(call, browse->tree, parent, GUI_TVI_LAST, &item);
    if (node->item == 0) {
        return NULL;
    }
    browse->count++;

    return node;
}

/* The drives there are, under My Computer: C:, and every letter a server offers. */
static void add_drives(const GuiCall *call, Browse *browse, uint32_t computer)
{
    DWORD drives = k32_GetLogicalDrives();

    for (char letter = 'A'; letter <= 'Z'; letter++) {
        if ((drives & (1U << (letter - 'A'))) != 0) {
            (void) add_node(call, browse, computer, BrowseDrive, letter, true);
        }
    }
}

static void enable_ok(const GuiCall *call, const Browse *browse, bool enabled)
{
    (void) user32_enable_window(call, user32_dialog_item(browse->box, IDOK), enabled);
}

/* The program's callback, if it gave one; @p list its argument's bytes, or none. */
static void call_back(const GuiCall *call, const Browse *browse, uint32_t message,
                      const uint8_t *list, uint32_t size)
{
    uint32_t block = 0;
    uint32_t result = 0;

    if (browse->info.lpfn == 0) {
        return;
    }
    if (list != NULL && size != 0) {
        block = shell32_malloc_alloc(size);
        if (block == 0 || !process_copy_out((void *) (uintptr_t) block, list, size)) {
            shell32_malloc_free(block);
            return;
        }
    }

    uint32_t arguments[4] = {browse->box, message, block, browse->info.lParam};

    (void) gui_gateway_call_procedure(call, browse->info.lpfn, arguments, 4, &result);
    shell32_malloc_free(block);
}

/*
 * The selection changed: OK follows it, then the program is told with the
 * item's list. The Desktop the program named NULL is told as NULL, which no
 * path is read from (98F:9: both of the folder form's first two virtual).
 */
static void selection_changed(const GuiCall *call, Browse *browse, uint32_t item)
{
    const BrowseNode *node = node_of_item(browse, item);
    uint8_t list[BROWSE_LIST_MAX];
    uint32_t size = 0;

    enable_ok(call, browse, fits(browse, node));
    if (node != NULL && !(node->kind == BrowseDesktop && browse->root_null)) {
        size = list_of(node, list, sizeof(list));
    }
    call_back(call, browse, BFFM_SELCHANGED, size != 0 ? list : NULL, size);
}

/* The node a BFFM_SETSELECTIONA names: a path's drive root, or a list's bytes. */
static const BrowseNode *named_node(const Browse *browse, uint32_t by_path, uint32_t lparam)
{
    uint8_t wanted[BROWSE_LIST_MAX];
    uint8_t list[BROWSE_LIST_MAX];
    uint32_t wanted_size = 0;

    if (by_path != 0) {
        char path[BROWSE_TEXT_MAX];

        if (lparam == 0 || process_user_string(path, sizeof(path),
                                               (const char *) (uintptr_t) lparam) != UserAccessOk) {
            return NULL;
        }

        size_t length = strlen(path);

        /* A drive's root, "C:\" or "C:" (PROVISIONAL: folders are not in the tree). */
        if (!((length == 2 || (length == 3 && path[2] == '\\')) && path[1] == ':')) {
            return NULL;
        }
        for (uint32_t index = 0; index < browse->count; index++) {
            const BrowseNode *node = &browse->nodes[index];
            char letter = path[0] >= 'a' && path[0] <= 'z' ? (char) (path[0] - 'a' + 'A') : path[0];

            if (node->kind == BrowseDrive && node->drive == letter) {
                return node;
            }
        }
        return NULL;
    }
    if (lparam == 0) {
        return NULL;
    }
    wanted_size = shell32_read_list(lparam, wanted, sizeof(wanted));
    for (uint32_t index = 0; wanted_size != 0 && index < browse->count; index++) {
        const BrowseNode *node = &browse->nodes[index];
        uint32_t size = list_of(node, list, sizeof(list));

        if (size == wanted_size && memcmp(list, wanted, size) == 0) {
            return node;
        }
    }

    return NULL;
}

static bool browse_message(const GuiCall *call, uint32_t box, uint32_t message, uint32_t wparam,
                           uint32_t lparam, void *context, uint32_t *result_out)
{
    Browse *browse = context;
    DWORD header[3];

    (void) box;
    *result_out = 0;
    switch (message) {
    case WM_NOTIFY:
        if (wparam != ID_TREE ||
            !process_copy_in(header, (const void *) (uintptr_t) lparam, sizeof(header))) {
            return false;
        }
        if (header[2] == TVN_SELCHANGEDA) {
            uint32_t item = user32_tree_next(browse->tree, 0, GUI_TVGN_CARET);

            selection_changed(call, browse, item);
        }
        return true;
    case BFFM_SETSTATUSTEXTA:
        (void) user32_send(call, user32_dialog_item(browse->box, ID_STATUS), WM_SETTEXT, 0, lparam,
                           NULL);
        return true;
    case BFFM_ENABLEOK:
        enable_ok(call, browse, lparam != 0);
        return true;
    case BFFM_SETSELECTIONA: {
        const BrowseNode *node = named_node(browse, wparam, lparam);

        if (node != NULL) {
            (void) user32_tree_select(call, browse->tree, node->item);
        }
        return true;
    }
    default:
        return false;
    }
}

/* OK takes the caret's item, if OK may answer it. */
static bool browse_command(const GuiCall *call, uint32_t box, uint32_t id, uint32_t code,
                           void *context)
{
    Browse *browse = context;

    (void) call;
    (void) code;
    if (id != IDOK) {
        return false;
    }

    const BrowseNode *node =
        node_of_item(browse, user32_tree_next(browse->tree, 0, GUI_TVGN_CARET));
    const GuiWindow *ok = user32_window(user32_dialog_item(box, IDOK));

    if (node != NULL && ok != NULL && (ok->style & WS_DISABLED) == 0) {
        browse->chosen = (uint32_t) (node - browse->nodes) + 1U;
        user32_box_end(box, IDOK);
    }

    return true;
}

/* A child's place in its parent's client. */
static RECT client_rect_of(uint32_t parent, uint32_t child)
{
    const GuiWindow *outer = user32_window(parent);
    const GuiWindow *inner = user32_window(child);
    RECT rect = {0, 0, 0, 0};

    if (outer != NULL && inner != NULL) {
        rect.left = inner->window.left - outer->client.left;
        rect.top = inner->window.top - outer->client.top;
        rect.right = inner->window.right - outer->client.left;
        rect.bottom = inner->window.bottom - outer->client.top;
    }

    return rect;
}

/*
 * Without BIF_STATUSTEXT the tree takes the status line's place, its bottom
 * kept (85R:25: 11,44,307,250 under the title, where the template puts it at
 * 68); the box ends inside the work area less 4 below, moved up and left as
 * far as it must (98F:30, owner at 400,300: 316,145).
 */
static void lay_out(const GuiCall *call, Browse *browse)
{
    if ((browse->info.ulFlags & BIF_STATUSTEXT) == 0) {
        RECT status = client_rect_of(browse->box, user32_dialog_item(browse->box, ID_STATUS));
        RECT tree = client_rect_of(browse->box, browse->tree);

        (void) user32_set_window_pos(call, browse->tree, 0, tree.left, status.top,
                                     tree.right - tree.left, tree.bottom - status.top,
                                     SWP_NOZORDER | SWP_NOACTIVATE);
    }

    const GuiWindow *window = user32_window(browse->box);

    if (window == NULL) {
        return;
    }

    RECT area = user32_desktop()->work_area;
    RECT frame = window->window;
    int32_t width = frame.right - frame.left;
    int32_t height = frame.bottom - frame.top;
    int32_t x = frame.left;
    int32_t y = frame.top;

    if (x + width > area.right) {
        x = area.right - width;
    }
    if (y + height > area.bottom - BROWSE_BOTTOM_GAP) {
        y = area.bottom - BROWSE_BOTTOM_GAP - height;
    }
    if (x < area.left) {
        x = area.left;
    }
    if (y < area.top) {
        y = area.top;
    }
    if (x != frame.left || y != frame.top) {
        (void) user32_set_window_pos(call, browse->box, 0, x, y, 0, 0,
                                     SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

/*
 * The tree filled as the root's form shows it, then BFFM_INITIALIZED. The
 * folder form selects the Desktop, then My Computer, expanding each; the
 * others select nothing, the tree taking its first item with the focus.
 */
static void browse_made(const GuiCall *call, uint32_t box, void *context)
{
    Browse *browse = context;

    browse->box = box;
    browse->tree = user32_dialog_item(box, ID_TREE);
    lay_out(call, browse);
    enable_ok(call, browse, false);
    if (!browse->known) {
        call_back(call, browse, BFFM_INITIALIZED, NULL, 0);
        return;
    }

    switch (browse->root) {
    case BrowseDesktop: {
        BrowseNode *desktop = add_node(call, browse, GUI_TVI_ROOT, BrowseDesktop, 0, true);

        if (desktop == NULL) {
            break;
        }

        uint32_t desktop_item = desktop->item;

        (void) user32_tree_select(call, browse->tree, desktop_item);

        BrowseNode *computer = add_node(call, browse, desktop_item, BrowseComputer, 0, true);
        uint32_t computer_item = computer != NULL ? computer->item : 0U;

        (void) add_node(call, browse, desktop_item, BrowseBin, 0, false);
        (void) user32_tree_expand(call, browse->tree, desktop_item, GUI_TVE_EXPAND);
        if (computer_item != 0) {
            add_drives(call, browse, computer_item);
            (void) user32_tree_select(call, browse->tree, computer_item);
            (void) user32_tree_expand(call, browse->tree, computer_item, GUI_TVE_EXPAND);
        }
        break;
    }
    case BrowseComputer: {
        BrowseNode *computer = add_node(call, browse, GUI_TVI_ROOT, BrowseComputer, 0, true);

        if (computer != NULL) {
            uint32_t computer_item = computer->item;

            add_drives(call, browse, computer_item);
            (void) user32_tree_expand(call, browse->tree, computer_item, GUI_TVE_EXPAND);
        }
        break;
    }
    case BrowseNetwork:
    case BrowseBin:
    case BrowseDrive:
    default: {
        BrowseNode *root = add_node(call, browse, GUI_TVI_ROOT, browse->root, browse->root_drive,
                                    browse->root != BrowseBin);

        if (root != NULL) {
            (void) user32_tree_expand(call, browse->tree, root->item, GUI_TVE_EXPAND);
        }
        break;
    }
    }
    call_back(call, browse, BFFM_INITIALIZED, NULL, 0);
}

static const User32BoxHandler browse_handler = {browse_made, browse_command, browse_message};

/*
 * The root's form, from pidlRoot: NULL or the Desktop's CSIDL, My Computer's,
 * Network Neighborhood's or the Recycle Bin's, as a CSIDL in its low word or
 * as their lists, or a drive's list. Any other root shows an empty tree
 * (PROVISIONAL: folders are not read here).
 */
static void root_of(Browse *browse)
{
    uint32_t given = browse->info.pidlRoot;
    uint8_t list[BROWSE_LIST_MAX];
    uint8_t known[BROWSE_LIST_MAX];
    uint32_t size;
    uint32_t known_size = 0;
    static const browse_kind_t kinds[] = {BrowseDesktop, BrowseComputer, BrowseNetwork, BrowseBin};
    static const uint32_t csidls[] = {CSIDL_DESKTOP, CSIDL_DRIVES, CSIDL_NETWORK, CSIDL_BITBUCKET};

    browse->root_null = given == 0;
    if ((given & 0xFFFF0000U) == 0) {
        for (uint32_t index = 0; index < sizeof(csidls) / sizeof(csidls[0]); index++) {
            if (csidls[index] == given) {
                browse->root = kinds[index];
                browse->known = true;
            }
        }
        return;
    }

    size = shell32_read_list(given, list, sizeof(list));
    for (uint32_t index = 0; size != 0 && index < sizeof(csidls) / sizeof(csidls[0]); index++) {
        (void) shell32_special_list(csidls[index], known, sizeof(known), &known_size);
        if (known_size == size && memcmp(known, list, size) == 0) {
            browse->root = kinds[index];
            browse->known = true;
            return;
        }
    }
    for (char letter = 'A'; size != 0 && letter <= 'Z'; letter++) {
        known_size = idlist_build(letter, NULL, 0, IdListNamesFound, known, sizeof(known));
        if (known_size == size && memcmp(known, list, size) == 0) {
            browse->root = BrowseDrive;
            browse->root_drive = letter;
            browse->known = true;
            return;
        }
    }
}

/*
 * What OK answers: the node's list in a block SHFree frees, its display name
 * in pszDisplayName and its picture's number in iImage, the last error 0
 * (98F:56-58).
 */
static DWORD answer_chosen(const Browse *browse)
{
    const BrowseNode *node = &browse->nodes[browse->chosen - 1U];
    uint8_t list[BROWSE_LIST_MAX];
    uint32_t size = list_of(node, list, sizeof(list));
    DWORD given = size != 0 ? shell32_give_list(list, size) : 0U;
    char name[8];
    const char *shown = display_name(node, name);
    int32_t image = image_of(node->kind);

    if (given == 0) {
        return 0;
    }
    if (browse->info.pszDisplayName != 0) {
        (void) process_copy_out((void *) (uintptr_t) browse->info.pszDisplayName, shown,
                                (uint32_t) strlen(shown) + 1U);
    }
    (void) process_copy_out((void *) (uintptr_t) (browse->address + offsetof(BrowseInfoA, iImage)),
                            &image, sizeof(image));
    thread_set_last_error(0);

    return given;
}

DWORD WINAPI sh32_SHBrowseForFolderA(const void *lpbi)
{
    Browse browse;
    char title[BROWSE_TEXT_MAX];
    GuiCall call;
    uint32_t answer;

    memset(&browse, 0, sizeof(browse));
    title[0] = '\0';
    if (!process_copy_in(&browse.info, lpbi, sizeof(browse.info))) {
        return 0;
    }
    browse.address = (uint32_t) (uintptr_t) lpbi;
    if (browse.info.lpszTitle != 0 &&
        process_user_string(title, sizeof(title),
                            (const char *) (uintptr_t) browse.info.lpszTitle) != UserAccessOk) {
        title[0] = '\0';
    }
    root_of(&browse);

    gui_gateway_enter(&call, GuiOpMessageBox);

    /* The box, in dialog units of MS Sans Serif 8. */
    const User32BoxItem items[] = {
        {"STATIC", ID_TITLE, 7, 7, 160, 20, WS_GROUP, title, 0},
        {"STATIC", ID_STATUS, 7, 27, 160, 12, WS_GROUP, "", 0},
        {USER32_TREE_CLASS, ID_TREE, 7, 42, 197, 112, TREE_STYLE, "", WS_EX_CLIENTEDGE},
        {"BUTTON", IDOK, 100, 166, 50, 14, WS_GROUP | WS_TABSTOP | BS_DEFPUSHBUTTON, "OK", 0},
        {"BUTTON", IDCANCEL, 154, 166, 50, 14, WS_GROUP | WS_TABSTOP, "Cancel", 0},
    };
    User32Box layout = {
        .caption = (browse.info.ulFlags & BIF_BROWSEFORCOMPUTER) != 0 ? "Browse for Computer"
                                                                      : "Browse for Folder",
        .x = 46,
        .y = 21,
        .cx = 212,
        .cy = 188,
        .style = BROWSE_STYLE,
        .ex_style = BROWSE_EX_STYLE,
        .items = items,
        .count = (uint32_t) (sizeof(items) / sizeof(items[0])),
        .hidden = (browse.info.ulFlags & BIF_STATUSTEXT) != 0 ? 0U : 1U << STATUS_ITEM,
        .default_id = IDOK,
        .focus_id = ID_TREE,
        .handler = &browse_handler,
        .context = &browse,
    };

    answer = user32_system_box(&call, browse.info.hwndOwner, &layout);

    gui_gateway_leave(&call);

    if (answer != IDOK || browse.chosen == 0) {
        return 0;
    }

    return answer_chosen(&browse);
}
