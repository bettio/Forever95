/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The list box's items and view, replayed through Q28DLG's list_api and
 * list_fill phases and held to what Windows 95 answered there, read from the
 * trace itself (w95tests/REF/OSR2/RESULTS/AUTO/Q28DLG.TXT): its lb, lbtext
 * and lbview lines, in the probe's order. Then Q38LBOX's boxes of several
 * selected items, columns and extent, and its sorted box, gesture by gesture
 * as the probe made them, held to its st, st2, ans, cols, colbar, ngeom,
 * nrect, added and sorted lines; Q39ODRAW's WM_COMPAREITEM questions; and
 * Q46PROV's letters typed into a plain box. Then what the traces cannot
 * show: a full box, text kept in order through inserts and deletes, the
 * keys, and hits.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gui_listbox.h"

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q28DLG.TXT"
#define Q38_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q38LBOX.TXT"
#define Q39_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q39ODRAW.TXT"
#define Q46_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q46PROV.TXT"

#define VK_PRIOR 0x21U
#define VK_NEXT 0x22U
#define VK_END 0x23U
#define VK_HOME 0x24U
#define VK_LEFT 0x25U
#define VK_UP 0x26U
#define VK_RIGHT 0x27U
#define VK_DOWN 0x28U

/* Q28DLG's box: 13-pixel rows, four of them once the dialog's font came. */
#define Q28_ITEM_HEIGHT 13
#define Q28_ROWS 4

static char trace[262144];
static char q38[262144];
static char q39[262144];
static char q46[262144];

static bool load(const char *path, char *buffer, size_t capacity)
{
    FILE *file = fopen(path, "rb");

    if (file == NULL) {
        return false;
    }

    size_t size = fread(buffer, 1, capacity - 1, file);

    buffer[size] = '\0';
    fclose(file);

    return size > 0 && size < capacity - 1;
}

static bool load_trace(void)
{
    return load(TRACE_PATH, trace, sizeof(trace));
}

/* The next line of @p text, from *@p cursor on, that starts with @p prefix; the cursor moves past
 * it. */
static const char *next_line(const char *text, const char **cursor, const char *prefix)
{
    const char *from = *cursor != NULL ? *cursor : text;
    size_t length = strlen(prefix);

    for (const char *line = from; *line != '\0';) {
        if (strncmp(line, prefix, length) == 0) {
            const char *end = strchr(line, '\n');

            *cursor = end != NULL ? end + 1 : line + strlen(line);
            return line;
        }

        const char *end = strchr(line, '\n');

        if (end == NULL) {
            break;
        }
        line = end + 1;
    }

    return NULL;
}

/* The number after @p key on @p line, which ends at its newline. */
static bool field(const char *line, const char *key, long *value_out)
{
    const char *end = line != NULL ? strchr(line, '\n') : NULL;
    const char *at = line != NULL ? strstr(line, key) : NULL;

    if (at == NULL || (end != NULL && at > end)) {
        return false;
    }
    *value_out = strtol(at + strlen(key), NULL, 10);

    return true;
}

/* The text after @p key on @p line, up to the next field or the line's end. */
static bool text_field(const char *line, const char *key, char *out, size_t size)
{
    const char *end = line != NULL ? strchr(line, '\n') : NULL;
    const char *at = line != NULL ? strstr(line, key) : NULL;
    size_t used = 0;

    if (at == NULL || (end != NULL && at > end) || size == 0) {
        return false;
    }
    for (at += strlen(key);
         *at != '\0' && *at != '|' && *at != '\r' && *at != '\n' && used < size - 1; at++) {
        out[used++] = *at;
    }
    out[used] = '\0';

    return true;
}

/* The value after @p key on the first line that starts with @p prefix. */
static bool traced(const char *prefix, const char *key, long *value_out)
{
    const char *line = strstr(trace, prefix);

    if (line == NULL) {
        return false;
    }

    const char *end = strchr(line, '\n');
    const char *at = strstr(line, key);

    if (at == NULL || (end != NULL && at > end)) {
        return false;
    }
    *value_out = strtol(at + strlen(key), NULL, 10);

    return true;
}

static void expect_lb(const char *name, int32_t answer)
{
    char prefix[64];
    char message[96];
    long expected = 0;

    snprintf(prefix, sizeof(prefix), "Q28DLG|lb|f=%s|", name);
    snprintf(message, sizeof(message), "%s answers as Windows 95 did", name);
    host_expect(message, traced(prefix, "|r=", &expected) && (long) answer == expected);
}

/* The probe printed lbtext lines in order, an index twice; each is read once, in turn. */
static const char *next_lbtext;

/* The memory the box of each test has, one box at a time. */
#define ITEMS_HELD 256U
#define TEXT_HELD 4096U

static GuiListBoxItem held_items[ITEMS_HELD];
static char held_text[TEXT_HELD];

static void begin(GuiListBox *list, int32_t item_height)
{
    gui_listbox_init(list, item_height);
    gui_listbox_give(list, held_items, ITEMS_HELD, held_text, TEXT_HELD);
}

