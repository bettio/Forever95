/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The clipboard through Q22MEMO's steps: a box's copy offers 1, 16 and 7 and
 * is owned by the box; the probe's own text makes its window the owner; an
 * empty clipboard offers nothing and still has an owner, which hears of every
 * emptying. Then what Q22 could not show: one opener at a time, and the data
 * outliving its owner and an opener whose process ended; and the formats kept
 * as bytes (ADR-249): their order after the text's, a packed DIB offered as
 * its twin, a format put twice, memory that runs out, and an emptying and a
 * release that give every byte back.
 */

#include "host_test.h"

#include <string.h>

#include "gui_clipboard.h"

#define BOX 0x282U
#define PROBE 0x286U
#define OTHER 0x28AU

static GuiClipboard clipboard;
static char text_room[256];

static void put(uint32_t pid, uint32_t tid, const char *text, uint32_t length)
{
    char *bytes = gui_clipboard_begin_text(&clipboard, pid, tid);

    host_expect("the opener may write", bytes != NULL);
    if (bytes != NULL) {
        memcpy(bytes, text, length);
        gui_clipboard_end_text(&clipboard, length);
    }
}

static void test_copy(void)
{
    uint32_t old = 1;
    char out[32];

    gui_clipboard_init(&clipboard);
    gui_clipboard_set_text_room(&clipboard, text_room, sizeof(text_room));
    host_expect_u32("nothing offered at first", gui_clipboard_count(&clipboard), 0);
    host_expect_u32("no first format", gui_clipboard_next_format(&clipboard, 0), 0);

    host_expect("the box opens it", gui_clipboard_open(&clipboard, BOX, 1, 1));
    host_expect("the box empties it", gui_clipboard_empty(&clipboard, 1, 1, &old));
    host_expect_u32("there was no owner", old, 0);
    put(1, 1, "First", 5);
    host_expect("the box closes it", gui_clipboard_close(&clipboard, 1, 1));

    host_expect_u32("owned by the box", clipboard.owner, BOX);
    host_expect_u32("count 3", gui_clipboard_count(&clipboard), 3);
    host_expect_u32("enum 1", gui_clipboard_next_format(&clipboard, 0), GUI_CF_TEXT);
    host_expect_u32("enum 16", gui_clipboard_next_format(&clipboard, GUI_CF_TEXT), GUI_CF_LOCALE);
    host_expect_u32("enum 7", gui_clipboard_next_format(&clipboard, GUI_CF_LOCALE), GUI_CF_OEMTEXT);
    host_expect_u32("enum ends", gui_clipboard_next_format(&clipboard, GUI_CF_OEMTEXT), 0);
    host_expect("TEXT offered", gui_clipboard_available(&clipboard, GUI_CF_TEXT));
    host_expect("OEMTEXT offered", gui_clipboard_available(&clipboard, GUI_CF_OEMTEXT));
    host_expect("LOCALE offered", gui_clipboard_available(&clipboard, GUI_CF_LOCALE));
    host_expect("UNICODETEXT is not", !gui_clipboard_available(&clipboard, 13));

    host_expect_u32("the text and its NUL", gui_clipboard_size(&clipboard, GUI_CF_TEXT), 6);
    host_expect_u32("rendered", gui_clipboard_render(&clipboard, GUI_CF_TEXT, 0, out, sizeof(out)),
                    6);
    host_expect("the text", strcmp(out, "First") == 0);
    host_expect_u32("the locale's size", gui_clipboard_size(&clipboard, GUI_CF_LOCALE), 4);
    (void) gui_clipboard_render(&clipboard, GUI_CF_LOCALE, 0, out, sizeof(out));
    host_expect_u32("U.S. English", (uint8_t) out[0] | ((uint32_t) (uint8_t) out[1] << 8), 0x0409);
}

