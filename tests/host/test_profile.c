/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The profile engine held to Windows 95's answers: Q71INI's raw and write
 * phases (its trace's lines, "71:"), Q53GAME's profile phase and Q18RES's
 * profile strings. A flush drops the cache, so a text read again after one
 * starts with nothing written: profile_text_init again.
 */

#include "host_test.h"

#include <string.h>

#include "profile.h"

#define TEXT_CAPACITY 0x20000U

static uint8_t text_bytes[TEXT_CAPACITY];
static ProfileText text;

/* A text given as a literal, NULs and all. */
#define LOAD(literal) load((literal), sizeof(literal) - 1)
#define EXPECT_TEXT(what, literal) expect_text((what), (literal), sizeof(literal) - 1)

static void load(const char *bytes, uint32_t length)
{
    memcpy(text_bytes, bytes, length);
    profile_text_init(&text, text_bytes, TEXT_CAPACITY, length);
}

/* The text read again after a flush: the same bytes, nothing written since. */
static void reload(void)
{
    profile_text_init(&text, text_bytes, TEXT_CAPACITY, text.length);
}

/* GetPrivateProfileStringA's value: NULL when it gives the default. */
static void expect_get(const char *what, const char *section, const char *key, const char *expected,
                       uint32_t expected_length)
{
    ProfileSpan value;
    bool found = profile_text_value(&text, section, key, &value);

    if (expected == NULL) {
        host_expect(what, !found);
        return;
    }
    host_expect(what, found);
    if (!found) {
        return;
    }
    value = profile_unquote(&text, value);
    host_expect_u32(what, value.length, expected_length);
    host_expect(what, value.length == expected_length &&
                          memcmp(text.bytes + value.start, expected, expected_length) == 0);
}

static void expect_text(const char *what, const char *expected, uint32_t length)
{
    host_expect_u32(what, text.length, length);
    host_expect(what, text.length == length && memcmp(text.bytes, expected, length) == 0);
}

static void expect_keys(const char *what, const char *section, uint32_t size, uint32_t answer,
                        const char *bytes, uint32_t bytes_length)
{
    uint8_t out[4096];
    uint32_t extent;

    memset(out, 'x', sizeof(out));
    host_expect_u32(what, profile_text_keys(&text, section, out, size, &extent), answer);
    host_expect_u32(what, extent, bytes_length);
    host_expect(what, memcmp(out, bytes, bytes_length) == 0);
    host_expect(what, out[bytes_length] == 'x');
}

static void expect_section(const char *what, const char *section, uint32_t size, uint32_t answer,
                           const char *bytes, uint32_t bytes_length)
{
    uint8_t out[4096];
    uint32_t extent;

    memset(out, 'x', sizeof(out));
    host_expect_u32(what, profile_text_section(&text, section, out, size, &extent), answer);
    host_expect_u32(what, extent, bytes_length);
    host_expect(what, memcmp(out, bytes, bytes_length) == 0);
    host_expect(what, out[bytes_length] == 'x');
}

static void expect_sections(const char *what, uint32_t size, uint32_t answer, const char *bytes,
                            uint32_t bytes_length)
{
    uint8_t out[4096];
    uint32_t extent;

    memset(out, 'x', sizeof(out));
    host_expect_u32(what, profile_text_sections(&text, out, size, &extent), answer);
    host_expect_u32(what, extent, bytes_length);
    host_expect(what, memcmp(out, bytes, bytes_length) == 0);
    host_expect(what, out[bytes_length] == 'x');
}

/* Q71INI's R1: everything a file may hold besides keys (71:2-87). */
static void test_r1(void)
{
    static const char r1[] = "pre=0\r\n"
                             "; comment=1\r\n"
                             "[s1]\r\n"
                             "a=1\r\n"
                             "  b  =  2  \r\n"
                             "\tc\t=\t3\t\r\n"
                             "d=4 ; note\r\n"
                             "\r\n"
                             "    \r\n"
                             "noequal\r\n"
                             "=v\r\n"
                             "dup=first\r\n"
                             "dup=second\r\n"
                             "k=a=b\r\n"
                             "my key=5\r\n"
                             "q1=\"x\"\r\n"
                             "q2='x'\r\n"
                             "q3=\"x\" y\r\n"
                             "q4=\" x \"\r\n"
                             "q5=\"x\r\n"
                             "e=\r\n"
                             ";f=6\r\n"
                             "g = 7 ;c\r\n"
                             "  ;h=8\r\n"
                             "i=a;b\r\n"
                             "[s2]\r\n"
                             "x=1\r\n"
                             "[ spaced ]\r\n"
                             "y=2\r\n"
                             "[s1]\r\n"
                             "h=9\r\n"
                             "dup=third\r\n"
                             "[s3] junk\r\n"
                             "z=3\r\n"
                             "[open\r\n"
                             "w=4\r\n"
                             "  [s4]  \r\n"
                             "v=5\r\n"
                             "[S1]\r\n"
                             "j=10\r\n"
                             "[]\r\n"
                             "t=11\r\n"
                             "[s6]x=12\r\n"
                             "u=13\r\n";

    load(r1, sizeof(r1) - 1);
    expect_get("nothing before a section", "", "pre", NULL, 0);
    expect_get("a comment before a section", "", "; comment", NULL, 0);
    expect_get("[] is the section \"\"", "", "t", "11", 2);
    expect_get("a", "s1", "a", "1", 1);
    expect_get("blanks around a key and its value", "s1", "b", "2", 1);
    expect_get("the caller's key loses its blanks", "s1", "  b", "2", 1);
    expect_get("and its trailing ones", "s1", "b  ", "2", 1);
    expect_get("a key in capitals", "s1", "B", "2", 1);
    expect_get("tabs are blanks", "s1", "c", "3", 1);
    expect_get("so are the caller's", "s1", "\tc\t", "3", 1);
    expect_get("a value keeps its comment", "s1", "d", "4 ; note", 8);
    expect_get("a line without '=' is no key", "s1", "noequal", NULL, 0);
    expect_get("the key \"\"", "s1", "", "v", 1);
    expect_get("the first of two keys", "s1", "dup", "first", 5);
    expect_get("the first '=' splits", "s1", "k", "a=b", 3);
    expect_get("a key with a blank inside", "s1", "my key", "5", 1);
    expect_get("no part of it", "s1", "my", NULL, 0);
    expect_get("double quotes go", "s1", "q1", "x", 1);
    expect_get("single quotes go", "s1", "q2", "x", 1);
    expect_get("quotes that do not end it stay", "s1", "q3", "\"x\" y", 5);
    expect_get("blanks inside quotes stay", "s1", "q4", " x ", 3);
    expect_get("a lone quote stays", "s1", "q5", "\"x", 2);
    expect_get("an empty value", "s1", "e", "", 0);
    expect_get("a comment's key is not f", "s1", "f", NULL, 0);
    expect_get("but ;f", "s1", ";f", "6", 1);
    expect_get("blanks before '='", "s1", "g", "7 ;c", 4);
    expect_get("a blank-led comment", "s1", "h", NULL, 0);
    expect_get("';' inside a value", "s1", "i", "a;b", 3);
    expect_get("only the first [s1] counts", "s1", "j", NULL, 0);
    expect_get("a section in capitals", "S1", "a", "1", 1);
    expect_get("the caller's section loses its blanks", " s1 ", "a", "1", 1);
    expect_get("s2", "s2", "x", "1", 1);
    expect_get("[ spaced ] is not spaced", "spaced", "y", NULL, 0);
    expect_get("nor  spaced ", " spaced ", "y", NULL, 0);
    expect_get("junk after ]", "s3", "z", "3", 1);
    expect_get("nor s3] junk", "s3] junk", "z", NULL, 0);
    expect_get("[open names nothing", "open", "w", NULL, 0);
    expect_get("nor [open", "[open", "w", NULL, 0);
    expect_get("a blank-led header", "s4", "v", "5", 1);
    expect_get("nor  [s4] ", "  [s4]  ", "v", NULL, 0);
    expect_get("[s6]x=12 holds no key x", "s6", "x", NULL, 0);
    expect_get("but s6 has u", "s6", "u", "13", 2);
    expect_get("nor s6]x=12", "s6]x=12", "u", NULL, 0);
    expect_get("a section not there", "none", "a", NULL, 0);

    expect_keys("s1's keys (71:63-64)", "s1", 65000, 47,
                "a\0b\0c\0d\0\0dup\0dup\0k\0my key\0q1\0q2\0q3\0q4\0q5\0e\0g\0i\0\0", 48);
    expect_keys("s2's", "s2", 65000, 2, "x\0\0", 3);
    expect_keys("the section \"\"'s", "", 65000, 2, "t\0\0", 3);
    expect_keys("s3's", "s3", 65000, 2, "z\0\0", 3);
    expect_keys("s4's", "s4", 65000, 2, "v\0\0", 3);
    expect_keys("s6's", "s6", 65000, 2, "u\0\0", 3);
    host_expect("spaced is not there", !profile_text_has_section(&text, "spaced"));
    host_expect("nor open", !profile_text_has_section(&text, "open"));
    expect_sections("a header with no ']' lists none (71:78)", 65000, 0, "", 0);
}

/* Q71INI R2-RA: odd bytes, and one kind of line end alone (71:88-175). */
static void test_ends(void)
{
    LOAD("[s]\r\na=1\r\nb=x\x1Ay\r\nc=3\r\n");
    expect_get("^Z inside a value stays (71:91)", "s", "b", "x\x1Ay", 3);
    LOAD("[s]\r\na=1\r\nb=x\0y\r\nc=3\r\n");
    expect_get("a NUL ends a value (71:100)", "s", "b", "x", 1);
    expect_get("but not its line", "s", "c", "3", 1);

    LOAD("[s]\ra=1\rb=2\r[t]\rc=3\r");
    expect_get("CR alone ends no line (71:128)", "s", "a", NULL, 0);
    expect_get("so t is not there", "t", "c", NULL, 0);
    expect_keys("s holds no keys, and lists none (71:131)", "s", 65000, 0, "\0", 1);
    expect_sections("s alone, a byte longer (71:132)", 65000, 3, "s\0\0", 3);

    LOAD("[s]\na=1\nb=2\n[t]\nc=3\n");
    expect_get("LF alone ends a line (71:138)", "s", "a", "1", 1);
    expect_get("t", "t", "c", "3", 1);
    expect_keys("s's keys", "s", 65000, 4, "a\0b\0\0", 5);
    expect_sections("s and t (71:143)", 65000, 5, "s\0t\0\0", 5);

    LOAD("[s]\r\na=1\r\nb=2\r\n[t]\r\nc=3");
    expect_get("a last line without its end (71:152)", "t", "c", "3", 1);

    LOAD("[s]\n\ra=1\n\rb=2\n\r[t]\n\rc=3\n\r");
    expect_get("a CR starts each line (71:160)", "s", "a", NULL, 0);
    expect_keys("whose keys start with it (71:163)", "s", 65000, 6, "\ra\0\rb\0\0", 7);
    expect_sections("and \\r[t] is no header (71:165)", 65000, 3, "s\0\0", 3);

    LOAD("[s]\r\na=1\r\n\x1A");
    expect_get("a last ^Z (71:171)", "s", "a", "1", 1);
    expect_sections("lists s (71:172)", 65000, 3, "s\0\0", 3);
}

/* Q71INI W1: a file changed, key by key, flushed after each (71:176-274). */
static void test_w1(void)
{
    static const char start[] = "[a]\r\nk1=v1\r\n; comment in a\r\nk2=v2\r\n\r\n[b]\r\n"
                                "k3=v3\r\n;tail comment\r\n";
    static const char change[] = "[a]\r\nk1=new1\r\n; comment in a\r\nk2=v2\r\n\r\n[b]\r\n"
                                 "k3=v3\r\n;tail comment\r\n";
    static const char add_key[] = "[a]\r\nk1=new1\r\n; comment in a\r\nk2=v2\r\nk9=v9\r\n\r\n"
                                  "[b]\r\nk3=v3\r\n;tail comment\r\n";
    static const char add_section[] = "[a]\r\nk1=new1\r\n; comment in a\r\nk2=v2\r\nk9=v9\r\n"
                                      "\r\n[b]\r\nk3=v3\r\n;tail comment\r\n\r\n[c]\r\nk5=v5\r\n";
    static const char del_key[] = "[a]\r\nk1=new1\r\n; comment in a\r\nk2=v2\r\nk9=v9\r\n\r\n"
                                  "[b]\r\n;tail comment\r\n\r\n[c]\r\nk5=v5\r\n";
    static const char del_section[] = "; comment in a\r\n[b]\r\n;tail comment\r\n\r\n[c]\r\n"
                                      "k5=v5\r\n";
    static const char odd[] = "; comment in a\r\n[b]\r\n;tail comment\r\nsp=up\r\n key=x\r\n"
                              "tab=\r\nempty=\r\nk4=v4\r\nq=\"in\"\r\n\r\n[c]\r\nk5=v5\r\n";

    load(start, sizeof(start) - 1);
    host_expect("change", profile_text_set(&text, "a", "k1", "new1"));
    expect_text("a value written in its line (71:191)", change, sizeof(change) - 1);
    reload();
    host_expect("add a key", profile_text_set(&text, "a", "k9", "v9"));
    expect_text("after the section's last line, before its blank (71:205)", add_key,
                sizeof(add_key) - 1);
    reload();
    host_expect("add a section", profile_text_set(&text, "c", "k5", "v5"));
    expect_text("a blank line, then the section (71:222-224)", add_section,
                sizeof(add_section) - 1);
    reload();
    profile_text_delete_key(&text, "b", "k3");
    expect_text("a key's line gone (71:227-238)", del_key, sizeof(del_key) - 1);
    reload();
    profile_text_delete_section(&text, "a");
    expect_text("a section gone but its comment (71:241-247)", del_section,
                sizeof(del_section) - 1);
    reload();
    host_expect("spaced value", profile_text_set(&text, "b", "sp", "  sp  "));
    expect_get("written leading blanks read back (Q53GAME spaced)", "b", "sp", "  sp", 4);
    host_expect("spaced key", profile_text_set(&text, "b", " key ", "x"));
    host_expect("tab value", profile_text_set(&text, "b", "tab", "\tv\t"));
    host_expect("empty value", profile_text_set(&text, "b", "empty", ""));
    host_expect("section in capitals", profile_text_set(&text, "B", "k4", "v4"));
    host_expect("key in capitals", profile_text_set(&text, "b", "SP", "up"));
    host_expect("quoted", profile_text_set(&text, "b", "q", "\"in\""));
    expect_text("the odd writes (71:249-268)", odd, sizeof(odd) - 1);
    reload();
    expect_get("sp", "b", "sp", "up", 2);
    expect_get("key", "b", "key", "x", 1);
    expect_get(" key ", "b", " key ", "x", 1);
    expect_get("tab", "b", "tab", "", 0);
    expect_get("q", "b", "q", "in", 2);
}

/* Q71INI W2 and W5-WA (71:275-371): line ends, new files, keys out of place. */
static void test_writes(void)
{
    LOAD("[a]\r\nk1=v1");
    host_expect("after a last line without its end", profile_text_set(&text, "a", "k2", "v2"));
    EXPECT_TEXT("which the new line lacks too (71:278-281)", "[a]\r\nk1=v1\r\nk2=v2");

    LOAD("[a]\rk1=v1\r");
    host_expect("a CR-only file", profile_text_set(&text, "a", "k2", "v2"));
    EXPECT_TEXT("at its end between two CRs (71:287-291)", "[a]\rk1=v1\r\rk2=v2\r");
    LOAD("[a]\nk1=v1\n");
    host_expect("an LF-only file", profile_text_set(&text, "a", "k2", "v2"));
    EXPECT_TEXT("the same (71:297-301)", "[a]\nk1=v1\n\rk2=v2\r");
    LOAD("[a]\nk1=v1\n[b]\nx=1\n");
    host_expect("not after the text's last line", profile_text_set(&text, "a", "k2", "v2"));
    EXPECT_TEXT("the rule for a CR LF file", "[a]\nk1=v1\r\nk2=v2\n[b]\nx=1\n");

    LOAD("");
    host_expect("a new file", profile_text_set(&text, "a", "k", "v"));
    EXPECT_TEXT("no blank line first (71:305-307)", "[a]\r\nk=v\r\n");
    reload();
    host_expect("a second section", profile_text_set(&text, "b", "k", "v"));
    EXPECT_TEXT("71:310-315", "[a]\r\nk=v\r\n\r\n[b]\r\nk=v\r\n");

    /* W1: Acrobat's ACROREAD.INI, a CR LF that [OEM]'s three keys made 152 bytes. */
    LOAD("\r\n");
    host_expect("into a text of blank lines only", profile_text_set(&text, "OEM", "k1", "v1") &&
                                                       profile_text_set(&text, "OEM", "k2", "v2"));
    EXPECT_TEXT("the section first, its blank line after it", "[OEM]\r\nk1=v1\r\nk2=v2\r\n\r\n");
    LOAD("\r\n\n\r\n");
    host_expect("more blank lines", profile_text_set(&text, "a", "k", "v"));
    EXPECT_TEXT("all kept after it", "[a]\r\nk=v\r\n\r\n\n\r\n");
    LOAD("; note\r\n");
    host_expect("a comment is not blank", profile_text_set(&text, "a", "k", "v"));
    EXPECT_TEXT("so the section goes after it", "; note\r\n\r\n[a]\r\nk=v\r\n");

    LOAD("k0=v0\r\n[a]\r\nk1=v1\r\n");
    host_expect("a key before the section", profile_text_set(&text, "a", "k2", "v2"));
    host_expect("the section \"\"", profile_text_set(&text, "", "k0", "new"));
    EXPECT_TEXT("71:325-332", "k0=v0\r\n[a]\r\nk1=v1\r\nk2=v2\r\n\r\n[]\r\nk0=new\r\n");

    LOAD("[a]\r\nk1=v1\r\n[b]\r\nx=1\r\n[a]\r\nk2=v2\r\n");
    host_expect("a key only the second [a] has", profile_text_set(&text, "a", "k2", "new"));
    host_expect("and another", profile_text_set(&text, "a", "k3", "v3"));
    EXPECT_TEXT("both in the first (71:341-349)",
                "[a]\r\nk1=v1\r\nk2=new\r\nk3=v3\r\n[b]\r\nx=1\r\n[a]\r\nk2=v2\r\n");

    LOAD("[a]\r\nk1=v1 ; note\r\n");
    host_expect("a value with a comment", profile_text_set(&text, "a", "k1", "new"));
    EXPECT_TEXT("loses it (71:356)", "[a]\r\nk1=new\r\n");

    LOAD("[a]\r\nk1=v1\r\n[b]\r\nk2=v2\r\n");
    profile_text_delete_key(&text, "a", "k1");
    EXPECT_TEXT("the last key gone leaves its header (71:362)", "[a]\r\n[b]\r\nk2=v2\r\n");
    profile_text_delete_key(&text, "b", "zz");
    profile_text_delete_section(&text, "zz");
    EXPECT_TEXT("what is not there changes nothing (71:365-371)", "[a]\r\n[b]\r\nk2=v2\r\n");

    LOAD("[v]\r\nnext=1\r\n");
    host_expect("a long value", profile_text_set(&text, "v", "w", "WWWWWWWWWWWWWWWWWWWWWWWWWWW"));
    EXPECT_TEXT("written whole", "[v]\r\nnext=1\r\nw=WWWWWWWWWWWWWWWWWWWWWWWWWWW\r\n");

    /* Q78PROF secwrite: WritePrivateProfileSectionA, each step flushed (78:101-160). */
    LOAD("[a]\r\nk1=v1\r\n; comment in a\r\nk2=v2\r\n\r\n[b]\r\nx=1\r\n");
    host_expect("a section's lines replaced",
                profile_text_set_section(&text, "a", (const uint8_t *) "n1=1\0n2=2\0", 11));
    EXPECT_TEXT("its comment gone, a blank line before [b] (78:106-112)",
                "[a]\r\nn1=1\r\nn2=2\r\n\r\n[b]\r\nx=1\r\n");
    reload();
    host_expect("a new section",
                profile_text_set_section(&text, "c", (const uint8_t *) "z=26\0", 6));
    EXPECT_TEXT("after two blank lines, its last line with no end (78:115-125)",
                "[a]\r\nn1=1\r\nn2=2\r\n\r\n[b]\r\nx=1\r\n\r\n\r\n[c]\r\nz=26");
    reload();
    host_expect("odd lines", profile_text_set_section(
                                 &text, "b", (const uint8_t *) "plain\0  y = 2 \0;c=3\0", 22));
    EXPECT_TEXT("as given, one blank line of two left (78:129-140)",
                "[a]\r\nn1=1\r\nn2=2\r\n\r\n[b]\r\nplain\r\n  y = 2 \r\n;c=3\r\n\r\n[c]\r\nz=26");
    reload();
    host_expect("no lines", profile_text_set_section(&text, "a", (const uint8_t *) "\0", 2));
    EXPECT_TEXT("[a] and a blank line, y loaded again (78:143-152)",
                "[a]\r\n\r\n[b]\r\nplain\r\ny=2 \r\n;c=3\r\n\r\n[c]\r\nz=26");
    reload();
    profile_text_delete_section(&text, "b");
    EXPECT_TEXT("[b] gone but its comment (78:155-160)", "[a]\r\n\r\n;c=3\r\n[c]\r\nz=26");
    LOAD("[c]\r\nz=26");
    host_expect("the last section's",
                profile_text_set_section(&text, "c", (const uint8_t *) "q=1\0", 5));
    EXPECT_TEXT("each line ended, no blank line (PROVISIONAL)", "[c]\r\nq=1\r\n");
    LOAD("[c]");
    host_expect("a header with no line end",
                profile_text_set_section(&text, "c", (const uint8_t *) "q=1\0", 5));
    EXPECT_TEXT("gets one first (PROVISIONAL)", "[c]\r\nq=1\r\n");

    LOAD("[a]\r\nk=v\r\n");
    text.capacity = 12;
    host_expect("a write the text has no room for is refused",
                !profile_text_set(&text, "a", "key", "value"));
    EXPECT_TEXT("and changes nothing", "[a]\r\nk=v\r\n");
}

/* Q53GAME's profile phase: the lists, cut, and GetPrivateProfileSectionA. */
static void test_q53game(void)
{
    static const char *const keys[] = {"name", "spaced", "quoted", "single", "num",
                                       "neg",  "hex",    "tail",   "big",    "blank"};
    uint8_t out[64];
    uint32_t extent;

    LOAD("");
    for (uint32_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        host_expect("a key", profile_text_set(&text, "game", keys[i], i == 0 ? "Cards" : "1"));
    }
    host_expect("another section", profile_text_set(&text, "other", "k", "v"));

    expect_keys("keys (53:30)", "game", 128, 53,
                "name\0spaced\0quoted\0single\0num\0neg\0hex\0tail\0big\0blank\0\0", 54);
    expect_keys("cut mid-key, two NULs (53:31)", "GAME", 12, 10, "name\0spac\0\0", 11);
    expect_sections("game then other, one byte longer (53:32)", 128, 12, "game\0other\0\0", 12);
    expect_sections("cut (53:33)", 8, 6, "game\0\0\0", 7);

    memset(out, 'x', sizeof(out));
    host_expect_u32("a section's entries (53:45)",
                    profile_text_section(&text, "other", out, 64, &extent), 4);
    host_expect("k=v", memcmp(out, "k=v\0", 5) == 0 && extent == 5);
    memset(out, 'x', sizeof(out));
    host_expect_u32("cut two short (53:46)", profile_text_section(&text, "game", out, 16, &extent),
                    14);
    host_expect("name=Cards, then spa", memcmp(out, "name=Cards\0spa\0\0", 16) == 0);
    host_expect_u32("all sixteen", extent, 16);

    profile_text_delete_section(&text, "other");
    expect_sections("other gone (53:50)", 128, 6, "game\0\0", 6);
    profile_text_delete_section(&text, "game");
    expect_sections("none left, still a byte (53:52)", 128, 1, "\0", 1);
    expect_keys("a list too short for anything", "x", 1, 0, "\0", 1);

    host_expect_u32("0x10", (uint32_t) profile_int((const uint8_t *) "0x10", 4), 16);
    host_expect_u32("4294967295", (uint32_t) profile_int((const uint8_t *) "4294967295", 10),
                    0xFFFFFFFFU);
    host_expect_u32("42abc", (uint32_t) profile_int((const uint8_t *) "42abc", 5), 42);
    host_expect_u32("-7", (uint32_t) profile_int((const uint8_t *) "-7", 2), (uint32_t) -7);
    host_expect_u32("Cards", (uint32_t) profile_int((const uint8_t *) "Cards", 5), 0);
    host_expect_u32("4 ; note (71:53)", (uint32_t) profile_int((const uint8_t *) "4 ; note", 8), 4);
}

/* Q18RES's profile strings, in WIN.INI's section of its own (18:67-89). */
static void test_q18res(void)
{
    uint8_t out[8];

    LOAD("");
    host_expect("k", profile_text_set(&text, "W95TQ18", "k", "v42"));
    host_expect("n", profile_text_set(&text, "W95TQ18", "n", "12abc"));
    host_expect("m", profile_text_set(&text, "W95TQ18", "m", " 34 "));
    expect_get("k", "W95TQ18", "k", "v42", 3);
    expect_get("K", "W95TQ18", "K", "v42", 3);
    expect_get("m keeps the blank it was written with", "W95TQ18", "m", " 34", 3);
    expect_keys("the keys", "w95tq18", 32, 6, "k\0n\0m\0\0", 7);
    expect_keys("cut", "W95TQ18", 4, 2, "k\0\0", 3);
    expect_keys("one byte", "W95TQ18", 1, 0, "\0", 1);
    profile_text_delete_key(&text, "W95TQ18", "k");
    expect_get("k gone", "W95TQ18", "k", NULL, 0);
    profile_text_delete_section(&text, "W95TQ18");
    host_expect("the section gone", !profile_text_has_section(&text, "W95TQ18"));
    EXPECT_TEXT("and the text with it", "");

    host_expect_u32("a value cut to the buffer (71:48)",
                    profile_copy((const uint8_t *) "5", 1, out, 1), 0);
    host_expect("just its NUL", out[0] == 0);
    host_expect_u32("71:49", profile_copy((const uint8_t *) " x ", 3, out, 3), 2);
    host_expect("\" x\"", memcmp(out, " x\0", 3) == 0);
}

/* Q78PROF's lists: a section's entries at Windows 95's sizes, and the names with "[]". */
static void test_q78_lists(void)
{
    LOAD("[sec]\r\na=1\r\nb=22\r\nc=333\r\n[z]\r\nq=1\r\n");
    expect_section("one byte, one NUL (78:63)", "sec", 1, 0, "\0", 1);
    expect_section("two bytes, still one (78:64)", "sec", 2, 0, "\0", 1);
    expect_section("cut mid-entry, ended by a NUL (78:65)", "sec", 8, 6, "a=1\0b=\0\0", 8);
    expect_section("78:66", "sec", 15, 13, "a=1\0b=22\0c=33\0\0", 15);
    expect_section("room for it all, yet cut (78:67)", "sec", 16, 14, "a=1\0b=22\0c=333\0\0", 16);
    expect_section("whole: one NUL (78:68)", "sec", 17, 15, "a=1\0b=22\0c=333\0\0", 16);
    expect_section("78:69", "sec", 64, 15, "a=1\0b=22\0c=333\0\0", 16);
    expect_section("78:71", "sec", 32767, 15, "a=1\0b=22\0c=333\0\0", 16);
    expect_keys("the keys, one NUL (78:74)", "sec", 32768, 6, "a\0b\0c\0\0", 7);
    expect_sections("the names, one NUL (78:75)", 32768, 7, "sec\0z\0\0", 7);

    LOAD("[Q78PROF]\r\na=1\r\nb=2\r\n");
    expect_section("cut at an entry's end, one NUL (78:163)", "Q78PROF", 6, 4, "a=1\0\0", 5);
    LOAD("[s]\r\n[t]\r\nx=1\r\n");
    expect_section("an empty section, two NULs", "s", 64, 0, "\0\0", 2);
    expect_section("and one not there (78:170)", "none", 64, 0, "\0\0", 2);

    LOAD("pre=0\r\n[s]\r\na=1\r\n");
    expect_sections("keys before the first section (78:228)", 256, 3, "s\0\0", 3);
    LOAD("[s]\r\na=1\r\n[]\r\nt=11\r\n");
    expect_sections("[] last, an empty name (78:233)", 256, 4, "s\0\0\0", 4);
    expect_get("whose key reads (78:235)", "", "t", "11", 2);
    LOAD("[]\r\nt=11\r\n[s]\r\na=1\r\n");
    expect_sections("[] first (78:238)", 256, 4, "\0s\0\0", 4);
}

/* Q78PROF cut: a text cut between a line's CR and its LF reads that line without the CR. */
static void test_q78_cut(void)
{
    LOAD("[t]\r\nlast=1\r");
    expect_get("the CR at the end is no part of the value (78:87)", "t", "last", "1", 1);
    LOAD("[t]\r\nlast=1");
    expect_get("nor is anything missing without it (78:88)", "t", "last", "1", 1);
}

/*
 * Q78PROF's loads and lists: a loaded line loses its leading blanks and
 * those around its first '=', a written one keeps them, and a section lists
 * its lines as they stand.
 */
static void test_q78_lines(void)
{
    uint8_t name[4] = {'k', '0', '0', 0};

    LOAD("[b]\r\nplain\r\n  y = 2 \r\n;c=3\r\n\r\n[c]\r\nz=26");
    EXPECT_TEXT("loaded, normalized (78:148)", "[b]\r\nplain\r\ny=2 \r\n;c=3\r\n\r\n[c]\r\nz=26");
    LOAD("  ;d=4\r\n  [b]  \r\n\tx\t=\t1\t\r\n   \r\n=v\r\n");
    EXPECT_TEXT("a comment, a header, a key, a blank line (78:223)",
                ";d=4\r\n[b]  \r\nx=1\t\r\n\r\n=v\r\n");

    LOAD("[s]\r\nk=x\r\n");
    host_expect("a value with leading blanks", profile_text_set(&text, "s", "k", "  lead"));
    expect_get("read back with them (78:178)", "s", "k", "  lead", 6);
    reload();
    expect_get("but not once loaded again (78:183)", "s", "k", "lead", 4);

    LOAD("");
    for (uint32_t i = 0; i < 70; i++) {
        name[1] = (uint8_t) ('0' + i / 10);
        name[2] = (uint8_t) ('0' + i % 10);
        host_expect("seventy values", profile_text_set(&text, "s", (const char *) name, "  v"));
    }
    expect_get("the first keeps its blanks (78:191)", "s", "k00", "  v", 3);
    expect_get("the sixth too (78:193)", "s", "k06", "  v", 3);
    expect_get("and the last (78:194)", "s", "k69", "  v", 3);

    LOAD("[b]\r\nx=1\r\n");
    host_expect("written lines", profile_text_set_section(
                                     &text, "b", (const uint8_t *) "plain\0  y = 2 \0;c=3\0", 21));
    expect_section("listed as written (78:127)", "b", 256, 20, "plain\0  y = 2 \0;c=3\0\0", 21);
}

/* A value written keeps its leading blanks as other lines come and go before it. */
static void test_marks(void)
{
    LOAD("[a]\r\nz=1\r\n");
    host_expect("written", profile_text_set(&text, "a", "k", "  v"));
    host_expect("a line added before it", profile_text_set(&text, "a", "z", "longer"));
    expect_get("still read with its blanks", "a", "k", "  v", 3);
    profile_text_delete_key(&text, "a", "z");
    expect_get("and after a line before it went", "a", "k", "  v", 3);
    reload();
    expect_get("but not once read again", "a", "k", "v", 1);
    host_expect("written over", profile_text_set(&text, "a", "k", "  w"));
    expect_get("a value written over another keeps its blanks too", "a", "k", "  w", 3);
}

static void expect_struct(const char *what, const char *digits, bool summed, uint8_t first,
                          uint8_t second)
{
    uint8_t bytes[2] = {0, 0};

    host_expect(what, profile_struct_bytes((const uint8_t *) digits, 2, bytes) == summed);
    host_expect_u32(what, bytes[0], first);
    host_expect_u32(what, bytes[1], second);
}

/* A structure's digits, as Q113INI's file has them and as Windows 95 read back others. */
static void test_structs(void)
{
    static const uint8_t five[] = {0x00, 0x7F, 0x80, 0xFF, 0x1A};
    char digits[PROFILE_STRUCT_TEXT_SIZE(5)];

    profile_struct_text(five, 5, digits);
    host_expect_string("five bytes and their sum", digits, "007F80FF1A18");
    memcpy(&digits[sizeof(digits) - 5], five, 5);
    profile_struct_text((const uint8_t *) &digits[sizeof(digits) - 5], 5, digits);
    host_expect_string("made from the end of its own room", digits, "007F80FF1A18");
    profile_struct_text(five, 0, digits);
    host_expect_string("no bytes", digits, "00");

    expect_struct("good", "010203", true, 0x01, 0x02);
    expect_struct("sum", "010204", false, 0x01, 0x02);
    expect_struct("wide", "FFFFFE", true, 0xFF, 0xFF);
    expect_struct("small", "fffffe", true, 0xFF, 0xFF);
    expect_struct("letters", "01G203", true, 0x01, 0x02);
}

void test_profile(void)
{
    test_r1();
    test_ends();
    test_w1();
    test_writes();
    test_q53game();
    test_q18res();
    test_q78_lists();
    test_q78_cut();
    test_q78_lines();
    test_marks();
    test_structs();
}
