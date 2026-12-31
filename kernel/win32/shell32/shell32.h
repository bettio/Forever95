/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SHELL32_H_
#define _SHELL32_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "abi.h"
#include "file_path.h"
#include "fs_protocol.h"
#include "gui_gateway.h"
#include "idlist.h"
#include "phys.h"
#include "shell32_registry.h"

/* A file no class takes, or a verb its class lacks. */
#define ERROR_NO_ASSOCIATION 1155U

/* The SHELL32 exports that have a body, which the syscall table is built from. */
#define SHELL32_BODIES(X)                                                                          \
    X(ShellAboutA)                                                                                 \
    X(ShellExecuteA)                                                                               \
    X(DragAcceptFiles)                                                                             \
    X(DragQueryFileA)                                                                              \
    X(DragFinish)                                                                                  \
    X(ExtractIconA)                                                                                \
    X(ExtractIconExA)                                                                              \
    X(ArrangeWindows)                                                                              \
    X(PathSetDlgItemPath)                                                                          \
    X(RegisterShellHook)                                                                           \
    X(SHFree)                                                                                      \
    X(RunFileDlg)                                                                                  \
    X(ExitWindowsDialog)                                                                           \
    X(FindExecutableA)                                                                             \
    X(Shell_NotifyIconA)                                                                           \
    X(SHAppBarMessage)                                                                             \
    X(SHGetFileInfoA)                                                                              \
    X(SHFileOperationA)                                                                            \
    X(SHGetSpecialFolderLocation)                                                                  \
    X(SHGetPathFromIDListA)                                                                        \
    X(SHAddToRecentDocs)                                                                           \
    X(SHChangeNotify)                                                                              \
    X(ILCreateFromPath)                                                                            \
    X(DragQueryPoint)                                                                              \
    X(SHGetMalloc)                                                                                 \
    X(SHBrowseForFolderA)                                                                          \
    X(SHFreeNameMappings)                                                                          \
    X(SHGetDesktopFolder)                                                                          \
    X(SHGetDataFromIDListA)                                                                        \
    X(ShellExecuteExA)

/* A file read for its icons before the gateway, as ExtractIconA reads one (ADR-189). */
typedef struct
{
    char name[260];
    bool named;
    struct LoadSet *set;
    const uint8_t *bytes;
    uint32_t size;
} ExtractRead;

struct GuiCall;

/** @brief The bytes of a file read: a drive's, else those of the boot module of its name */
bool shell32_extract_bytes(const ExtractRead *read, const uint8_t **bytes_out, uint32_t *size_out);

/**
 * @brief Read a file of the kernel's naming for its icons; before the gateway
 */
void shell32_extract_read(const char *name, ExtractRead *read);

void shell32_extract_done(ExtractRead *read);

/**
 * @brief The icon at an index of a file read, as an icon of the caller's, or 0
 */
uint32_t shell32_extract_icon(const struct GuiCall *call, const ExtractRead *read, int32_t index,
                              uint32_t size);

/**
 * @brief Take SHFileOperationA's working memory, once, at boot
 */
bool shell32_file_op_boot(PhysAllocator *allocator);

/*
 * The SFGAO_ attributes of a drive, a folder and a file (Q85SHL2, 85:245-325;
 * Q113LIST), and those looked up only where they are asked for: a folder in a
 * folder, a file that is a shortcut.
 */
#define ATTRIBUTES_DRIVE 0xF0000144U
#define ATTRIBUTES_FOLDER 0x60000177U
#define ATTRIBUTES_FILE 0x40000177U
#define SFGAO_HASSUBFOLDER 0x80000000U
#define SFGAO_LINK 0x00010000U

/**
 * @brief Whether a folder holds one that is not hidden; before any gateway
 *
 * The search that finds none leaves its last error, 18.
 */
bool shell32_holds_folders(const char *full);

/** @brief Whether a file's name is a shortcut's */
bool shell32_is_link(const char *name);

/** @brief Whether the shell shows a file without its extension */
bool shell32_extension_hidden(const char *name);

/**
 * @brief The type the shell gives a file or a folder: its class's name, or its extension
 */
void shell32_type_name(const char *name, bool folder, char *out, size_t size);

/**
 * @brief A drive's name as the shell shows it: its label as a name is shown, then its letter in
 * brackets; " (C:)", with its leading space, for a drive with no label or none to read.
 *
 * @param label The drive's label, "" for none.
 * @param letter The drive's letter.
 * @param out Where the name goes.
 * @param size The room at @p out.
 */
