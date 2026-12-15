/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "appsinf.h"

/*
 * A file of the test's own in APPS.INF's shape. EDIT.COM's, COMMAND.COM's
 * and MEM.EXE's lines and sections are the ones Windows 95's file has for
 * them (D2, W6); the others are made up, one for each thing a line or a
 * section can say.
 */
static const char appsinf_text[] =
    "; A comment, and a blank line after it.\r\n"
    "\r\n"
    "[PIF95]\r\n"
    "EDIT.COM=%EDIT.COM%,pifmgr.dll,12,1,EDIT.COM,ATTRIB.EXE,1\r\n"
    "COMMAND.COM=%COMMAND.COM%,pifmgr.dll,0,1,COMMAND.COM\r\n"
    "MEM.EXE=%MEM.EXE%,,0,,MEM.EXE,ATTRIB.EXE,1\r\n"
    "SETUP.EXE=%SETUP.EXE.1%,moricons.dll,1,,SETUP.EXE.1,FIRST.DAT,1\r\n"
    "SETUP.EXE=%SETUP.EXE.2%,moricons.dll,56,,SETUP.EXE.2,SECOND.DAT ,1\r\n"
    "SETUP.EXE=%SETUP.EXE%,pifmgr.dll,0,1,SETUP.EXE,,1\r\n"
    "TOOL.EXE=%TOOL.EXE%,moricons.dll,45,,TOOL.EXE\r\n"
    "PLAIN.EXE=\"A Plain Title\",,3\r\n"
    "LOST.EXE=%NO.SUCH.STRING%,,0,,NO.SUCH.SECTION\r\n"
    "\r\n"
    "[EDIT.COM]\r\n"
    "LowMem=330\r\n"
    "EMSMem=None\r\n"
    "XMSMem=None\r\n"
    "\r\n"
    "[COMMAND.COM]\r\n"
    "\r\n"
    "[MEM.EXE]\r\n"
    "Params=\"/c /p\"\r\n"
    "\r\n"
    "[setup.exe.1]\r\n"
    "lowmem = 512\r\n"
    "Enable=uus,lie\r\n"
    "Disable=win,hma\r\n"
    "\r\n"
    "[SETUP.EXE.2]\r\n"
    "XMSMem=-1\r\n"
    "DPMIMem=4096\r\n"
    "EMSMem=plenty\r\n"
    "Params=\"/J , set hot-key none\"\r\n"
    "\r\n"
    "[SETUP.EXE]\r\n"
    "\r\n"
    "[TOOL.EXE]\r\n"
    "Params=\"?\"\r\n"
    "BatchFile=\"cls\"\r\n"
    "; Not a key.\r\n"
    "Enable=CWE\r\n"
    "Disable=win,hma, ata ,ces,psc,aps,asp,aen\r\n"
    "Enable=mse\r\n"
    "\r\n"
    "[Strings]\r\n"
    "EDIT.COM=\"MS-DOS Editor\"\r\n"
    "COMMAND.COM=\"MS-DOS Prompt\"\r\n"
    "MEM.EXE=\"MS-DOS Memory Information\"\r\n"
    "SETUP.EXE.1=\"First Setup\"\r\n"
    "SETUP.EXE.2=\"Second Setup\"\r\n"
    "SETUP.EXE=\"\"\r\n"
    "ONLY.EXE=\"Only A String\"\r\n"
    "TOOL.EXE=\"A Title Much Longer Than A PIF Can Hold\"";

/*
 * Lines Windows 95's file has none of: what the reader makes of blanks that
 * are tabs, of a header with no end, of a line with no equals sign, of
 * values that are not what their keys want, and of more than it can hold.
 */
