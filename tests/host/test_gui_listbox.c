/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The list box's items and view, replayed through Q28DLG's list_api and
 * list_fill phases and held to what Windows 95 answered there, read from the
 * trace itself (w95tests/REF/OSR2/RESULTS/AUTO/Q28DLG.TXT): its lb, lbtext
 * and lbview lines, in the probe's order. Then what the trace cannot show:
 * a full box, text kept in order through inserts and deletes, the keys, and
 * hits.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gui_listbox.h"

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q28DLG.TXT"

#define VK_PRIOR 0x21U
#define VK_NEXT 0x22U
#define VK_END 0x23U
#define VK_HOME 0x24U
#define VK_UP 0x26U
#define VK_DOWN 0x28U

/* Q28DLG's box: 13-pixel rows, four of them once the dialog's font came. */
#define Q28_ITEM_HEIGHT 13
#define Q28_ROWS 4

static char trace[262144];

static bool load_trace(void)
{
    FILE *file = fopen(TRACE_PATH, "rb");

    if (file == NULL) {
        return false;
    }

    size_t size = fread(trace, 1, sizeof(trace) - 1, file);

    trace[size] = '\0';
    fclose(file);

    return size > 0 && size < sizeof(trace) - 1;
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

    gui_listbox_init(&list, Q28_ITEM_HEIGHT);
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

/* A box takes no more items than it holds, nor text past its room. */
static void full(void)
{
    static GuiListBox list;
    static char big[GUI_LISTBOX_TEXT_SIZE];

    gui_listbox_init(&list, Q28_ITEM_HEIGHT);
    for (uint32_t index = 0; index < GUI_LISTBOX_ITEMS; index++) {
        add(&list, -1, "x");
    }
    host_expect("one more item is LB_ERRSPACE", add(&list, -1, "x") == GUI_LB_ERRSPACE);

    gui_listbox_reset(&list);
    memset(big, 'a', sizeof(big));
    host_expect("text that fills it fits",
                gui_listbox_insert(&list, -1, big, GUI_LISTBOX_TEXT_SIZE) == 0);
    host_expect("one more byte is LB_ERRSPACE", add(&list, -1, "b") == GUI_LB_ERRSPACE);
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
}

/* A sorted box puts each item after every one that does not sort after it, case ignored. */
static void sorted(void)
{
    static GuiListBox list;
    static const char *const fruit[] = {"pear", "apple", "Banana", "cherry", "apricot", "berry"};
    static const char *const want[] = {"apple", "apricot", "Banana", "berry", "cherry", "pear"};

    gui_listbox_init(&list, Q28_ITEM_HEIGHT);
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
    host_expect_u32("an equal one goes after its twin",
                    (uint32_t) gui_listbox_sorted_index(&list, "APPLE", 5), 1);
}

void test_gui_listbox(void)
{
    static GuiListBox list;

    host_expect("the Q28DLG trace can be read", load_trace());

    gui_listbox_init(&list, Q28_ITEM_HEIGHT);
    gui_listbox_set_rows(&list, Q28_ROWS);
    list_api(&list);
    list_fill(&list);
    keys(&list);
    hits(&list);
    order();
    full();
    heights();
    sorted();
}
