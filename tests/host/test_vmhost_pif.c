/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "pif.h"

/*
 * Files of the test's own in the three shapes a PIF has: the first fields
 * alone, 171h bytes; Windows 3.x's 545 bytes, with a 286 section before the
 * 386 one; and Windows 95's 967, the 386 section at 19Dh and its own at
 * 21Bh (D2, W9).
 */
#define PIF_FIRST_SIZE 0x171U
#define PIF_OLD_SIZE 545U
#define PIF_NEW_SIZE 967U
#define PIF_NEW_386 0x19DU
#define PIF_NEW_WINDOW 0x21BU
#define PIF_OLD_386 0x1B9U

static uint8_t pif_bytes[1024];
static PifFile pif;

static void pif_text(uint32_t at, const char *text)
{
    memcpy(&pif_bytes[at], text, strlen(text) + 1U);
}

static void pif_word(uint32_t at, uint16_t value)
{
    pif_bytes[at] = (uint8_t) (value & 0xFFU);
    pif_bytes[at + 1U] = (uint8_t) (value >> 8);
}

static void pif_header(uint32_t at, const char *name, uint16_t next, uint16_t data, uint16_t size)
{
    memset(&pif_bytes[at], 0, 16);
    pif_text(at, name);
    pif_word(at + 16U, next);
    pif_word(at + 18U, data);
    pif_word(at + 20U, size);
}

/* The title's thirty bytes, filled out with blanks as Windows writes them. */
static void pif_title(const char *title)
{
    memset(&pif_bytes[0x02], ' ', 30);
    memcpy(&pif_bytes[0x02], title, strlen(title));
}

static void pif_first(void)
{
    memset(pif_bytes, 0, sizeof(pif_bytes));
    pif_title("");
}

static void pif_old(void)
{
    pif_first();
    pif_header(0x171, "MICROSOFT PIFEX", 0x187, 0, 0x171);
    pif_header(0x187, "WINDOWS 286 3.0", 0x1A3, 0x19D, 6);
    pif_header(0x1A3, "WINDOWS 386 3.0", 0xFFFF, PIF_OLD_386, 0x68);
}

static void pif_new(void)
{
    pif_first();
    pif_header(0x171, "MICROSOFT PIFEX", 0x187, 0, 0x171);
    pif_header(0x187, "WINDOWS 386 3.0", 0x205, PIF_NEW_386, 0x68);
    pif_header(0x205, "WINDOWS VMM 4.0", 0xFFFF, PIF_NEW_WINDOW, 0x1AC);
    /* As Windows 95's own files have them: in the background, both kinds of font, a toolbar. */
    pif_word(PIF_NEW_WINDOW + 0xAAU, 0x0002);
    pif_word(PIF_NEW_WINDOW + 0xDEU, 0x001C);
    pif_word(PIF_NEW_WINDOW + 0x12CU, 0x0003);
}

static void test_pif_first(void)
{
    pif_first();
    pif_title("A Title");
    pif_text(0x24, "C:\\APPS\\TOOL.EXE");
    pif_bytes[0x63] = 0x10;
    pif_text(0x65, "C:\\APPS\\DATA");
    pif_text(0xA5, "/a /b");

    host_expect("the first fields are a file", pif_read(pif_bytes, PIF_FIRST_SIZE, &pif));
    host_expect_string("title, its blanks dropped", pif.title, "A Title");
    host_expect_string("program", pif.program, "C:\\APPS\\TOOL.EXE");
    host_expect_string("directory", pif.directory, "C:\\APPS\\DATA");
    host_expect_string("parameters", pif.params, "/a /b");
    host_expect("close on exit", pif.close_on_exit);
    host_expect("no section of Windows 95's", !pif.has_window);
    host_expect("which warns", pif.warns);
    host_expect("and shows its toolbar", pif.toolbar);
    host_expect_string("no other file", pif.other_file, "");
    host_expect_u32("no limit on extended memory", pif.xms_kilobytes, PIF_NO_LIMIT);
    host_expect_u32("nor on a DPMI client's", pif.dpmi_kilobytes, PIF_NO_LIMIT);

    host_expect("a byte short is no file", !pif_read(pif_bytes, PIF_FIRST_SIZE - 1U, &pif));
    host_expect("nor is nothing", !pif_read(pif_bytes, 0, &pif));

    pif_bytes[0x63] = 0xEF;
    pif_title("");
    host_expect("read again", pif_read(pif_bytes, PIF_FIRST_SIZE, &pif));
    host_expect("the flag is one bit", !pif.close_on_exit);
    host_expect_string("blanks are no title", pif.title, "");

    pif_title("Thirty Characters Of A Title..");
    pif_bytes[0x20] = 0x7F;
    host_expect("read again", pif_read(pif_bytes, PIF_FIRST_SIZE, &pif));
    host_expect_string("a title that fills its field", pif.title, "Thirty Characters Of A Title..");

    pif_title("In  side");
    host_expect("read again", pif_read(pif_bytes, PIF_FIRST_SIZE, &pif));
    host_expect_string("blanks inside stay", pif.title, "In  side");
}

