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
 * - a drive's or a folder's folders under it, read as it is first expanded,
 *   sorted, each with a + while a folder is in it in turn (BF03, BF04);
 * - OK enabled only on an item the flags let it answer: a folder of the file
 *   system for BIF_RETURNONLYFSDIRS, a computer for BIF_BROWSEFORCOMPUTER;
 * - BFFM_SETSTATUSTEXTA sets the status line even while it is hidden,
 *   BFFM_ENABLEOK enables OK by lParam alone, and BFFM_SETSELECTIONA opens
 *   each folder down a path, selects its last and opens that too, as far as
 *   the folders are there; each answers 0 (98F:7-8, 46-60);
 * - OK answers the item's list in a block SHFree frees, its display name and
 *   its picture's number; Cancel answers NULL and writes nothing (85R:42-44).
 *
 * The shell's namespace is shown as hand.shell shows it: My Computer with the
 * drives there are, a CD-ROM drive among them, each named by its label as
 * 100BRWS showed them ("W95tflop (D:)", " (E:)" for a drive with no disc in),
 * and the Recycle Bin; no Network Neighborhood, Control Panel, Printers or
 * Dial-Up Networking, and not the desktop folder's own folders
 * (PROVISIONAL). The labels are read before the box, as the folders are.
 *
 * Folders are read from their drives in the box's prepare, before any
 * gateway, as LB_DIR reads one; the message that follows puts them in the
 * tree. The box's own memory, its items and what was read, lives in frames
 * of its own for the call.
 */

#include "shell32.h"

#include <stddef.h>

#include "file.h"
#include "gui_gateway.h"
#include "gui_tree.h"
#include "idlist.h"
#include "kernel32.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "registry.h"
#include "thread.h"
#include "user32_internal.h"
#include "user_access.h"
#include "volume.h"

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
#define CSIDL_DESKTOPDIRECTORY 0x10U
#define CSIDL_DRIVES 0x11U
#define CSIDL_NETWORK 0x12U

#define TVN_SELCHANGEDA 0xFFFFFE6EU
#define TVN_ITEMEXPANDINGA 0xFFFFFE6BU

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

#define BROWSE_NODES GUI_TREE_ITEMS
#define BROWSE_NAMES_SIZE 8192U
#define BROWSE_READ_MAX GUI_TREE_ITEMS
#define BROWSE_READ_NAMES 8192U
/* A path's folders read at once, its drive's root first. */
#define BROWSE_LEVELS 12U
#define BROWSE_LIST_MAX 1024U
#define BROWSE_CHAIN_MAX 32U

/* The system image list's numbers Windows 95 gives the items (85R:35-88; 98F:69). */
#define IMAGE_FOLDER 3
#define IMAGE_FOLDER_OPEN 4
#define IMAGE_DRIVE 8
#define IMAGE_CD 11
#define IMAGE_NETWORK 17
#define IMAGE_BIN 31
#define IMAGE_DESKTOP 34
#define IMAGE_COMPUTER 48

#define BIN_ICON_KEY "SOFTWARE\\Classes\\CLSID\\{645FF040-5081-101B-9F08-00AA002F954E}\\DefaultIcon"

/* NMTREEVIEWA's fields the box reads: its code, its action, and the new item's handle and value. */
#define NOTICE_HEADER 12U
#define NOTICE_CODE 8U
#define NOTICE_ACTION 12U
#define NOTICE_NEW_ITEM 60U
#define NOTICE_NEW_PARAM 92U
#define NOTICE_SIZE 104U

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
    BrowseNetwork,
    BrowseFolder
} browse_kind_t;

/* An item the box knows: what it names, its place among the others, and its handle in the tree. */
typedef struct
{
    browse_kind_t kind;
    char drive;
    /* Its folders were put under it. */
    bool filled;
    /* Whether it shows a + before its folders are read. */
    bool has_folders;
    /* Its parent's index + 1, 0 for none; a folder's line of parents ends at its drive's. */
    uint16_t parent;
    /* A folder's long name in the box's pool, its alias, and what a search found of it. */
    uint16_t name_offset;
    uint16_t name_length;
    char alias[FS_ALIAS_SIZE];
    uint16_t date;
    uint16_t time;
    uint32_t attributes;
    /* 0 for the folders above a folder the program rooted the tree at, never shown. */
    uint32_t item;
} BrowseNode;

