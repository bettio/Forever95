/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What metafiles do not do here is a trap (ADR-026): a call a metafile DC
 * does not record, LineTo, or with /file a metafile on disk. A program
 * reaching one ends there, and any APP_EXIT: means it came back as if it had
 * worked.
 */

__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall CreateMetaFileA(const char *lpszFile);
__declspec(dllimport) int __stdcall LineTo(void *hdc, int nXEnd, int nYEnd);

static int on_disk(void)
{
    const char *line = GetCommandLineA();

    for (; *line != '\0'; line++) {
        if (line[0] == '/' && line[1] == 'f') {
            return 1;
        }
    }

    return 0;
}

void mainCRTStartup(void)
{
    if (on_disk()) {
        CreateMetaFileA("C:\\TEST.WMF");
    } else {
        LineTo(CreateMetaFileA(0), 1, 1);
    }
}