static void test_own_text(void)
{
    uint32_t old = 0;
    uint32_t before = clipboard.generation;

    host_expect("the probe opens it", gui_clipboard_open(&clipboard, PROBE, 1, 1));
    host_expect("the probe empties it", gui_clipboard_empty(&clipboard, 1, 1, &old));
    host_expect_u32("the box is told", old, BOX);
    host_expect("emptying is a change", clipboard.generation != before);
    put(1, 1, "a\nb\r\nc", 6);
    host_expect("closed", gui_clipboard_close(&clipboard, 1, 1));
    host_expect_u32("owned by the probe", clipboard.owner, PROBE);
    host_expect_u32("kept as is", clipboard.length, 6);

    host_expect("not open, not closed again", !gui_clipboard_close(&clipboard, 1, 1));
    host_expect("not open, not emptied", !gui_clipboard_empty(&clipboard, 1, 1, &old));
    host_expect("not open, nothing written", gui_clipboard_begin_text(&clipboard, 1, 1) == NULL);

    /* empty_paste: the owner empties it itself, and is told so. */
    host_expect("opened", gui_clipboard_open(&clipboard, PROBE, 1, 1));
    host_expect("emptied", gui_clipboard_empty(&clipboard, 1, 1, &old));
    host_expect_u32("the probe told of its own emptying", old, PROBE);
    host_expect("closed again", gui_clipboard_close(&clipboard, 1, 1));
    host_expect_u32("count 0", gui_clipboard_count(&clipboard), 0);
    host_expect_u32("enum empty", gui_clipboard_next_format(&clipboard, 0), 0);
    host_expect("TEXT gone", !gui_clipboard_available(&clipboard, GUI_CF_TEXT));
    host_expect_u32("still owned", clipboard.owner, PROBE);
}

static void test_openers(void)
{
    char out[8];

    gui_clipboard_init(&clipboard);
    gui_clipboard_set_text_room(&clipboard, text_room, sizeof(text_room));
    host_expect("one thread opens it", gui_clipboard_open(&clipboard, BOX, 1, 1));
    host_expect("the same thread again", gui_clipboard_open(&clipboard, BOX, 1, 1));
    host_expect("another thread may not", !gui_clipboard_open(&clipboard, OTHER, 2, 3));
    host_expect("nor close it", !gui_clipboard_close(&clipboard, 2, 3));
    put(1, 1, "\xE9t\xE9", 3);

    /* A NUL ends the text even when the block went on. */
    host_expect("written again", gui_clipboard_begin_text(&clipboard, 1, 1) != NULL);
    memcpy(clipboard.text, "ab\0cd", 5);
    gui_clipboard_end_text(&clipboard, 5);
    host_expect_u32("up to the NUL", clipboard.length, 2);
    put(1, 1, "\xE9t\xE9", 3);

    gui_clipboard_forget_process(&clipboard, 1);
    host_expect("an ended opener closes it", !clipboard.open);
    host_expect("the other thread opens it", gui_clipboard_open(&clipboard, OTHER, 2, 3));
    (void) gui_clipboard_render(&clipboard, GUI_CF_OEMTEXT, 0, out, sizeof(out));
    host_expect_u32("OEMTEXT is 437", (uint8_t) out[0], 0x82);
    host_expect_u32("ASCII unchanged", (uint8_t) out[1], 't');
    host_expect_u32("NUL ended", (uint8_t) out[3], 0);
    host_expect_u32("a short buffer is filled",
                    gui_clipboard_render(&clipboard, GUI_CF_TEXT, 0, out, 2), 2);
    host_expect_u32("the rest from an offset",
                    gui_clipboard_render(&clipboard, GUI_CF_OEMTEXT, 2, out, sizeof(out)), 2);
    host_expect_u32("converted there too", (uint8_t) out[0], 0x82);
    host_expect_u32("nothing past the end",
                    gui_clipboard_render(&clipboard, GUI_CF_TEXT, 4, out, sizeof(out)), 0);

    clipboard.owner = BOX;
    gui_clipboard_forget_window(&clipboard, BOX);
    host_expect_u32("a destroyed owner owns nothing", clipboard.owner, 0);
    host_expect("its data stays", gui_clipboard_available(&clipboard, GUI_CF_TEXT));
    gui_clipboard_forget_window(&clipboard, OTHER);
    host_expect_u32("the opener's window is gone", clipboard.open_hwnd, 0);
    host_expect("but its thread still has it open", clipboard.open);
}