/* What a prepare read of one folder: the folder, and where its own are among the read ones. */
typedef struct
{
    char path[FILE_PATH_MAX];
    uint32_t first;
    uint32_t count;
} BrowseLevel;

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
    char names[BROWSE_NAMES_SIZE];
    uint32_t names_used;
    /* What the last read found, for the message after it, or the root's before the box. */
    BrowseLevel levels[BROWSE_LEVELS];
    uint32_t level_count;
    Kernel32Folder read[BROWSE_READ_MAX];
    uint32_t read_count;
    char read_names[BROWSE_READ_NAMES];
    uint32_t read_used;
    uint32_t box;
    uint32_t tree;
    /* The node OK took, its index + 1; 0 for none. */
    uint32_t chosen;
    /* Each drive's label, A: first, as it was read before the box; "" for none. */
    char labels[26][33];
    PhysAllocator *allocator;
    PhysRange range;
} Browse;

static BrowseNode *node_at(Browse *browse, uint32_t index_plus_one)
{
    return index_plus_one != 0 && index_plus_one <= browse->count
               ? &browse->nodes[index_plus_one - 1]
               : NULL;
}

static const char *node_name(const Browse *browse, const BrowseNode *node)
{
    return &browse->names[node->name_offset];
}

/* What the tree shows: the shell's own names, " (C:)", a folder's name as Explorer shows it. */
static const char *display_name(const Browse *browse, const BrowseNode *node, char *out,
                                size_t size)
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
    case BrowseFolder:
        idlist_shown_name(node_name(browse, node), out, size);
        return out;
    case BrowseDrive:
    default: {
        char upper = (node->drive >= 'a' && node->drive <= 'z') ? (char) (node->drive - 'a' + 'A')
                                                                : node->drive;

        shell32_drive_shown(upper >= 'A' && upper <= 'Z' ? browse->labels[upper - 'A'] : "",
                            node->drive, out, (uint32_t) size);
        return out;
    }
    }
}

/*
 * The Recycle Bin's picture is its DefaultIcon's, which follows whether it
 * holds anything: 31 empty, 32 full (85R:84, the reference machine's full).
 */
static int32_t bin_image(void)
{
    Registry *registry = registry_machine();
    RegistryValueView value;
    uint32_t key;
    int32_t image = IMAGE_BIN;

    if (registry_open(registry, REGISTRY_LOCAL_MACHINE, BIN_ICON_KEY, false, &key, NULL) !=
        RegistryOk) {
        return image;
    }
    if (registry_query(registry, key, NULL, &value) == RegistryOk &&
        value.type == REGISTRY_TYPE_SZ) {
        const char *text = (const char *) value.data;
        int32_t comma = -1;
        int32_t number = 0;

        for (uint32_t index = 0; index < value.data_length && text[index] != '\0'; index++) {
            if (text[index] == ',') {
                comma = (int32_t) index;
                number = 0;
            } else if (comma >= 0 && text[index] >= '0' && text[index] <= '9') {
                number = number * 10 + (text[index] - '0');
            }
        }
        if (comma >= 0) {
            image = number;
        }
    }
    registry_close(registry, key);

    return image;
}

static int32_t image_of(const BrowseNode *node)
{
    switch (node->kind) {
    case BrowseDesktop:
        return IMAGE_DESKTOP;
    case BrowseComputer:
        return IMAGE_COMPUTER;
    case BrowseBin:
        return bin_image();
    case BrowseNetwork:
        return IMAGE_NETWORK;
    case BrowseFolder:
        return IMAGE_FOLDER;
    case BrowseDrive:
        /* 100BRWS:20: a CD-ROM drive's own picture. */
        return volume_is_cd_rom((uint8_t) node->drive) ? IMAGE_CD : IMAGE_DRIVE;
    default:
        return IMAGE_DRIVE;
    }
}

/* A drive's or a folder's full path; false for any other item. */
static bool path_of(Browse *browse, const BrowseNode *node, char *out, size_t size)
{
    const BrowseNode *chain[BROWSE_CHAIN_MAX];
    uint32_t depth = 0;
    size_t length = 3;

    while (node != NULL && node->kind == BrowseFolder && depth < BROWSE_CHAIN_MAX) {
        chain[depth++] = node;
        node = node_at(browse, node->parent);
    }
    if (node == NULL || node->kind != BrowseDrive || size < 4) {
        return false;
    }
    out[0] = node->drive;
    out[1] = ':';
    out[2] = '\\';
    out[3] = '\0';
    while (depth > 0) {
        const BrowseNode *folder = chain[--depth];

        if (length + (length > 3 ? 1U : 0U) + folder->name_length + 1 > size) {
            return false;
        }
        if (length > 3) {
            out[length++] = '\\';
        }
        memcpy(out + length, node_name(browse, folder), folder->name_length);
        length += folder->name_length;
        out[length] = '\0';
    }

    return true;
}

