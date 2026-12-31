/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * VER, Windows 95's 16-bit version module, for 16-bit programs (ADR-511). The
 * blocks, sizes and places W2's Q102VER measured through VERSION.DLL are taken
 * for VER.DLL's own answers; here they are our VERSION.DLL's, in W16HOST's own
 * process, loaded when a program first asks, as MMSYSTEM loads WINMM
 * (ADR-392). A W16HOST without it answers as for a file with no version
 * information (PROVISIONAL). What Q102VER did not measure is PROVISIONAL until
 * a 16-bit probe does (Q108V16): a bare name looked for as OpenFile looks; the
 * handle; a buffer too small for cbBuf refused; the pointer VerQueryValue
 * hands back in the caller's own selector; VerLanguageName's cut.
 */

#include "w16_handlers.h"

#include "win32.h"

/* Room for a language's name (PROVISIONAL). */
#define NAME_SIZE 258U
#define PATH_SIZE 260U
#define HANDLE_BYTES 4U
#define FAR_BYTES 4U

typedef DWORD(WINAPI *SizeProcedure)(const char *name, DWORD *handle);
typedef BOOL(WINAPI *InfoProcedure)(const char *name, DWORD handle, DWORD length, void *data);
typedef BOOL(WINAPI *QueryProcedure)(const void *block, const char *path, void **value,
                                     UINT *length);
typedef DWORD(WINAPI *NameProcedure)(DWORD language, char *name, DWORD size);
typedef DWORD(WINAPI *FindProcedure)(DWORD flags, const char *file, const char *windows,
                                     const char *program, char *now, UINT *now_length, char *to,
                                     UINT *to_length);

typedef struct
{
    bool tried;
    SizeProcedure size;
    InfoProcedure info;
    QueryProcedure query;
    NameProcedure name;
    FindProcedure find;
} Version;

/* One task a process (ADR-276), so one set of calls, loaded once. */
static Version version;

static const Version *version_calls(void)
{
    if (!version.tried) {
        HINSTANCE module = LoadLibraryExA("VERSION.DLL", 0, 0);

        version.tried = true;
        if (module != 0) {
            version.size = (SizeProcedure) GetProcAddress(module, "GetFileVersionInfoSizeA");
            version.info = (InfoProcedure) GetProcAddress(module, "GetFileVersionInfoA");
            version.query = (QueryProcedure) GetProcAddress(module, "VerQueryValueA");
            version.name = (NameProcedure) GetProcAddress(module, "VerLanguageNameA");
            version.find = (FindProcedure) GetProcAddress(module, "VerFindFileA");
        }
    }

    return &version;
}

static uint16_t selector_of(uint32_t far)
{
    return (uint16_t) (far >> 16);
}

static uint32_t offset_of(uint32_t far)
{
    return far & 0xFFFFU;
}

static bool has_folder(const char *name)
{
    for (; *name != '\0'; name++) {
        if (*name == '\\' || *name == '/' || *name == ':') {
            return true;
        }
    }

    return false;
}

/*
 * The file a program names: one with a folder made full; a bare name looked
 * for as OpenFile looks (PROVISIONAL: Q108V16 measures the order).
 */
static bool file_of(W16Host *host, uint32_t far, char *path, uint32_t size)
{
    uint32_t length = 0;
    const char *name;

    if (far == 0) {
        return false;
    }
    name = cpu_string_at(host->vm, selector_of(far), offset_of(far), &length);
    if (name == NULL || length == 0 || length >= size) {
        return false;
    }
    if (!has_folder(name)) {
        w16_search(host, name, path, size);
        return true;
    }
    if (host->os->full_path(host->os_context, name, path, size) == 0) {
        for (uint32_t at = 0; at <= length; at++) {
            path[at] = name[at];
        }
    }

    return true;
}

/*
 * GetFileVersionInfoSize(lpszFileName, lpdwHandle): VERSION.DLL's size, a PE's
 * raw resource's (W2). The handle is written as 0 where a size is found, as
 * the 32-bit call answers it (PROVISIONAL).
 */
