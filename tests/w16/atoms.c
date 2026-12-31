/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A program's own atoms: the same for a name whatever its case, counted, a
 * number for "#n", found and named, and gone with the last that has it.
 */
#include "kit.h"

const char w16_name[] = "W16ATOMS";

static void name_of(const char *tag, ATOM atom)
{
    char text[16];
    UINT length;

    text[0] = '\0';
    length = GetAtomName(atom, text, sizeof(text));
    w16_line(tag);
    w16_dec("length", length);
    w16_text("name", text);
    w16_flush();
}

int w16_main(void)
{
    char cut[4];
    ATOM first, again, other, number;

    w16_line("table");
    w16_dec("made", InitAtomTable(61) != 0);
    w16_flush();
    first = AddAtom("An atom");
    again = AddAtom("AN ATOM");
    other = AddAtom("Another");
    number = AddAtom("#1234");
    w16_line("added");
    w16_dec("strings", first >= 0xC000 && other >= 0xC000);
    w16_dec("same", first == again);
    w16_dec("other", first != other);
    w16_dec("number", number);
    w16_dec("byint", AddAtom(MAKEINTATOM(77)));
    w16_dec("empty", AddAtom("") != 0);
    w16_flush();
    w16_line("found");
    w16_dec("name", FindAtom("an atom") == first);
    w16_dec("number", FindAtom("#1234"));
    w16_dec("nobody", FindAtom("nobody"));
    w16_flush();
    name_of("first", first);
    name_of("number", number);
    name_of("nobody", 0xCFFF);
    w16_line("cut");
    w16_dec("length", GetAtomName(first, cut, sizeof(cut)));
    w16_text("name", cut);
    w16_flush();
    w16_line("deleted");
    w16_dec("once", DeleteAtom(first));
    w16_dec("there", FindAtom("An atom") == first);
    w16_dec("twice", DeleteAtom(first));
    w16_dec("gone", FindAtom("An atom"));
    w16_dec("number", DeleteAtom(number));
    w16_dec("global", GlobalFindAtom("Another"));
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