void shell32_drive_shown(const char *label, char letter, char *out, uint32_t size);

DWORD WINAPI sh32_SHFileOperationA(void *lpFileOp);

/**
 * @brief Free what FOF_WANTMAPPINGHANDLE gave a program (SHELL32 #214)
 */
void WINAPI sh32_SHFreeNameMappings(DWORD hNameMappings);

DWORD WINAPI sh32_SHGetFileInfoA(const char *pszPath, DWORD dwFileAttributes, void *psfi,
                                 UINT cbFileInfo, UINT uFlags);

LONG WINAPI sh32_ShellAboutA(DWORD hWnd, const char *szApp, const char *szOtherStuff, DWORD hIcon);

/* Exported by ordinal only, #184, as Windows 95 exports it. */
WORD WINAPI sh32_ArrangeWindows(DWORD hwndParent, DWORD wFlags, DWORD lpRect, DWORD cKids,
                                DWORD lpKids);

/*
 * What the kernel sends the shell's desktop as WM_COPYDATA, after the tray's
 * kinds 0 and 1 (ADR-217, ADR-228): a folder to open, as the show command and
 * the path; a change SHChangeNotify was told of.
 */
#define SHELL32_SHELL_OPEN_FOLDER 2U
#define SHELL32_SHELL_CHANGE 3U

/**
 * @brief Send @p size bytes to the shell's desktop, the window of class Progman,
 *        as WM_COPYDATA of @p kind
 *
 * @return true when a shell took it, answering other than 0
 */
bool shell32_tell_shell(uint32_t kind, const void *bytes, uint32_t size);

/* The words for a missing file, its name where Windows 95 has it (92R:26-31, Q92Rnofi). */
#define SHELL32_NOT_FOUND_BEFORE "There is no file '"
#define SHELL32_NOT_FOUND_AFTER                                                                    \
    "'. Check how its name and its folder are spelt. If they are right, a library it needs may "   \
    "be missing."

#define SHELL32_VERB_MAX 32U
#define SHELL32_CLASS_MAX 64U

/* What a ShellExecute call asks for, its texts the kernel's (ADR-664). */
typedef struct
{
    /* NULL for the class's own first verb. */
    const char *verb;
    /* An empty one is the folder C:\. */
    const char *file;
    const char *parameters;
    const char *directory;
    uint32_t show;
    /* The class the file is opened with, by its name or by an open key; NULL and 0 for its own. */
    const char *class_name;
    uint32_t class_key;
    /* Where the started program's handle goes, the caller's to close; NULL for none. */
    DWORD *process;
} ShellExecution;

typedef struct
{
    /* ShellExecuteA's answer: above 32 for what was started or opened. */
    uint32_t instance;
    /* The last error it leaves. */
    DWORD error;
} ShellExecuted;

/**
 * @brief Start the program, open the document with its class's command
 *        (ADR-190), or have the shell open the folder (ADR-228)
 *
 * The last error is left to the caller.
 */
ShellExecuted shell32_execute(const ShellExecution *how);

/**
 * @brief Have the shell open a place only it has, named as it names it ("::DRIVES")
 *
 * @param how Whose verb and show command are read, and no more
 */
ShellExecuted shell32_open_place(const char *place, const ShellExecution *how);

/** @brief What a folder the shell opened answers */
ShellExecuted shell32_folder_opened(void);

/** @brief What a failure with this error answers */
ShellExecuted shell32_failed(DWORD error);

/** @brief ShellExecuteExA's request, a SHELLEXECUTEINFOA */
BOOL WINAPI sh32_ShellExecuteExA(void *lpExecInfo);

/* Exported by ordinal only: #48, #181 and #195, as Windows 95 exports them. */
void WINAPI sh32_PathSetDlgItemPath(DWORD hDlg, DWORD id, const char *pszPath);
DWORD WINAPI sh32_RegisterShellHook(DWORD hwnd, DWORD fn);
void WINAPI sh32_SHFree(DWORD pv);
DWORD WINAPI sh32_RunFileDlg(DWORD hwndOwner, DWORD hIcon, const char *lpszDir,
                             const char *lpszTitle, const char *lpszDesc, DWORD uFlags);
DWORD WINAPI sh32_ExitWindowsDialog(DWORD hwndOwner);

/**
 * @brief The procedure of the window that dims the screen behind the Shut Down
 *        box: it goes once another window than its own is active (ADR-828)
 */