static const char appsinf_odd_text[] =
    "[PIF95]\r\n"
    "[BROKEN\r\n"
    "NAKED.EXE\r\n"
    ";HIDDEN.EXE=%TABS.EXE%,,0,1\r\n"
    "TABS.EXE\t=\t%TABS.EXE%\t,\ticons.dll\t,\t7\t,\t1\t,\tTABS.EXE\r\n"
    "ZERO.EXE=%done,,-1,0,ZERO.EXE,,0\r\n"
    "FULL.EXE=\"Full\",,0,,FULL.EXE,LONGNAME.OVL\r\n"
    "\r\n"
    "[TABS.EXE]\r\n"
    "Params=\"a]b\"\r\n"
    "LowMem=640\r\n"
    "\r\n"
    "[ZERO.EXE]\r\n"
    "LowMem=\r\n"
    "EMSMem=-\r\n"
    "XMSMem=99999999999\r\n"
    "DPMIMem=999999999\r\n"
    "Params=\"\r\n"
    "Enable=cwe,,dos,\r\n"
    "Disable=longword,win\r\n"
    "\r\n"
    "[FULL.EXE]\r\n"
    "Params=\"0123456789012345678901234567890123456789012345678901234567890123456789\"\r\n"
    "Enable=a01,a02,a03,a04,a05,a06,a07,a08,a09,a10,a11,a12,a13,a14,a15,a16,a17\r\n"
    "Disable=win\r\n"
    "\r\n"
    "[Strings]\r\n"
    "TABS.EXE\t=\t\"Tabs\"\t\r\n";

/* The files beside the program, and what the reader asked about. */
typedef struct
{
    const char *present[3];
    uint32_t asked;
    char last[APPS_INF_FILE_SIZE];
} AppsInfBeside;

static bool appsinf_beside(void *context, const char *file)
{
    AppsInfBeside *beside = context;

    beside->asked++;
    strncpy(beside->last, file, sizeof(beside->last) - 1);
    beside->last[sizeof(beside->last) - 1] = '\0';
    for (uint32_t at = 0; at < 3; at++) {
        if (beside->present[at] != NULL && strcmp(beside->present[at], file) == 0) {
            return true;
        }
    }

    return false;
}

static AppsInfEntry entry;

static bool appsinf_find_in(const char *text, uint32_t size, const char *name,
                            AppsInfBeside *beside)
{
    beside->asked = 0;
    beside->last[0] = '\0';
    /* What a search that finds nothing must leave alone, and one that finds must replace. */
    memset(&entry, 0x5A, sizeof(entry));

    return apps_inf_find(text, size, name, appsinf_beside, beside, &entry);
}

static bool appsinf_find(const char *name, AppsInfBeside *beside)
{
    return appsinf_find_in(appsinf_text, sizeof(appsinf_text) - 1, name, beside);
}

static bool appsinf_find_odd(const char *name, AppsInfBeside *beside)
{
    return appsinf_find_in(appsinf_odd_text, sizeof(appsinf_odd_text) - 1, name, beside);
}

/* EDIT.COM's line counts only with ATTRIB.EXE beside it (D2: A1 against A2). */
static void test_other_file(void)
{
    AppsInfBeside with = {{"ATTRIB.EXE", NULL, NULL}, 0, ""};
    AppsInfBeside without = {{NULL, NULL, NULL}, 0, ""};

    host_expect("EDIT.COM beside ATTRIB.EXE is known", appsinf_find("EDIT.COM", &with));
    host_expect_string("its title, from [Strings]", entry.title, "MS-DOS Editor");
    host_expect_string("its icon's file", entry.icon_file, "pifmgr.dll");
    host_expect_u32("its icon", entry.icon_index, 12);
    host_expect("it runs where it was started", entry.starts_in_place);
    host_expect("no PIF is written for it", entry.no_pif);
    host_expect_u32("the other file asked about once", with.asked, 1);
    host_expect_string("by its name", with.last, "ATTRIB.EXE");
    host_expect("a name in small letters is the same program", appsinf_find("edit.com", &with));
    host_expect_string("with the same title", entry.title, "MS-DOS Editor");

    host_expect("EDIT.COM alone is not known", !appsinf_find("EDIT.COM", &without));
    host_expect_u32("after its other file was asked about", without.asked, 1);
    host_expect("and nothing is written for it", (unsigned char) entry.title[0] == 0x5A);
}

