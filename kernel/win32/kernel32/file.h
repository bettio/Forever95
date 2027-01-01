/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: the Win32 types the calls below take, as KERNEL32's bodies
 * keep them.
 */

#ifndef _KERNEL32_FILE_H_
#define _KERNEL32_FILE_H_

#include "kernel32.h"

#include "file_object.h"
#include "file_path.h"
#include "fs_protocol.h"

/*
 * Files on a drive a server offers (ADR-178, ADR-179), for KERNEL32's bodies:
 * CreateFileA's open there, and what a handle to such a file does.
 */

/**
 * @brief The error for a name that is no path here: 161 for one that no file
 *        can have, 53 for one on another computer (Q138ODD), 206 for one too
 *        long; ERROR_SUCCESS for a path
 */
DWORD kernel32_path_error(file_path_error_t made);

/**
 * @brief The error as the calls say it that Windows 95 has ask for a name's
 *        attributes first: 5 for one on a computer that is not there, where the
 *        others say 53 (Q138ODD)
 */
DWORD kernel32_asked_first(DWORD error);

/**
 * @brief The attributes of a full path on a drive a server offers
 *
 * @return The server's error, or ERROR_NOT_READY when it has ended
 */
DWORD kernel32_served_attributes(const char *full, uint32_t *attributes_out);

/**
 * @brief A drive's label as its server keeps it, for the shell's names of drives.
 *
 * The thread's last error is left alone.
 *
 * @param letter The drive's letter.
 * @param out Where the label goes, without the spaces at its end; "" when it has none or the
 * server gives none.
 * @param size The room at @p out.
 * @return ERROR_SUCCESS, the server's error (ERROR_NOT_READY with no disc in), or
 * ERROR_INVALID_DATA for a letter no server serves, as GetVolumeInformationA answers there
 */
DWORD kernel32_served_label(char letter, char *out, uint32_t size);

/**
 * @brief One request naming entries of a served drive (an FS_OP_), its change told to the watches
 *
 * @return The server's error, or ERROR_NOT_READY
 */
DWORD kernel32_named(uint32_t op, const char *full, const char *full2, uint32_t argument);

/**
 * @brief A drive's cluster as GetDiskFreeSpaceA reports it, its sectors times their bytes
 *
 * @return 0 when no server answers
 */
uint32_t kernel32_cluster_bytes(uint8_t letter);

/**
 * @brief Whether a file's handle may read, or write, as its own access says
 *
 * Only a handle DuplicateHandle gave an access of its own can refuse.
 */
bool kernel32_file_handle_allows(DWORD handle, bool write);

/**
 * @brief CreateFileA, for a name on a drive a server offers
 *
 * @return false when the name is on no such drive, which leaves the call
 *         to the rules for a drive nobody serves; else true, the handle or
 *         INVALID_HANDLE_VALUE at handle_out and the last error set
 */
bool kernel32_file_create(const char *lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode,
                          void *lpSecurityAttributes, DWORD dwCreationDisposition,
                          DWORD dwFlagsAndAttributes, DWORD hTemplateFile, DWORD *handle_out);

/*
 * A file the kernel opens itself on a drive a server offers, for the profile
 * calls (ADR-191): the server's name for the open while it is open, so that a
 * caller ended midway can have it closed (kernel32_file_forget).
 */
typedef struct KernelFile
{
    uint32_t letter;
    uint32_t open;
    bool live;
} KernelFile;

/**
 * @brief Read a whole file at a full path into kernel memory, up to
 *        @p capacity bytes of it
 *
 * It waits for the server, so it runs on a thread inside its call.
 *
 * @param size_out The file's whole size, which may pass @p capacity
 * @return The server's error (2 for no such file, 3 for no such directory),
 *         or ERROR_NOT_READY when nothing serves the drive or it is not
 *         mounted
 */
DWORD kernel32_file_load(const char *full, uint8_t *bytes, uint32_t capacity, uint32_t *length_out,
                         uint32_t *size_out, KernelFile *file);

/**
 * @brief Make a file at a full path hold @p length bytes, whether it was
 *        there or not
 *
 * @param existed_out Whether the file was there before
 * @return As kernel32_file_load
 */
DWORD kernel32_file_store(const char *full, const uint8_t *bytes, uint32_t length,
                          bool *existed_out, KernelFile *file);

/**
 * @brief Tell the server to close a kernel open left open, without waiting
 */
void kernel32_file_forget(KernelFile *file);

/**
 * @brief Copy a file at a full path to a full path on another drive
 *
 * Q77DRV xdrive: each drive's server does its own side, by the rules one
 * server keeps for a copy on its own drive (Q56DIR copy). The source is read
 * as an open sharing reads and writes would read it; the copy is made anew,
 * or over a file there as @p how allows (FS_COPY_*), and given the source's
 * bytes, its write stamp and, once closed, its attributes; then the source's
 * close dates its access. The file that is there gets them once the copy is
 * whole beside it, where the disk has room for both, and is lost by a copy
 * that fails midway only where it has not. Nothing is left of one that fails,
 * as of one server's (Q138OVER full). It waits for the servers, so it runs on
 * a thread inside its call.
 *
 * @return The servers' error: the source's open's, the copy's open's (80 for
 *         a name there with FS_COPY_REFUSES, 5 for one that is read-only or
 *         open), then the copy's own
 */
DWORD kernel32_file_copy_across(const char *from, const char *to, uint32_t how);

/**
 * @brief The bytes of a drive's cluster as the disk has it, 0 when its server
 *        cannot say: GetDiskFreeSpaceA tells of a larger one on a large drive
 *        (Q56DIR free)
 */
