/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * VERSION.DLL, ours, in ring 3 (ADR-290). Version information is read from the
 * file itself, never through LoadLibraryExA, so a program's file answers as a
 * DLL's does. A PE's Unicode block is handed back in the ANSI layout of a
 * 16-bit one, as Windows 95 converts it (W2's Q102VER: USER32.DLL byte for
 * byte); an NE's block is that layout already.
 */

#include "win32.h"

#define ERROR_BAD_FORMAT 11
#define ERROR_CALL_NOT_IMPLEMENTED 120

#define DOS_SIGNATURE 0x5A4DU
#define NE_SIGNATURE 0x454EU
#define PE_SIGNATURE 0x00004550UL
#define RT_VERSION 16U
#define NE_RT_VERSION 0x8010U
#define SUBDIRECTORY 0x80000000UL

/* A resource walk gives up past these: a file that loops or lies finds nothing. */
#define MOST_SECTIONS 96U
#define MOST_ENTRIES 512U
#define MOST_TYPES 128U
#define MOST_DEPTH 8

/* Where a file keeps its version block, and in which layout. */
typedef struct
{
    DWORD offset;
    DWORD size;
    BOOL unicode;
} VersionPlace;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) instance;
    (void) reason;
    (void) reserved;

    return TRUE;
}

static WORD get16(const BYTE *at)
{
    return (WORD) (at[0] | (at[1] << 8));
}

static DWORD get32(const BYTE *at)
{
    return (DWORD) get16(at) | ((DWORD) get16(at + 2) << 16);
}

static void put16(BYTE *at, WORD value)
{
    at[0] = (BYTE) value;
    at[1] = (BYTE) (value >> 8);
}

static DWORD align4(DWORD value)
{
    return (value + 3U) & ~3U;
}

static BOOL read_at(HANDLE file, DWORD offset, void *out, DWORD size)
{
    DWORD read = 0;

    if (SetFilePointer(file, (LONG) offset, 0, FILE_BEGIN) == 0xFFFFFFFFUL) {
        return FALSE;
    }

    return ReadFile(file, out, size, &read, 0) && read == size;
}

/* A PE's section that holds @p rva, as a place in the file. */
static BOOL file_offset(HANDLE file, DWORD sections_at, WORD sections, DWORD rva, DWORD *offset)
{
    for (WORD index = 0; index < sections && index < MOST_SECTIONS; index++) {
        BYTE header[40];

        if (!read_at(file, sections_at + 40U * index, header, sizeof(header))) {
            return FALSE;
        }

        DWORD size = get32(header + 8) > get32(header + 16) ? get32(header + 8)
                                                             : get32(header + 16);
        DWORD start = get32(header + 12);

        if (rva >= start && rva - start < size) {
            *offset = rva - start + get32(header + 20);
            return TRUE;
        }
    }

    return FALSE;
}

/*
 * The entry of a resource directory at @p directory: RT_VERSION's at the
 * first level, the first entry, named or numbered, below it.
 */
static BOOL directory_entry(HANDLE file, DWORD directory, BOOL want_version, DWORD *target)
{
    BYTE header[16];
    BYTE entry[8];

    if (!read_at(file, directory, header, sizeof(header))) {
        return FALSE;
    }

    DWORD count = (DWORD) get16(header + 12) + get16(header + 14);

    for (DWORD index = 0; index < count && index < MOST_ENTRIES; index++) {
        if (!read_at(file, directory + 16U + 8U * index, entry, sizeof(entry))) {
            return FALSE;
        }
        if (!want_version || get32(entry) == RT_VERSION) {
            *target = get32(entry + 4);
            return TRUE;
        }
    }

    return FALSE;
}

static BOOL pe_place(HANDLE file, DWORD header_at, VersionPlace *place)
{
    BYTE header[24];
    BYTE directory[8];

    if (!read_at(file, header_at, header, sizeof(header))) {
        return FALSE;
    }

    WORD sections = get16(header + 6);
    DWORD optional_at = header_at + 24U;
    DWORD sections_at = optional_at + get16(header + 20);

    if (!read_at(file, optional_at + 96U + 8U * 2U, directory, sizeof(directory)) ||
        get32(directory) == 0) {
        return FALSE;
    }

    DWORD root;
    DWORD target;
    BYTE data[8];

    if (!file_offset(file, sections_at, sections, get32(directory), &root) ||
        !directory_entry(file, root, TRUE, &target) || (target & SUBDIRECTORY) == 0 ||
        !directory_entry(file, root + (target & ~SUBDIRECTORY), FALSE, &target) ||
        (target & SUBDIRECTORY) == 0 ||
        !directory_entry(file, root + (target & ~SUBDIRECTORY), FALSE, &target) ||
        (target & SUBDIRECTORY) != 0 || !read_at(file, root + target, data, sizeof(data)) ||
        !file_offset(file, sections_at, sections, get32(data), &place->offset)) {
        return FALSE;
    }
    place->size = get32(data + 4);
    place->unicode = TRUE;

    return place->size != 0;
}

