/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * A folder of Windows 95's cabinets as Setup's source (ADR-456), as a
 * Windows 95 CD's WIN95 folder holds them, or C:\WIN95 once SETUP.EXE has
 * copied it there. Every cabinet's list is read from its first bytes into
 * one index; the files Setup takes are then taken in one pass through each
 * folder that holds any, the folder's stream followed from cabinet to
 * cabinet as the reader goes.
 */

#include "f95setup.h"

#include "cab_index.h"

/* What a cabinet's header and files' list take, read to index it. */
#define HEADER_READ 0x10000UL
/* Quantum's largest window: 2 MiB. */
#define WINDOW_SIZE 0x200000UL
#define CABINET_NAME_SIZE 16
#define CABINETS_MOST 256
#define ENTRIES_MOST 4096

typedef struct
{
    char folder[SETUP_PATH_SIZE];
    char names[CABINETS_MOST][CABINET_NAME_SIZE];
    DWORD count;
    CabIndex index;
    CabIndexEntry entries[ENTRIES_MOST];
    /* The cabinets a stream reads: the one it started in, and the two it went on into last. */
    BYTE *loaded[3];
    DWORD next_slot;
} Cabinets;

static Cabinets cabinets;
static BYTE header[HEADER_READ];
static BYTE block[CAB_BLOCK_SIZE];
static CabStream stream;
static CabDecoder decoder;
static BYTE *window;

static BOOL join(char *out, const char *folder, const char *name)
{
    DWORD at = 0;

    for (const char *from = folder; *from != '\0'; from++) {
        if (at + 1 >= SETUP_PATH_SIZE) {
            return FALSE;
        }
        out[at++] = *from;
    }
    if (at > 0 && out[at - 1] != '\\') {
        out[at++] = '\\';
    }
    for (const char *from = name; *from != '\0'; from++) {
        if (at + 1 >= SETUP_PATH_SIZE) {
            return FALSE;
        }
        out[at++] = *from;
    }
    out[at] = '\0';

    return TRUE;
}

/* At most @p room bytes of a file; 0 when it cannot be read. */
static DWORD read_file(const char *path, BYTE *out, DWORD room)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    DWORD got = 0;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    if (!ReadFile(file, out, room, &got, 0)) {
        got = 0;
    }
    CloseHandle(file);

    return got;
}

/* A whole cabinet in memory of its own, which the next load after the one after frees. */
static BOOL load(const char *name, CabCabinet *out)
{
    char path[SETUP_PATH_SIZE];
    HANDLE file;
    DWORD size;
    DWORD got = 0;
    BYTE *data;

    if (!join(path, cabinets.folder, name)) {
        return FALSE;
    }
    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    size = GetFileSize(file, 0);
    data = size != INVALID_FILE_SIZE ? VirtualAlloc(0, size, MEM_COMMIT, PAGE_READWRITE) : 0;
    if (data == 0 || !ReadFile(file, data, size, &got, 0) || got != size ||
        cab_open(data, size, out) != CabOk) {
        CloseHandle(file);
        if (data != 0) {
            VirtualFree(data, 0, MEM_RELEASE);
        }
        return FALSE;
    }
    CloseHandle(file);
    if (cabinets.loaded[cabinets.next_slot] != 0) {
        VirtualFree(cabinets.loaded[cabinets.next_slot], 0, MEM_RELEASE);
    }
    cabinets.loaded[cabinets.next_slot] = data;
    cabinets.next_slot = (cabinets.next_slot + 1) % 3;

    return TRUE;
}

static bool open_next(void *context, const char *name, CabCabinet *out)
{
    (void) context;

    return load(name, out) != FALSE;
}

static void release_all(void)
{
    for (DWORD slot = 0; slot < 3; slot++) {
        if (cabinets.loaded[slot] != 0) {
            VirtualFree(cabinets.loaded[slot], 0, MEM_RELEASE);
            cabinets.loaded[slot] = 0;
        }
    }
}

static BOOL is_cabinet_name(const char *name)
{
    DWORD length = lstrlenA(name);

    return length > 4 && length < CABINET_NAME_SIZE && lstrcmpiA(name + length - 4, ".CAB") == 0;
}

