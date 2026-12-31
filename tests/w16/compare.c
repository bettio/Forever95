/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * lstrcmp and lstrcmpi of 16-bit USER, whose order is not KERNEL32's: every
 * character sorted by them, and pairs of words that show what case, length,
 * a hyphen and an accent count for.
 */
#include "kit.h"

const char w16_name[] = "W16CMP";

#define CHARACTERS 255

static BYTE order[CHARACTERS];

static int of_two(BYTE left, BYTE right, int ignore)
{
    char one[2], two[2];

    one[0] = (char) left;
    two[0] = (char) right;
    one[1] = two[1] = '\0';

    return ignore ? lstrcmpi(one, two) : lstrcmp(one, two);
}

/* Each character put behind those that come before it or equal it. */
static void sort_all(int ignore)
{
    int count;

    for (count = 0; count < CHARACTERS; count++) {
        BYTE c = (BYTE) (count + 1);
        int low = 0, high = count, at;

        while (low < high) {
            int middle = (low + high) / 2;

            if (of_two(order[middle], c, ignore) <= 0) {
                low = middle + 1;
            } else {
                high = middle;
            }
        }
        for (at = count; at > low; at--) {
            order[at] = order[at - 1];
        }
        order[low] = c;
    }
}

/* The order as codes, neighbours by code as a range, equal ones joined by "=". */
static void show_order(const char *tag, int ignore)
{
    char text[100];
    int at = 0, used = 0, line = 0;

    sort_all(ignore);
    while (at < CHARACTERS) {
        int from = at;

        while (at + 1 < CHARACTERS && order[at + 1] == order[at] + 1 &&
               of_two(order[at], order[at + 1], ignore) < 0) {
            at++;
        }
        used += wsprintf(text + used, at > from ? "%d-%d" : "%d", order[from], order[at]);
        at++;
        used += wsprintf(text + used, "%s",
                         (LPSTR) (at < CHARACTERS && of_two(order[at - 1], order[at], ignore) == 0
                                      ? "="
                                      : " "));
        if (used > 80 || at == CHARACTERS) {
            w16_line(tag);
            w16_dec("n", line++);
            w16_text("order", text);
            w16_flush();
            used = 0;
        }
    }
}

static void pair(const char *left, const char *right)
{
    w16_line("pair");
    w16_text("left", left);
    w16_text("right", right);
    w16_dec("cmp", lstrcmp(left, right));
    w16_dec("cmpi", lstrcmpi(left, right));
    w16_flush();
}

int w16_main(void)
{
    LPSTR beyond = (LPSTR) MAKELP(SELECTOROF((LPSTR) order), 0xFFF0);

    show_order("cmp", 0);
    show_order("cmpi", 1);
    pair("ab", "AC");
    pair("AC", "ab");
    pair("aB", "Ab");
    pair("Ab", "aB");
    pair("aa", "A");
    pair("A", "aa");
    pair("Z", "a");
    pair("", "");
    pair("", "a");
    pair("a", "");
    pair("a-b", "ab");
    pair("a b", "ab");
    pair("it's", "its");
    pair("file10", "file9");
    pair("_x", "ax");
    pair("Hello, World", "hello, world");
    pair("Hello, World", "hello, worle");
    w16_line("nothing");
    w16_dec("left", lstrcmp(NULL, "a"));
    w16_dec("right", lstrcmp("a", NULL));
    w16_dec("both", lstrcmpi(NULL, NULL));
    w16_dec("bad", lstrcmp(beyond, "a"));
    w16_dec("badright", lstrcmpi("a", beyond));
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
