/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Our VERSION.DLL (ADR-290) reading version information from files on C:, as
 * W2's Q102VER measured Windows 95's: this program's own file, whose size is
 * its resource's and whose block comes back in the 16-bit ANSI layout; a
 * program with no version information, a text file and a file that is not
 * there; VerQueryValueA's paths; and the W calls, Windows 95's failing stubs.
 * It reports through its exit status (ADR-029).
 *
 * With /w95 it reads Windows 95's own USER32.DLL, USER.EXE and VER.DLL from
 * C:\W95 instead (local files): the sizes, the block's first 96 bytes and the
 * places and lengths of six names, as W2's trace has them.
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall GetFileVersionInfoSizeA(const char *lptstrFilename,
                                                                      unsigned long *lpdwHandle);
__declspec(dllimport) int __stdcall GetFileVersionInfoA(const char *lptstrFilename,
                                                        unsigned long dwHandle,
                                                        unsigned long dwLen, void *lpData);
__declspec(dllimport) int __stdcall VerQueryValueA(const void *pBlock, const char *lpSubBlock,
                                                   void **lplpBuffer, unsigned int *puLen);
__declspec(dllimport) unsigned long __stdcall GetFileVersionInfoSizeW(const unsigned short *name,
                                                                      unsigned long *handle);
__declspec(dllimport) int __stdcall GetFileVersionInfoW(const unsigned short *name,
                                                        unsigned long handle, unsigned long size,
                                                        void *data);
__declspec(dllimport) unsigned long __stdcall VerFindFileW(unsigned long flags,
                                                           const unsigned short *name,
                                                           const unsigned short *windows,
                                                           const unsigned short *application,
                                                           unsigned short *current,
                                                           unsigned int *current_length,
                                                           unsigned short *destination,
                                                           unsigned int *destination_length);
__declspec(dllimport) unsigned long __stdcall VerInstallFileW(
    unsigned long flags, const unsigned short *source_name, const unsigned short *destination_name,
    const unsigned short *source_directory, const unsigned short *destination_directory,
    const unsigned short *current_directory, unsigned short *temporary,
    unsigned int *temporary_length);
__declspec(dllimport) unsigned long __stdcall VerLanguageNameW(unsigned long language,
                                                               unsigned short *name,
                                                               unsigned long size);
__declspec(dllimport) int __stdcall VerQueryValueW(const void *block, const unsigned short *path,
                                                   void **buffer, unsigned int *length);
__declspec(dllimport) void *__stdcall FindResourceA(void *hModule, const char *lpName,
                                                    const char *lpType);
__declspec(dllimport) unsigned long __stdcall SizeofResource(void *hModule, void *hResInfo);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);

#define RT_VERSION ((const char *) 16)
#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_BAD_FORMAT 11UL
#define ERROR_CALL_NOT_IMPLEMENTED 120UL
#define FIXED_SIGNATURE 0xFEEF04BDUL
#define SENTINEL 0xA5U
#define UNTOUCHED 0xDEADUL
#define BLOCK_ROOM 2048

static unsigned char block[BLOCK_ROOM];
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static unsigned int word_at(const unsigned char *at)
{
    return (unsigned int) (at[0] | (at[1] << 8));
}

static unsigned long dword_at(const unsigned char *at)
{
    return (unsigned long) word_at(at) | ((unsigned long) word_at(at + 2) << 16);
}

static int same_text(const char *one, const char *other)
{
    while (*one != '\0' && *one == *other) {
        one++;
        other++;
    }

    return *one == *other;
}

static void arm(void)
{
    for (int index = 0; index < BLOCK_ROOM; index++) {
        block[index] = SENTINEL;
    }
}

/* This program's own file: its resource's size, handle 0, the block in the 16-bit layout. */
static unsigned long size_right(unsigned long *size_out)
{
    unsigned long handle = 0x5A5A5A5AUL;
    unsigned long size;
    void *own = FindResourceA(0, (const char *) 1, RT_VERSION);

    CALL(size = GetFileVersionInfoSizeA("C:\\VER\\SELF.EXE", &handle));
    *size_out = size;

    return own != 0 && size == SizeofResource(0, own) && handle == 0 && size < BLOCK_ROOM
               ? APP_VERSION_SIZE
               : 0;
}

static unsigned long block_right(unsigned long size)
{
    int ok;
    unsigned int length;
    int tail = 1;

    arm();
    CALL(ok = GetFileVersionInfoA("C:\\VER\\SELF.EXE", 0, size, block));
    length = word_at(block);
    for (unsigned long index = size; index < BLOCK_ROOM; index++) {
        tail = tail && block[index] == SENTINEL;
    }

    return ok && length != 0 && length <= size && word_at(block + 2) == 52 &&
                   same_text((const char *) block + 4, "VS_VERSION_INFO") &&
                   dword_at(block + 20) == FIXED_SIGNATURE && tail
               ? APP_VERSION_BLOCK
               : 0;
}