#define PRIVATE_FORMAT 0xC123U

/*
 * The window system's memory as the clipboard takes and gives it: a place of
 * 64 bytes for each of four formats, and 64 bytes to share among them.
 */
#define ROOM_PLACES 4U
#define ROOM_BUDGET 64U

static uint8_t places[ROOM_PLACES][64];
static bool places_taken[ROOM_PLACES];
static uint32_t budget;

static uint8_t *take_room(void *context, uint32_t size)
{
    (void) context;
    if (size > budget || size > sizeof(places[0])) {
        return NULL;
    }
    for (uint32_t index = 0; index < ROOM_PLACES; index++) {
        if (!places_taken[index]) {
            places_taken[index] = true;
            budget -= size;
            return places[index];
        }
    }

    return NULL;
}

static void give_room(void *context, uint8_t *bytes, uint32_t size)
{
    (void) context;
    for (uint32_t index = 0; index < ROOM_PLACES; index++) {
        if (places[index] == bytes && places_taken[index]) {
            places_taken[index] = false;
            budget += size;
        }
    }
}

static uint32_t places_held(void)
{
    uint32_t held = 0;

    for (uint32_t index = 0; index < ROOM_PLACES; index++) {
        held += places_taken[index] ? 1U : 0U;
    }

    return held;
}

static const char filler[60];

static bool put_bytes(uint32_t format, const char *bytes, uint32_t length)
{
    uint8_t *place = gui_clipboard_begin_bytes(&clipboard, 1, 1, format, length);

    if (place == NULL) {
        return false;
    }
    memcpy(place, bytes, length);
    gui_clipboard_end_bytes(&clipboard, format, length);

    return true;
}