uint32_t kernel32_disk_cluster(char letter);

/**
 * @brief The open file a handle names, or NULL for any other handle
 */
FileObject *kernel32_file_of(DWORD handle);

/**
 * @brief The error a name's characters give before the disk, or 0
 *
 * Q55FILE open and Q69NAME forbidden, edge: a wildcard, '"', ':' past a
 * drive's, or 0x80, which Windows 95's code page did not have, is not found
 * (2; PROVISIONAL for the code page's other gaps); '<', '>', '|' or a control
 * character is a bad path name (161); a last name of dots and blanks alone is
 * refused (5). CreateFileA's name and MoveFileA's new one are held to them.
 */
DWORD kernel32_name_error(const char *name);

/* ReadFile's and WriteFile's work on a file, with the counts already checked writable. */
bool kernel32_file_read(FileObject *file, void *buffer, DWORD count, DWORD *read_out);
bool kernel32_file_write(FileObject *file, const void *buffer, DWORD count, DWORD *written_out);

/*
 * A file mapping's own work on the open it holds (ADR-201): at a place of
 * its own, to and from the kernel's memory, never moving the open's
 * position nor touching the last error. Each answers the server's error.
 */
DWORD kernel32_file_read_at(FileObject *file, uint32_t where, void *bytes, uint32_t count,
                            uint32_t *got_out);
DWORD kernel32_file_write_at(FileObject *file, uint32_t where, const void *bytes, uint32_t count);
DWORD kernel32_file_length(FileObject *file, uint32_t *size_out);

/**
 * @brief The server's FS_OP_INFORMATION results for an open file
 *
 * results_out[4] holds its write time as FAT stamps it, the date above the
 * time, which OpenFile hands back in its OFSTRUCT (Q75FIO2 ofr).
 *
 * @return false with the last error set
 */
bool kernel32_file_information_of(FileObject *file, uint32_t results_out[FS_ARGUMENTS]);

/**
 * @brief Open a program's or DLL's file as Windows 95 holds one while it runs
 *
 * Open for reading, others let read it as well, so that deleting or moving it
 * is 5 and opening it to write 32 (Q70FIO busy). No handle names the open.
 *
 * @param full A full path on a drive a server offers
 * @param[out] size_out The file's size
 * @return ERROR_SUCCESS, or the server's error
 */
DWORD kernel32_file_hold(const char *full, FileObject **file_out, uint32_t *size_out);

/**
 * @brief A full path with every name long, and the same with every name short, in capitals
 *
 * What a program or DLL from a drive is named by, and the other path
 * GetModuleHandleA answers to (Q73NAME, 73N:4-24), each name found by one
 * search for it in its directory.
 *
 * @param long_out MAX_PATH bytes
 * @param short_out MAX_PATH bytes
 * @return ERROR_SUCCESS, or the error that stopped a name being found
 */
DWORD kernel32_path_forms(const char *full, char *long_out, char *short_out);

/**
 * @brief What one search for a full path finds: the entry itself, as FindFirstFileA sees it
 *
 * @return ERROR_SUCCESS, or the search's error (ERROR_NOT_READY for a drive no server serves)
 */
DWORD kernel32_entry_of(const char *full, FsFindEntry *entry_out);

/**
 * @brief FindFirstFileA's search for a full path, its last name the pattern
 *
 * The search is a handle of the running process's, as the call's own is: it
 * is closed by FindClose, or when the process ends.
 *
 * @param[out] entry_out The first entry found
 * @return ERROR_SUCCESS, or the search's error (ERROR_NOT_READY for a drive no server serves)
 */
DWORD kernel32_search_first(const char *full, FsFindEntry *entry_out, DWORD *handle_out);

/**
 * @brief The next entry of a search
 *
 * @return ERROR_SUCCESS, ERROR_NO_MORE_FILES at its end, or why there is none
 */
DWORD kernel32_search_next(DWORD handle, FsFindEntry *entry_out);

/**
 * @brief A served drive's serial number, as GetVolumeInformationA gives it; 0 when it has none
 */
uint32_t kernel32_volume_serial(uint8_t letter);
DWORD kernel32_file_resize(FileObject *file, uint32_t size);

DWORD kernel32_file_seek(FileObject *file, LONG distance, LONG *distance_high, DWORD method);
DWORD kernel32_file_size(FileObject *file, DWORD *size_high);
BOOL kernel32_file_set_end(FileObject *file);
BOOL kernel32_file_flush(FileObject *file);

/**
 * @brief A FAT stamp as Win32 counts time: 0 for one that names no moment
 */
FILETIME kernel32_filetime_of(uint16_t date, uint16_t time, uint32_t hundredths);

/**
 * @brief GetFileTime on a file a server offers; each place may be NULL
 */
BOOL kernel32_file_times(FileObject *file, FILETIME *lpCreationTime, FILETIME *lpLastAccessTime,
                         FILETIME *lpLastWriteTime);

/**
 * @brief SetFileTime on a file a server offers; each time may be NULL
 */
BOOL kernel32_file_set_times(FileObject *file, const FILETIME *lpCreationTime,
                             const FILETIME *lpLastAccessTime, const FILETIME *lpLastWriteTime);

/**
 * @brief LockFile (lock true) or UnlockFile on a file a server offers
 */
BOOL kernel32_file_lock(FileObject *file, DWORD offset_low, DWORD offset_high, DWORD length_low,
                        DWORD length_high, bool lock);

/**
 * @brief GetFileInformationByHandle on a file a server offers
 */
BOOL kernel32_file_information(FileObject *file, BY_HANDLE_FILE_INFORMATION *lpFileInformation);

#endif /* _KERNEL32_FILE_H_ */