/* A node's length: a parent's counts its padding to a DWORD (W2's 364 and 344). */
static unsigned long query_right(void)
{
    void *value = 0;
    unsigned int length = 0;
    int ok[6];
    unsigned long translation;
    unsigned int fixed_length;
    unsigned int company_length;
    const char *company;
    const unsigned char *string_file_info;

    CALL(ok[0] = VerQueryValueA(block, "\\", &value, &fixed_length));
    ok[0] = ok[0] && fixed_length == 52 && dword_at(value) == FIXED_SIGNATURE &&
            (const unsigned char *) value == block + 20;
    CALL(ok[1] = VerQueryValueA(block, "\\VarFileInfo\\Translation", &value, &length));
    translation = dword_at(value);
    ok[1] = ok[1] && length == 4 && translation == 0x04E40409UL;
    CALL(ok[2] = VerQueryValueA(block, "\\StringFileInfo\\040904e4\\CompanyName", &value,
                                &company_length));
    company = value;
    ok[2] = ok[2] && company_length == 10 && same_text(company, "Forever95");
    CALL(ok[3] = VerQueryValueA(block, "\\StringFileInfo", &value, &length));
    string_file_info = (const unsigned char *) value;
    ok[3] = ok[3] && length == 0;
    length = UNTOUCHED;
    CALL(ok[4] = VerQueryValueA(block, "\\StringFileInfo\\040904E4\\NoSuchName", &value,
                                &length));
    ok[4] = !ok[4] && length == UNTOUCHED;
    CALL(ok[5] = VerQueryValueA(block, "", &value, &length));
    ok[5] = ok[5] && length == 52;

    /* StringFileInfo's node begins 20 bytes before its value: 4, its key and padding. */
    const unsigned char *node = string_file_info - 20;

    return ok[0] && ok[1] && ok[2] && ok[3] && ok[4] && ok[5] && (word_at(node) & 3) == 0 &&
                   same_text((const char *) node + 4, "StringFileInfo")
               ? APP_VERSION_QUERY
               : 0;
}

/* GetFileVersionInfoA writes nothing past what it was given. */
static unsigned long cut_right(void)
{
    int ok;
    int tail = 1;

    arm();
    CALL(ok = GetFileVersionInfoA("C:\\VER\\SELF.EXE", 0, 10, block));
    for (int index = 10; index < BLOCK_ROOM; index++) {
        tail = tail && block[index] == SENTINEL;
    }

    return ok && same_text((const char *) block + 4, "VS_VE") == 0 && tail ? APP_VERSION_CUT : 0;
}

static int refused_with(const char *path, unsigned long error)
{
    unsigned long handle = 0x5A5A5A5AUL;
    unsigned long size;

    SetLastError(0);
    CALL(size = GetFileVersionInfoSizeA(path, &handle));

    return size == 0 && handle == 0 && GetLastError() == error;
}

static unsigned long errors_right(void)
{
    return refused_with("C:\\VER\\PLAIN.EXE", ERROR_BAD_FORMAT) &&
                   refused_with("C:\\VER\\NOTE.TXT", ERROR_BAD_FORMAT) &&
                   refused_with("C:\\VER\\NOSUCH.DLL", ERROR_FILE_NOT_FOUND)
               ? APP_VERSION_ERRORS
               : 0;
}

static int stub_right(unsigned long answer)
{
    return answer == 0 && GetLastError() == ERROR_CALL_NOT_IMPLEMENTED;
}

static unsigned long wide_right(void)
{
    static const unsigned short name[] = {'C', ':', '\\', 0};
    unsigned short buffer[8];
    unsigned int length = 8;
    void *value = 0;
    int right = 1;

    CALL(right = stub_right(GetFileVersionInfoSizeW(name, 0)));
    CALL(right = right && stub_right((unsigned long) GetFileVersionInfoW(name, 0, 8, buffer)));
    CALL(right = right && stub_right(VerFindFileW(0, name, name, name, buffer, &length, buffer,
                                                  &length)));
    CALL(right = right && stub_right(VerInstallFileW(0, name, name, name, name, name, buffer,
                                                     &length)));
    CALL(right = right && stub_right(VerLanguageNameW(0x409, buffer, 8)));
    CALL(right = right && stub_right((unsigned long) VerQueryValueW(block, name, &value, &length)));

    return right ? APP_VERSION_WIDE : 0;
}