cpu_next_t ver16_GetFileVersionInfoSize(W16Host *host, GuestRegs *regs)
{
    uint32_t handle_far = w16_arg32(host, regs, 0);
    uint32_t name_far = w16_arg32(host, regs, 4);
    const Version *calls = version_calls();
    char path[PATH_SIZE];
    DWORD handle = 0;
    DWORD size = 0;

    if (calls->size != NULL && file_of(host, name_far, path, sizeof(path))) {
        size = calls->size(path, &handle);
    }
    if (size != 0 && handle_far != 0) {
        static const uint8_t zero[HANDLE_BYTES] = {0};

        (void) cpu_write(host->vm, selector_of(handle_far), offset_of(handle_far), zero,
                         sizeof(zero));
    }
    w16_set_dx_ax(regs, size);

    return CpuGoOn;
}

/*
 * GetFileVersionInfo(lpszFileName, dwHandle, cbBuf, lpvData): the block in the
 * 16-bit layout, written straight into the caller's segment, nothing past
 * cbBuf (W2). A buffer the segment cannot hold for cbBuf bytes is refused with
 * nothing written (PROVISIONAL).
 */
cpu_next_t ver16_GetFileVersionInfo(W16Host *host, GuestRegs *regs)
{
    uint32_t data_far = w16_arg32(host, regs, 0);
    uint32_t length = w16_arg32(host, regs, 4);
    uint32_t name_far = w16_arg32(host, regs, 12);
    const Version *calls = version_calls();
    char path[PATH_SIZE];
    uint8_t nothing[1];
    void *data = nothing;
    BOOL answer = FALSE;

    if (length != 0) {
        data = cpu_host_at(host->vm, selector_of(data_far), offset_of(data_far), length, true);
    }
    if (calls->info != NULL && data != NULL && file_of(host, name_far, path, sizeof(path))) {
        answer = calls->info(path, 0, length, data);
    }
    w16_set_ax(regs, answer ? 1U : 0U);

    return CpuGoOn;
}

/*
 * VerQueryValue(lpvBlock, lpszSubBlock, lplpBuffer, lpcb): VERSION.DLL's walk
 * of the block where the program keeps it, as far as its first word says it
 * runs inside its segment. The value's place is handed back in the block's own
 * selector, its offset moved by the value's place in the block; the length is
 * written only where lpcb is not NULL, and a failure writes neither
 * (PROVISIONAL until Q108V16).
 */
cpu_next_t ver16_VerQueryValue(W16Host *host, GuestRegs *regs)
{
    uint32_t length_far = w16_arg32(host, regs, 0);
    uint32_t value_far = w16_arg32(host, regs, 4);
    uint32_t path_far = w16_arg32(host, regs, 8);
    uint32_t block_far = w16_arg32(host, regs, 12);
    const Version *calls = version_calls();
    uint16_t block_length = 0;
    const uint8_t *block = NULL;
    const char *path;
    uint32_t path_length = 0;
    void *value = NULL;
    UINT value_length = 0;
    BOOL answer = FALSE;

    path = cpu_string_at(host->vm, selector_of(path_far), offset_of(path_far), &path_length);
    if (cpu_read16(host->vm, selector_of(block_far), offset_of(block_far), &block_length) &&
        block_length >= 4U) {
        block = cpu_host_at(host->vm, selector_of(block_far), offset_of(block_far), block_length,
                            false);
    }
    if (calls->query != NULL && block != NULL && path != NULL) {
        answer = calls->query(block, path, &value, &value_length);
    }
    if (answer) {
        uint32_t place = offset_of(block_far) + (uint32_t) ((const uint8_t *) value - block);
        uint8_t far[FAR_BYTES] = {(uint8_t) place, (uint8_t) (place >> 8),
                                  (uint8_t) selector_of(block_far),
                                  (uint8_t) (selector_of(block_far) >> 8)};

        answer =
            cpu_write(host->vm, selector_of(value_far), offset_of(value_far), far, sizeof(far));
        if (answer && length_far != 0) {
            (void) cpu_write16(host->vm, selector_of(length_far), offset_of(length_far),
                               (uint16_t) value_length);
        }
    }
    w16_set_ax(regs, answer ? 1U : 0U);

    return CpuGoOn;
}

