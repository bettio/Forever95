/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The three calls that would make an enhanced metafile are traps until those
 * are built (ADR-026): /create for a DC to record one, /bits for a 16-bit
 * metafile's bytes, /get for a file that holds one. What falls short of a
 * metafile by one field is refused before that (PROVISIONAL). An APP_EXIT:
 * means that a trap came back as if it had worked.
 */

#include "app_support.h"

__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName, unsigned long dwAccess,
                                                  unsigned long dwShareMode, void *lpAttributes,
                                                  unsigned long dwDisposition,
                                                  unsigned long dwFlags, void *hTemplateFile);
__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

__declspec(dllimport) void *__stdcall CreateEnhMetaFileA(void *hdcRef, const char *lpFilename,
                                                         const void *lpRect,
                                                         const char *lpDescription);
__declspec(dllimport) void *__stdcall GetEnhMetaFileA(const char *lpszMetaFile);
__declspec(dllimport) void *__stdcall SetWinMetaFileBits(unsigned int cbBuffer,
                                                         const unsigned char *lpbBuffer,
                                                         void *hdcRef, const void *lpmfp);

#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL

#define EMF_PATH "C:\\PICTURE.EMF"
#define KEPT 1234UL

/* An ENHMETAHEADER in dwords: the fields that tell a metafile, by their places. */
#define EMF_DWORDS 22U
#define EMF_TYPE 0U
#define EMF_SIGNATURE 10U
#define EMF_BYTES 12U
#define EMF_HANDLES 14U

/* A METAHEADER and the record that ends a metafile, in words. */
#define WMF_WORDS 12U
#define WMF_TYPE 0U
#define WMF_HEADER_SIZE 1U
#define WMF_VERSION 2U

static unsigned long emf[EMF_DWORDS];
static unsigned short wmf[WMF_WORDS] = {1, 9, 0x300, 12, 0, 0, 3, 0, 0, 3, 0, 0};

static void say(const char *what, unsigned long answer, unsigned long error)
{
    static char line[96];
    char digits[11];
    unsigned long used = 0;
    unsigned long written;

    while (*what != '\0') {
        line[used++] = *what++;
    }
    line[used++] = ' ';
    line[used++] = answer != 0 ? '1' : '0';
    line[used++] = ' ';
    app_dec(error, digits);
    for (const char *from = digits; *from != '\0'; from++) {
        line[used++] = *from;
    }
    line[used++] = '\r';
    line[used++] = '\n';
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, used, &written, 0);
}

/* The file of @p bytes bytes of the header, opened as a metafile. */
static void get(const char *what, unsigned long bytes)
{
    void *file = CreateFileA(EMF_PATH, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    unsigned long written;

    WriteFile(file, emf, bytes, &written, 0);
    CloseHandle(file);
    SetLastError(KEPT);

    void *metafile = GetEnhMetaFileA(EMF_PATH);

    say(what, (unsigned long) metafile, GetLastError());
}

/* The same with one field of the header changed, and put back. */
static void get_with(const char *what, unsigned int field, unsigned long value)
{
    unsigned long kept = emf[field];

    emf[field] = value;
    get(what, sizeof(emf));
    emf[field] = kept;
}

static void from_file(void)
{
    emf[EMF_TYPE] = 1;
    emf[1] = sizeof(emf);
    emf[EMF_SIGNATURE] = 0x464D4520UL;
    emf[11] = 0x10000UL;
    emf[EMF_BYTES] = sizeof(emf) + 20;
    emf[13] = 2;
    emf[EMF_HANDLES] = 1;

    get("a byte short", sizeof(emf) - 1);
    get_with("another first record", EMF_TYPE, 2);
    get_with("another signature", EMF_SIGNATURE, 0x464D4521UL);
    get_with("a size of odd bytes", EMF_BYTES, sizeof(emf) + 18);
    get_with("no handles", EMF_HANDLES, 0x10000UL);
    get("a metafile", sizeof(emf));
}

static void bits_with(const char *what, unsigned int bytes, unsigned int field,
                      unsigned short value)
{
    unsigned short kept = wmf[field];

    wmf[field] = value;
    SetLastError(KEPT);

    void *metafile = SetWinMetaFileBits(bytes, (const unsigned char *) wmf, 0, 0);

    say(what, (unsigned long) metafile, GetLastError());
    wmf[field] = kept;
}

static void from_bits(void)
{
    bits_with("a byte short", 17, WMF_TYPE, 1);
    bits_with("another type", sizeof(wmf), WMF_TYPE, 3);
    bits_with("another header", sizeof(wmf), WMF_HEADER_SIZE, 10);
    bits_with("another version", sizeof(wmf), WMF_VERSION, 0x200);
    bits_with("a metafile", sizeof(wmf), WMF_TYPE, 1);
}

void mainCRTStartup(void)
{
    const char *line = GetCommandLineA();

    while (line[0] != '\0' && line[0] != '/') {
        line++;
    }
    if (line[0] != '\0' && line[1] == 'b') {
        from_bits();
    } else if (line[0] != '\0' && line[1] == 'g') {
        from_file();
    } else {
        CreateEnhMetaFileA(0, 0, 0, 0);
    }
    ExitProcess(0);
}