BOOL setup_cabinets_open(const char *folder)
{
    char pattern[SETUP_PATH_SIZE];
    WIN32_FIND_DATAA found;
    HANDLE search;

    cabinets.count = 0;
    cab_index_start(&cabinets.index, cabinets.entries, ENTRIES_MOST);
    if (!join(cabinets.folder, folder, "") || !join(pattern, folder, "*.CAB")) {
        return FALSE;
    }
    search = FindFirstFileA(pattern, &found);
    if (search == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    do {
        if (cabinets.count < CABINETS_MOST && is_cabinet_name(found.cFileName)) {
            lstrcpyA(cabinets.names[cabinets.count++], found.cFileName);
        }
    } while (FindNextFileA(search, &found));
    FindClose(search);

    /* Each cabinet's list, from its first bytes: a file is found where it starts, whatever the
     * order. */
    for (DWORD number = 0; number < cabinets.count; number++) {
        char path[SETUP_PATH_SIZE];
        DWORD size;
        CabCabinet cabinet;

        if (!join(path, folder, cabinets.names[number])) {
            continue;
        }
        size = read_file(path, header, HEADER_READ);
        if (size != 0 && cab_open_header(header, size, &cabinet) == CabOk) {
            (void) cab_index_add(&cabinets.index, &cabinet, number);
        }
    }

    return cabinets.index.count > 0 && !cabinets.index.overrun;
}

BOOL setup_cabinets_has(const char *name)
{
    return cab_index_find(&cabinets.index, name) != 0;
}

/* The folders a file's path needs, made where they are not there yet. */
static BOOL make_folders(const char *path)
{
    char folder[SETUP_PATH_SIZE];

    for (DWORD at = 3; path[at] != '\0'; at++) {
        if (path[at] != '\\') {
            continue;
        }
        for (DWORD i = 0; i < at; i++) {
            folder[i] = path[i];
        }
        folder[at] = '\0';
        if (GetFileAttributesA(folder) == INVALID_FILE_ATTRIBUTES && !CreateDirectoryA(folder, 0)) {
            return FALSE;
        }
    }

    return TRUE;
}

/*
 * Each taken file's bytes, in the order cab_index_order gives: one stream a
 * folder, from its first block, each file written as its stretch goes by.
 * A file that comes before the stream's place, its folder already passed,
 * starts the folder again.
 */
BOOL setup_cabinets_take(SetupTake *takes, DWORD count, HWND wizard, DWORD first_step)
{
    static const CabIndexEntry *entries[SETUP_TAKES_MOST];
    static DWORD order[SETUP_TAKES_MOST];
    const CabIndexEntry *streaming = 0;
    DWORD position = 0;
    DWORD made = 0;
    BOOL taken = TRUE;

    if (count > SETUP_TAKES_MOST) {
        return FALSE;
    }
    if (window == 0) {
        window = VirtualAlloc(0, WINDOW_SIZE, MEM_COMMIT, PAGE_READWRITE);
        if (window == 0) {
            return FALSE;
        }
    }
    for (DWORD i = 0; i < count; i++) {
        entries[i] = cab_index_find(&cabinets.index, takes[i].name);
        if (entries[i] == 0) {
            return FALSE;
        }
    }
    cab_index_order(entries, count);
    /* Which take each ordered entry is: the names are each a take's own. */
    for (DWORD i = 0; i < count; i++) {
        for (DWORD take = 0; take < count; take++) {
            if (cab_index_find(&cabinets.index, takes[take].name) == entries[i]) {
                order[i] = take;
            }
        }
    }

    for (DWORD i = 0; taken && i < count; i++) {
        const CabIndexEntry *entry = entries[i];
        SetupTake *take = &takes[order[i]];
        DWORD written = 0;
        HANDLE out;

        PostMessageA(wizard, SETUP_WM_STEP, first_step + i, (LPARAM) take->target);
        if (streaming == 0 || streaming->cabinet != entry->cabinet ||
            streaming->folder != entry->folder || entry->offset < position) {
            CabCabinet start;

            if (!load(cabinets.names[entry->cabinet], &start) ||
                cab_stream_start(&stream, &start, entry->folder, &decoder, window, WINDOW_SIZE) !=
                    CabOk) {
                taken = FALSE;
                break;
            }
            position = 0;
            made = 0;
        }
        streaming = entry;
        if (!make_folders(take->target)) {
            taken = FALSE;
            break;
        }
        out =
            CreateFileA(take->target, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
        if (out == INVALID_HANDLE_VALUE) {
            taken = FALSE;
            break;
        }
        /* The bytes of the block already decoded that belong to this file, then the blocks after.
         */
        while (written < entry->size) {
            DWORD at = entry->offset + written;

            if (at >= position + made) {
                uint32_t next = 0;

                position += made;
                made = 0;
                if (cab_stream_next(&stream, open_next, 0, block, &next) != CabOk || next == 0) {
                    taken = FALSE;
                    break;
                }
                made = next;
                continue;
            }
            if (at < position) {
                taken = FALSE;
                break;
            }

            DWORD from = at - position;
            DWORD length = position + made - at;
            DWORD done = 0;

            if (length > entry->size - written) {
                length = entry->size - written;
            }
            if (!WriteFile(out, block + from, length, &done, 0) || done != length) {
                taken = FALSE;
                break;
            }
            written += length;
        }
        CloseHandle(out);
    }
    release_all();

    return taken;
}