static void expect_text(const GuiListBox *list, int32_t index)
{
    char prefix[64];
    char message[96];
    long length = 0;
    uint32_t got_length = 0;
    const char *got = gui_listbox_text(list, index, &got_length);
    int32_t answer = gui_listbox_text_length(list, index);

    snprintf(prefix, sizeof(prefix), "Q28DLG|lbtext|i=%d|", (int) index);

    const char *line = strstr(next_lbtext != NULL ? next_lbtext : trace, prefix);
    const char *len = line != NULL ? strstr(line, "|len=") : NULL;

    if (len != NULL) {
        length = strtol(len + 5, NULL, 10);
        next_lbtext = line + 1;
    }
    snprintf(message, sizeof(message), "item %d's length is Windows 95's", (int) index);
    host_expect(message, len != NULL && (long) answer == length);

    const char *text = line != NULL ? strstr(line, "|s=") : NULL;

    snprintf(message, sizeof(message), "item %d's text is Windows 95's", (int) index);
    host_expect(message, text != NULL && (got == NULL ? text[3] == '\n' || text[3] == '\r'
                                                      : strncmp(text + 3, got, got_length) == 0));
}

static void expect_view(const GuiListBox *list, const char *name)
{
    char prefix[64];
    char message[96];
    long selection = 0;
    long top = 0;
    long count = 0;
    long max = 0;
    long pos = 0;
    int32_t bar_max;
    int32_t page;
    int32_t bar_pos;

    (void) gui_listbox_bar(list, &bar_max, &page, &bar_pos);
    snprintf(prefix, sizeof(prefix), "Q28DLG|lbview|f=%s|", name);
    snprintf(message, sizeof(message), "the view %s is Windows 95's", name);
    host_expect(message, traced(prefix, "|sel=", &selection) && traced(prefix, "|top=", &top) &&
                             traced(prefix, "|count=", &count) && traced(prefix, "|max=", &max) &&
                             traced(prefix, "|pos=", &pos) && selection == list->selection &&
                             top == list->top && count == (long) list->count && max == bar_max &&
                             pos == bar_pos);
}

static int32_t add(GuiListBox *list, int32_t index, const char *text)
{
    return gui_listbox_insert(list, index, text, (uint32_t) strlen(text));
}

static int32_t find(const GuiListBox *list, int32_t after, const char *text, bool exact)
{
    return gui_listbox_find(list, after, text, (uint32_t) strlen(text), exact);
}

static void list_api(GuiListBox *list)
{
    uint32_t data = 0;

    expect_lb("count0", (int32_t) list->count);
    expect_lb("cursel0", list->selection);
    expect_lb("add_beta", add(list, -1, "beta"));
    expect_lb("add_alpha", add(list, -1, "alpha"));
    expect_lb("add_gamma", add(list, -1, "gamma"));
    expect_lb("ins_delta", add(list, 1, "delta"));
    expect_lb("ins_tail", add(list, -1, "tail"));
    expect_lb("ins_far", add(list, 40, "far"));
    expect_lb("count", (int32_t) list->count);
    expect_text(list, 0);
    expect_text(list, 1);
    expect_text(list, 4);
    expect_text(list, 9);
    expect_lb("setcur2", gui_listbox_select(list, 2));
    expect_lb("cursel2", list->selection);
    expect_lb("setcur99", gui_listbox_select(list, 99));
    expect_lb("cursel99", list->selection);
    expect_lb("setcur3", gui_listbox_select(list, 3));
    expect_lb("setcur_none", gui_listbox_select(list, -1));
    expect_lb("cursel_none", list->selection);
    expect_lb("find_ga", find(list, -1, "ga", false));
    expect_lb("find_A", find(list, -1, "A", false));
    expect_lb("find_after", find(list, 1, "a", false));
    expect_lb("find_none", find(list, -1, "zz", false));
    expect_lb("exact_GAMMA", find(list, -1, "GAMMA", true));
    expect_lb("exact_gam", find(list, -1, "gam", true));
    expect_lb("setdata", gui_listbox_set_data(list, 1, 0x00C0FFEE));
    expect_lb("getdata", gui_listbox_data(list, 1));
    expect_lb("getdata0", gui_listbox_data(list, 0));
    expect_lb("getdata99", gui_listbox_data(list, 99));
    expect_lb("height", list->item_height);
    expect_lb("setcur1", gui_listbox_select(list, 1));
    expect_lb("del0", gui_listbox_delete(list, 0, &data));
    host_expect_u32("beta held no value", data, 0);
    expect_lb("cursel_del0", list->selection);
    expect_lb("del_sel", gui_listbox_delete(list, 0, &data));
    host_expect_u32("delta's value comes back, for WM_DELETEITEM", data, 0x00C0FFEE);
    expect_lb("cursel_delsel", list->selection);
    expect_lb("del99", gui_listbox_delete(list, 99, NULL));
    expect_text(list, 0);
    expect_lb("top", list->top);
    gui_listbox_reset(list);
    expect_lb("count_reset", (int32_t) list->count);
    expect_lb("cursel_reset", list->selection);
    expect_view(list, "empty");
}

