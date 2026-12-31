/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a file is to the loader (ADR-269): by its signature first, then the
 * new-format header its DOS header names, and for a file without MZ by its
 * name alone. pe_validate tells a 16-bit module from a file that is no
 * program, since LoadLibraryA answers them differently.
 */

#include "host_test.h"

#include <string.h>

#include "classify.h"
#include "format.h"

#define FILE_SIZE 0x100U
#define NEW_HEADER_AT 0x80U

static uint8_t file[FILE_SIZE];

/* An MZ file of FILE_SIZE bytes whose e_lfanew names @p at, with @p signature there. */
static void make(uint32_t at, const char *signature)
{
    memset(file, 0, sizeof(file));
    file[0] = 'M';
    file[1] = 'Z';
    file[PE_DOS_LFANEW_OFFSET] = (uint8_t) at;
    file[PE_DOS_LFANEW_OFFSET + 1] = (uint8_t) (at >> 8);
    file[PE_DOS_LFANEW_OFFSET + 2] = (uint8_t) (at >> 16);
    file[PE_DOS_LFANEW_OFFSET + 3] = (uint8_t) (at >> 24);
    if (signature != NULL && at < FILE_SIZE) {
        memcpy(&file[at], signature,
               strlen(signature) + 1U <= FILE_SIZE - at ? strlen(signature) + 1U : FILE_SIZE - at);
    }
}

void test_executable(void)
{
    PeHeaders checked;

    make(NEW_HEADER_AT, "PE");
    host_expect("PE", pe_classify(file, FILE_SIZE, "A.EXE") == PeFilePe);
    make(NEW_HEADER_AT, "NE");
    host_expect("NE", pe_classify(file, FILE_SIZE, "A.EXE") == PeFileNe);
    host_expect("NE named .COM", pe_classify(file, FILE_SIZE, "A.COM") == PeFileNe);
    file[NEW_HEADER_AT + 0x3EU] = 10;
    file[NEW_HEADER_AT + 0x3FU] = 3;
    host_expect("NE made for Windows 3.10", pe_ne_made_for(file, FILE_SIZE) == 0x0003000AU);
    host_expect("NE cut short", pe_ne_made_for(file, NEW_HEADER_AT + 0x3FU) == 0);
    host_expect("NE cut in its DOS header", pe_ne_made_for(file, 0x20U) == 0);
    host_expect("NE in pe_validate",
                pe_validate(file, FILE_SIZE, PeImageLibrary, &checked) == PeSixteenBit);
    make(NEW_HEADER_AT, "LE");
    host_expect("LE runs its stub", pe_classify(file, FILE_SIZE, "A.EXE") == PeFileDos);
    host_expect("LE in pe_validate",
                pe_validate(file, FILE_SIZE, PeImageLibrary, &checked) == PeBadPeSignature);
    make(NEW_HEADER_AT, "LX");
    host_expect("LX runs its stub", pe_classify(file, FILE_SIZE, NULL) == PeFileDos);
    make(0, NULL);
    host_expect("MZ alone", pe_classify(file, FILE_SIZE, "A.EXE") == PeFileDos);
    host_expect("MZ named .COM", pe_classify(file, FILE_SIZE, "A.COM") == PeFileDos);
    make(PE_DOS_HEADER_SIZE - 2U, "NE");
    host_expect("a new header inside the DOS header",
                pe_classify(file, FILE_SIZE, NULL) == PeFileDos);
    make(PE_DOS_HEADER_SIZE, "NE");
    host_expect("a new header right after it", pe_classify(file, FILE_SIZE, NULL) == PeFileNe);
    make(FILE_SIZE - 2U, "NE");
    host_expect("NE at the file's end", pe_classify(file, FILE_SIZE, NULL) == PeFileNe);
    make(FILE_SIZE - 1U, "N");
    host_expect("a new header past the end", pe_classify(file, FILE_SIZE, NULL) == PeFileDos);
    make(0xFFFFFFFFU, NULL);
    host_expect("e_lfanew far out", pe_classify(file, FILE_SIZE, NULL) == PeFileDos);
    make(NEW_HEADER_AT, "PE");
    host_expect("short of its DOS header",
                pe_classify(file, PE_DOS_HEADER_SIZE - 1U, NULL) == PeFileDos);

    make(NEW_HEADER_AT, "PE");
    file[0] = 'Z';
    file[1] = 'M';
    host_expect("ZM is DOS's", pe_classify(file, FILE_SIZE, "A.EXE") == PeFileDos);

    static const uint8_t text[] = "This is a text file.\r\n";
    host_expect("text named .COM",
                pe_classify(text, sizeof(text) - 1U, "C:\\TEXT.COM") == PeFileCom);
    host_expect("text named .com", pe_classify(text, sizeof(text) - 1U, "text.com") == PeFileCom);
    host_expect("text named .EXE", pe_classify(text, sizeof(text) - 1U, "TEXT.EXE") == PeFileOther);
    host_expect("text named COM", pe_classify(text, sizeof(text) - 1U, "TEXTCOM") == PeFileOther);
    host_expect("text with no name", pe_classify(text, sizeof(text) - 1U, NULL) == PeFileOther);
    host_expect("one byte named .COM", pe_classify(text, 1, "A.COM") == PeFileCom);
    host_expect("nothing at all", pe_classify(text, 0, "A.EXE") == PeFileOther);
    host_expect("text named .BAT",
                pe_classify(text, sizeof(text) - 1U, "C:\\A.BAT") == PeFileBatch);
    host_expect("named .bat", pe_classify(text, sizeof(text) - 1U, "a.bat") == PeFileBatch);
    host_expect("an empty batch file", pe_classify(text, 0, "A.BAT") == PeFileBatch);
    make(NEW_HEADER_AT, "PE");
    host_expect("a PE named .BAT is a batch file",
                pe_classify(file, FILE_SIZE, "A.BAT") == PeFileBatch);
    host_expect("named BAT, no dot", pe_classify(text, sizeof(text) - 1U, "ABAT") == PeFileOther);
    host_expect("text named .PIF", pe_classify(text, sizeof(text) - 1U, "C:\\A.PIF") == PeFilePif);
    host_expect("named .pif", pe_classify(text, sizeof(text) - 1U, "a.pif") == PeFilePif);
    host_expect("a PE named .PIF is a PIF", pe_classify(file, FILE_SIZE, "A.PIF") == PeFilePif);
    host_expect("named PIF, no dot", pe_classify(text, sizeof(text) - 1U, "APIF") == PeFileOther);
}