/* EDIT.COM's section: 330 KB, no EMS, no XMS, nothing else. */
static void test_memory(void)
{
    AppsInfBeside with = {{"ATTRIB.EXE", "SECOND.DAT", NULL}, 0, ""};

    host_expect("EDIT.COM", appsinf_find("EDIT.COM", &with));
    host_expect("LowMem given", entry.low_memory.given);
    host_expect_u32("330 KB", (uint32_t) entry.low_memory.kilobytes, 330);
    host_expect("EMSMem given", entry.ems_memory.given);
    host_expect_u32("None is 0", (uint32_t) entry.ems_memory.kilobytes, 0);
    host_expect("XMSMem given", entry.xms_memory.given);
    host_expect_u32("None is 0 there too", (uint32_t) entry.xms_memory.kilobytes, 0);
    host_expect("DPMIMem not given", !entry.dpmi_memory.given);
    host_expect("no parameters", !entry.has_params && entry.params[0] == '\0');
    host_expect("no batch file", entry.batch_file[0] == '\0');
    host_expect_u32("no Enable", entry.enabled_count, 0);
    host_expect_u32("no Disable", entry.disabled_count, 0);
    host_expect("so no close on exit", !apps_inf_enables(&entry, "cwe"));

    host_expect("SETUP.EXE beside SECOND.DAT", appsinf_find("SETUP.EXE", &with));
    host_expect("XMSMem given", entry.xms_memory.given);
    host_expect("-1 is all there is", entry.xms_memory.kilobytes == APPS_INF_MEMORY_ALL);
    host_expect("DPMIMem given", entry.dpmi_memory.given);
    host_expect_u32("4096 KB", (uint32_t) entry.dpmi_memory.kilobytes, 4096);
    host_expect("a value that is no number is not given", !entry.ems_memory.given);
    host_expect("LowMem not given", !entry.low_memory.given);
}

/* COMMAND.COM's line has five fields and an empty section; MEM.EXE's gives parameters. */
static void test_lines(void)
{
    AppsInfBeside with = {{"ATTRIB.EXE", NULL, NULL}, 0, ""};

    host_expect("COMMAND.COM", appsinf_find("COMMAND.COM", &with));
    host_expect_string("its title", entry.title, "MS-DOS Prompt");
    host_expect("it runs where it was started", entry.starts_in_place);
    host_expect("a PIF may be written for it", !entry.no_pif);
    host_expect_u32("no other file to ask about", with.asked, 0);
    host_expect("nothing from its empty section",
                !entry.has_params && !entry.low_memory.given && entry.enabled_count == 0);

    host_expect("MEM.EXE", appsinf_find("MEM.EXE", &with));
    host_expect_string("its title", entry.title, "MS-DOS Memory Information");
    host_expect_string("no icon file", entry.icon_file, "");
    host_expect_u32("icon 0", entry.icon_index, 0);
    host_expect("it runs in its own directory", !entry.starts_in_place);
    host_expect("parameters", entry.has_params);
    host_expect_string("without their quotes", entry.params, "/c /p");

    host_expect("PLAIN.EXE", appsinf_find("PLAIN.EXE", &with));
    host_expect_string("a title written in the line", entry.title, "A Plain Title");
    host_expect_u32("its icon", entry.icon_index, 3);
    host_expect("the fields it lacks are empty",
                !entry.starts_in_place && !entry.no_pif && !entry.has_params);

    host_expect("LOST.EXE", appsinf_find("LOST.EXE", &with));
    host_expect_string("a string that is not there gives no title", entry.title, "");
    host_expect("a section that is not there gives nothing", !entry.has_params);

    host_expect("a name with no line", !appsinf_find("NOTHERE.EXE", &with));
    host_expect("a name only [Strings] has", !appsinf_find("ONLY.EXE", &with));
    host_expect("a section's key is no program", !appsinf_find("LowMem", &with));
}