/*
 * A node's list: a CSIDL's for the shell's own items, My Computer's, the
 * drive's and each folder's down to it for a folder, its names as Explorer
 * shows them (98F:69: "W95t").
 */
static uint32_t list_of(Browse *browse, const BrowseNode *node, uint8_t *out, uint32_t capacity)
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
    default:
        break;
    }

    IdListEntry entries[BROWSE_CHAIN_MAX];
    uint32_t depth = 0;
    const BrowseNode *up = node;

    while (up != NULL && up->kind == BrowseFolder && depth < BROWSE_CHAIN_MAX) {
        up = node_at(browse, up->parent);
        depth++;
    }
    if (up == NULL || up->kind != BrowseDrive) {
        return 0;
    }

    uint32_t at = depth;

    for (up = node; up != NULL && up->kind == BrowseFolder; up = node_at(browse, up->parent)) {
        IdListEntry *entry = &entries[--at];

        entry->name = node_name(browse, up);
        entry->alias = up->alias;
        entry->size = 0;
        entry->date = up->date;
        entry->time = up->time;
        entry->attributes = up->attributes;
        entry->folder = true;
    }

    uint8_t drive[IDLIST_DRIVE_SIZE];
    char shown[40];

    idlist_drive_item(up->drive, volume_is_cd_rom((uint8_t) up->drive) ? DRIVE_CDROM : DRIVE_FIXED,
                      display_name(browse, up, shown, sizeof(shown)), drive);

    return idlist_build(drive, entries, depth, out, capacity);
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
    /*
     * The file system's folders only: the Desktop, drives and folders; My
     * Computer and the Recycle Bin are not (PROVISIONAL for the bin: 98F
     * never selected it).
     */
    if ((flags & BIF_RETURNONLYFSDIRS) != 0) {
        return node->kind == BrowseDesktop || node->kind == BrowseDrive ||
               node->kind == BrowseFolder;
    }
    if ((flags & BIF_RETURNFSANCESTORS) != 0) {
        /* PROVISIONAL: My Computer counts as an ancestor of the file system's folders. */
        return node->kind != BrowseBin && node->kind != BrowseNetwork;
    }

    return true;
}

static BrowseNode *node_of_item(Browse *browse, uint32_t item)
{
    uint32_t param = 0;

    if (item == 0 || !user32_tree_param(browse->tree, item, &param)) {
        return NULL;
    }

    return node_at(browse, param);
}

/* A node, not yet in the tree; NULL when the box holds no more. */
static BrowseNode *new_node(Browse *browse, browse_kind_t kind, char drive, uint32_t parent)
{
    if (browse->count == BROWSE_NODES) {
        return NULL;
    }

    BrowseNode *node = &browse->nodes[browse->count++];

    memset(node, 0, sizeof(*node));
    node->kind = kind;
    node->drive = drive;
    node->parent = (uint16_t) parent;
    node->has_folders = kind != BrowseBin && kind != BrowseNetwork;

    return node;
}

/* A node put in the tree under @p under, after @p after; false when the tree holds no more. */
static bool show_node(const GuiCall *call, Browse *browse, BrowseNode *node, uint32_t under,
                      uint32_t after)
{
    char name[FILE_PATH_MAX];
    const char *text = display_name(browse, node, name, sizeof(name));
    GuiTreeNew item = {
        .text = text,
        .text_length = (uint32_t) strlen(text),
        .image = image_of(node),
        .selected_image = node->kind == BrowseFolder ? IMAGE_FOLDER_OPEN : image_of(node),
        .children = node->has_folders || node->kind == BrowseNetwork ? 1 : 0,
        .param = (uint32_t) (node - browse->nodes) + 1U,
    };

    node->item = user32_tree_insert(call, browse->tree, under, after, &item);

    return node->item != 0;
}

/* The shell's own item, in the tree under @p under; NULL when it cannot be. */
static BrowseNode *add_node(const GuiCall *call, Browse *browse, uint32_t under, browse_kind_t kind,
                            char drive)
{
    uint32_t parent = 0;
    BrowseNode *above = node_of_item(browse, under);

    if (above != NULL) {
        parent = (uint32_t) (above - browse->nodes) + 1U;
    }

    BrowseNode *node = new_node(browse, kind, drive, parent);

    if (node == NULL || !show_node(call, browse, node, under, GUI_TVI_LAST)) {
        return NULL;
    }

    return node;
}