uint32_t shell32_fake_desktop_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                        uint32_t wparam, uint32_t lparam);

/**
 * @brief SYSCALL_SHELL_END_SESSION: ask every window whether the session may
 *        end, and end it, or take the dimming away where one says no
 *
 * @param how An INIT_SESSION_* value; for what is no way to end a session
 *            here, nothing is done
 */
void shell32_end_session(uint32_t how);

DWORD WINAPI sh32_FindExecutableA(const char *lpFile, const char *lpDirectory, char *lpResult);
BOOL WINAPI sh32_Shell_NotifyIconA(DWORD dwMessage, const void *lpData);
DWORD WINAPI sh32_SHAppBarMessage(DWORD dwMessage, void *pData);
DWORD WINAPI sh32_ShellExecuteA(DWORD hwnd, const char *lpOperation, const char *lpFile,
                                const char *lpParameters, const char *lpDirectory, LONG nShowCmd);

void WINAPI sh32_DragAcceptFiles(DWORD hWnd, BOOL fAccept);

UINT WINAPI sh32_DragQueryFileA(DWORD hDrop, UINT iFile, char *lpszFile, UINT cch);

void WINAPI sh32_DragFinish(DWORD hDrop);

BOOL WINAPI sh32_DragQueryPoint(DWORD hDrop, void *lppt);

DWORD WINAPI sh32_SHGetMalloc(DWORD *ppMalloc);

DWORD WINAPI sh32_SHBrowseForFolderA(const void *lpbi);

/*
 * The IMalloc's methods SHELL32's code enters (ADR-241): each its private
 * call's answer, on the process heap.
 */
uint32_t shell32_malloc_alloc(uint32_t size);
uint32_t shell32_malloc_realloc(uint32_t block, uint32_t size);
void shell32_malloc_free(uint32_t block);
uint32_t shell32_malloc_size(uint32_t block);
uint32_t shell32_malloc_query(uint32_t riid, uint32_t ppv);

/**
 * @brief An address in SHELL32's own code, alike in every process; 0 for none
 *
 * @param offset One of SHELL32_CODE_'s
 */
uint32_t shell32_code_address(uint32_t offset);

DWORD WINAPI sh32_ExtractIconA(DWORD hInst, const char *lpszExeFileName, UINT nIconIndex);

UINT WINAPI sh32_ExtractIconExA(const char *lpszFile, LONG nIconIndex, DWORD *phiconLarge,
                                DWORD *phiconSmall, UINT nIcons);

/**
 * @brief The folder a CSIDL names, from Shell Folders or under the Windows folder
 *
 * @return false for a CSIDL that is no folder of the file system
 */
bool shell32_special_path(uint32_t csidl, char path[FILE_PATH_MAX]);

/* What GetDriveTypeA answers, which a drive's item keeps. */
#define DRIVE_NO_ROOT_DIR 1U
#define DRIVE_FIXED 3U
#define DRIVE_CDROM 5U

/**
 * @brief A drive's name as the shell shows it, its label asked of its server; before any gateway
 *
 * @return ERROR_SUCCESS, or the label's error, which is then the last one
 */
DWORD shell32_drive_name(char letter, char *out, uint32_t size);

/**
 * @brief A drive's item, its label asked of its server; before any gateway
 *
 * The last error is the label's where there is none to be had: 21 with no
 * disc in the drive, 13 for a drive that is not there (Q85SHL2 cd, Q113PARS
 * no_drive).
 */
void shell32_drive_item(char letter, uint8_t out[IDLIST_DRIVE_SIZE]);

/**
 * @brief The item of what a search found, as idlist_entry_item makes one
 */
uint32_t shell32_entry_item(FsFindEntry *entry, uint8_t *out, uint32_t capacity);

/**
 * @brief The items of names one inside another, each found by a search, added
 *        to a list; before any gateway
 *
 * @param[in,out] path The folder the first name is in; then the last one's
 *                own path, each name as its entry has it
 * @param names "WINDOWS\\WIN.INI", a backslash after the last or not
 * @param[in,out] end Where in the list they go, and where they end; no terminator follows
 * @return ERROR_SUCCESS, or the first error: ERROR_FILE_NOT_FOUND for a name
 *         that is empty, ERROR_DIRECTORY for one inside a file
 */
DWORD shell32_add_names(char path[FILE_PATH_MAX], const char *names, uint8_t *list,
                        uint32_t capacity, uint32_t *end);

