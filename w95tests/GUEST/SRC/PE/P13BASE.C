/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime, so it neither calls the CRT nor uses any
 * construct that makes the compiler emit a runtime helper.
 */

#include "RAWTEST.H"

static DWORD probe_global = 0x600D;

void w95t_entry(void)
{
    HMODULE module = GetModuleHandleA(NULL);
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *) module;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *) ((BYTE *) module + dos->e_lfanew);
    DWORD image_base = nt->OptionalHeader.ImageBase;
    DWORD image_size = nt->OptionalHeader.SizeOfImage;
    DWORD global_address = (DWORD) &probe_global;

    rawtest_begin("P13BASE");
    rawtest_check_u32(dos->e_magic, IMAGE_DOS_SIGNATURE, "mz");
    rawtest_check_u32(nt->Signature, IMAGE_NT_SIGNATURE, "pe");
    rawtest_check_u32((DWORD) module, image_base, "handle_is_base");
    rawtest_check(global_address >= image_base && global_address < image_base + image_size,
                  "global_in_image");
    rawtest_note_hex("base", image_base);
    rawtest_note_hex("size", image_size);
    rawtest_finish();
}