static int switch_given(void)
{
    const char *line = GetCommandLineA();

    for (; *line != '\0'; line++) {
        if (line[0] == '/' && line[1] == 'w') {
            return 1;
        }
    }

    return 0;
}

/* One of Windows 95's own files as W2's Q102VER read it: sizes, head and six names' places. */
typedef struct
{
    const char *path;
    unsigned long size;
    unsigned char head[96];
    unsigned short places[6][2];
    unsigned short translation;
} W95File;

#define HEAD_TAIL                                                                                  \
    0xBD, 0x04, 0xEF, 0xFE, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x04, 0x00, 0xB6, 0x03, 0x00, 0x00, \
        0x00, 0x00, 0x04, 0x00, 0xB6, 0x03, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  \
        0x00, 0x01, 0x00, 0x01, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  \
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00
#define HEAD_KEY 0x56, 0x53, 0x5F, 0x56, 0x45, 0x52, 0x53, 0x49, 0x4F, 0x4E, 0x5F, 0x49, 0x4E, 0x46, 0x4F, 0x00
#define STRING_FILE_INFO 0x53, 0x74, 0x72, 0x69, 0x6E, 0x67, 0x46, 0x69, 0x6C, 0x65, 0x49, 0x6E, 0x66, 0x6F, 0x00, 0x00

static const W95File w95_files[] = {
    {"C:\\W95\\USER32.DLL",
     832,
     {0xD8, 0x01, 0x34, 0x00, HEAD_KEY, HEAD_TAIL, 0x6C, 0x01, 0x00, 0x00, STRING_FILE_INFO, 0x58,
      0x01, 0x00, 0x00},
     {{124, 22}, {168, 28}, {212, 9}, {244, 7}, {364, 37}, {424, 9}},
     468},
    {"C:\\W95\\USER.EXE",
     484,
     {0xE4, 0x01, 0x34, 0x00, HEAD_KEY, HEAD_TAIL, 0x75, 0x01, 0x00, 0x00, STRING_FILE_INFO, 0x61,
      0x01, 0x00, 0x00},
     {{124, 22}, {168, 38}, {224, 9}, {256, 5}, {376, 37}, {436, 9}},
     480},
    {"C:\\W95\\VER.DLL",
     480,
     {0xE0, 0x01, 0x34, 0x00, HEAD_KEY, HEAD_TAIL, 0x71, 0x01, 0x00, 0x00, STRING_FILE_INFO, 0x5D,
      0x01, 0x00, 0x00},
     {{124, 22}, {168, 49}, {236, 9}, {268, 4}, {372, 37}, {432, 9}},
     476},
};

static const char *const w95_names[] = {
    "\\StringFileInfo\\040904E4\\CompanyName",  "\\StringFileInfo\\040904E4\\FileDescription",
    "\\StringFileInfo\\040904E4\\FileVersion",  "\\StringFileInfo\\040904E4\\InternalName",
    "\\StringFileInfo\\040904E4\\ProductName",  "\\StringFileInfo\\040904E4\\ProductVersion"};

/* Windows 95's three files, each as W2 read it: the bits W2's numbers hold. */
static unsigned long w95_checks(void)
{
    unsigned long sizes = 1;
    unsigned long heads = 1;
    unsigned long places = 1;

    for (unsigned int file = 0; file < sizeof(w95_files) / sizeof(w95_files[0]); file++) {
        const W95File *expected = &w95_files[file];
        unsigned long handle = 0x5A5A5A5AUL;
        unsigned long size = GetFileVersionInfoSizeA(expected->path, &handle);
        void *value;
        unsigned int length;

        sizes = sizes && size == expected->size && handle == 0;
        arm();
        heads = heads && GetFileVersionInfoA(expected->path, 0, size, block) &&
                app_bytes_equal(block, expected->head, sizeof(expected->head));
        for (unsigned int name = 0; name < 6; name++) {
            places = places && VerQueryValueA(block, w95_names[name], &value, &length) &&
                     (unsigned char *) value - block == expected->places[name][0] &&
                     length == expected->places[name][1];
        }
        places = places && VerQueryValueA(block, "\\VarFileInfo\\Translation", &value, &length) &&
                 (unsigned char *) value - block == expected->translation && length == 4;
    }

    return (sizes ? APP_VERSION_W95_SIZES : 0) | (heads ? APP_VERSION_W95_HEADS : 0) |
           (places ? APP_VERSION_W95_PLACES : 0);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long size = 0;

    if (switch_given()) {
        ExitProcess(APP_CHECKS_STATUS(w95_checks()));
    }

    checks |= size_right(&size);
    checks |= block_right(size);
    checks |= query_right();
    checks |= cut_right();
    checks |= errors_right();
    checks |= wide_right();
    if (stack_balanced) {
        checks |= APP_VERSION_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
