/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "f95setup.h"

#include "dos/setup_ini.h"
#include "dos/setup_paths.h"
#include "freedos.h"
#include "packages.h"
#include "zip.h"

#define DOS_DIR "C:\\FREEDOS"
#define F95_COM "C:\\WINDOWS\\F95.COM"
#define KERNEL_SYS "C:\\KERNEL.SYS"
/* FreeDOS's kernel for a 386, which Forever95 needs anyway, takes the name its boot code loads. */
#define KERNEL_386 DOS_DIR "\\BIN\\KERNL386.SYS"
/* With it FreeDOS's prompt draws what programs send as ANSI's sequences. */
#define NANSI_SYS DOS_DIR "\\BIN\\NANSI.SYS"
#define COMMAND_FOLDER DOS_DIR "\\LINKS\\"
#define FDCONFIG_SYS "C:\\FDCONFIG.SYS"
#define FDAUTO_BAT "C:\\FDAUTO.BAT"
#define START_LIST "C:\\WINDOWS\\SYSTEM\\F95\\START.LST"
#define START_LIST_TWO_DISKS "C:\\WINDOWS\\SYSTEM\\F95\\START2.LST"
#define ASIDE_FOLDER "C:\\F95OLD"
#define START_TEXT_SIZE 1024U
#define COMMAND_TEXT_SIZE 256U
/* A package has no more commands than this: their paths go into its list too. */
#define COMMANDS_MOST 8U
#define FILE_ATTRIBUTE_ARCHIVE 0x00000020UL
/* The kernel's copy, the two start files and the boot code. */
#define START_STEPS 4U

static CabInflate inflate;
/* What a package's file is unpacked into, as large as the largest so far. */
static BYTE *unpacked;
static DWORD unpacked_size;

static void path_on(const SetupMedia *media, const char *name, char *path)
{
    lstrcpyA(path, media->root);
    lstrcatA(path, name);
}

/* A file of the CD, its text or bytes kept as long as Setup runs. */
static const BYTE *read_from(const SetupMedia *media, const char *name, DWORD *length)
{
    char path[SETUP_PATH_SIZE];

    path_on(media, name, path);

    return setup_file_read(path, length);
}

/* The next file of SETUP.INI's [Files]: where it is on the CD, and where it goes. */
static BOOL next_file(const SetupMedia *media, uint32_t *cursor, char *from, char *to)
{
    char entry[SETUP_PATH_SIZE / 2];

    if (setup_ini_line(media->files, media->files_length, "Files", cursor, entry, sizeof(entry)) !=
            SetupIniOk ||
        !setup_paths_entry(entry)) {
        return FALSE;
    }
    wsprintfA(from, "%sF95\\%s", media->root, entry);
    wsprintfA(to, "C:\\%s", entry);

    return TRUE;
}

static void count_files(SetupMedia *media)
{
    char from[SETUP_PATH_SIZE];
    char to[SETUP_PATH_SIZE];
    WIN32_FIND_DATAA found;
    uint32_t cursor = 0;

    media->files_count = 0;
    media->files_bytes = 0;
    while (next_file(media, &cursor, from, to)) {
        HANDLE search = FindFirstFileA(from, &found);

        if (search != INVALID_HANDLE_VALUE) {
            media->files_bytes += found.nFileSizeLow;
            FindClose(search);
        }
        media->files_count++;
    }
}