/* A name several programs share: the first line whose other file is there. */
static void test_shared_name(void)
{
    AppsInfBeside first = {{"FIRST.DAT", NULL, NULL}, 0, ""};
    AppsInfBeside second = {{"SECOND.DAT", NULL, NULL}, 0, ""};
    AppsInfBeside both = {{"SECOND.DAT", "FIRST.DAT", NULL}, 0, ""};
    AppsInfBeside neither = {{"THIRD.DAT", NULL, NULL}, 0, ""};

    host_expect("SETUP.EXE beside FIRST.DAT", appsinf_find("SETUP.EXE", &first));
    host_expect_string("is the first", entry.title, "First Setup");
    host_expect_u32("found at the first question", first.asked, 1);
    host_expect("a section's name and keys in any case", entry.low_memory.given);
    host_expect_u32("and blanks around a value", (uint32_t) entry.low_memory.kilobytes, 512);
    host_expect("uus enabled", apps_inf_enables(&entry, "uus"));
    host_expect("lie enabled", apps_inf_enables(&entry, "lie"));
    host_expect("win disabled", apps_inf_disables(&entry, "win"));
    host_expect("hma disabled", apps_inf_disables(&entry, "hma"));
    host_expect("win not enabled", !apps_inf_enables(&entry, "win"));
    host_expect("uus not disabled", !apps_inf_disables(&entry, "uus"));

    host_expect("beside SECOND.DAT", appsinf_find("SETUP.EXE", &second));
    host_expect_string("is the second", entry.title, "Second Setup");
    host_expect_u32("at the second question", second.asked, 2);
    host_expect_string("a blank after the other file's name is not part of it", second.last,
                       "SECOND.DAT");
    host_expect_u32("its icon", entry.icon_index, 56);
    host_expect_string("a comma between quotes stays", entry.params, "/J , set hot-key none");

    host_expect("beside both", appsinf_find("SETUP.EXE", &both));
    host_expect_string("is the first again", entry.title, "First Setup");

    host_expect("beside neither", appsinf_find("SETUP.EXE", &neither));
    host_expect_u32("after two questions", neither.asked, 2);
    host_expect_string("is the line with no other file, whose title is empty", entry.title, "");
    host_expect("which runs where it was started", entry.starts_in_place);
    host_expect_string("with the system's icon", entry.icon_file, "pifmgr.dll");
}

/* What a section can say besides memory, and what is cut. */
static void test_section(void)
{
    AppsInfBeside none = {{NULL, NULL, NULL}, 0, ""};

    host_expect("TOOL.EXE", appsinf_find("TOOL.EXE", &none));
    host_expect_string("a title cut to a PIF's 30", entry.title, "A Title Much Longer Than A PIF");
    host_expect("Params", entry.has_params);
    host_expect_string("asking for them", entry.params, APPS_INF_PARAMS_ASK);
    host_expect_string("a batch file", entry.batch_file, "cls");
    host_expect("close on exit, in any case", apps_inf_enables(&entry, "cwe"));
    host_expect("a second Enable line adds to the first", apps_inf_enables(&entry, "mse"));
    host_expect_u32("two words enabled", entry.enabled_count, 2);
    host_expect_u32("eight disabled", entry.disabled_count, 8);
    host_expect("the first", apps_inf_disables(&entry, "win"));
    host_expect("one with blanks around it", apps_inf_disables(&entry, "ata"));
    host_expect("the last", apps_inf_disables(&entry, "aen"));
    host_expect("a comment's words are not keys", !apps_inf_enables(&entry, "not"));
}

/* Lines that end in LF alone, a file with no section for programs, and an empty one. */
static void test_shapes(void)
{
    static char unix_text[sizeof(appsinf_text)];
    AppsInfBeside with = {{"ATTRIB.EXE", NULL, NULL}, 0, ""};
    uint32_t length = 0;

    for (uint32_t at = 0; at < sizeof(appsinf_text) - 1; at++) {
        if (appsinf_text[at] != '\r') {
            unix_text[length++] = appsinf_text[at];
        }
    }
    memset(&entry, 0x5A, sizeof(entry));
    host_expect("lines ending in LF alone",
                apps_inf_find(unix_text, length, "MEM.EXE", appsinf_beside, &with, &entry));
    host_expect_string("read the same", entry.params, "/c /p");
    host_expect_string("the title too", entry.title, "MS-DOS Memory Information");
    host_expect("the last line, which has no end",
                apps_inf_find(unix_text, length, "TOOL.EXE", appsinf_beside, &with, &entry));
    host_expect_string("is read", entry.title, "A Title Much Longer Than A PIF");

    const char *strings = strstr(appsinf_text, "[Strings]");

    host_expect("a file with no [PIF95]",
                !apps_inf_find(strings, (uint32_t) strlen(strings), "EDIT.COM", appsinf_beside,
                               &with, &entry));
    host_expect("an empty file", !apps_inf_find("", 0, "EDIT.COM", appsinf_beside, &with, &entry));

    /* Nothing past the size given is read: EDIT.COM's line cut inside its second field. */
    const char *cut = strstr(appsinf_text, "mgr.dll,12");

    host_expect("a file cut inside a line",
                apps_inf_find(appsinf_text, (uint32_t) (cut - appsinf_text), "EDIT.COM",
                              appsinf_beside, &with, &entry));
    host_expect_string("has what the line had so far", entry.icon_file, "pif");
    host_expect_string("no title, its strings gone", entry.title, "");
    host_expect("and no other file to count by", !entry.no_pif && !entry.low_memory.given);
}