/* An NE keeps its block in the 16-bit layout, its size its own first word. */
static BOOL ne_place(HANDLE file, DWORD header_at, VersionPlace *place)
{
    BYTE word[2];
    BYTE type[8];
    BYTE name[12];

    if (!read_at(file, header_at + 0x24U, word, sizeof(word))) {
        return FALSE;
    }

    DWORD table = header_at + get16(word);

    if (!read_at(file, table, word, sizeof(word))) {
        return FALSE;
    }

    WORD shift = get16(word);
    DWORD at = table + 2U;

    for (DWORD types = 0; types < MOST_TYPES && shift < 16; types++) {
        if (!read_at(file, at, type, sizeof(type)) || get16(type) == 0) {
            return FALSE;
        }
        if (get16(type) == NE_RT_VERSION && get16(type + 2) != 0) {
            if (!read_at(file, at + 8U, name, sizeof(name))) {
                return FALSE;
            }
            place->offset = (DWORD) get16(name) << shift;
            place->unicode = FALSE;
            return read_at(file, place->offset, word, sizeof(word)) &&
                   (place->size = get16(word)) != 0;
        }
        at += 8U + 12U * get16(type + 2);
    }

    return FALSE;
}

/*
 * Where the file at @p path keeps its version block. A file that is not
 * there leaves CreateFileA's error; one that is not an executable, or holds
 * no version information, answers ERROR_BAD_FORMAT, as Windows 95's does.
 */
static BOOL find_place(const char *path, VersionPlace *place)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    BYTE dos[64];
    BYTE signature[4];
    BOOL found = FALSE;

    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    if (read_at(file, 0, dos, sizeof(dos)) && get16(dos) == DOS_SIGNATURE &&
        read_at(file, get32(dos + 0x3C), signature, sizeof(signature))) {
        DWORD header_at = get32(dos + 0x3C);

        if (get32(signature) == PE_SIGNATURE) {
            found = pe_place(file, header_at, place);
        } else if (get16(signature) == NE_SIGNATURE) {
            found = ne_place(file, header_at, place);
        }
    }
    (void) CloseHandle(file);
    if (!found) {
        SetLastError(ERROR_BAD_FORMAT);
    }

    return found;
}

/* The block itself, read whole into a buffer from the process heap. */
static BYTE *read_block(const char *path, const VersionPlace *place)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    BYTE *block;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    block = HeapAlloc(GetProcessHeap(), 0, place->size);
    if (block != 0 && !read_at(file, place->offset, block, place->size)) {
        (void) HeapFree(GetProcessHeap(), 0, block);
        block = 0;
    }
    (void) CloseHandle(file);

    return block;
}

/* Pads @p out with zeros to a DWORD from its start; FALSE when that leaves no room. */
static BOOL pad(BYTE *out, DWORD *made, DWORD room)
{
    while ((*made & 3U) != 0) {
        if (*made >= room) {
            return FALSE;
        }
        out[(*made)++] = 0;
    }

    return TRUE;
}

/* Unicode text up to its NUL, at most @p most characters, as ANSI with its NUL. */
static BOOL ansi_text(const BYTE *in, DWORD most, BYTE *out, DWORD *made, DWORD room,
                      DWORD *length)
{
    DWORD count = 0;

    while (count < most && get16(in + 2U * count) != 0) {
        count++;
    }

    int written = count == 0 ? 0
                             : WideCharToMultiByte(CP_ACP, 0, (const unsigned short *) in, (int) count,
                                                   (char *) out + *made, (int) (room - *made),
                                                   0, 0);

    if ((count != 0 && written <= 0) || *made + (DWORD) written >= room) {
        return FALSE;
    }
    *made += (DWORD) written;
    out[(*made)++] = 0;
    *length = (DWORD) written + 1U;

    return TRUE;
}