/* Each drive's label, read before the gateway: a server's answer waits for it. */
static void read_labels(Browse *browse)
{
    DWORD drives = k32_GetLogicalDrives();

    for (uint32_t slot = 0; slot < 26U; slot++) {
        browse->labels[slot][0] = '\0';
        if ((drives & (1U << slot)) != 0) {
            (void) kernel32_served_label((char) ('A' + slot), browse->labels[slot],
                                         sizeof(browse->labels[slot]));
        }
    }
}

/* The drives there are, under My Computer: C:, and every letter a server offers. */
static void add_drives(const GuiCall *call, Browse *browse, uint32_t computer)
{
    DWORD drives = k32_GetLogicalDrives();

    for (char letter = 'A'; letter <= 'Z'; letter++) {
        if ((drives & (1U << (letter - 'A'))) != 0) {
            (void) add_node(call, browse, computer, BrowseDrive, letter);
        }
    }
}

/* A folder's line in the read: false when it is not there. */
static BrowseLevel *level_for(Browse *browse, const char *path)
{
    for (uint32_t index = 0; index < browse->level_count; index++) {
        if (libk_strcasecmp(browse->levels[index].path, path) == 0) {
            return &browse->levels[index];
        }
    }

    return NULL;
}

/*
 * A folder's folders read, after what was read before: before any gateway.
 * False when the read can hold no more, or the folder is not there.
 */
static bool read_level(Browse *browse, const char *path)
{
    if (browse->level_count == BROWSE_LEVELS || strlen(path) >= FILE_PATH_MAX) {
        return false;
    }

    BrowseLevel *level = &browse->levels[browse->level_count];
    uint32_t count = 0;

    memcpy(level->path, path, strlen(path) + 1);
    level->first = browse->read_count;
    if (kernel32_list_folders(path, &browse->read[browse->read_count],
                              BROWSE_READ_MAX - browse->read_count, browse->read_names,
                              sizeof(browse->read_names), &browse->read_used,
                              &count) != ERROR_SUCCESS) {
        return false;
    }
    level->count = count;
    browse->read_count += count;
    browse->level_count++;

    return true;
}

static void forget_read(Browse *browse)
{
    browse->level_count = 0;
    browse->read_count = 0;
    browse->read_used = 0;
}

/* A folder's full path: its parent's, a backslash but after a root's, then its name. */
static bool join_path(const char *parent, const char *name, char *out, size_t size)
{
    size_t length = strlen(parent);
    size_t name_length = strlen(name);
    bool root = length == 3;

    if (length + (root ? 0U : 1U) + name_length + 1 > size) {
        return false;
    }
    memcpy(out, parent, length);
    if (!root) {
        out[length++] = '\\';
    }
    memcpy(out + length, name, name_length + 1);

    return true;
}

/*
 * A drive's or folder's folders put under it from what was read, sorted as
 * Explorer sorts them, each with a + while a folder is in it in turn (BF04:
 * Forms and Java). False when nothing was read for it.
 */
static bool fill(const GuiCall *call, Browse *browse, BrowseNode *node)
{
    char path[FILE_PATH_MAX];
    BrowseLevel *level;

    if (node->filled) {
        return true;
    }
    if (!path_of(browse, node, path, sizeof(path)) || (level = level_for(browse, path)) == NULL) {
        return false;
    }
    node->filled = true;

    uint32_t parent = (uint32_t) (node - browse->nodes) + 1U;
    uint32_t under = node->item;
    char desktop[FILE_PATH_MAX];
    char folder_path[FILE_PATH_MAX];

    if (!shell32_special_path(CSIDL_DESKTOPDIRECTORY, desktop)) {
        desktop[0] = '\0';
    }
    for (uint32_t index = 0; index < level->count; index++) {
        const Kernel32Folder *found = &browse->read[level->first + index];

        if (browse->names_used + found->name_length + 1 > sizeof(browse->names)) {
            break;
        }
        /* The Desktop's own folder is the Desktop, not one of its parent's (98F: 17 of 18). */
        if (join_path(path, &browse->read_names[found->name_offset], folder_path,
                      sizeof(folder_path)) &&
            libk_strcasecmp(folder_path, desktop) == 0) {
            continue;
        }

        BrowseNode *folder = new_node(browse, BrowseFolder, 0, parent);

        if (folder == NULL) {
            break;
        }
        folder->name_offset = (uint16_t) browse->names_used;
        folder->name_length = found->name_length;
        memcpy(&browse->names[browse->names_used], &browse->read_names[found->name_offset],
               found->name_length);
        browse->names[browse->names_used + found->name_length] = '\0';
        browse->names_used += found->name_length + 1U;
        memcpy(folder->alias, found->alias, sizeof(folder->alias));
        folder->date = found->written_date;
        folder->time = found->written_time;
        folder->attributes = found->attributes;
        folder->has_folders = found->has_folders;
        if (under != 0 && !show_node(call, browse, folder, under, GUI_TVI_SORT)) {
            browse->count--;
            break;
        }
    }

    return true;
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
        size = list_of(browse, node, list, sizeof(list));
    }
    call_back(call, browse, BFFM_SELCHANGED, size != 0 ? list : NULL, size);
}

