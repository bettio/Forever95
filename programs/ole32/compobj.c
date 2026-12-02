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
 * What OLE keeps in a storage about the object in it (ADR-251): its class,
 * through the storage's own; a stream's class as its 16 bytes; the
 * "\1CompObj" stream with the clipboard format and user type, laid out as
 * OLE 2 writes it (its ANSI part, then the Unicode marker and its Unicode
 * part); and "\1Ole"'s convert flag.
 */

#include "ole32.h"

#define COMPOBJ_VERSION 0x00000A03UL
#define UNICODE_MARKER 0x71B239F4UL
#define OLE_STREAM_VERSION 0x02000001UL
#define OLE_STREAM_CONVERT 0x00000004UL
#define OLE_STREAM_SIZE 20
#define NAME_SIZE 260

/* The marker before a predefined clipboard format's number. */
#define FORMAT_NUMBER 0xFFFFFFFFUL
#define FIRST_REGISTERED_FORMAT 0xC000U

__declspec(dllimport) int WINAPI GetClipboardFormatNameA(UINT format, char *lpszFormatName,
                                                         int cchMaxCount);
__declspec(dllimport) UINT WINAPI RegisterClipboardFormatA(const char *lpszFormat);

static const OLECHAR compobj_name[] = {1, 'C', 'o', 'm', 'p', 'O', 'b', 'j', 0};
static const OLECHAR ole_name[] = {1, 'O', 'l', 'e', 0};

HRESULT WINAPI WriteClassStg(IStorage *pStg, REFCLSID rclsid)
{
    if (pStg == 0) {
        return E_INVALIDARG;
    }

    return pStg->lpVtbl->SetClass(pStg, rclsid);
}

HRESULT WINAPI ReadClassStg(IStorage *pStg, CLSID *pclsid)
{
    STATSTG stat;
    HRESULT answer;

    if (pStg == 0 || pclsid == 0) {
        return E_INVALIDARG;
    }
    answer = pStg->lpVtbl->Stat(pStg, &stat, STATFLAG_NONAME);
    *pclsid = answer == S_OK ? stat.clsid : ole32_guid_null;

    return answer;
}

HRESULT WINAPI WriteClassStm(IStream *pStm, REFCLSID rclsid)
{
    if (pStm == 0 || rclsid == 0) {
        return E_INVALIDARG;
    }

    return pStm->lpVtbl->Write(pStm, rclsid, sizeof(CLSID), 0);
}

HRESULT WINAPI ReadClassStm(IStream *pStm, CLSID *pclsid)
{
    ULONG read = 0;
    HRESULT answer;

    if (pStm == 0 || pclsid == 0) {
        return E_INVALIDARG;
    }
    answer = pStm->lpVtbl->Read(pStm, pclsid, sizeof(CLSID), &read);
    if (answer == S_OK && read != sizeof(CLSID)) {
        answer = STG_E_READFAULT;
    }
    if (answer != S_OK) {
        *pclsid = ole32_guid_null;
    }

    return answer;
}

/* The bytes of CompObj as they are put together, on the process heap. */
typedef struct Record
{
    BYTE *bytes;
    ULONG size;
    ULONG capacity;
    BOOL failed;
} Record;

static void put_bytes(Record *record, const void *bytes, ULONG count)
{
    if (record->failed) {
        return;
    }
    if (record->size + count > record->capacity) {
        ULONG capacity = (record->size + count) * 2 + 64;
        BYTE *grown = record->bytes == 0
                          ? HeapAlloc(GetProcessHeap(), 0, capacity)
                          : HeapReAlloc(GetProcessHeap(), 0, record->bytes, capacity);

        if (grown == 0) {
            record->failed = TRUE;
            return;
        }
        record->bytes = grown;
        record->capacity = capacity;
    }
    for (ULONG index = 0; index < count; index++) {
        record->bytes[record->size + index] = ((const BYTE *) bytes)[index];
    }
    record->size += count;
}

static void put_word(Record *record, DWORD value)
{
    put_bytes(record, &value, sizeof(value));
}

/* A length with its NUL, then the bytes, or a length of 0 for nothing. */
static void put_text(Record *record, const char *text)
{
    DWORD length = text != 0 && text[0] != 0 ? (DWORD) lstrlenA(text) + 1 : 0;

    put_word(record, length);
    put_bytes(record, text, length);
}

static void put_wide(Record *record, const OLECHAR *text)
{
    DWORD length = 0;

    while (text != 0 && text[length] != 0) {
        length++;
    }
    length = length != 0 ? length + 1 : 0;
    put_word(record, length);
    put_bytes(record, text, length * sizeof(OLECHAR));
}

static void put_format(Record *record, UINT cf, const char *name, BOOL wide)
{
    if (cf == 0) {
        put_word(record, 0);
    } else if (cf < FIRST_REGISTERED_FORMAT || name[0] == 0) {
        put_word(record, FORMAT_NUMBER);
        put_word(record, cf);
    } else if (wide) {
        OLECHAR name_wide[NAME_SIZE];

        (void) MultiByteToWideChar(CP_ACP, 0, name, -1, name_wide, NAME_SIZE);
        put_wide(record, name_wide);
    } else {
        put_text(record, name);
    }
}