/* Blanks that are tabs, and lines that are neither a header nor a key. */
static void test_odd_lines(void)
{
    AppsInfBeside none = {{NULL, NULL, NULL}, 0, ""};

    host_expect("a line after a header with no end", appsinf_find_odd("TABS.EXE", &none));
    host_expect_string("tabs around a key and a value are blanks", entry.title, "Tabs");
    host_expect_string("around a field too", entry.icon_file, "icons.dll");
    host_expect_u32("its icon", entry.icon_index, 7);
    host_expect("it runs where it was started", entry.starts_in_place);
    host_expect_string("a bracket inside a value heads no section", entry.params, "a]b");
    host_expect("so the key after it is read", entry.low_memory.given);
    host_expect_u32("640 KB", (uint32_t) entry.low_memory.kilobytes, 640);

    host_expect("a line with no equals sign is no program", !appsinf_find_odd("NAKED.EXE", &none));
    host_expect("nor is the header with no end", !appsinf_find_odd("[BROKEN", &none));
    host_expect("a comment gives no key, asked for as it may be",
                !appsinf_find_odd(";HIDDEN.EXE", &none));
}

/* Values that are not what their fields and keys want. */
static void test_odd_values(void)
{
    AppsInfBeside none = {{NULL, NULL, NULL}, 0, ""};

    host_expect("ZERO.EXE", appsinf_find_odd("ZERO.EXE", &none));
    host_expect_string("a title with one percent sign is itself", entry.title, "%done");
    host_expect_u32("an icon below 0 is the first", entry.icon_index, 0);
    host_expect("a fourth field of 0 is as an empty one", !entry.starts_in_place);
    host_expect("a seventh too", !entry.no_pif);
    host_expect("a memory key with no value is not given", !entry.low_memory.given);
    host_expect("nor one with a sign alone", !entry.ems_memory.given);
    host_expect("nor one with more digits than a number has", !entry.xms_memory.given);
    host_expect("nine digits are a number", entry.dpmi_memory.given);
    host_expect_u32("the largest", (uint32_t) entry.dpmi_memory.kilobytes, 999999999);
    host_expect("Params with a lone quote", entry.has_params);
    host_expect_string("which is no pair to take off", entry.params, "\"");
    host_expect_u32("empty words are not counted", entry.enabled_count, 2);
    host_expect("the word after one", apps_inf_enables(&entry, "dos"));
    host_expect_u32("two words disabled", entry.disabled_count, 2);
    host_expect_string("a long word is cut to three letters", entry.disabled[0], "lon");
    host_expect_string("and the next is whole", entry.disabled[1], "win");
}

/* More than an entry holds. */
static void test_limits(void)
{
    AppsInfBeside with = {{"LONGNAME.OVL", NULL, NULL}, 0, ""};
    AppsInfBeside without = {{"LONGNAME.OV", NULL, NULL}, 0, ""};

    host_expect("FULL.EXE beside its other file", appsinf_find_odd("FULL.EXE", &with));
    host_expect_string("a name of eight and three is asked about whole", with.last, "LONGNAME.OVL");
    host_expect_string("parameters cut to a PIF's 63", entry.params,
                       "012345678901234567890123456789012345678901234567890123456789012");
    host_expect_u32("sixteen words kept", entry.enabled_count, APPS_INF_WORDS);
    host_expect("the sixteenth", apps_inf_enables(&entry, "a16"));
    host_expect("the seventeenth is dropped", !apps_inf_enables(&entry, "a17"));
    host_expect_u32("and the line after it is whole", entry.disabled_count, 1);
    host_expect("with its word", apps_inf_disables(&entry, "win"));

    host_expect("not beside a file of nearly the name", !appsinf_find_odd("FULL.EXE", &without));
}

void test_vmhost_appsinf(void)
{
    test_other_file();
    test_memory();
    test_lines();
    test_shared_name();
    test_section();
    test_shapes();
    test_odd_lines();
    test_odd_values();
    test_limits();
}