static void list_fill(GuiListBox *list)
{
    char text[8] = "item 00";

    for (int index = 0; index < 12; index++) {
        text[5] = (char) ('0' + index / 10);
        text[6] = (char) ('0' + index % 10);
        add(list, -1, text);
    }
    expect_view(list, "filled");
    expect_lb("setcur11", gui_listbox_select(list, 11));
    expect_view(list, "cur11");
    expect_lb("settop0", gui_listbox_set_top(list, 0));
    expect_lb("settop99", gui_listbox_set_top(list, 99));
    expect_view(list, "top0");
    expect_lb("setcur0", gui_listbox_select(list, 0));
    expect_view(list, "cur0");
}

/* The keys from Q28DLG's clicks on: item 1, Down, then End from item 0. */
static void keys(GuiListBox *list)
{
    gui_listbox_select(list, 1);
    gui_listbox_select(list, gui_listbox_key_target(list, VK_DOWN));
    expect_view(list, "clicked");
    gui_listbox_select(list, 0);
    gui_listbox_select(list, gui_listbox_key_target(list, VK_END));
    expect_view(list, "end");

    host_expect_u32("Home is the first", (uint32_t) gui_listbox_key_target(list, VK_HOME), 0);
    gui_listbox_select(list, 0);
    host_expect_u32("Up from the top stays at it", (uint32_t) gui_listbox_key_target(list, VK_UP),
                    0);
    host_expect_u32("PgDn moves a row fewer than shown",
                    (uint32_t) gui_listbox_key_target(list, VK_NEXT), Q28_ROWS - 1);
    gui_listbox_select(list, 11);
    host_expect_u32("PgUp likewise", (uint32_t) gui_listbox_key_target(list, VK_PRIOR),
                    11 - (Q28_ROWS - 1));
    host_expect_u32("Down from the last stays", (uint32_t) gui_listbox_key_target(list, VK_DOWN),
                    11);
}

static void hits(GuiListBox *list)
{
    gui_listbox_set_top(list, 2);
    host_expect_u32("the top row is the top item", (uint32_t) gui_listbox_item_at(list, 0), 2);
    host_expect_u32("a row's last pixel is still it",
                    (uint32_t) gui_listbox_item_at(list, Q28_ITEM_HEIGHT - 1), 2);
    host_expect_u32("the next row's first is the next",
                    (uint32_t) gui_listbox_item_at(list, Q28_ITEM_HEIGHT), 3);
    host_expect("above the box is no item", gui_listbox_item_at(list, -1) == -1);
    host_expect_u32("an item above the view is drawn above it",
                    (uint32_t) -gui_listbox_item_top(list, 0), 2 * Q28_ITEM_HEIGHT);
}

/* Text stays with its item through inserts and deletes in the middle. */
static void order(void)
{
    GuiListBox list;
    uint32_t length = 0;

    begin(&list, Q28_ITEM_HEIGHT);
    add(&list, -1, "one");
    add(&list, -1, "three");
    add(&list, 1, "two");
    add(&list, 0, "zero");
    gui_listbox_delete(&list, 2, NULL);

    const char *first = gui_listbox_text(&list, 0, &length);

    host_expect("the first is zero", first != NULL && length == 4 && memcmp(first, "zero", 4) == 0);

    const char *second = gui_listbox_text(&list, 1, &length);

    host_expect("the second is one",
                second != NULL && length == 3 && memcmp(second, "one", 3) == 0);

    const char *third = gui_listbox_text(&list, 2, &length);

    host_expect("the third is three",
                third != NULL && length == 5 && memcmp(third, "three", 5) == 0);
    host_expect("the text is kept end to end", list.text_used == 12);
}

/* A box takes no more items than it has memory for, nor text past it, and keeps all in more. */
static void full(void)
{
    static GuiListBox list;
    static char big[TEXT_HELD];
    static GuiListBoxItem more_items[2U * ITEMS_HELD];
    static char more_text[2U * TEXT_HELD];

    gui_listbox_init(&list, Q28_ITEM_HEIGHT);
    host_expect("a box begins with no memory", add(&list, -1, "x") == GUI_LB_ERRSPACE);
    gui_listbox_give(&list, held_items, ITEMS_HELD, held_text, TEXT_HELD);
    for (uint32_t index = 0; index < ITEMS_HELD; index++) {
        add(&list, 0, index == 0 ? "last" : "x");
    }
    host_expect("one more item is LB_ERRSPACE", add(&list, -1, "x") == GUI_LB_ERRSPACE);
    host_expect("and there is no memory for it", !gui_listbox_holds(&list, 0));
    list.items[7].selected = true;

    gui_listbox_give(&list, more_items, 2U * ITEMS_HELD, more_text, 2U * TEXT_HELD);
    memset(held_items, 0xEE, sizeof(held_items));
    memset(held_text, 0xEE, sizeof(held_text));
    host_expect("with more memory there is", add(&list, -1, "new") == (int32_t) ITEMS_HELD);

    uint32_t length = 0;
    const char *last = gui_listbox_text(&list, (int32_t) ITEMS_HELD - 1, &length);

    host_expect("the items went with it", list.items[7].selected && !list.items[8].selected &&
                                              length == 4 && memcmp(last, "last", 4) == 0);

    begin(&list, Q28_ITEM_HEIGHT);
    memset(big, 'a', sizeof(big));
    host_expect("text that fills it fits", gui_listbox_insert(&list, -1, big, TEXT_HELD) == 0);
    host_expect("one more byte is LB_ERRSPACE", add(&list, -1, "b") == GUI_LB_ERRSPACE);
}

