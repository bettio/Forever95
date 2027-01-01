/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* STYLE EXCEPTION: entry points keep the Windows spelling of the API they
 * implement, so the export table and the implementation read alike.
 */

#include "shell32.h"

#include "../../../programs/vmhost/include/pif.h"
#include "classify.h"
#include "file.h"
#include "gui_gateway.h"
#include "icon.h"
#include "kernel32.h"
#include "libk.h"
#include "link_read.h"
#include "process.h"
#include "registry.h"
#include "user32_internal.h"
#include "user_access.h"
#include "volume.h"

/* SHGetFileInfoA's flags. */
#define SHGFI_SMALLICON 0x00000001U
#define SHGFI_OPENICON 0x00000002U
#define SHGFI_PIDL 0x00000008U
#define SHGFI_USEFILEATTRIBUTES 0x00000010U
#define SHGFI_ICON 0x00000100U
#define SHGFI_DISPLAYNAME 0x00000200U
#define SHGFI_TYPENAME 0x00000400U
#define SHGFI_ATTRIBUTES 0x00000800U
#define SHGFI_ICONLOCATION 0x00001000U
#define SHGFI_EXETYPE 0x00002000U
#define SHGFI_SYSICONINDEX 0x00004000U
#define SHGFI_LINKOVERLAY 0x00008000U

/* The SHGFI_ flags that ask for something; the others only say how. */
#define SHGFI_ASKS                                                                                 \
    (SHGFI_ICON | SHGFI_DISPLAYNAME | SHGFI_TYPENAME | SHGFI_ATTRIBUTES | SHGFI_ICONLOCATION |     \
     SHGFI_EXETYPE | SHGFI_SYSICONINDEX)

#define CLASSES "SOFTWARE\\Classes\\"
#define SHELL32_FILE "C:\\WINDOWS\\SYSTEM\\SHELL32.DLL"

/*
 * SHELL32's own icons by index: a document, a program, a folder, an open one, a disk drive, a
 * CD-ROM drive.
 */
#define SHELL_INDEX_DOCUMENT 0
#define SHELL_INDEX_PROGRAM 2
#define SHELL_INDEX_FOLDER 3
#define SHELL_INDEX_FOLDER_OPEN 4
#define SHELL_INDEX_DRIVE 8
#define SHELL_INDEX_CDROM 11

#define FILE_ATTRIBUTE_SYSTEM 0x00000004U

/* SHFILEINFOA, as a program lays it out. */
typedef struct
{
    DWORD hIcon;
    int32_t iIcon;
    DWORD dwAttributes;
    char szDisplayName[260];
    char szTypeName[80];
} SHFILEINFOA;

_Static_assert(sizeof(SHFILEINFOA) == 352, "SHFILEINFOA is 352 bytes");

typedef enum
{
    InfoDrive,
    InfoFolder,
    InfoFile
} info_kind_t;

/* Where a file's icon is looked for, and what is shown where there is none. */
typedef struct
{
    /* The file it is in and its index there, looked for only where @c own. */
    char file[FILE_PATH_MAX];
    int32_t index;
    bool own;
    /* Whether @c file is the file itself, not one its class names for every file of the type. */
    bool itself;
    /* Whether @c file is a program, which with no icon of its own shows what runs it. */
    bool program;
    /* SHELL32's own picture otherwise, and its index there. */
    uint32_t picture;
    int32_t shell_index;
} IconPlace;

typedef struct
{
    info_kind_t kind;
    /* The full path, its last name as the directory has it, and its extension with the dot. */
    char full[FILE_PATH_MAX];
    char name[FILE_PATH_MAX];
    const char *extension;
    /* The class its extension names under HKEY_CLASSES_ROOT, or "". */
    char class_name[FILE_PATH_MAX];
    /* A file that is there, given as a folder with SHGFI_USEFILEATTRIBUTES; one not there. */
    bool given_mismatch;
    bool missing;
    /* Given its attributes, a path whose last element is no name: it shows none. */
    bool nameless;
} InfoTarget;