HRESULT WINAPI WriteFmtUserTypeStg(IStorage *pstg, UINT cf, OLECHAR *lpszUserType)
{
    char user_type[NAME_SIZE];
    char format_name[NAME_SIZE];
    char prog_id[NAME_SIZE];
    OLECHAR *prog_id_wide = 0;
    Record record = {0, 0, 0, FALSE};
    IStream *stream = 0;
    CLSID clsid;
    HRESULT answer;

    if (pstg == 0) {
        return E_INVALIDARG;
    }
    user_type[0] = 0;
    format_name[0] = 0;
    prog_id[0] = 0;
    (void) ReadClassStg(pstg, &clsid);
    if (lpszUserType != 0) {
        (void) ole32_text_of_wide(lpszUserType, user_type, NAME_SIZE);
    }
    if (cf >= FIRST_REGISTERED_FORMAT) {
        (void) GetClipboardFormatNameA(cf, format_name, NAME_SIZE);
    }
    if (ProgIDFromCLSID(&clsid, &prog_id_wide) == S_OK) {
        (void) ole32_text_of_wide(prog_id_wide, prog_id, NAME_SIZE);
    }

    put_word(&record, 0xFFFE0001UL);
    put_word(&record, COMPOBJ_VERSION);
    put_word(&record, 0xFFFFFFFFUL);
    put_bytes(&record, &clsid, sizeof(clsid));
    put_text(&record, user_type);
    put_format(&record, cf, format_name, FALSE);
    put_text(&record, prog_id);
    put_word(&record, UNICODE_MARKER);
    put_wide(&record, lpszUserType);
    put_format(&record, cf, format_name, TRUE);
    put_wide(&record, prog_id_wide);
    CoTaskMemFree(prog_id_wide);

    answer = record.failed ? E_OUTOFMEMORY
                           : pstg->lpVtbl->CreateStream(pstg, compobj_name,
                                                        STGM_CREATE | STGM_READWRITE |
                                                            STGM_SHARE_EXCLUSIVE,
                                                        0, 0, &stream);
    if (answer == S_OK) {
        answer = stream->lpVtbl->Write(stream, record.bytes, record.size, 0);
        (void) stream->lpVtbl->Release(stream);
    }
    if (record.bytes != 0) {
        (void) HeapFree(GetProcessHeap(), 0, record.bytes);
    }

    return answer;
}

/* A stream read whole onto the process heap. */
static HRESULT read_whole(IStorage *pstg, const OLECHAR *name, BYTE **bytes_out, ULONG *size_out)
{
    IStream *stream = 0;
    STATSTG stat;
    BYTE *bytes;
    ULONG read = 0;
    HRESULT answer;

    *bytes_out = 0;
    *size_out = 0;
    answer = pstg->lpVtbl->OpenStream(pstg, name, 0, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &stream);
    if (answer != S_OK) {
        return answer;
    }
    answer = stream->lpVtbl->Stat(stream, &stat, STATFLAG_NONAME);
    bytes = answer == S_OK ? HeapAlloc(GetProcessHeap(), 0, (ULONG) stat.cbSize + 1) : 0;
    if (bytes == 0) {
        (void) stream->lpVtbl->Release(stream);
        return answer == S_OK ? E_OUTOFMEMORY : answer;
    }
    answer = stream->lpVtbl->Read(stream, bytes, (ULONG) stat.cbSize, &read);
    (void) stream->lpVtbl->Release(stream);
    *bytes_out = bytes;
    *size_out = read;

    return answer;
}

typedef struct Reader
{
    const BYTE *bytes;
    ULONG size;
    ULONG at;
} Reader;

static BOOL take_word(Reader *reader, DWORD *out)
{
    if (reader->size - reader->at < sizeof(DWORD)) {
        return FALSE;
    }
    *out = (DWORD) reader->bytes[reader->at] | ((DWORD) reader->bytes[reader->at + 1] << 8) |
           ((DWORD) reader->bytes[reader->at + 2] << 16) |
           ((DWORD) reader->bytes[reader->at + 3] << 24);
    reader->at += sizeof(DWORD);

    return TRUE;
}

/* A length-prefixed ANSI string into text, cut to its room. */
static BOOL take_text(Reader *reader, char *text, ULONG room)
{
    DWORD length;

    text[0] = 0;
    if (!take_word(reader, &length) || length > reader->size - reader->at) {
        return FALSE;
    }
    for (DWORD index = 0; index < length && index + 1 < room; index++) {
        text[index] = (char) reader->bytes[reader->at + index];
        text[index + 1] = 0;
    }
    reader->at += length;

    return TRUE;
}