static void test_bytes(void)
{
    uint32_t old = 0;
    uint32_t length = 0;
    char out[8];

    GuiClipboardMemory memory = {take_room, give_room, NULL};

    budget = ROOM_BUDGET;
    gui_clipboard_init(&clipboard);
    gui_clipboard_set_text_room(&clipboard, text_room, sizeof(text_room));
    gui_clipboard_set_memory(&clipboard, &memory);
    host_expect("not open: no place", gui_clipboard_begin_bytes(&clipboard, 1, 1, 8, 4) == NULL);
    host_expect("opened", gui_clipboard_open(&clipboard, BOX, 1, 1));
    host_expect("emptied", gui_clipboard_empty(&clipboard, 1, 1, &old));
    host_expect("another thread: no place",
                gui_clipboard_begin_bytes(&clipboard, 2, 3, GUI_CF_DIB, 4) == NULL);

    host_expect("a private format", put_bytes(PRIVATE_FORMAT, "abc", 3));
    host_expect("a DIB", put_bytes(GUI_CF_DIB, "dib!", 4));
    put(1, 1, "T", 1);
    host_expect_u32("text, its two, the formats, the twin", gui_clipboard_count(&clipboard), 6);
    host_expect_u32("the text first", gui_clipboard_next_format(&clipboard, 0), GUI_CF_TEXT);
    host_expect_u32("then the formats in order",
                    gui_clipboard_next_format(&clipboard, GUI_CF_OEMTEXT), PRIVATE_FORMAT);
    host_expect_u32("the DIB", gui_clipboard_next_format(&clipboard, PRIVATE_FORMAT), GUI_CF_DIB);
    host_expect_u32("its bitmap last", gui_clipboard_next_format(&clipboard, GUI_CF_DIB),
                    GUI_CF_BITMAP);
    host_expect_u32("the end", gui_clipboard_next_format(&clipboard, GUI_CF_BITMAP), 0);
    host_expect("the bitmap offered", gui_clipboard_available(&clipboard, GUI_CF_BITMAP));
    host_expect("no palette", !gui_clipboard_available(&clipboard, GUI_CF_PALETTE));
    host_expect_u32("the private size", gui_clipboard_size(&clipboard, PRIVATE_FORMAT), 3);
    host_expect_u32("the bitmap reads as the DIB", gui_clipboard_size(&clipboard, GUI_CF_BITMAP),
                    4);
    host_expect_u32("rendered from an offset",
                    gui_clipboard_render(&clipboard, GUI_CF_BITMAP, 1, out, sizeof(out)), 3);
    host_expect("the DIB's bytes", memcmp(out, "ib!", 3) == 0);
    host_expect_u32("the text kept apart", gui_clipboard_size(&clipboard, GUI_CF_TEXT), 2);

    host_expect("put again", put_bytes(PRIVATE_FORMAT, "wxyz", 4));
    host_expect_u32("still in its place", gui_clipboard_next_format(&clipboard, GUI_CF_OEMTEXT),
                    PRIVATE_FORMAT);
    host_expect("the new bytes",
                gui_clipboard_bytes(&clipboard, PRIVATE_FORMAT, &length) != NULL && length == 4);
    host_expect_u32("the old bytes given back", places_held(), 2);
    host_expect("a block there is no memory for",
                !put_bytes(GUI_CF_PALETTE, filler, sizeof(filler)));
    host_expect("nothing put", !gui_clipboard_available(&clipboard, GUI_CF_PALETTE));
    host_expect("begun, then abandoned",
                gui_clipboard_begin_bytes(&clipboard, 1, 1, GUI_CF_PALETTE, 8) != NULL);
    gui_clipboard_abandon_bytes(&clipboard);
    host_expect_u32("its place given back", places_held(), 2);

    uint32_t generation = clipboard.generation;

    host_expect("emptied again", gui_clipboard_empty(&clipboard, 1, 1, &old));
    host_expect_u32("nothing offered", gui_clipboard_count(&clipboard), 0);
    host_expect("a new generation", clipboard.generation != generation);
    host_expect_u32("every place given back", places_held(), 0);
    host_expect_u32("all the memory", budget, ROOM_BUDGET);
    host_expect("room again", put_bytes(GUI_CF_PALETTE, filler, sizeof(filler)));
    host_expect("a bitmap", put_bytes(GUI_CF_BITMAP, "bm", 2));
    host_expect_u32("its DIB offered after it",
                    gui_clipboard_next_format(&clipboard, GUI_CF_BITMAP), GUI_CF_DIB);
    host_expect_u32("and nothing after that", gui_clipboard_next_format(&clipboard, GUI_CF_DIB), 0);

    generation = clipboard.generation;
    gui_clipboard_release(&clipboard);
    host_expect_u32("released: nothing offered", gui_clipboard_count(&clipboard), 0);
    host_expect_u32("released: every place given back", places_held(), 0);
    host_expect_u32("released: all the memory", budget, ROOM_BUDGET);
    host_expect("released: a new generation", clipboard.generation != generation);
}

/* The text's room, taken at boot: none refuses text, and text past it is cut to fit. */
static void test_text_room(void)
{
    uint32_t old = 0;
    char *room;

    gui_clipboard_init(&clipboard);
    host_expect("opened", gui_clipboard_open(&clipboard, BOX, 1, 1));
    host_expect("with no room, nowhere to write",
                gui_clipboard_begin_text(&clipboard, 1, 1) == NULL);
    host_expect("closed", gui_clipboard_close(&clipboard, 1, 1));

    gui_clipboard_set_text_room(&clipboard, text_room, sizeof(text_room));
    host_expect("opened again", gui_clipboard_open(&clipboard, BOX, 1, 1));
    host_expect("emptied", gui_clipboard_empty(&clipboard, 1, 1, &old));
    room = gui_clipboard_begin_text(&clipboard, 1, 1);
    host_expect("the room to write in", room == text_room);
    memset(text_room, 'x', sizeof(text_room));
    gui_clipboard_end_text(&clipboard, sizeof(text_room) + 10);
    host_expect_u32("cut to the room, its NUL kept", clipboard.length, sizeof(text_room) - 1);
    host_expect("ended there", text_room[sizeof(text_room) - 1] == '\0');
}

void test_gui_clipboard(void)
{
    test_copy();
    test_own_text();
    test_openers();
    test_bytes();
    test_text_room();
}