static bool class_value(const char *path, const char *value_name, char *out, size_t size,
                        bool *present_out)
{
    Registry *registry = registry_machine();
    uint32_t key;
    RegistryValueView value;
    bool found = false;

    if (present_out != NULL) {
        *present_out = false;
    }
    if (registry_open(registry, REGISTRY_LOCAL_MACHINE, path, false, &key, NULL) != RegistryOk) {
        return false;
    }
    if (registry_query(registry, key, value_name, &value) == RegistryOk) {
        if (present_out != NULL) {
            *present_out = true;
        }
        if (value.type == REGISTRY_TYPE_SZ && value.data_length > 1 && value.data_length <= size) {
            memcpy(out, value.data, value.data_length);
            out[value.data_length - 1] = '\0';
            found = true;
        }
    }
    registry_close(registry, key);

    return found;
}

static void class_path(char *out, size_t size, const char *a, const char *b)
{
    out[0] = '\0';
    if (strlen(CLASSES) + strlen(a) + strlen(b) + 1 > size) {
        return;
    }
    memcpy(out, CLASSES, strlen(CLASSES) + 1);
    memcpy(out + strlen(out), a, strlen(a) + 1);
    memcpy(out + strlen(out), b, strlen(b) + 1);
}

static bool is_upper(char c)
{
    return c >= 'A' && c <= 'Z';
}

static char lower(char c)
{
    return is_upper(c) ? (char) (c - 'A' + 'a') : c;
}

/*
 * The shell shows a name in capitals, as an 8.3 name or a volume's label
 * comes, with its first letter alone in capitals: "Q85doc", "W95tflop",
 * "Kernel32.dll" (85:322-468, 85R:72). A name with a small letter is shown as
 * it is.
 */
static void pretty(char *name)
{
    for (const char *at = name; *at != '\0'; at++) {
        if (*at >= 'a' && *at <= 'z') {
            return;
        }
    }
    for (char *at = name + 1; *at != '\0'; at++) {
        *at = lower(*at);
    }
}

/*
 * A drive's name: its label shown as the shell shows a name, a space, then
 * its letter in brackets (Q100SHL d: "W95tflop (D:)"); with no label the
 * name starts with that space (85:246, " (C:)"), and so does a drive's with
 * no disc in (85:273, " (E:)").
 */
void shell32_drive_shown(const char *label, char letter, char *out, uint32_t size)
{
    char shown[33];
    size_t length = 0;
    char upper = (letter >= 'a' && letter <= 'z') ? (char) (letter - 'a' + 'A') : letter;

    while (length + 1 < sizeof(shown) && label[length] != '\0') {
        shown[length] = label[length];
        length++;
    }
    shown[length] = '\0';
    pretty(shown);
    if (size < length + 6U) {
        if (size != 0) {
            out[0] = '\0';
        }
        return;
    }
    memcpy(out, shown, length);
    out[length] = ' ';
    out[length + 1] = '(';
    out[length + 2] = upper;
    out[length + 3] = ':';
    out[length + 4] = ')';
    out[length + 5] = '\0';
}

/* What a name says of its file: the extension, and the class it names. */
static void classify(InfoTarget *target)
{
    target->extension = NULL;
    for (const char *at = target->name; *at != '\0'; at++) {
        if (*at == '.') {
            target->extension = at;
        }
    }
    target->class_name[0] = '\0';
    if (target->kind == InfoFile && target->extension != NULL) {
        char key[FILE_PATH_MAX];

        class_path(key, sizeof(key), target->extension, "");
        (void) class_value(key, NULL, target->class_name, sizeof(target->class_name), NULL);
    }
}

/* A registered class's extension is hidden, unless the class says to show it (.dll's). */
static bool extension_hidden(const InfoTarget *target)
{
    char path[FILE_PATH_MAX];
    char unused[4];
    bool always = false;

    if (target->class_name[0] == '\0') {
        return false;
    }
    class_path(path, sizeof(path), target->class_name, "");
    (void) class_value(path, "AlwaysShowExt", unused, sizeof(unused), &always);

    return !always;
}