/**
 * @brief The item ID list of a full path, each name found by a search; before any gateway
 *
 * @param[out] error_out The search's error when a name is not there
 * @return the list's size, or 0
 */
uint32_t shell32_path_list(const char *full, uint8_t *out, uint32_t capacity, DWORD *error_out);

/**
 * @brief As shell32_path_list for @p folder, then an item made from @p name alone
 */
uint32_t shell32_path_list_with(const char *folder, const char *name, uint8_t *out,
                                uint32_t capacity, DWORD *error_out);

/**
 * @brief A list from the program's memory, item by item; its size, or 0
 */
uint32_t shell32_read_list(DWORD pidl, uint8_t *out, uint32_t capacity);

/**
 * @brief The list a CSIDL names into @p out, read before any gateway for a
 *        folder of the file system
 *
 * @return its HRESULT, as SHGetSpecialFolderLocation answers it
 */
DWORD shell32_special_list(uint32_t csidl, uint8_t *out, uint32_t capacity, uint32_t *size_out);

/**
 * @brief A list copied into the program's process heap, a block SHFree frees; 0 when none
 *        can be had
 */
DWORD shell32_give_list(const uint8_t *list, uint32_t size);

/**
 * @brief The file-system path a list names: one that holds nothing names the
 *        desktop's folder, and one that begins with a file or a folder starts
 *        from there (Q113PARS, path)
 */
bool shell32_path_of(const uint8_t *list, uint32_t size, char path[FILE_PATH_MAX]);

/**
 * @brief The file-system path a program's list names (SHGetPathFromIDListA's rule)
 *
 * @return false when the list is unreadable or names no file-system place
 */
bool shell32_list_path(DWORD pidl, char path[FILE_PATH_MAX]);

/* One of the shell's own items on the desktop: its item, IDLIST_COMPUTER_SIZE bytes. */
typedef struct
{
    const uint8_t *item;
    const char *name;
    /* What the shell calls its folder window's place (programs/shell/folder.h). */
    const char *place;
    uint32_t attributes;
} Shell32OwnItem;

/**
 * @brief The shell's own items on the desktop, in the order it lists them: My
 *        Computer, then the Recycle Bin
 *
 * @return NULL past the last
 */
const Shell32OwnItem *shell32_own_item(uint32_t index);

/** @brief The desktop's folder, an IShellFolder (ADR-663) */
DWORD WINAPI sh32_SHGetDesktopFolder(DWORD *ppshf);

/** @brief What a folder's item says of its file, as WIN32_FIND_DATAA holds it */
DWORD WINAPI sh32_SHGetDataFromIDListA(DWORD psf, DWORD pidl, int nFormat, void *pv, int cb);

/**
 * @brief A folder's methods and its list's, private calls 0xF0D0 and 0xF0D1 (user_startup.h)
 *
 * @param method Its number in SHELL32_FOLDER_METHODS, or in SHELL32_LIST_METHODS
 * @param arguments Where the program's arguments are, the object first
 */
uint32_t shell32_folder_serve(uint32_t method, uint32_t arguments);
uint32_t shell32_folder_list_serve(uint32_t method, uint32_t arguments);

/** @brief The Recycle Bin's verbs, private calls 0xF019-0xF01C (ADR-229, user_startup.h) */
DWORD shell32_bin_list(DWORD buffer, DWORD capacity);
DWORD shell32_bin_restore(DWORD request);
DWORD shell32_bin_delete(DWORD request);
DWORD shell32_bin_empty(DWORD owner);
DWORD shell32_item_link(DWORD request);

/**
 * @brief Tell the shell that the Recycle Bin's icon changed, its DefaultIcon now
 *        @p index (SHCNE_UPDATEIMAGE, as SHChangeNotify tells it, ADR-228)
 */
void shell32_tell_bin_icon(uint32_t index);

DWORD WINAPI sh32_SHGetSpecialFolderLocation(DWORD hwndOwner, DWORD nFolder, DWORD *ppidl);
BOOL WINAPI sh32_SHGetPathFromIDListA(DWORD pidl, char *pszPath);
void WINAPI sh32_SHAddToRecentDocs(UINT uFlags, DWORD pv);
void WINAPI sh32_SHChangeNotify(LONG wEventId, UINT uFlags, DWORD dwItem1, DWORD dwItem2);
DWORD WINAPI sh32_ILCreateFromPath(const char *pszPath);

#ifdef __cplusplus
}
#endif

#endif /* _SHELL32_H_ */