/* The most items a box takes, whatever memory there is, and text past 64 KB. */
static void most(void)
{
    static GuiListBox list;
    static GuiListBoxItem items[GUI_LISTBOX_ITEMS_MOST + 1U];
    static char text[4U * (GUI_LISTBOX_ITEMS_MOST + 1U)];
    int32_t chosen[3] = {0, 0, 0};
    uint32_t length = 0;

    gui_listbox_init(&list, Q28_ITEM_HEIGHT);
    gui_listbox_set_style(&list, GUI_LBS_EXTENDEDSEL);
    gui_listbox_give(&list, items, GUI_LISTBOX_ITEMS_MOST + 1U, text, sizeof(text));
    for (uint32_t index = 0; index < GUI_LISTBOX_ITEMS_MOST; index++) {
        add(&list, -1, index == 30000U ? "far" : "abcd");
    }
    host_expect_u32("32767 items", list.count, 32767);
    host_expect("and no more", add(&list, -1, "x") == GUI_LB_ERRSPACE);
    host_expect("nor room for more", gui_listbox_init_storage(&list, 1) == GUI_LB_ERRSPACE);
    host_expect("one past 64 KB of text is found", find(&list, -1, "far", true) == 30000);
    gui_listbox_delete(&list, 0, NULL);

    const char *far = gui_listbox_text(&list, 29999, &length);

    host_expect("and moves down whole", length == 3 && memcmp(far, "far", 3) == 0);
    gui_listbox_select_range(&list, true, 29998, 30001);
    host_expect("the selected ones from the first",
                gui_listbox_selected_items(&list, 0, chosen, 3) == 3 && chosen[0] == 29998 &&
                    chosen[2] == 30000);
    host_expect("and from where those ended",
                gui_listbox_selected_items(&list, chosen[2] + 1, chosen, 3) == 1 &&
                    chosen[0] == 30001);
}

static void heights(void)
{
    /* Q28DLG: made 81 pixels tall (77 inside) in the system font, then 13-pixel rows. */
    host_expect_u32("77 pixels of 16-pixel rows keep 4", (uint32_t) gui_listbox_rows_for(77, 16),
                    4);
    host_expect_u32("those 64 pixels keep 4 rows of 13",
                    (uint32_t) gui_listbox_integral_height(64, Q28_ITEM_HEIGHT),
                    4 * Q28_ITEM_HEIGHT);
    host_expect_u32("a box shorter than a row still shows one",
                    (uint32_t) gui_listbox_rows_for(5, Q28_ITEM_HEIGHT), 1);
    host_expect_u32("but keeps no height",
                    (uint32_t) gui_listbox_integral_height(5, Q28_ITEM_HEIGHT), 0);
}

/* A sorted box keeps word order, case ignored, and puts an equal item before its twin. */
static void sorted(void)
{
    static GuiListBox list;
    static const char *const fruit[] = {"pear", "apple", "Banana", "cherry", "apricot", "berry"};
    static const char *const want[] = {"apple", "apricot", "Banana", "berry", "cherry", "pear"};

    begin(&list, Q28_ITEM_HEIGHT);
    for (uint32_t index = 0; index < sizeof(fruit) / sizeof(fruit[0]); index++) {
        uint32_t length = (uint32_t) strlen(fruit[index]);

        (void) gui_listbox_insert(&list, gui_listbox_sorted_index(&list, fruit[index], length),
                                  fruit[index], length);
    }
    for (uint32_t index = 0; index < sizeof(want) / sizeof(want[0]); index++) {
        uint32_t length = 0;
        const char *text = gui_listbox_text(&list, (int32_t) index, &length);

        host_expect("in word order", text != NULL && length == strlen(want[index]) &&
                                         memcmp(text, want[index], length) == 0);
    }
    host_expect_u32("an equal one goes before its twin",
                    (uint32_t) gui_listbox_sorted_index(&list, "APPLE", 5), 0);
}

/*
 * LB_DIR's order in a sorted box (Q93WRAR dirs and dirdrv): the files in word
 * order, then the folders, whatever order the search found them in, and a
 * drive added at the end stays after any folder placed later.
 */
static void dir_sorted(void)
{
    static GuiListBox list;
    static const char *const found[] = {"[..]",  "[sub]",     "[longfo~1]",   "a.txt",
                                        "b.dat", "mixed.txt", "longfi~1.txt", "ro.txt"};
    static const char *const want[] = {"a.txt",  "b.dat", "longfi~1.txt", "mixed.txt",
                                       "ro.txt", "[..]",  "[longfo~1]",   "[sub]"};

    begin(&list, Q28_ITEM_HEIGHT);
    for (uint32_t index = 0; index < sizeof(found) / sizeof(found[0]); index++) {
        uint32_t length = (uint32_t) strlen(found[index]);

        (void) gui_listbox_insert(&list, gui_listbox_dir_index(&list, found[index], length),
                                  found[index], length);
    }
    for (uint32_t index = 0; index < sizeof(want) / sizeof(want[0]); index++) {
        uint32_t length = 0;
        const char *text = gui_listbox_text(&list, (int32_t) index, &length);

        host_expect("files, then folders", text != NULL && length == strlen(want[index]) &&
                                               memcmp(text, want[index], length) == 0);
    }
    host_expect_u32("the word sort alone would put a folder first",
                    (uint32_t) gui_listbox_sorted_index(&list, "[a]", 3), 0);
    (void) add(&list, -1, "[-c-]");
    host_expect_u32("a folder goes before the drive",
                    (uint32_t) gui_listbox_dir_index(&list, "[x]", 3), 8);
    host_expect_u32("a file goes before every folder",
                    (uint32_t) gui_listbox_dir_index(&list, "zz.txt", 6), 5);
}