/*
 * The path a BFFM_SETSELECTIONA names, as a full path with no backslash at
 * its end but a root's: a path itself (wParam TRUE), or a list's of the file
 * system. False for anything else, which selects nothing.
 */
static bool wanted_path(uint32_t by_path, uint32_t lparam, char *out)
{
    char given[FILE_PATH_MAX];

    if (lparam == 0) {
        return false;
    }
    if (by_path != 0) {
        int32_t part;

        if (process_user_string(given, sizeof(given), (const char *) (uintptr_t) lparam) !=
                UserAccessOk ||
            process_path_full(given, out, &part) != FilePathOk) {
            return false;
        }
    } else if (!shell32_list_path(lparam, out)) {
        return false;
    }

    size_t length = strlen(out);

    if (length > 3 && out[length - 1] == '\\') {
        out[length - 1] = '\0';
    }
    if (out[0] >= 'a' && out[0] <= 'z') {
        out[0] = (char) (out[0] - 'a' + 'A');
    }

    return length >= 3 && out[1] == ':' && out[2] == '\\';
}

/* The name after @p at in a path, its length; 0 at the path's end. */
static size_t next_name(const char *path, size_t at, size_t *start_out)
{
    while (path[at] == '\\') {
        at++;
    }
    *start_out = at;

    size_t end = at;

    while (path[end] != '\0' && path[end] != '\\') {
        end++;
    }

    return end - at;
}

/* Whether a read folder is the one a path names next, by its long name or its alias. */
static bool same_name(const char *name, uint32_t name_length, const char *alias, const char *wanted,
                      size_t wanted_length)
{
    char one[FILE_PATH_MAX];
    char other[FILE_PATH_MAX];

    if (wanted_length >= sizeof(one) || name_length >= sizeof(other)) {
        return false;
    }
    memcpy(one, wanted, wanted_length);
    one[wanted_length] = '\0';
    memcpy(other, name, name_length);
    other[name_length] = '\0';

    return libk_strcasecmp(other, one) == 0 || libk_strcasecmp(alias, one) == 0;
}

/*
 * BFFM_SETSELECTIONA's read, before any gateway: the drive's root, then each
 * folder down the path that is there, the last one's own folders too (98F:
 * C:\NOSUCH reads C:\ alone, C:\WINDOWS both).
 */
static void read_path(Browse *browse, const char *path)
{
    char prefix[FILE_PATH_MAX];
    size_t at = 3;
    size_t start = 0;

    memcpy(prefix, path, 3);
    prefix[3] = '\0';
    if (!read_level(browse, prefix)) {
        return;
    }
    for (size_t length = next_name(path, at, &start); length != 0;
         length = next_name(path, at, &start)) {
        const BrowseLevel *level = &browse->levels[browse->level_count - 1];
        bool there = false;

        for (uint32_t index = 0; index < level->count && !there; index++) {
            const Kernel32Folder *found = &browse->read[level->first + index];

            there = same_name(&browse->read_names[found->name_offset], found->name_length,
                              found->alias, path + start, length);
        }
        if (!there) {
            return;
        }
        memcpy(prefix, path, start + length);
        prefix[start + length] = '\0';
        if (!read_level(browse, prefix)) {
            return;
        }
        at = start + length;
    }
}

/* A tree's notice to the box: the NMHDR, and the rest for the two it reads; false for any other. */
static bool read_notice(uint32_t wparam, uint32_t lparam, uint8_t notice[NOTICE_SIZE])
{
    DWORD code;

    if (wparam != ID_TREE ||
        !process_copy_in(notice, (const void *) (uintptr_t) lparam, NOTICE_HEADER)) {
        return false;
    }
    memcpy(&code, notice + NOTICE_CODE, sizeof(code));

    return (code == TVN_SELCHANGEDA || code == TVN_ITEMEXPANDINGA) &&
           process_copy_in(notice, (const void *) (uintptr_t) lparam, NOTICE_SIZE);
}