/* The 386 section's most extended memory, a word before its parameters; -1 is no limit. */
static void test_pif_extended_memory(void)
{
    pif_new();
    pif_word(PIF_NEW_386 + 0x0CU, 0xFFFF);
    pif_word(PIF_NEW_386 + 0x0EU, 512);
    host_expect("read", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect_u32("as much as there is", pif.xms_kilobytes, PIF_NO_LIMIT);

    pif_word(PIF_NEW_386 + 0x0CU, 1024);
    host_expect("read", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect_u32("1024 KB", pif.xms_kilobytes, 1024);

    pif_word(PIF_NEW_386 + 0x0CU, 0);
    host_expect("read", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect_u32("none", pif.xms_kilobytes, 0);

    pif_old();
    pif_word(PIF_OLD_386 + 0x0CU, 4096);
    host_expect("a file of Windows 3.x's", pif_read(pif_bytes, PIF_OLD_SIZE, &pif));
    host_expect_u32("its limit", pif.xms_kilobytes, 4096);
}

/* A DPMI client's most memory is near the end of Windows 95's section, and there 0 is no limit. */
static void test_pif_dpmi_memory(void)
{
    pif_new();
    pif_word(PIF_NEW_386 + 0x0CU, 1024);
    pif_word(PIF_NEW_WINDOW + 0x1A8U, 4096);
    host_expect("read", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect_u32("4096 KB", pif.dpmi_kilobytes, 4096);
    host_expect_u32("extended memory has its own", pif.xms_kilobytes, 1024);

    pif_word(PIF_NEW_WINDOW + 0x1A8U, 0);
    host_expect("read", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect_u32("0 is as much as there is", pif.dpmi_kilobytes, PIF_NO_LIMIT);

    /* A section that ends before the word says nothing of it, though the file goes on. */
    pif_word(PIF_NEW_WINDOW + 0x1A8U, 4096);
    pif_word(0x205U + 20U, 0x1A9);
    host_expect("a shorter section", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect("which is still read", pif.has_window);
    host_expect_u32("no limit", pif.dpmi_kilobytes, PIF_NO_LIMIT);
    pif_word(0x205U + 20U, 0x1AA);
    host_expect("one that just holds it", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect_u32("the limit", pif.dpmi_kilobytes, 4096);

    pif_old();
    host_expect("a file of Windows 3.x's", pif_read(pif_bytes, PIF_OLD_SIZE, &pif));
    host_expect_u32("has none", pif.dpmi_kilobytes, PIF_NO_LIMIT);
}

static void test_pif_new(void)
{
    pif_new();
    pif_title("D2 Params");
    pif_text(0xA5, "BASIC");
    pif_text(PIF_NEW_386 + 0x28U, "/X:3 P386");
    pif_text(PIF_NEW_WINDOW + 0x08U, "ATTRIB.EXE");
    pif_text(PIF_NEW_WINDOW + 0x58U, "PIFMGR.DLL");
    pif_word(PIF_NEW_WINDOW + 0xA8U, 12);
    pif_word(PIF_NEW_WINDOW + 0xDEU, 0x040C);
    pif_word(PIF_NEW_WINDOW + 0xE2U, 4);
    pif_word(PIF_NEW_WINDOW + 0xE4U, 6);
    pif_word(PIF_NEW_WINDOW + 0xE6U, 6);
    pif_word(PIF_NEW_WINDOW + 0xE8U, 11);
    pif_text(PIF_NEW_WINDOW + 0xEAU, "Terminal");
    pif_text(PIF_NEW_WINDOW + 0x10AU, "Courier New");
    pif_word(PIF_NEW_WINDOW + 0x14AU, 22);
    pif_word(PIF_NEW_WINDOW + 0x14CU, 0xFFFC);
    pif_word(PIF_NEW_WINDOW + 0x14EU, 514);
    pif_word(PIF_NEW_WINDOW + 0x150U, 281);

    host_expect("Windows 95's shape", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect_string("the 386 section's parameters count", pif.params, "/X:3 P386");
    host_expect("its own section", pif.has_window);
    host_expect("warns", pif.warns);
    host_expect("toolbar", pif.toolbar);
    host_expect_string("other file", pif.other_file, "ATTRIB.EXE");
    host_expect_string("icon file", pif.icon_file, "PIFMGR.DLL");
    host_expect_u32("icon index", pif.icon_index, 12);
    host_expect_u32("font flags", pif.font_flags,
                    PIF_FONT_IS_RASTER | PIF_FONT_TRUETYPE | PIF_FONT_RASTER);
    host_expect_u32("wanted width", pif.font_wanted_width, 4);
    host_expect_u32("wanted height", pif.font_wanted_height, 6);
    host_expect_u32("drawn width", pif.font_width, 6);
    host_expect_u32("drawn height", pif.font_height, 11);
    host_expect_string("raster face", pif.raster_face, "Terminal");
    host_expect_string("TrueType face", pif.truetype_face, "Courier New");
    host_expect("left", pif.window[0] == 22);
    host_expect("a top above the screen", pif.window[1] == -4);
    host_expect("right", pif.window[2] == 514);
    host_expect("bottom", pif.window[3] == 281);

    pif_word(PIF_NEW_WINDOW + 0xAAU, 0x0012);
    pif_word(PIF_NEW_WINDOW + 0x12CU, 0x0001);
    pif_text(PIF_NEW_386 + 0x28U, "");
    host_expect("read again", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect("no warning", !pif.warns);
    host_expect("no toolbar", !pif.toolbar);
    host_expect_string("the 386 section's empty parameters count too", pif.params, "");

    pif_word(PIF_NEW_WINDOW + 0xAAU, 0xFFEF);
    pif_word(PIF_NEW_WINDOW + 0x12CU, 0xFFFD);
    host_expect("read again", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect("the warning is one bit", pif.warns);
    host_expect("and the toolbar another", !pif.toolbar);
}

static void test_pif_old(void)
{
    pif_old();
    pif_title("MS-DOS Prompt");
    pif_text(0x24, "COMMAND.COM");
    pif_bytes[0x63] = 0x10;
    pif_text(0xA5, "first");
    pif_text(PIF_OLD_386 + 0x28U, "/e:2048");

    host_expect("Windows 3.x's shape", pif_read(pif_bytes, PIF_OLD_SIZE, &pif));
    host_expect_string("title", pif.title, "MS-DOS Prompt");
    host_expect_string("program", pif.program, "COMMAND.COM");
    host_expect("close on exit", pif.close_on_exit);
    host_expect_string("the 386 section is found past the 286 one", pif.params, "/e:2048");
    host_expect("no section of Windows 95's", !pif.has_window && pif.warns && pif.toolbar);
}

static void test_pif_chains(void)
{
    pif_new();
    pif_text(0xA5, "first");
    pif_text(PIF_NEW_386 + 0x28U, "second");
    pif_word(PIF_NEW_WINDOW + 0xAAU, 0x0012);

    /* The file cut inside Windows 95's section: its header says more than there is. */
    host_expect("cut short", pif_read(pif_bytes, PIF_NEW_SIZE - 1U, &pif));
    host_expect_string("the section before counts", pif.params, "second");
    host_expect("the cut one does not", !pif.has_window && pif.warns);

    /* Cut inside the 386 section's data, and inside its header. */
    host_expect("cut in the data", pif_read(pif_bytes, PIF_NEW_386 + 0x67U, &pif));
    host_expect_string("the first parameters stand", pif.params, "first");
    host_expect("cut in the header", pif_read(pif_bytes, 0x187U + 21U, &pif));
    host_expect_string("and stand", pif.params, "first");

    /* A header that names itself as the next: the chain is left, nothing found past it. */
    pif_word(0x187U + 16U, 0x187);
    host_expect("a chain that goes round", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect_string("the section it reached counts", pif.params, "second");
    host_expect("the one past it is not reached", !pif.has_window);

    /* A next that points past the file. */
    pif_word(0x187U + 16U, 0x7FF0);
    host_expect("a next outside the file", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect("ends the chain", !pif.has_window);

    /* A section smaller than its fields, and one whose data is at no place. */
    pif_new();
    pif_word(PIF_NEW_WINDOW + 0xAAU, 0x0012);
    pif_word(0x205U + 20U, 0x151);
    host_expect("a small section", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect("is not read", !pif.has_window && pif.warns);
    pif_word(0x205U + 20U, 0x152);
    host_expect("its fields' size", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect("is enough", pif.has_window && !pif.warns);
    pif_word(0x205U + 18U, 0);
    host_expect("data at 0", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect("is none", !pif.has_window);

    /* A name that only starts the same is another section, and so is a longer one. */
    pif_new();
    pif_text(PIF_NEW_386 + 0x28U, "second");
    pif_text(0xA5, "first");
    pif_text(0x187, "WINDOWS 386 3.1");
    host_expect("another name", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect_string("is not the 386 section", pif.params, "first");
    host_expect("and the chain goes on past it", pif.has_window);
    pif_text(0x187, "WINDOWS 386 3.0");
    pif_bytes[0x187U + 15U] = '!';
    host_expect("a name with no end", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect_string("is not the 386 section either", pif.params, "first");

    /*
     * A header the file ends in is no header, even where the data it names
     * lies whole in the file: here in the first fields, before the header.
     */
    pif_new();
    pif_text(0xA5, "first");
    pif_word(0x187U + 18U, 0x100);
    pif_text(0x100U + 0x28U, "inside");
    host_expect("data before its header", pif_read(pif_bytes, PIF_NEW_SIZE, &pif));
    host_expect_string("is read where it is", pif.params, "inside");
    host_expect("a header cut by a byte", pif_read(pif_bytes, 0x187U + 21U, &pif));
    host_expect_string("is none", pif.params, "first");
}

/*
 * FFFFh as the next header's place ends the chain whatever the file holds
 * there: here a file long enough to hold a header at FFFFh, Windows 95's
 * section's by its name.
 */
static void test_pif_last(void)
{
    static uint8_t long_file[0x10000U + 0x200U];

    pif_new();
    pif_word(0x187U + 16U, 0xFFFF);
    memcpy(long_file, pif_bytes, PIF_NEW_SIZE);
    memcpy(&long_file[0xFFFF], &pif_bytes[0x205], 22);
    long_file[0xFFFFU + 18U] = (uint8_t) (PIF_NEW_WINDOW & 0xFFU);
    long_file[0xFFFFU + 19U] = (uint8_t) (PIF_NEW_WINDOW >> 8);

    host_expect("a long file", pif_read(long_file, sizeof(long_file), &pif));
    host_expect("the chain ends at FFFFh", !pif.has_window);
}

void test_vmhost_pif(void)
{
    test_pif_first();
    test_pif_extended_memory();
    test_pif_dpmi_memory();
    test_pif_new();
    test_pif_old();
    test_pif_chains();
    test_pif_last();
}