static void display_name(const InfoTarget *target, char *out)
{
    if (target->nameless) {
        out[0] = '\0';
        return;
    }
    if (target->kind == InfoDrive) {
        char label[33];
        DWORD error = kernel32_served_label(target->full[0], label, sizeof(label));

        /* Q85SHL2 cd: a drive with no disc leaves the error its label's lookup met (21). */
        if (error != ERROR_SUCCESS) {
            thread_set_last_error(error);
        }
        shell32_drive_shown(label, target->full[0], out,
                            sizeof(((SHFILEINFOA *) 0)->szDisplayName));
        return;
    }

    size_t length = strlen(target->name);

    /*
     * The extension goes first, then the rest is shown so: SAVEDNX.txt is
     * "Savednx" (99C3:67: Notepad's title after a Save As that added .txt).
     */
    memcpy(out, target->name, length + 1);
    if (target->kind == InfoFile && target->extension != NULL && extension_hidden(target)) {
        out[target->extension - target->name] = '\0';
    }
    pretty(out);
}

/*
 * A folder's and a drive's type is "File Folder"; a file's is its class's
 * name, or for an extension no class has "<EXT> ", four characters for
 * ".q85" (85:466-468: Windows 95's text ends there); with no extension
 * "File" (PROVISIONAL: as Explorer's Type column says, R11:2187-2197).
 */
static void type_name(const InfoTarget *target, char *out, size_t size)
{
    char path[FILE_PATH_MAX];

    if (target->kind != InfoFile) {
        memcpy(out, "File Folder", 12);
        return;
    }
    if (target->class_name[0] != '\0') {
        class_path(path, sizeof(path), target->class_name, "");
        if (class_value(path, NULL, out, size, NULL)) {
            return;
        }
    }
    if (target->extension == NULL || target->extension[1] == '\0') {
        memcpy(out, "File", 5);
        return;
    }

    size_t at = 0;

    for (const char *letter = target->extension + 1; *letter != '\0' && at + 2 < size; letter++) {
        out[at++] = (*letter >= 'a' && *letter <= 'z') ? (char) (*letter - 'a' + 'A') : *letter;
    }
    out[at++] = ' ';
    out[at] = '\0';
}

static bool is_pif(const InfoTarget *target)
{
    return target->kind == InfoFile && strcmp(target->class_name, "piffile") == 0;
}

/* SHELL32's index for a drive's, a folder's or a document's own picture, and its picture here. */
static int32_t shell_index(const InfoTarget *target, uint32_t flags, uint32_t *picture_out)
{
    /* Q85SHL2 cd: a CD-ROM drive's own picture, SHELL32's 11th. */
    if (target->kind == InfoDrive && volume_is_cd_rom((uint8_t) target->full[0])) {
        *picture_out = GfxIconCdrom;
        return SHELL_INDEX_CDROM;
    }
    if (target->kind == InfoDrive) {
        *picture_out = GfxIconDrive;
        return SHELL_INDEX_DRIVE;
    }
    if (target->kind == InfoFolder) {
        bool open = (flags & SHGFI_OPENICON) != 0;

        *picture_out = open ? GfxIconFolderOpen : GfxIconFolder;
        return open ? SHELL_INDEX_FOLDER_OPEN : SHELL_INDEX_FOLDER;
    }
    /*
     * A batch file's picture is its own; its index stays the document's
     * (PROVISIONAL: Windows 95's batfile DefaultIcon was not read).
     */
    if (target->kind == InfoFile && strcmp(target->class_name, "batfile") == 0) {
        *picture_out = GfxIconBatch;
        return SHELL_INDEX_DOCUMENT;
    }
    /*
     * So is a PIF's that names no icon; its index stays the document's (PROVISIONAL: Windows
     * 95 takes one of PIFMGR.DLL's, at whatever index the system's list has it).
     */
    if (is_pif(target)) {
        *picture_out = GfxIconPif;
        return SHELL_INDEX_DOCUMENT;
    }
    *picture_out = GfxIconDocument;

    return SHELL_INDEX_DOCUMENT;
}

