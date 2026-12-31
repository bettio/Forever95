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
 * does not record, PolylineTo, or with /file or /get a metafile on disk. A program
 * reaching one ends there, and any APP_EXIT: means it came back as if it had
 * worked.
 */

__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall CreateMetaFileA(const char *lpszFile);
__declspec(dllimport) int __stdcall PolylineTo(void *hdc, const long *lpPoints, int nCount);

__declspec(dllimport) void *__stdcall GetMetaFileA(const char *lpszFile);

/* The switch the test gave, '/f' or '/g', or 0 for none. */
static char switch_given(void)
{
    const char *line = GetCommandLineA();

    for (; *line != '\0'; line++) {
        if (line[0] == '/' && (line[1] == 'f' || line[1] == 'g')) {
            return line[1];
        }
    }

    return 0;
}

void mainCRTStartup(void)
{
    static const long points[6] = {1, 1, 9, 1, 5, 9};
    char given = switch_given();

    if (given == 'f') {
        CreateMetaFileA("C:\\TEST.WMF");
    } else if (given == 'g') {
        GetMetaFileA("C:\\TEST.WMF");
    } else {
        PolylineTo(CreateMetaFileA(0), points, 3);
    }
}
