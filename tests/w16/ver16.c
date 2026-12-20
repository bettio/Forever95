/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * VER for a 16-bit program (ADR-511), over our VERSION.DLL: the sizes and
 * handles of a PE's, an NE's and a text file's version information and of a
 * missing file's; the block in the 16-bit layout, its head and what a short
 * length leaves; VerQueryValue's places, lengths and the far pointers it
 * hands back, the block at the start of its segment and 10h into another;
 * VerLanguageName's names and cuts; a block too small for the length asked
 * refused; and where a bare name is found. Its disk
 * holds C:\VER\SELF.EXE (dll.version_info's program, a PE with version
 * information), C:\VER\W16VER.EXE (this program, an NE with its own),
 * C:\VER\NOTE.TXT, and one name twice, C:\WINDOWS\TWIN.EXE (the NE) and
 * C:\WINDOWS\SYSTEM\TWIN.EXE (the PE).
 */
#include "kit.h"

#include <ver.h>

#define BLOCK_BYTES 2048
/* Fewer bytes than either file's version information takes. */
#define SMALL_BYTES 64

const char w16_name[] = "W16VER";

static BYTE FAR *block_of(DWORD bytes)
{
    HGLOBAL handle = GlobalAlloc(GMEM_MOVEABLE, bytes);

    return handle != NULL ? (BYTE FAR *) GlobalLock(handle) : NULL;
}

static void fill(BYTE FAR *block, WORD bytes, BYTE value)
{
    WORD at;

    for (at = 0; at < bytes; at++) {
        block[at] = value;
    }
}

static WORD changed(const BYTE FAR *block, WORD bytes, BYTE value)
{
    WORD at;
    WORD count = 0;

    for (at = 0; at < bytes; at++) {
        if (block[at] != value) {
            count++;
        }
    }
    return count;
}

static DWORD size_of(const char *tag, LPCSTR path)
{
    DWORD handle = 0xDEADBEEFL;
    DWORD size = GetFileVersionInfoSize(path, &handle);

    w16_line("size");
    w16_text("n", tag);
    w16_dec("size", (long) size);
    w16_hex("handle", handle, 8);
    w16_flush();
    return size;
}

static void query(const char *tag, const void FAR *block, LPCSTR path)
{
    void FAR *value = (void FAR *) 0x12345678L;
    UINT length = 0x5555;
    BOOL ok = VerQueryValue(block, path, &value, &length);

    w16_line("query");
    w16_text("n", tag);
    w16_text("path", path);
    w16_dec("ok", ok);
    w16_dec("len", length);
    w16_dec("same_selector", SELECTOROF(value) == SELECTOROF(block));
    w16_dec("delta", (long) OFFSETOF(value) - (long) OFFSETOF(block));
    if (ok && path[0] == '\\' && path[1] == 'S' && length > 0 && length < 40) {
        w16_text("text", (LPCSTR) value);
    }
    w16_flush();
}

static void head(const BYTE FAR *block)
{
    WORD at;

    for (at = 0; at < 64; at += 16) {
        w16_line("head");
        w16_dec("at", at);
        w16_hex("w0", *(const DWORD FAR *) (block + at), 8);
        w16_hex("w1", *(const DWORD FAR *) (block + at + 4), 8);
        w16_hex("w2", *(const DWORD FAR *) (block + at + 8), 8);
        w16_hex("w3", *(const DWORD FAR *) (block + at + 12), 8);
        w16_flush();
    }
}

static void block_queries(const char *tag, LPCSTR path)
{
    DWORD size = size_of(tag, path);
    BYTE FAR *block = block_of(BLOCK_BYTES);
    BYTE FAR *moved = block_of(BLOCK_BYTES);
    BYTE FAR *small;
    void FAR *value;
    WORD at;
    BOOL ok;

    if (size == 0 || size > BLOCK_BYTES - 64 || block == NULL || moved == NULL) {
        return;
    }
    fill(block, BLOCK_BYTES, 0xCC);
    ok = GetFileVersionInfo(path, 0, size, block);
    w16_line("info");
    w16_text("n", tag);
    w16_dec("ok", ok);
    w16_dec("first_word", *(WORD FAR *) block);
    w16_dec("tail_untouched", changed(block + (WORD) size, 64, 0xCC) == 0);
    w16_flush();
    head(block);
    query(tag, block, "\\");
    query(tag, block, "");
    query(tag, block, "\\VarFileInfo\\Translation");
    query(tag, block, "\\StringFileInfo\\040904E4\\CompanyName");
    query(tag, block, "\\StringFileInfo\\040904e4\\FileVersion");
    query(tag, block, "\\StringFileInfo");
    query(tag, block, "\\StringFileInfo\\040904E4\\NoSuchName");
    ok = VerQueryValue(block, "\\", &value, NULL);
    w16_line("query");
    w16_text("n", tag);
    w16_text("lpcb", "null");
    w16_dec("ok", ok);
    w16_dec("delta", (long) OFFSETOF(value) - (long) OFFSETOF(block));
    w16_flush();
    for (at = 0; at < (WORD) size; at++) {
        moved[0x10 + at] = block[at];
    }
    query("moved", moved + 0x10, "\\VarFileInfo\\Translation");

    fill(block, BLOCK_BYTES, 0xCC);
    ok = GetFileVersionInfo(path, 0, 100, block);
    w16_line("info");
    w16_text("n", tag);
    w16_dec("len", 100);
    w16_dec("ok", ok);
    w16_dec("written", changed(block, (WORD) size + 64, 0xCC));
    w16_flush();
    fill(block, BLOCK_BYTES, 0xCC);
    ok = GetFileVersionInfo(path, 0, 0, block);
    w16_line("info");
    w16_text("n", tag);
    w16_dec("len", 0);
    w16_dec("ok", ok);
    w16_dec("written", changed(block, (WORD) size + 64, 0xCC));
    w16_flush();

    small = block_of(SMALL_BYTES);
    if (small == NULL) {
        return;
    }
    fill(small, SMALL_BYTES, 0xCC);
    ok = GetFileVersionInfo(path, 0, size, small);
    w16_line("info");
    w16_text("n", tag);
    w16_text("block", "small");
    w16_dec("ok", ok);
    w16_dec("written", changed(small, SMALL_BYTES, 0xCC));
    w16_flush();
}

static void language(const char *tag, UINT id, UINT size)
{
    static char name[64];
    UINT length;
    int at;

    for (at = 0; at < sizeof(name) - 1; at++) {
        name[at] = '#';
    }
    name[sizeof(name) - 1] = '\0';
    length = VerLanguageName(id, name, size);
    name[40] = '\0';
    w16_line("language");
    w16_text("n", tag);
    w16_hex("id", id, 4);
    w16_dec("size", size);
    w16_dec("answer", length);
    w16_text("text", name);
    w16_flush();
}

int w16_main(void)
{
    size_of("missing", "C:\\NOSUCH.DLL");
    size_of("text", "C:\\VER\\NOTE.TXT");
    block_queries("pe", "C:\\VER\\SELF.EXE");
    block_queries("ne", "C:\\VER\\W16VER.EXE");
    size_of("bare", "TWIN.EXE");
    size_of("bare_lower", "twin.exe");
    language("us", 0x0409, 64);
    language("it8", 0x0410, 8);
    language("us0", 0x0409, 0);
    language("us1", 0x0409, 1);
    language("unknown", 0x1234, 64);
    return 37;
}