/* A program's file, by its class, whose picture says what runs it when it has no other. */
static bool is_program(const InfoTarget *target)
{
    return target->kind == InfoFile && (strcmp(target->class_name, "exefile") == 0 ||
                                        strcmp(target->class_name, "comfile") == 0);
}

/*
 * Where a file's own icon is: its class's DefaultIcon, "%1" for a program's
 * own first icon, else a file and an index. None is the shell's document
 * picture, or a program's: Windows 95's one for every program (its NOSUCH.EXE,
 * 85:526-534), which it also names for a .COM, "shell32.dll,2".
 */
static void file_icon_place(const InfoTarget *target, IconPlace *place)
{
    char path[FILE_PATH_MAX];
    char value[FILE_PATH_MAX];

    memcpy(place->file, target->full, strlen(target->full) + 1);
    place->index = 0;
    place->own = false;
    place->program = is_program(target);
    if (place->program) {
        place->picture = GfxIconApplication;
        place->shell_index = SHELL_INDEX_PROGRAM;
    }
    if (target->class_name[0] == '\0' || strcmp(target->class_name, "comfile") == 0) {
        return;
    }
    class_path(path, sizeof(path), target->class_name, "\\DefaultIcon");
    if (!class_value(path, NULL, value, sizeof(value), NULL)) {
        return;
    }
    place->own = true;
    place->itself = strcmp(value, "%1") == 0;
    if (place->itself) {
        return;
    }

    char *comma = NULL;

    for (char *at = value; *at != '\0'; at++) {
        if (*at == ',') {
            comma = at;
        }
    }

    int32_t index = 0;

    if (comma != NULL) {
        bool negative = comma[1] == '-';

        *comma = '\0';
        for (const char *digit = comma + (negative ? 2 : 1); *digit >= '0' && *digit <= '9';
             digit++) {
            index = index * 10 + (*digit - '0');
        }
        index = negative ? -index : index;
    }
    memcpy(place->file, value, strlen(value) + 1);
    place->index = index;
}

/* A shortcut, by its class's mark: Windows 95 marks a .LNK's and a .PIF's. */
static bool is_link(const InfoTarget *target)
{
    char path[FILE_PATH_MAX];
    char unused[4];
    bool marked = false;

    if (target->kind != InfoFile || target->class_name[0] == '\0') {
        return false;
    }
    class_path(path, sizeof(path), target->class_name, "");
    (void) class_value(path, "IsShortcut", unused, sizeof(unused), &marked);

    return marked;
}

static bool find_target(const char *path, uint32_t given_attributes, bool use_given, bool asks,
                        InfoTarget *target);

/*
 * A shortcut's picture: the icon it names, else its target's own or the
 * shell's for its target (a folder's, a document's), its target read from
 * the file before the gateway. The place stays as it is for a shortcut that
 * cannot be read or whose target is gone.
 */
static void link_icon_place(const InfoTarget *link_target, uint32_t flags, IconPlace *place)
{
    ShellLink link;
    InfoTarget pointed;
    ExtractRead read;
    bool read_whole;

    shell32_extract_read(link_target->full, &read);
    read_whole = read.bytes != NULL && link_read(read.bytes, read.size, &link);
    shell32_extract_done(&read);
    if (!read_whole) {
        return;
    }
    if (link.icon_file[0] != '\0') {
        memcpy(place->file, link.icon_file, strlen(link.icon_file) + 1);
        place->index = link.icon_index;
        place->own = true;
        return;
    }
    if (link.target[0] == '\0' || !find_target(link.target, 0, false, false, &pointed)) {
        return;
    }
    place->shell_index = shell_index(&pointed, flags, &place->picture);
    if (pointed.kind == InfoFile) {
        file_icon_place(&pointed, place);
    }
}

/*
 * The icon a PIF names, which only Windows 95's section of one can: PIFMGR.DLL's
 * by its number, or another file's. The place stays as it is for a PIF that
 * names none.
 */