static void browse_prepare(uint32_t box, uint32_t message, uint32_t wparam, uint32_t lparam,
                           void *context)
{
    Browse *browse = context;
    uint8_t notice[NOTICE_SIZE];
    char path[FILE_PATH_MAX];

    (void) box;
    if (message == WM_NOTIFY && read_notice(wparam, lparam, notice)) {
        DWORD code;
        DWORD action;
        DWORD param;

        memcpy(&code, notice + NOTICE_CODE, sizeof(code));
        memcpy(&action, notice + NOTICE_ACTION, sizeof(action));
        memcpy(&param, notice + NOTICE_NEW_PARAM, sizeof(param));

        const BrowseNode *node = node_at(browse, param);

        if (code == TVN_ITEMEXPANDINGA && action == GUI_TVE_EXPAND && node != NULL &&
            !node->filled && path_of(browse, node, path, sizeof(path))) {
            forget_read(browse);
            (void) read_level(browse, path);
        }
    } else if (message == BFFM_SETSELECTIONA && wanted_path(wparam, lparam, path)) {
        forget_read(browse);
        read_path(browse, path);
    }
}

/* The node a full path names among the nodes the box has. */
static BrowseNode *node_of_path(Browse *browse, const char *path)
{
    char known[FILE_PATH_MAX];

    for (uint32_t index = 0; index < browse->count; index++) {
        BrowseNode *node = &browse->nodes[index];

        if (node->item != 0 && path_of(browse, node, known, sizeof(known)) &&
            libk_strcasecmp(known, path) == 0) {
            return node;
        }
    }

    return NULL;
}

/*
 * BFFM_SETSELECTIONA: each folder down the path filled and expanded, the
 * last one selected, then expanded too (98F:76-83: Windows selected, 0x62,
 * C:'s folders and its own under it). A path that is not there opens what
 * it can and selects nothing (98F:70-74).
 */
static void select_path(const GuiCall *call, Browse *browse, const char *path)
{
    BrowseNode *target = NULL;

    for (uint32_t index = 0; index < browse->level_count; index++) {
        BrowseNode *node = node_of_path(browse, browse->levels[index].path);

        if (node == NULL || !fill(call, browse, node)) {
            return;
        }
        if (libk_strcasecmp(browse->levels[index].path, path) == 0) {
            target = node;
            break;
        }
        (void) user32_tree_expand(call, browse->tree, node->item, GUI_TVE_EXPAND);
    }
    if (target == NULL) {
        target = node_of_path(browse, path);
    }
    if (target == NULL) {
        return;
    }

    uint32_t item = target->item;

    (void) user32_tree_select(call, browse->tree, item);
    (void) user32_tree_expand(call, browse->tree, item, GUI_TVE_EXPAND);
}