/* Q38LBOX's st and st2 lines for box @p name, the next of each, held to the box's state now. */
static const char *q38_st_cursor;
static const char *q38_st2_cursor;

static void expect_state(const GuiListBox *list, const char *name, const char *when)
{
    char prefix[48];
    char bits[32];
    char message[128];
    char items[32];
    char want_items[32];
    long count = 0;
    long got = 0;
    long caret = 0;
    long anchor = 0;
    long current = 0;
    long top = 0;
    int32_t selected[8];
    size_t used = 0;

    snprintf(prefix, sizeof(prefix), "Q38LBOX|st|f=%s|", name);

    const char *line = next_line(q38, &q38_st_cursor, prefix);

    snprintf(message, sizeof(message), "%s, %s: the selection is Windows 95's", name, when);
    for (uint32_t index = 0; index < list->count && index < 24; index++) {
        int32_t is = gui_listbox_get_sel(list, (int32_t) index);

        bits[index] = is > 0 ? '1' : (is == 0 ? '0' : 'x');
    }
    bits[list->count < 24 ? list->count : 24] = '\0';

    int32_t written = gui_listbox_selected_items(list, 0, selected, 8);

    for (int32_t index = 0; index < written && used < sizeof(items) - 4; index++) {
        used += (size_t) snprintf(&items[used], sizeof(items) - used, "%s%d", index != 0 ? "," : "",
                                  (int) selected[index]);
    }
    if (used == 0) {
        snprintf(items, sizeof(items), "-");
    }

    char want_bits[32];

    host_expect(message, line != NULL && text_field(line, "|sel=", want_bits, sizeof(want_bits)) &&
                             strcmp(want_bits, bits) == 0 && field(line, "|cnt=", &count) &&
                             count == gui_listbox_selected_count(list) &&
                             field(line, "|got=", &got) && got == written &&
                             text_field(line, "|items=", want_items, sizeof(want_items)) &&
                             strcmp(want_items, items) == 0);

    snprintf(prefix, sizeof(prefix), "Q38LBOX|st2|f=%s|", name);
    line = next_line(q38, &q38_st2_cursor, prefix);
    snprintf(message, sizeof(message), "%s, %s: caret, anchor, current and top are Windows 95's",
             name, when);
    host_expect(message, line != NULL && field(line, "|caret=", &caret) && caret == list->caret &&
                             field(line, "|anchor=", &anchor) && anchor == list->anchor &&
                             field(line, "|cur=", &current) &&
                             current == gui_listbox_current(list) && field(line, "|top=", &top) &&
                             top == list->top);
}

static void expect_answer(const char *name, int32_t answer)
{
    char prefix[64];
    char message[96];
    long expected = 0;

    snprintf(prefix, sizeof(prefix), "Q38LBOX|ans|f=%s|", name);

    const char *cursor = NULL;
    const char *line = next_line(q38, &cursor, prefix);

    snprintf(message, sizeof(message), "%s answers as Windows 95 did", name);
    host_expect(message, field(line, "|r=", &expected) && (long) answer == expected);
}

static void fill(GuiListBox *list, char letter, int count)
{
    char text[4] = {letter, '0', '0', '\0'};

    for (int index = 0; index < count; index++) {
        text[1] = (char) ('0' + index / 10);
        text[2] = (char) ('0' + index % 10);
        (void) gui_listbox_insert(list, -1, text, 3);
    }
}

static void key(GuiListBox *list, uint32_t vk, bool shift)
{
    gui_listbox_key_move(list, gui_listbox_key_target(list, vk), shift, false);
}