/*
 * One node of a PE's Unicode block, @p limit bytes at most, made into the
 * 16-bit layout at @p out: its length and value's length, its key, padding
 * to a DWORD from the node's start, its value (text as ANSI, counted with its
 * NUL), then its children, each at a DWORD. A node with children ends padded
 * to a DWORD, its length counting the padding; a leaf's ends at its value
 * (W2: StringFileInfo 364, its table 344). Answers the node's length, 0 when
 * the block does not hold together.
 */
static DWORD convert_node(const BYTE *node, DWORD limit, BYTE *out, DWORD room, int depth)
{
    if (limit < 6U || room < 4U || depth > MOST_DEPTH) {
        return 0;
    }

    DWORD length = get16(node);
    DWORD value_length = get16(node + 2);
    BOOL text = get16(node + 4) == 1;
    DWORD made = 4;
    DWORD key_length;
    DWORD out_value = 0;

    if (length < 6U || length > limit) {
        return 0;
    }
    if (!ansi_text(node + 6, (length - 6U) / 2U, out, &made, room, &key_length) ||
        !pad(out, &made, room)) {
        return 0;
    }

    DWORD at = align4(6U + 2U * key_length);

    if (value_length != 0 && at < length) {
        DWORD bytes = text ? 2U * value_length : value_length;

        if (bytes > length - at) {
            bytes = length - at;
        }
        if (text) {
            if (!ansi_text(node + at, bytes / 2U, out, &made, room, &out_value)) {
                return 0;
            }
        } else {
            if (bytes > room - made) {
                return 0;
            }
            for (DWORD index = 0; index < bytes; index++) {
                out[made++] = node[at + index];
            }
            out_value = bytes;
        }
        at += bytes;
    }

    BOOL parent = FALSE;

    for (at = align4(at); at + 6U <= length;) {
        DWORD child_length = get16(node + at);

        if (child_length == 0) {
            break;
        }
        if (!pad(out, &made, room)) {
            return 0;
        }

        DWORD child = convert_node(node + at, length - at, out + made, room - made, depth + 1);

        if (child == 0) {
            return 0;
        }
        made += child;
        parent = TRUE;
        at = align4(at + child_length);
    }
    if (parent && !pad(out, &made, room)) {
        return 0;
    }
    if (made > 0xFFFFU) {
        return 0;
    }
    put16(out, (WORD) made);
    put16(out + 2, (WORD) out_value);

    return made;
}

/* GetFileVersionInfoSizeA's handle is always 0 (W2). */
DWORD WINAPI GetFileVersionInfoSizeA(const char *lptstrFilename, DWORD *lpdwHandle)
{
    VersionPlace place;

    if (lpdwHandle != 0) {
        *lpdwHandle = 0;
    }
    if (!find_place(lptstrFilename, &place)) {
        return 0;
    }

    return place.size;
}

/*
 * The block, in the 16-bit layout, cut at @p dwLen: nothing past it is
 * written (W2's tail_untouched). A PE's raw size, GetFileVersionInfoSizeA's
 * answer, is larger than what it converts to (USER32.DLL: 832 for 472).
 */
BOOL WINAPI GetFileVersionInfoA(const char *lptstrFilename, DWORD dwHandle, DWORD dwLen,
                                void *lpData)
{
    VersionPlace place;
    BYTE *block;
    BYTE *converted = 0;
    const BYTE *source;
    DWORD length;

    (void) dwHandle;

    if (!find_place(lptstrFilename, &place) || (block = read_block(lptstrFilename, &place)) == 0) {
        return FALSE;
    }
    if (place.unicode) {
        converted = HeapAlloc(GetProcessHeap(), 0, place.size);
        length = converted == 0 ? 0 : convert_node(block, place.size, converted, place.size, 0);
        source = converted;
    } else {
        length = get16(block) <= place.size ? get16(block) : place.size;
        source = block;
    }
    if (length > dwLen) {
        length = dwLen;
    }
    for (DWORD index = 0; source != 0 && index < length; index++) {
        ((BYTE *) lpData)[index] = source[index];
    }
    if (converted != 0) {
        (void) HeapFree(GetProcessHeap(), 0, converted);
    }
    (void) HeapFree(GetProcessHeap(), 0, block);
    if (place.unicode && length == 0) {
        SetLastError(ERROR_BAD_FORMAT);
        return FALSE;
    }

    return TRUE;
}