static void pif_icon_place(const InfoTarget *target, IconPlace *place)
{
    ExtractRead read;
    PifFile pif;

    shell32_extract_read(target->full, &read);
    if (read.bytes != NULL && pif_read(read.bytes, read.size, &pif) && pif.icon_file[0] != '\0') {
        memcpy(place->file, pif.icon_file, strlen(pif.icon_file) + 1);
        place->index = pif.icon_index;
        place->own = true;
    }
    shell32_extract_done(&read);
}

/*
 * The picture of a program with no icon of its own: what runs it, sorted as
 * the loader sorts it, whatever its name says (ADR-636). Windows 95 shows its
 * one program picture for all of them.
 */
static uint32_t program_picture(const ExtractRead *read)
{
    const uint8_t *bytes;
    uint32_t size;

    if (!shell32_extract_bytes(read, &bytes, &size)) {
        return GfxIconApplication;
    }
    switch (pe_classify(bytes, size, read->name)) {
    case PeFileDos:
    case PeFileCom:
        return GfxIconDosProgram;
    case PeFileNe:
        return GfxIconWin16Program;
    default:
        return GfxIconApplication;
    }
}

static bool is_separator(char c)
{
    return c == '\\' || c == '/';
}

/*
 * The path find_target goes by; false, its error said, when there is none. One
 * that no file can have has a title all the same where its attributes are given,
 * for nobody looks for it then (Q138ODD, Q86FIND gft lt); but of a name that
 * ends in a '\\' nothing is said then, as never of another computer's, and no
 * error either.
 */
static bool resolve_target(const char *path, bool use_given, InfoTarget *target, bool *nowhere_out)
{
    int32_t part;
    file_path_error_t made = process_path_full(path, target->full, &part);

    *nowhere_out = false;
    if (is_separator(path[0]) && is_separator(path[1])) {
        return false;
    }
    *nowhere_out = use_given && made == FilePathBad;
    if (*nowhere_out) {
        memcpy(target->full, path, strlen(path) + 1);
        return true;
    }

    if (made != FilePathOk) {
        thread_set_last_error(made == FilePathBad ? ERROR_BAD_PATHNAME : ERROR_PATH_NOT_FOUND);
        return false;
    }

    size_t length = strlen(target->full);

    if (use_given && length > 3 && target->full[length - 1] == '\\') {
        return false;
    }
    if (file_path_elsewhere(target->full)) {
        if (!use_given) {
            thread_set_last_error(ERROR_FILE_NOT_FOUND);
        }
        return false;
    }

    return true;
}