/* The format as written: none, a predefined number, or a registered name. */
static BOOL take_format(Reader *reader, UINT *cf_out)
{
    DWORD marker;

    *cf_out = 0;
    if (!take_word(reader, &marker)) {
        return FALSE;
    }
    if (marker == 0) {
        return TRUE;
    }
    if (marker == FORMAT_NUMBER || marker == 0xFFFFFFFEUL) {
        DWORD number;

        if (!take_word(reader, &number)) {
            return FALSE;
        }
        *cf_out = (UINT) number;
        return TRUE;
    }

    char name[NAME_SIZE];

    reader->at -= sizeof(DWORD);
    if (!take_text(reader, name, NAME_SIZE)) {
        return FALSE;
    }
    *cf_out = RegisterClipboardFormatA(name);

    return TRUE;
}

HRESULT WINAPI ReadFmtUserTypeStg(IStorage *pstg, UINT *pcf, OLECHAR **lplpszUserType)
{
    char user_type[NAME_SIZE];
    Reader reader = {0, 0, 28};
    BYTE *bytes = 0;
    UINT cf = 0;
    HRESULT answer;

    if (pstg == 0) {
        return E_INVALIDARG;
    }
    if (lplpszUserType != 0) {
        *lplpszUserType = 0;
    }
    answer = read_whole(pstg, compobj_name, &bytes, &reader.size);
    reader.bytes = bytes;
    if (answer == S_OK &&
        (reader.size < 28 || !take_text(&reader, user_type, NAME_SIZE) || !take_format(&reader, &cf))) {
        answer = STG_E_READFAULT;
    }
    if (answer == S_OK && pcf != 0) {
        *pcf = cf;
    }
    if (answer == S_OK && lplpszUserType != 0 && user_type[0] != 0) {
        *lplpszUserType = ole32_wide_copy(user_type);
        if (*lplpszUserType == 0) {
            answer = E_OUTOFMEMORY;
        }
    }
    if (bytes != 0) {
        (void) HeapFree(GetProcessHeap(), 0, bytes);
    }

    return answer;
}

/* S_OK when "\1Ole" says the object is to be converted, S_FALSE otherwise. */
HRESULT WINAPI GetConvertStg(IStorage *pStg)
{
    BYTE *bytes = 0;
    ULONG size = 0;
    Reader reader;
    DWORD version;
    DWORD flags = 0;
    HRESULT answer;

    if (pStg == 0) {
        return E_INVALIDARG;
    }
    answer = read_whole(pStg, ole_name, &bytes, &size);
    if (answer == STG_E_FILENOTFOUND) {
        return S_FALSE;
    }
    reader.bytes = bytes;
    reader.size = size;
    reader.at = 0;
    if (answer == S_OK && (!take_word(&reader, &version) || !take_word(&reader, &flags))) {
        answer = STG_E_READFAULT;
    }
    if (bytes != 0) {
        (void) HeapFree(GetProcessHeap(), 0, bytes);
    }
    if (answer != S_OK) {
        return answer;
    }

    return (flags & OLE_STREAM_CONVERT) != 0 ? S_OK : S_FALSE;
}

/* "\1Ole" made when there is none, its convert flag then set or cleared. */
HRESULT WINAPI SetConvertStg(IStorage *pStg, BOOL fConvert)
{
    BYTE header[OLE_STREAM_SIZE];
    IStream *stream = 0;
    ULONG read = 0;
    HRESULT answer;
    DWORD flags;

    if (pStg == 0) {
        return E_INVALIDARG;
    }
    for (int index = 0; index < OLE_STREAM_SIZE; index++) {
        header[index] = 0;
    }
    answer = pStg->lpVtbl->OpenStream(pStg, ole_name, 0, STGM_READWRITE | STGM_SHARE_EXCLUSIVE,
                                      0, &stream);
    if (answer == STG_E_FILENOTFOUND) {
        answer = pStg->lpVtbl->CreateStream(pStg, ole_name,
                                            STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0,
                                            0, &stream);
        header[0] = (BYTE) OLE_STREAM_VERSION;
        header[3] = (BYTE) (OLE_STREAM_VERSION >> 24);
    } else if (answer == S_OK) {
        answer = stream->lpVtbl->Read(stream, header, OLE_STREAM_SIZE, &read);
    }
    if (answer != S_OK) {
        if (stream != 0) {
            (void) stream->lpVtbl->Release(stream);
        }
        return answer;
    }
    flags = (DWORD) header[4] | ((DWORD) header[5] << 8) | ((DWORD) header[6] << 16) |
            ((DWORD) header[7] << 24);
    flags = fConvert ? flags | OLE_STREAM_CONVERT : flags & ~OLE_STREAM_CONVERT;
    header[4] = (BYTE) flags;
    header[5] = (BYTE) (flags >> 8);
    header[6] = (BYTE) (flags >> 16);
    header[7] = (BYTE) (flags >> 24);
    answer = stream->lpVtbl->Seek(stream, 0, STREAM_SEEK_SET, 0);
    if (answer == S_OK) {
        answer = stream->lpVtbl->Write(stream, header, read > 8 ? read : OLE_STREAM_SIZE, 0);
    }
    (void) stream->lpVtbl->Release(stream);

    return answer;
}