/* a: LBS_MULTIPLESEL, 8 items, 120 by 120 with a border, so 7 rows of 16. */
static void q38_multiple(void)
{
    static GuiListBox list;
    int32_t few[2];

    begin(&list, 16);
    gui_listbox_set_style(&list, GUI_LBS_MULTIPLESEL);
    gui_listbox_set_view(&list, 102, 112);
    fill(&list, 'a', 8);

    gui_listbox_press(&list, 1, false, false);
    expect_state(&list, "a", "a click on 1");
    gui_listbox_press(&list, 3, false, false);
    expect_state(&list, "a", "a click on 3");
    gui_listbox_press(&list, 1, false, false);
    expect_state(&list, "a", "a click on 1 again");
    key(&list, VK_DOWN, false);
    key(&list, VK_DOWN, false);
    gui_listbox_space(&list);
    key(&list, VK_UP, false);
    gui_listbox_space(&list);
    expect_state(&list, "a", "Down, Down, Space, Up, Space");
    expect_answer("setsel_all", gui_listbox_set_sel(&list, true, -1));
    expect_state(&list, "a", "LB_SETSEL of every item");
    expect_answer("setsel_2", gui_listbox_set_sel(&list, false, 2));
    expect_answer("range", gui_listbox_select_range(&list, false, 4, 6));
    expect_state(&list, "a", "LB_SELITEMRANGE");
    /* LB_SELITEMRANGEEX from 7 down to 5 drops 5 to 7. */
    expect_answer("rangeex", gui_listbox_select_range(&list, false, 5, 7));
    expect_state(&list, "a", "LB_SELITEMRANGEEX");
    expect_answer("getitems2", gui_listbox_selected_items(&list, 0, few, 2));
    expect_answer("setcursel", gui_listbox_select(&list, 3));
    expect_answer("setcaret", gui_listbox_set_caret(&list, 6));
    expect_answer("setanchor", gui_listbox_set_anchor(&list, 2));
    expect_answer("setsel_bad", gui_listbox_set_sel(&list, true, 40));
    expect_state(&list, "a", "the caret and the anchor set");
}

/* What a program that selects by itself finds with LB_GETCARETINDEX, on Windows 95 too. */
static void by_program(void)
{
    static GuiListBox list;

    begin(&list, 16);
    gui_listbox_set_style(&list, GUI_LBS_MULTIPLESEL);
    fill(&list, 'a', 4);

    host_expect_u32("the caret of a new box", (uint32_t) gui_listbox_caret(&list), 0);
    (void) gui_listbox_set_sel(&list, true, 1);
    (void) gui_listbox_set_sel(&list, true, 3);
    host_expect_u32("the caret of the last item selected", (uint32_t) gui_listbox_caret(&list), 3);
    (void) gui_listbox_set_sel(&list, false, 1);
    host_expect_u32("the caret once another is dropped", (uint32_t) gui_listbox_caret(&list), 3);
    gui_listbox_reset(&list);
    host_expect_u32("the caret of an empty box", (uint32_t) gui_listbox_caret(&list), 0);
}

/* e: LBS_EXTENDEDSEL, 10 items, 7 rows. Its Ctrl presses and its keys went elsewhere. */
static void q38_extended(void)
{
    static GuiListBox list;

    begin(&list, 16);
    gui_listbox_set_style(&list, GUI_LBS_EXTENDEDSEL);
    gui_listbox_set_view(&list, 102, 112);
    fill(&list, 'e', 10);

    gui_listbox_press(&list, 2, false, false);
    expect_state(&list, "e", "a click on 2");
    gui_listbox_press(&list, 5, true, false);
    for (int round = 0; round < 6; round++) {
        expect_state(&list, "e", "Shift and a click on 5");
    }
    gui_listbox_press(&list, 1, false, false);
    gui_listbox_drag(&list, 4);
    expect_state(&list, "e", "a drag from 1 to 4");
    key(&list, VK_HOME, false);
    key(&list, VK_END, true);
    expect_state(&list, "e", "Home, then Shift and End");
}

static void expect_columns(const GuiListBox *list, const char *when)
{
    static const int32_t items[5] = {0, 3, 4, 5, 19};
    static const char *const keys[5] = {"|r0=", "|r3=", "|r4=", "|r5=", "|r19="};
    char prefix[48];
    char message[96];
    char want[32];
    char got[32];
    long position = 0;
    long maximum = 0;
    int32_t bar_max;
    int32_t page;
    int32_t bar_pos;

    snprintf(prefix, sizeof(prefix), "Q38LBOX|cols|f=%s|", when);

    const char *cursor = NULL;
    const char *line = next_line(q38, &cursor, prefix);

    for (int index = 0; index < 5; index++) {
        RECT rect = gui_listbox_item_rect(list, items[index]);

        snprintf(got, sizeof(got), "%d,%d,%d,%d", (int) rect.left, (int) rect.top, (int) rect.right,
                 (int) rect.bottom);
        snprintf(message, sizeof(message), "item %d's place, %s, is Windows 95's",
                 (int) items[index], when);
        host_expect(message,
                    text_field(line, keys[index], want, sizeof(want)) && strcmp(want, got) == 0);
    }

    (void) gui_listbox_column_bar(list, &bar_max, &page, &bar_pos);
    snprintf(prefix, sizeof(prefix), "Q38LBOX|colbar|f=%s|", when);
    cursor = NULL;
    line = next_line(q38, &cursor, prefix);
    snprintf(message, sizeof(message), "the columns' bar, %s, is Windows 95's", when);
    host_expect(message, field(line, "|pos=", &position) && position == bar_pos &&
                             field(line, "|max=", &maximum) && maximum == bar_max);
}

/*
 * c: LBS_MULTICOLUMN, 20 items, 200 by 100 with a border and a horizontal
 * bar: 198 wide, 5 rows of 16. A column is 120 wide until LB_SETCOLUMNWIDTH:
 * fifteen times the System font's 8.
 */