/* Where the target is and what it is, looked up on its drive unless the caller said. */
static bool find_target(const char *path, uint32_t given_attributes, bool use_given, bool asks,
                        InfoTarget *target)
{
    uint32_t attributes = given_attributes;
    bool nowhere;

    target->given_mismatch = false;
    target->missing = false;

    /*
     * Given its attributes, a path is named by its last element as it was
     * given, after its last backslash, a trailing dot or a slash in it kept;
     * only "." and ".." are named by the folder they mean. A last element
     * that is empty or holds a colon, a drive's or a root's, names nothing
     * (86F:11-29, as GetFileTitleA reads it: "C:" and "C:\" have no name,
     * "X." is "X.", "A\B/C.TXT" is "B/c", "A:B:C.TXT" none).
     */
    const char *given = path + strlen(path);

    while (given != path && given[-1] != '\\') {
        given--;
    }
    bool dots = strcmp(given, ".") == 0 || strcmp(given, "..") == 0;

    bool colon = false;

    for (const char *at = given; *at != '\0'; at++) {
        colon = colon || *at == ':';
    }
    target->nameless = use_given && (given[0] == '\0' || colon);

    if (!resolve_target(path, use_given, target, &nowhere)) {
        return false;
    }
    if (!nowhere && target->full[3] == '\0') {
        target->kind = InfoDrive;
        target->name[0] = '\0';
        target->extension = NULL;
        target->class_name[0] = '\0';
        return true;
    }
    if (use_given) {
        /*
         * What is there is still asked for the last error when its attributes
         * are, 2 for nothing and 3 for a file given as a folder (85:492-539),
         * but not for its names alone (Q138ODD); and a missing folder given as
         * a system one is refused (dsys, 85:540-541).
         */
        uint32_t found = 0;

        if (nowhere || kernel32_served_attributes(target->full, &found) != ERROR_SUCCESS) {
            target->missing = true;
            if (asks) {
                thread_set_last_error(ERROR_FILE_NOT_FOUND);
            }
            if ((given_attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_SYSTEM)) ==
                (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_SYSTEM)) {
                thread_set_last_error(ERROR_FILE_NOT_FOUND);
                return false;
            }
        } else if ((given_attributes & FILE_ATTRIBUTE_DIRECTORY) != 0 &&
                   (found & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            if (asks) {
                thread_set_last_error(ERROR_PATH_NOT_FOUND);
            }
            target->given_mismatch = true;
        }
    } else {
        /*
         * The path is made a list of items to be looked up, and a backslash at
         * its end adds none (Q113PARS, windows_slash): the folder has its name.
         */
        char *end = target->full + strlen(target->full);

        if (end[-1] == '\\') {
            end[-1] = '\0';
        }
        if (kernel32_served_attributes(target->full, &attributes) != ERROR_SUCCESS) {
            thread_set_last_error(ERROR_FILE_NOT_FOUND);
            return false;
        }
    }
    target->kind = (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0 ? InfoFolder : InfoFile;

    const char *last = target->full + strlen(target->full);

    while (last != target->full && last[-1] != '\\') {
        last--;
    }
    if (use_given && !dots && !target->nameless && strlen(given) < sizeof(target->name)) {
        last = given;
    }
    memcpy(target->name, last, strlen(last) + 1);

    classify(target);

    return true;
}

/* A file in a folder, by its name alone; false for a name longer than a path. */
static bool target_named(const char *name, bool folder, InfoTarget *target)
{
    size_t length = strlen(name);

    if (length >= sizeof(target->name)) {
        return false;
    }
    memset(target, 0, sizeof(*target));
    target->kind = folder ? InfoFolder : InfoFile;
    memcpy(target->name, name, length + 1);
    classify(target);

    return true;
}

bool shell32_extension_hidden(const char *name)
{
    InfoTarget target;

    return target_named(name, false, &target) && target.extension != NULL &&
           extension_hidden(&target);
}

void shell32_type_name(const char *name, bool folder, char *out, size_t size)
{
    InfoTarget target;

    out[0] = '\0';
    if (target_named(name, folder, &target)) {
        type_name(&target, out, size);
    }
}

bool shell32_holds_folders(const char *full)
{
    bool holds = kernel32_has_folders(full);

    if (!holds) {
        thread_set_last_error(ERROR_NO_MORE_FILES);
    }

    return holds;
}

bool shell32_is_link(const char *name)
{
    InfoTarget target;

    return target_named(name, false, &target) && is_link(&target);
}

/* SHGFI_EXETYPE: 'PE' with the subsystem's version for a GUI program, 'NE', 'MZ', or 0. */
static DWORD exe_type(const ExtractRead *read)
{
    const uint8_t *bytes;
    uint32_t size;

    /* A file the boot's catalog holds is read from there, as ExtractIconA reads it. */
    if (!shell32_extract_bytes(read, &bytes, &size) || size < 0x40 || bytes[0] != 'M' ||
        bytes[1] != 'Z') {
        return 0;
    }

    uint32_t header = (uint32_t) bytes[0x3C] | ((uint32_t) bytes[0x3D] << 8) |
                      ((uint32_t) bytes[0x3E] << 16) | ((uint32_t) bytes[0x3F] << 24);

    if (header + 0x60 <= size && bytes[header] == 'P' && bytes[header + 1] == 'E') {
        const uint8_t *optional = bytes + header + 24;
        uint32_t subsystem = (uint32_t) optional[68] | ((uint32_t) optional[69] << 8);
        uint32_t major = (uint32_t) optional[48] | ((uint32_t) optional[49] << 8);
        uint32_t minor = (uint32_t) optional[50] | ((uint32_t) optional[51] << 8);

        /* IMAGE_SUBSYSTEM_WINDOWS_GUI is shown with its version, a console program with none. */
        return subsystem == 2 ? ((major << 24) | (minor << 16) | 0x4550U) : 0x4550U;
    }
    if (header + 0x40 <= size && bytes[header] == 'N' && bytes[header + 1] == 'E') {
        return ((uint32_t) bytes[header + 0x3F] << 24) | ((uint32_t) bytes[header + 0x3E] << 16) |
               0x454EU;
    }

    return 0x5A4DU;
}

/*
 * Run 9's Q85SHL2 (85:244-566; R9:988-1069) says what each flag writes:
 * hIcon is written 0 unless SHGFI_ICON is asked, both names empty unless
 * asked, iIcon only by an icon flag, dwAttributes by SHGFI_ATTRIBUTES or
 * SHGFI_ICON; SHGFI_EXETYPE alone touches nothing and answers the type, and
 * with any other flag is ignored (85:553-554, missu's exe); a
 * NULL path answers 0 with the last error 0; a missing file 0 with 2, hIcon
 * and the names written. The last error is otherwise left alone.
 *
 * A shortcut's picture is the icon it names, else its target's, with
 * SHELL32's arrow at its bottom left, and SHGFI_LINKOVERLAY lays the arrow
 * over any picture (85:258-259, 334-335, 373-374). A PIF is a shortcut to a
 * DOS program, whose own picture it does not take. The index of an icon that
 * was found is its place in its file, where Windows 95 answers the system
 * image list's; of any other picture, SHELL32's.
 *
 * Not built (PROVISIONAL): SHGFI_SYSICONINDEX, whose answer is the system
 * image list, COMCTL32's, which this kernel's SHELL32 does not make: it
 * answers 0, as Windows 95 does with no structure; the selected blend; a
 * volume's label in a drive's name; SHGFI_PIDL.
 */
DWORD WINAPI sh32_SHGetFileInfoA(const char *pszPath, DWORD dwFileAttributes, void *psfi,
                                 UINT cbFileInfo, UINT uFlags)
{
    char path[FILE_PATH_MAX];
    InfoTarget target;
    SHFILEINFOA info;
    ExtractRead read;
    IconPlace place;

    (void) cbFileInfo;

    if (pszPath == NULL) {
        thread_set_last_error(ERROR_SUCCESS);
        return 0;
    }
    if ((uFlags & (SHGFI_PIDL | SHGFI_SYSICONINDEX)) != 0 ||
        process_user_string(path, sizeof(path), pszPath) != UserAccessOk) {
        return 0;
    }

    bool use_given = (uFlags & SHGFI_USEFILEATTRIBUTES) != 0;

    if (uFlags == SHGFI_EXETYPE) {
        int32_t part;
        DWORD type = 0;

        if (process_path_full(path, target.full, &part) == FilePathOk && target.full[3] != '\0') {
            size_t length = strlen(target.full);

            /* A batch file answers as COMMAND.COM, 'MZ' (85:561-565; PROVISIONAL, by its name). */
            if (length > 4 && target.full[length - 4] == '.' &&
                lower(target.full[length - 3]) == 'b' && lower(target.full[length - 2]) == 'a' &&
                lower(target.full[length - 1]) == 't') {
                return 0x5A4DU;
            }
            shell32_extract_read(target.full, &read);
            type = exe_type(&read);
            shell32_extract_done(&read);
        }

        return type;
    }
    if (psfi == NULL || !process_copy_in(&info, psfi, sizeof(info))) {
        return 0;
    }

    info.hIcon = 0;
    info.szDisplayName[0] = '\0';
    info.szTypeName[0] = '\0';
    if (!find_target(path, dwFileAttributes, use_given, (uFlags & SHGFI_ATTRIBUTES) != 0,
                     &target)) {
        (void) process_copy_out(psfi, &info, sizeof(info));
        return 0;
    }

    bool linked = (uFlags & SHGFI_ICON) != 0 && !use_given && is_link(&target);

    memset(&place, 0, sizeof(place));
    place.shell_index = shell_index(&target, uFlags, &place.picture);
    if (target.kind == InfoFile) {
        file_icon_place(&target, &place);
    }
    if (linked && is_pif(&target)) {
        pif_icon_place(&target, &place);
    } else if (linked) {
        link_icon_place(&target, uFlags, &place);
    }
    if (use_given) {
        /* A program's own icon is still looked for, and not found (85:526-534, missx). */
        if ((uFlags & SHGFI_ICON) != 0 && place.program && place.own && target.missing) {
            thread_set_last_error(ERROR_FILE_NOT_FOUND);
        }
        /* The file is not read; its class's icon is, as Nosuch.txt's was (85:495-511, missu). */
        place.own = place.own && !place.itself;
        place.program = false;
    }

    bool reads = (uFlags & SHGFI_ICON) != 0 && (place.own || place.program);

    if (reads) {
        shell32_extract_read(place.file, &read);
    }

    /* Asked for its attributes, a folder is looked through for one in it (85:297, 630). */
    bool holds_folders = target.kind == InfoFolder && !use_given &&
                         (uFlags & SHGFI_ATTRIBUTES) != 0 && shell32_holds_folders(target.full);

    GuiCall call;

    gui_gateway_enter(&call, GuiOpLoadResource);
    if ((uFlags & SHGFI_ICON) != 0) {
        uint32_t size = (uFlags & SHGFI_SMALLICON) != 0 ? 16U : 32U;

        info.hIcon = place.own ? shell32_extract_icon(&call, &read, place.index, size) : 0;
        info.iIcon = info.hIcon != 0 ? place.index : place.shell_index;
        if (info.hIcon == 0) {
            info.hIcon = user32_icon_from_system_picture(
                &call, place.program ? program_picture(&read) : place.picture, size);
        }
        if (info.hIcon != 0 && (linked || (uFlags & SHGFI_LINKOVERLAY) != 0)) {
            info.hIcon = user32_icon_overlaid(&call, info.hIcon, GfxIconLink);
        }
    }
    gui_gateway_leave(&call);
    if (reads) {
        shell32_extract_done(&read);
    }

    if ((uFlags & SHGFI_DISPLAYNAME) != 0) {
        display_name(&target, info.szDisplayName);
    }
    if ((uFlags & SHGFI_TYPENAME) != 0) {
        type_name(&target, info.szTypeName, sizeof(info.szTypeName));
    }
    if ((uFlags & (SHGFI_ATTRIBUTES | SHGFI_ICON)) != 0) {
        bool asked = (uFlags & SHGFI_ATTRIBUTES) != 0;

        if (use_given && target.given_mismatch) {
            /* Q85DOC.TXT given as a folder reads as a folder with its icon (85:535-539). */
            info.dwAttributes = ATTRIBUTES_FOLDER;
        } else if (use_given && (uFlags & SHGFI_ICON) == 0) {
            info.dwAttributes = 0xFFFFFFFFU;
        } else if (target.kind == InfoDrive) {
            info.dwAttributes = asked ? ATTRIBUTES_DRIVE : 0;
        } else if (target.kind == InfoFolder) {
            info.dwAttributes = ATTRIBUTES_FOLDER | (holds_folders ? SFGAO_HASSUBFOLDER : 0);
        } else {
            info.dwAttributes = ATTRIBUTES_FILE | (is_link(&target) ? SFGAO_LINK : 0);
        }
    }
    if ((uFlags & SHGFI_ICONLOCATION) != 0) {
        /* A drive's and a folder's are SHELL32's; a file's an empty name and 0 (85:252-533). */
        if (target.kind == InfoFile) {
            info.iIcon = 0;
        } else {
            memcpy(info.szDisplayName, SHELL32_FILE, sizeof(SHELL32_FILE));
            info.iIcon = place.shell_index;
        }
    }
    if (!process_copy_out(psfi, &info, sizeof(info))) {
        return 0;
    }

    return 1;
}