/* Two keys the same, ASCII letters matched without case (W2: "040904e4"). */
static BOOL same_key(const char *one, const char *other, DWORD other_length)
{
    for (DWORD index = 0; index < other_length; index++) {
        char a = one[index];
        char b = other[index];

        if (a >= 'a' && a <= 'z') {
            a = (char) (a - 'a' + 'A');
        }
        if (b >= 'a' && b <= 'z') {
            b = (char) (b - 'a' + 'A');
        }
        if (a != b || a == '\0') {
            return FALSE;
        }
    }

    return one[other_length] == '\0';
}

/* Where a node's value begins in the 16-bit layout: past its key, at a DWORD. */
static DWORD value_at(const BYTE *node)
{
    DWORD at = 4;

    while (node[at] != 0) {
        at++;
    }

    return align4(at + 1U);
}

/*
 * A path of keys from the block's root: "\" and "" name the root, whose
 * value is VS_FIXEDFILEINFO. Each name is matched without case. A missing
 * one answers FALSE and leaves the length alone (W2); a node with no value
 * answers its place and 0 ("\StringFileInfo").
 */
BOOL WINAPI VerQueryValueA(const void *pBlock, const char *lpSubBlock, void **lplpBuffer,
                           UINT *puLen)
{
    const BYTE *node = pBlock;
    const char *path = lpSubBlock;

    while (*path != '\0') {
        DWORD name_length = 0;

        while (*path == '\\') {
            path++;
        }
        while (path[name_length] != '\0' && path[name_length] != '\\') {
            name_length++;
        }
        if (name_length == 0) {
            break;
        }

        DWORD length = get16(node);
        DWORD at = align4(value_at(node) + get16(node + 2));
        const BYTE *found = 0;

        while (at + 4U <= length) {
            const BYTE *child = node + at;
            DWORD child_length = get16(child);

            if (child_length == 0) {
                break;
            }
            if (same_key((const char *) child + 4, path, name_length)) {
                found = child;
                break;
            }
            at = align4(at + child_length);
        }
        if (found == 0) {
            return FALSE;
        }
        node = found;
        path += name_length;
    }

    *lplpBuffer = (void *) (node + value_at(node));
    *puLen = get16(node + 2);

    return TRUE;
}

/*
 * Windows 95's VERSION.DLL exports its W calls only as failing stubs: 0, and
 * ERROR_CALL_NOT_IMPLEMENTED.
 */
DWORD WINAPI GetFileVersionInfoSizeW(const unsigned short *lptstrFilename, DWORD *lpdwHandle)
{
    (void) lptstrFilename;
    (void) lpdwHandle;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}

BOOL WINAPI GetFileVersionInfoW(const unsigned short *lptstrFilename, DWORD dwHandle, DWORD dwLen,
                                void *lpData)
{
    (void) lptstrFilename;
    (void) dwHandle;
    (void) dwLen;
    (void) lpData;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

DWORD WINAPI VerFindFileW(DWORD uFlags, const unsigned short *szFileName, const unsigned short *szWinDir,
                          const unsigned short *szAppDir, unsigned short *szCurDir, UINT *lpuCurDirLen,
                          unsigned short *szDestDir, UINT *lpuDestDirLen)
{
    (void) uFlags;
    (void) szFileName;
    (void) szWinDir;
    (void) szAppDir;
    (void) szCurDir;
    (void) lpuCurDirLen;
    (void) szDestDir;
    (void) lpuDestDirLen;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}

DWORD WINAPI VerInstallFileW(DWORD uFlags, const unsigned short *szSrcFileName, const unsigned short *szDestFileName,
                             const unsigned short *szSrcDir, const unsigned short *szDestDir,
                             const unsigned short *szCurDir, unsigned short *szTmpFile, UINT *lpuTmpFileLen)
{
    (void) uFlags;
    (void) szSrcFileName;
    (void) szDestFileName;
    (void) szSrcDir;
    (void) szDestDir;
    (void) szCurDir;
    (void) szTmpFile;
    (void) lpuTmpFileLen;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}

DWORD WINAPI VerLanguageNameW(DWORD wLang, unsigned short *szLang, DWORD nSize)
{
    (void) wLang;
    (void) szLang;
    (void) nSize;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}

BOOL WINAPI VerQueryValueW(const void *pBlock, const unsigned short *lpSubBlock, void **lplpBuffer,
                           UINT *puLen)
{
    (void) pBlock;
    (void) lpSubBlock;
    (void) lplpBuffer;
    (void) puLen;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