/* The node a list names, by its bytes, among the shell's own items. */
static BrowseNode *node_of_list(Browse *browse, uint32_t lparam)
{
    uint8_t wanted[BROWSE_LIST_MAX];
    uint8_t list[BROWSE_LIST_MAX];
    uint32_t wanted_size = lparam != 0 ? shell32_read_list(lparam, wanted, sizeof(wanted)) : 0U;

    for (uint32_t index = 0; wanted_size != 0 && index < browse->count; index++) {
        BrowseNode *node = &browse->nodes[index];
        uint32_t size = node->item != 0 ? list_of(browse, node, list, sizeof(list)) : 0U;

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
    uint8_t notice[NOTICE_SIZE];
    char path[FILE_PATH_MAX];

    (void) box;
    *result_out = 0;
    switch (message) {
    case WM_NOTIFY: {
        DWORD code;
        DWORD param;

        if (wparam != ID_TREE) {
            return false;
        }
        if (!read_notice(wparam, lparam, notice)) {
            return true;
        }
        memcpy(&code, notice + NOTICE_CODE, sizeof(code));
        memcpy(&param, notice + NOTICE_NEW_PARAM, sizeof(param));
        if (code == TVN_SELCHANGEDA) {
            DWORD item;

            memcpy(&item, notice + NOTICE_NEW_ITEM, sizeof(item));
            selection_changed(call, browse, item);
        } else if (code == TVN_ITEMEXPANDINGA) {
            BrowseNode *node = node_at(browse, param);

            if (node != NULL && (node->kind == BrowseDrive || node->kind == BrowseFolder)) {
                (void) fill(call, browse, node);
            }
        }
        return true;
    }
    case BFFM_SETSTATUSTEXTA:
        (void) user32_send(call, user32_dialog_item(browse->box, ID_STATUS), WM_SETTEXT, 0, lparam,
                           NULL);
        return true;
    case BFFM_ENABLEOK:
        enable_ok(call, browse, lparam != 0);
        return true;
    case BFFM_SETSELECTIONA: {
        if (wanted_path(wparam, lparam, path)) {
            select_path(call, browse, path);
        } else if (wparam == 0) {
            BrowseNode *node = node_of_list(browse, lparam);

            if (node != NULL) {
                (void) user32_tree_select(call, browse->tree, node->item);
            }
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
        BrowseNode *desktop = add_node(call, browse, GUI_TVI_ROOT, BrowseDesktop, 0);

        if (desktop == NULL) {
            break;
        }

        uint32_t desktop_item = desktop->item;

        (void) user32_tree_select(call, browse->tree, desktop_item);

        BrowseNode *computer = add_node(call, browse, desktop_item, BrowseComputer, 0);
        uint32_t computer_item = computer != NULL ? computer->item : 0U;

        (void) add_node(call, browse, desktop_item, BrowseBin, 0);
        (void) user32_tree_expand(call, browse->tree, desktop_item, GUI_TVE_EXPAND);
        if (computer_item != 0) {
            add_drives(call, browse, computer_item);
            (void) user32_tree_select(call, browse->tree, computer_item);
            (void) user32_tree_expand(call, browse->tree, computer_item, GUI_TVE_EXPAND);
        }
        break;
    }
    case BrowseComputer: {
        BrowseNode *computer = add_node(call, browse, GUI_TVI_ROOT, BrowseComputer, 0);

        if (computer != NULL) {
            uint32_t computer_item = computer->item;

            add_drives(call, browse, computer_item);
            (void) user32_tree_expand(call, browse->tree, computer_item, GUI_TVE_EXPAND);
        }
        break;
    }
    case BrowseFolder: {
        /* The folders above it are the box's already, never shown; it is the last of them. */
        BrowseNode *folder = &browse->nodes[browse->count - 1U];

        if (show_node(call, browse, folder, GUI_TVI_ROOT, GUI_TVI_LAST)) {
            (void) fill(call, browse, folder);
            (void) user32_tree_expand(call, browse->tree, folder->item, GUI_TVE_EXPAND);
        }
        break;
    }
    case BrowseDrive: {
        BrowseNode *drive = &browse->nodes[0];

        if (show_node(call, browse, drive, GUI_TVI_ROOT, GUI_TVI_LAST)) {
            (void) fill(call, browse, drive);
            (void) user32_tree_expand(call, browse->tree, drive->item, GUI_TVE_EXPAND);
        }
        break;
    }
    case BrowseNetwork:
    case BrowseBin:
    default: {
        BrowseNode *root = add_node(call, browse, GUI_TVI_ROOT, browse->root, 0);

        if (root != NULL) {
            (void) user32_tree_expand(call, browse->tree, root->item, GUI_TVE_EXPAND);
        }
        break;
    }
    }
    call_back(call, browse, BFFM_INITIALIZED, NULL, 0);
}

static const User32BoxHandler browse_handler = {browse_made, browse_command, browse_message,
                                                browse_prepare};

/*
 * A folder the program rooted the tree at: its drive and each folder down to
 * it as nodes the tree never shows, it last, its own folders read; before
 * the gateway. False when it is not there.
 */
static bool root_folder(Browse *browse, const char *path)
{
    char prefix[FILE_PATH_MAX];
    size_t at = 3;
    size_t start = 0;
    BrowseNode *drive = new_node(browse, BrowseDrive, path[0], 0);
    uint32_t parent = 1;

    if (drive == NULL) {
        return false;
    }
    for (size_t length = next_name(path, at, &start); length != 0;
         length = next_name(path, at, &start)) {
        FsFindEntry entry;

        memcpy(prefix, path, start + length);
        prefix[start + length] = '\0';
        if (kernel32_entry_of(prefix, &entry) != ERROR_SUCCESS) {
            return false;
        }

        BrowseNode *folder = new_node(browse, BrowseFolder, 0, parent);
        size_t name_length = strlen(entry.name);

        if (folder == NULL || browse->names_used + name_length + 1 > sizeof(browse->names)) {
            return false;
        }
        folder->name_offset = (uint16_t) browse->names_used;
        folder->name_length = (uint16_t) name_length;
        memcpy(&browse->names[browse->names_used], entry.name, name_length + 1);
        browse->names_used += (uint32_t) name_length + 1U;
        memcpy(folder->alias, entry.alias, sizeof(folder->alias));
        folder->alias[sizeof(folder->alias) - 1] = '\0';
        folder->date = entry.written_date;
        folder->time = entry.written_time;
        folder->attributes = entry.attributes;
        parent = browse->count;
        at = start + length;
    }
    if (browse->count == 1) {
        /* A drive's root: the drive itself is shown. */
        browse->root = BrowseDrive;
    } else {
        browse->root = BrowseFolder;
    }

    return read_level(browse, path);
}

/*
 * The root's form, from pidlRoot: NULL or the Desktop's CSIDL, My Computer's,
 * Network Neighborhood's or the Recycle Bin's, as a CSIDL in its low word or
 * as their lists; a drive or a folder, by a folder's CSIDL or a list of the
 * file system, read before the gateway. Any other shows an empty tree.
 */
static void root_of(Browse *browse)
{
    uint32_t given = browse->info.pidlRoot;
    uint8_t list[BROWSE_LIST_MAX];
    uint8_t known[BROWSE_LIST_MAX];
    char path[FILE_PATH_MAX];
    uint32_t size = 0;
    uint32_t known_size = 0;
    static const browse_kind_t kinds[] = {BrowseDesktop, BrowseComputer, BrowseNetwork, BrowseBin};
    static const uint32_t csidls[] = {CSIDL_DESKTOP, CSIDL_DRIVES, CSIDL_NETWORK, CSIDL_BITBUCKET};

    browse->root_null = given == 0;
    if ((given & 0xFFFF0000U) == 0) {
        for (uint32_t index = 0; index < sizeof(csidls) / sizeof(csidls[0]); index++) {
            if (csidls[index] == given) {
                browse->root = kinds[index];
                browse->known = true;
                return;
            }
        }
        browse->known = shell32_special_path(given, path) && root_folder(browse, path);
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
    browse->known =
        size != 0 && idlist_path(list, size, path, sizeof(path)) && root_folder(browse, path);
}

/*
 * What OK answers: the node's list in a block SHFree frees, its display name
 * in pszDisplayName and its picture's number in iImage, the last error 0
 * (98F:56-58).
 */
static DWORD answer_chosen(Browse *browse)
{
    const BrowseNode *node = &browse->nodes[browse->chosen - 1U];
    uint8_t list[BROWSE_LIST_MAX];
    uint32_t size = list_of(browse, node, list, sizeof(list));
    DWORD given = size != 0 ? shell32_give_list(list, size) : 0U;
    char name[FILE_PATH_MAX];
    const char *shown = display_name(browse, node, name, sizeof(name));
    int32_t image = image_of(node);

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

/* The box's own memory for the call, in frames of its own; NULL when there are none. */
static Browse *take_browse(void)
{
    VmSpace *space = process_space();
    PhysRange range;

    if (space == NULL || phys_allocate_aligned_range(space->allocator, sizeof(Browse),
                                                     PHYS_FRAME_SIZE, &range) != PhysOk) {
        return NULL;
    }

    Browse *browse = phys_to_virt(range.base);

    memset(browse, 0, sizeof(*browse));
    browse->allocator = space->allocator;
    browse->range = range;

    return browse;
}

static void give_browse(Browse *browse)
{
    PhysAllocator *allocator = browse->allocator;
    PhysRange range = browse->range;

    phys_release_range(allocator, range);
}

DWORD WINAPI sh32_SHBrowseForFolderA(const void *lpbi)
{
    Browse *browse = take_browse();
    char title[FILE_PATH_MAX];
    GuiCall call;
    uint32_t answer;
    DWORD given = 0;

    if (browse == NULL) {
        return 0;
    }
    title[0] = '\0';
    if (!process_copy_in(&browse->info, lpbi, sizeof(browse->info))) {
        give_browse(browse);
        return 0;
    }
    browse->address = (uint32_t) (uintptr_t) lpbi;
    if (browse->info.lpszTitle != 0 &&
        process_user_string(title, sizeof(title),
                            (const char *) (uintptr_t) browse->info.lpszTitle) != UserAccessOk) {
        title[0] = '\0';
    }
    root_of(browse);
    read_labels(browse);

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
        .caption = (browse->info.ulFlags & BIF_BROWSEFORCOMPUTER) != 0 ? "Browse for Computer"
                                                                       : "Browse for Folder",
        .x = 46,
        .y = 21,
        .cx = 212,
        .cy = 188,
        .style = BROWSE_STYLE,
        .ex_style = BROWSE_EX_STYLE,
        .items = items,
        .count = (uint32_t) (sizeof(items) / sizeof(items[0])),
        .hidden = (browse->info.ulFlags & BIF_STATUSTEXT) != 0 ? 0U : 1U << STATUS_ITEM,
        .default_id = IDOK,
        .focus_id = ID_TREE,
        .handler = &browse_handler,
        .context = browse,
    };

    answer = user32_system_box(&call, browse->info.hwndOwner, &layout);

    gui_gateway_leave(&call);

    if (answer == IDOK && browse->chosen != 0) {
        given = answer_chosen(browse);
    }
    give_browse(browse);

    return given;
}