static void q38_columns(void)
{
    static GuiListBox list;

    begin(&list, 16);
    gui_listbox_set_style(&list, GUI_LBS_MULTICOLUMN);
    gui_listbox_set_view(&list, 198, 82);
    gui_listbox_set_column_width(&list, 120);
    fill(&list, 'c', 20);

    expect_columns(&list, "before");
    gui_listbox_set_column_width(&list, 60);
    expect_columns(&list, "w60");
    gui_listbox_press(&list, 5, false, false);
    expect_state(&list, "c", "a click on 5");
    key(&list, VK_RIGHT, false);
    key(&list, VK_RIGHT, false);
    key(&list, VK_DOWN, false);
    key(&list, VK_END, false);
    expect_state(&list, "c", "Right, Right, Down, End");
    expect_columns(&list, "after");
    key(&list, VK_LEFT, false);
    key(&list, VK_HOME, false);
    expect_state(&list, "c", "Left, Home");
    expect_columns(&list, "left");
}

/* s: LBS_SORT, 120 by 100 with a border: 6 rows. Two items' first letters are 0xE9 and 0xE4. */
static void q38_sorted(void)
{
    static GuiListBox list;
    static const char *const in[] = {"beta",
                                     "Alpha",
                                     "alpha",
                                     "_under",
                                     "10",
                                     "9",
                                     "Zeta",
                                     "\xE9"
                                     "clair",
                                     "a-b",
                                     "ab",
                                     "a b",
                                     "\xE4"
                                     "x",
                                     "B",
                                     "b"};
    const char *added = NULL;
    const char *sorted = NULL;
    char message[96];

    begin(&list, 16);
    gui_listbox_set_view(&list, 102, 96);
    for (uint32_t index = 0; index < sizeof(in) / sizeof(in[0]); index++) {
        uint32_t length = (uint32_t) strlen(in[index]);
        int32_t at = gui_listbox_insert(&list, gui_listbox_sorted_index(&list, in[index], length),
                                        in[index], length);
        const char *line = next_line(q38, &added, "Q38LBOX|added|");
        long want = 0;

        snprintf(message, sizeof(message), "item %u goes where Windows 95 put it",
                 (unsigned) index);
        host_expect(message, field(line, "|at=", &want) && want == at);
    }
    for (uint32_t index = 0; index < list.count; index++) {
        const char *line = next_line(q38, &sorted, "Q38LBOX|sorted|");
        char want[32];
        char got[32];
        uint32_t length = 0;
        const char *text = gui_listbox_text(&list, (int32_t) index, &length);

        for (uint32_t at = 0; at < length && at < sizeof(got) - 1; at++) {
            got[at] = (uint8_t) text[at] >= 0x80 ? '?' : text[at];
        }
        got[length < sizeof(got) - 1 ? length : sizeof(got) - 1] = '\0';
        snprintf(message, sizeof(message), "item %u is Windows 95's", (unsigned) index);
        host_expect(message, text_field(line, "|t=", want, sizeof(want)) && strcmp(want, got) == 0);
    }
    expect_answer("find_a", find(&list, -1, "a", false));
    expect_answer("find_A", find(&list, -1, "A", false));
    expect_answer("exact_ALPHA", find(&list, -1, "ALPHA", true));
    expect_answer("find_1_from9", find(&list, 9, "1", false));
    expect_answer("find_none", find(&list, -1, "q", false));
    expect_answer("insert", add(&list, 1, "zzz"));
    expect_answer("selstr", gui_listbox_select(&list, find(&list, -1, "b", false)));
    expect_state(&list, "s", "LB_SELECTSTRING");
}

/*
 * n: LBS_NOINTEGRALHEIGHT, 12 items, 120 by 97 with a border: 118 by 95,
 * then 79 once LB_SETHORIZONTALEXTENT shows its horizontal bar.
 */
static void q38_extent(void)
{
    static GuiListBox list;
    char want[32];
    char got[32];
    long maximum = 0;
    int32_t bar_max;
    int32_t page;
    int32_t bar_pos;

    begin(&list, 16);
    gui_listbox_set_view(&list, 118, 95);
    fill(&list, 'n', 12);

    expect_answer("itemh", gui_listbox_item_height(&list, 0));
    expect_answer("hext0", list.extent);
    gui_listbox_set_extent(&list, 400);
    expect_answer("hext", list.extent);
    host_expect("an extent past the client asks for a bar",
                gui_listbox_extent_bar(&list, &bar_max, &page, &bar_pos));

    const char *cursor = NULL;
    const char *line = next_line(q38, &cursor, "Q38LBOX|ngeom|");

    host_expect("the bar's range is Windows 95's",
                field(line, "|hmax=", &maximum) && maximum == bar_max);
    gui_listbox_set_view(&list, 118, 79);
    expect_answer("ifp_top", (int32_t) gui_listbox_item_from_point(&list, 10, 5));
    expect_answer("ifp_low", (int32_t) gui_listbox_item_from_point(&list, 10, 300));
    expect_answer("ifp_mid", (int32_t) gui_listbox_item_from_point(&list, 10, 40));
    expect_answer("settop3", gui_listbox_set_top(&list, 3));
    expect_answer("gettop", list.top);
    expect_answer("settop99", gui_listbox_set_top(&list, 99));
    expect_answer("gettop2", list.top);
    expect_answer("setitemh", gui_listbox_set_item_height(&list, 0, 20));
    expect_answer("itemh2", gui_listbox_item_height(&list, 0));

    RECT rect = gui_listbox_item_rect(&list, 4);

    cursor = NULL;
    line = next_line(q38, &cursor, "Q38LBOX|nrect|");
    snprintf(got, sizeof(got), "%d,%d,%d,%d", (int) rect.left, (int) rect.top, (int) rect.right,
             (int) rect.bottom);
    host_expect("item 4's place is Windows 95's",
                text_field(line, "|r4=", want, sizeof(want)) && strcmp(want, got) == 0);
    expect_answer("initstorage", gui_listbox_init_storage(&list, 10));
    expect_answer("setdata", gui_listbox_set_data(&list, 2, 0x1234));
    expect_answer("getdata", gui_listbox_data(&list, 2));
    expect_answer("getdata_bad", gui_listbox_data(&list, 50));
    expect_answer("textlen_bad", gui_listbox_text_length(&list, 50));
    expect_answer("setcur", gui_listbox_select(&list, 2));
    expect_answer("delete", gui_listbox_delete(&list, 2, NULL));
    expect_answer("cur_after", gui_listbox_current(&list));
}