/*
 * VerLanguageName(wLang, lpszLang, cbLang): VERSION.DLL's name for the
 * language, which is language 0's, "Language Neutral", for one it has no name
 * for (M3's Q108VER), cut to cbLang − 1 characters only when cbLang is at most
 * the name's length: with cbLang 0 the whole name is copied. The answer is the
 * whole name's length (W2: "Italian" in 8 bytes, 18; the cut PROVISIONAL until
 * Q108V16).
 */
cpu_next_t ver16_VerLanguageName(W16Host *host, GuestRegs *regs)
{
    uint16_t size = w16_arg16(host, regs, 0);
    uint32_t name_far = w16_arg32(host, regs, 2);
    uint16_t language = w16_arg16(host, regs, 6);
    const Version *calls = version_calls();
    char name[NAME_SIZE];
    uint32_t length = 0;
    uint32_t written = 0;

    name[0] = '\0';
    if (calls->name != NULL) {
        length = calls->name(language, name, sizeof(name));
    }
    if (length >= sizeof(name)) {
        length = sizeof(name) - 1U;
    }
    if (size != 0 && size <= length) {
        name[size - 1U] = '\0';
    }
    while (name[written] != '\0') {
        written++;
    }
    if (name_far != 0) {
        (void) cpu_write(host->vm, selector_of(name_far), offset_of(name_far), name, written + 1U);
    }
    w16_set_ax(regs, (uint16_t) length);

    return CpuGoOn;
}

/* A text that a program may leave out; and where it wants one, with a word for the room there. */
static const char *text_at(W16Host *host, uint32_t far)
{
    uint32_t length = 0;

    return far != 0 ? cpu_string_at(host->vm, selector_of(far), offset_of(far), &length) : NULL;
}

static char *room_at(W16Host *host, uint32_t text_far, uint32_t length_far, UINT *length_out)
{
    uint16_t length = 0;

    if (!cpu_read16(host->vm, selector_of(length_far), offset_of(length_far), &length)) {
        return NULL;
    }
    *length_out = length;

    return cpu_host_at(host->vm, selector_of(text_far), offset_of(text_far),
                       length != 0 ? length : 1U, true);
}

/*
 * VerFindFile(fuFlags, lpszFilename, lpszWinDir, lpszAppDir, lpszCurDir,
 * lpuCurDirLen, lpszDestDir, lpuDestDirLen): VERSION.DLL's answer, the texts
 * where the program wants them and the two lengths as words.
 */
cpu_next_t ver16_VerFindFile(W16Host *host, GuestRegs *regs)
{
    uint32_t to_length_far = w16_arg32(host, regs, 0);
    uint32_t now_length_far = w16_arg32(host, regs, 8);
    const char *file = text_at(host, w16_arg32(host, regs, 24));
    const Version *calls = version_calls();
    UINT to_length = 0;
    UINT now_length = 0;
    char *to = room_at(host, w16_arg32(host, regs, 4), to_length_far, &to_length);
    char *now = room_at(host, w16_arg32(host, regs, 12), now_length_far, &now_length);
    DWORD answer = 0;

    if (calls->find != NULL && file != NULL && to != NULL && now != NULL) {
        answer =
            calls->find(w16_arg16(host, regs, 28), file, text_at(host, w16_arg32(host, regs, 20)),
                        text_at(host, w16_arg32(host, regs, 16)), now, &now_length, to, &to_length);
        (void) cpu_write16(host->vm, selector_of(now_length_far), offset_of(now_length_far),
                           (uint16_t) now_length);
        (void) cpu_write16(host->vm, selector_of(to_length_far), offset_of(to_length_far),
                           (uint16_t) to_length);
    }
    w16_set_ax(regs, (uint16_t) answer);

    return CpuGoOn;
}