static BOOL list_packages(SetupMedia *media)
{
    SetupPackageList *list = &media->packages;

    list->count = setup_packages_count(media->freedos, media->freedos_length);
    list->packages = VirtualAlloc(0, list->count * sizeof(*list->packages),
                                  MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

    return list->packages != 0 && setup_packages_read(media->freedos, media->freedos_length, list);
}

BOOL setup_media_open(SetupMedia *media)
{
    DWORD drives = GetLogicalDrives();

    for (int letter = 0; letter < 26; letter++) {
        DWORD boot_length = 0;

        wsprintfA(media->root, "%c:\\", 'A' + letter);
        if ((drives & (1UL << letter)) == 0 || GetDriveTypeA(media->root) != DRIVE_CDROM) {
            continue;
        }
        media->files = (const char *) read_from(media, "SETUP.INI", &media->files_length);
        media->freedos =
            (const char *) read_from(media, "FREEDOS\\FREEDOS.INI", &media->freedos_length);
        media->boot = read_from(media, "FREEDOS\\BOOT.BIN", &boot_length);
        if (media->files != 0 && media->freedos != 0 && media->boot != 0 &&
            boot_length == SETUP_BOOT_SIZE && list_packages(media)) {
            count_files(media);
            return media->files_count > 0;
        }
    }

    return FALSE;
}

DWORD setup_media_room(const SetupMedia *media, BOOL sources, DWORD cluster_bytes)
{
    SetupPackageSize size = setup_packages_installed_size(&media->packages, sources);

    size.bytes += media->files_bytes;
    size.count += media->files_count;

    return setup_packages_room(size, cluster_bytes);
}

DWORD setup_media_steps(const SetupState *state)
{
    return (state->disk.target == SetupTargetEmpty ? SETUP_DISK_STEPS : 0) +
           setup_packages_installed_size(&state->media.packages, state->sources).count +
           state->media.files_count + START_STEPS;
}

static void tell_format(void *context)
{
    setup_tell(context, "Drive C:");
}

/* A file's bytes out of its package, at @p path, with the package's time and date. */
static BOOL unpack_file(const SetupZip *zip, const SetupZipEntry *entry, const char *path)
{
    FILETIME local;
    FILETIME written;
    HANDLE file;

    if (entry->size > unpacked_size) {
        setup_file_release(unpacked);
        unpacked_size = 0;
        unpacked = VirtualAlloc(0, entry->size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (unpacked == 0) {
            return FALSE;
        }
        unpacked_size = entry->size;
    }
    if (setup_zip_extract(zip, entry, &inflate, unpacked) != SetupZipOk ||
        !setup_file_put_aside(path) || !setup_file_write(path, unpacked, entry->size)) {
        return FALSE;
    }
    if (DosDateTimeToFileTime((WORD) entry->dos_date, (WORD) entry->dos_time, &local) &&
        LocalFileTimeToFileTime(&local, &written)) {
        file = CreateFileA(path, GENERIC_WRITE, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
        if (file != INVALID_HANDLE_VALUE) {
            SetFileTime(file, 0, 0, &written);
            CloseHandle(file);
        }
    }

    return TRUE;
}

/* The folder of @p path made, but for the folder made last. */
static BOOL make_folder_of(const char *path, char *last)
{
    DWORD cut = 0;

    for (DWORD at = 0; path[at] != '\0'; at++) {
        if (path[at] == '\\') {
            cut = at;
        }
    }
    for (DWORD at = 0; last[at] == path[at]; at++) {
        if (at == cut) {
            return TRUE;
        }
    }
    lstrcpyA(last, path);
    last[cut + 1] = '\0';

    return setup_file_make_folders(path);
}

/* The batch file of each of the package's commands, and its path into the package's @p list. */
static BOOL write_commands(SetupState *state, const SetupPackage *package, char *list,
                           DWORD *length)
{
    const SetupMedia *media = &state->media;
    SetupCommand command;
    uint32_t cursor = 0;
    DWORD written = 0;
    setup_packages_result_t next;

    while ((next = setup_packages_command(media->freedos, media->freedos_length, package->name,
                                          &cursor, &command)) == SetupPackagesOk) {
        char program[SETUP_PATH_SIZE];
        char path[SETUP_PATH_SIZE];
        char text[COMMAND_TEXT_SIZE];

        wsprintfA(path, COMMAND_FOLDER "%s.BAT", command.name);
        setup_tell(state, path);
        if (written++ == COMMANDS_MOST ||
            !setup_packages_target(command.program, lstrlenA(command.program), DOS_DIR, program,
                                   SETUP_PATH_SIZE) ||
            !setup_freedos_command(program, command.in_its_folder, text, sizeof(text)) ||
            !setup_file_make_folders(path) || !setup_file_put_aside(path) ||
            !setup_file_write(path, text, lstrlenA(text))) {
            return FALSE;
        }
        lstrcatA(path, "\r\n");
        lstrcpyA(list + *length, path);
        *length += lstrlenA(path);
    }

    return next == SetupPackagesEnd;
}

/*
 * One package's files, and their list beside FreeDOS's others, a path a line,
 * by which FreeDOS's package manager knows what the package brought.
 */
static BOOL unpack(SetupState *state, const SetupPackage *package, const SetupZip *zip)
{
    char target[SETUP_PATH_SIZE];
    char last_folder[SETUP_PATH_SIZE] = "";
    DWORD at = zip->directory;
    DWORD length = 0;
    BYTE *list = VirtualAlloc(0, (zip->entries + COMMANDS_MOST + 1) * SETUP_PATH_SIZE,
                              MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    BOOL done = list != 0;

    for (DWORD i = 0; done && i < zip->entries; i++) {
        SetupZipEntry entry;

        if (setup_zip_entry(zip, at, &entry) != SetupZipOk) {
            done = FALSE;
            break;
        }
        at = entry.next;
        if (entry.folder || setup_packages_is_link(entry.name, entry.name_length) ||
            (!state->sources && setup_packages_is_source(entry.name, entry.name_length))) {
            continue;
        }
        if (!setup_packages_target(entry.name, entry.name_length, DOS_DIR, target,
                                   SETUP_PATH_SIZE - 2)) {
            done = FALSE;
            break;
        }
        setup_tell(state, target);
        done = make_folder_of(target, last_folder) && unpack_file(zip, &entry, target);
        lstrcatA(target, "\r\n");
        lstrcpyA((char *) list + length, target);
        length += lstrlenA(target);
    }
    done = done && write_commands(state, package, (char *) list, &length);
    wsprintfA(target, DOS_DIR "\\PACKAGES\\%s.LST", package->name);
    done = done && setup_file_make_folders(target) && setup_file_write(target, list, length);
    setup_file_release(list);

    return done;
}

static BOOL install_packages(SetupState *state)
{
    const SetupMedia *media = &state->media;

    for (DWORD i = 0; i < media->packages.count; i++) {
        const SetupPackage *package = &media->packages.packages[i];
        char name[SETUP_PATH_SIZE];
        DWORD first = state->step;
        DWORD length;
        const BYTE *bytes;
        SetupZip zip;
        BOOL done;

        if (!setup_packages_installs(&media->packages, i)) {
            continue;
        }
        wsprintfA(name, "FREEDOS\\%s.ZIP", package->name);
        bytes = read_from(media, name, &length);
        if (bytes == 0) {
            return FALSE;
        }
        done = setup_zip_open(&zip, bytes, length) == SetupZipOk && unpack(state, package, &zip);
        setup_file_release((BYTE *) bytes);
        if (!done) {
            return FALSE;
        }
        /* The folders count too, which are told of with no step of their own. */
        state->step = first + package->files.count + (state->sources ? package->sources.count : 0);
    }

    return TRUE;
}

/* The day a file was last written, 0 for no file. */
static WORD day_of(const char *path)
{
    WIN32_FIND_DATAA found;
    HANDLE search = FindFirstFileA(path, &found);
    WORD date = 0;
    WORD time;

    if (search != INVALID_HANDLE_VALUE) {
        FindClose(search);
        FileTimeToDosDateTime(&found.ftLastWriteTime, &date, &time);
    }

    return date;
}

/*
 * What the DOS stage does on a PC that has a DOS (dos/main.c): a file of the
 * PC's own stays where one of SETUP.INI's [IfMissing] would go, unless it is an
 * earlier Setup's, dated as every file of the CD is.
 */
static BOOL copy_files(SetupState *state)
{
    char from[SETUP_PATH_SIZE];
    char to[SETUP_PATH_SIZE];
    uint32_t cursor = 0;

    while (next_file(&state->media, &cursor, from, to)) {
        setup_tell(state, to);
        if (setup_ini_has_line(state->media.files, state->media.files_length, "IfMissing",
                               to + 3) &&
            setup_file_exists(to) && day_of(to) != day_of(from)) {
            continue;
        }
        /* A CD's file is read only, and its copy would be. */
        if (!setup_file_make_folders(to) || !setup_file_put_aside(to) ||
            !CopyFileA(from, to, FALSE) || !SetFileAttributesA(to, FILE_ATTRIBUTE_ARCHIVE)) {
            return FALSE;
        }
    }
    if (!setup_install_names()) {
        return FALSE;
    }

    /*
     * With a second hard disk, the installed system mounts it as D: (ADR-458);
     * one with no volume would have it ask about D: at every start.
     */
    return GetDriveTypeA("D:\\") != DRIVE_FIXED || !setup_file_exists("D:\\") ||
           CopyFileA(START_LIST_TWO_DISKS, START_LIST, FALSE);
}

static BOOL write_text(SetupState *state, const char *path, const char *text)
{
    setup_tell(state, path);

    return setup_file_put_aside(path) && setup_file_write(path, text, lstrlenA(text));
}

/* The files FreeDOS starts by, and the folder they name for what is temporary. */
static BOOL write_start_files(SetupState *state)
{
    char text[START_TEXT_SIZE];

    return setup_freedos_config(DOS_DIR, setup_file_exists(NANSI_SYS), text, sizeof(text)) &&
           write_text(state, FDCONFIG_SYS, text) &&
           setup_freedos_autoexec(DOS_DIR, F95_COM, text, sizeof(text)) &&
           write_text(state, FDAUTO_BAT, text) && setup_file_make_folders(DOS_DIR "\\TEMP\\");
}

const char *setup_media_install(SetupState *state)
{
    static const char cannot_start[] = "Setup could not write the files FreeDOS starts by. Restart "
                                       "the computer from the CD to try again.";

    if (state->disk.target == SetupTargetEmpty) {
        setup_say("formatting drive C:");
        if (!setup_disk_make(&state->disk, state->media.boot, tell_format, state)) {
            return "Setup could not format the hard disk. Nothing else was written to it.";
        }
    }
    setup_say("installing FreeDOS");
    if (!install_packages(state)) {
        return "Setup could not install FreeDOS. The Setup CD may have a file that cannot be "
               "read, or drive C: may be full. Restart the computer from the CD to try again.";
    }
    setup_say("copying Forever95's files");
    if (!copy_files(state)) {
        return "Setup could not copy Forever95's files. The Setup CD may have a file that cannot "
               "be read, or drive C: may be full. Restart the computer from the CD to try again.";
    }
    if (!write_start_files(state)) {
        return cannot_start;
    }
    setup_tell(state, "Drive C:");
    if (state->disk.target == SetupTargetVolume &&
        (!setup_file_make_folders(ASIDE_FOLDER "\\") ||
         !setup_disk_start(&state->disk, state->media.boot, ASIDE_FOLDER))) {
        return "Setup could not make the hard disk start FreeDOS. Its files are as they were; "
               "restart the computer from the CD to try again.";
    }
    /* Last: with it the disk has a system, which Setup, started again, would leave alone. */
    setup_tell(state, KERNEL_SYS);

    return CopyFileA(KERNEL_386, KERNEL_SYS, FALSE) ? 0 : cannot_start;
}