/* Q39ODRAW's lv: values 5, 2, 4, 0, 3 and 1 added to a sorted box, each compared by its owner. */
typedef struct Asked
{
    uint32_t value;
    const char *cursor;
    bool same;
} Asked;

static int32_t compare_value(void *context, const GuiListBox *list, int32_t index)
{
    Asked *asked = context;
    const char *line = next_line(q39, &asked->cursor, "Q39ODRAW|ci|");
    long item = 0;
    long data = 0;
    uint32_t held = (uint32_t) gui_listbox_data(list, index);

    if (!field(line, "|i1=", &item) || item != index || !field(line, "|d1=0x", &data)) {
        asked->same = false;
    }
    /* The trace prints d1 in hexadecimal; these values are below 10, so they read the same. */
    if ((uint32_t) data != held) {
        asked->same = false;
    }

    return held > asked->value ? 1 : (held < asked->value ? -1 : 0);
}

static void q39_compared(void)
{
    static GuiListBox list;
    static const uint32_t values[] = {5, 2, 4, 0, 3, 1};
    Asked asked = {0, NULL, true};
    const char *answers = NULL;

    begin(&list, 16);
    gui_listbox_set_style(&list, GUI_LBS_OWNERDRAWVARIABLE);
    for (uint32_t index = 0; index < sizeof(values) / sizeof(values[0]); index++) {
        asked.value = values[index];

        int32_t at = gui_listbox_insert_data(
            &list, gui_listbox_sorted_position(&list, compare_value, &asked), values[index]);
        const char *line = next_line(q39, &answers, "Q39ODRAW|ans|f=lv_add|");
        long want = 0;

        host_expect("a value goes where Windows 95 put it",
                    field(line, "|r=", &want) && want == at);
    }
    host_expect("the items compared are Windows 95's, in its order", asked.same);
    host_expect("no question is left over", next_line(q39, &asked.cursor, "Q39ODRAW|ci|") == NULL);
}

/*
 * Q46PROV's plain box of apple, apricot, banana, blueberry, cherry and
 * coconut: each letter picks the first item from the top that starts with
 * it, with no prefix and no time: B L gives banana, C then O cherry.
 */
static void q46_letters(void)
{
    static GuiListBox list;
    static const char *const fruit[] = {"apple",     "apricot", "banana",
                                        "blueberry", "cherry",  "coconut"};
    static const char *const typed[] = {"bl", "ap", "co", "ba", "bl"};
    const char *cursor = NULL;

    begin(&list, 16);
    for (uint32_t index = 0; index < sizeof(fruit) / sizeof(fruit[0]); index++) {
        add(&list, -1, fruit[index]);
    }
    for (uint32_t round = 0; round < sizeof(typed) / sizeof(typed[0]); round++) {
        for (const char *letter = typed[round]; *letter != '\0'; letter++) {
            int32_t found = gui_listbox_find(&list, -1, letter, 1, false);

            if (found >= 0) {
                gui_listbox_select(&list, found);
            }
        }

        const char *line = next_line(q46, &cursor, "Q46PROV|ta|");
        long want = 0;

        host_expect("the letters leave the selection where Windows 95 did",
                    field(line, "|cur=", &want) && want == list.selection);
    }
}

void test_gui_listbox(void)
{
    static GuiListBox list;

    host_expect("the Q28DLG trace can be read", load_trace());

    begin(&list, Q28_ITEM_HEIGHT);
    gui_listbox_set_rows(&list, Q28_ROWS);
    list_api(&list);
    list_fill(&list);
    keys(&list);
    hits(&list);
    order();
    full();
    most();
    heights();
    sorted();
    dir_sorted();

    host_expect("the Q38LBOX trace can be read", load(Q38_PATH, q38, sizeof(q38)));
    host_expect("the Q39ODRAW trace can be read", load(Q39_PATH, q39, sizeof(q39)));
    host_expect("the Q46PROV trace can be read", load(Q46_PATH, q46, sizeof(q46)));
    q38_multiple();
    by_program();
    q38_extended();
    q38_columns();
    q38_sorted();
    q38_extent();
    q39_compared();
    q46_letters();
}
