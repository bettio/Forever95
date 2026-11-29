/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "folder_text.h"

/* The first-open size's grid and bounds (SV4:105-119; R11:2109-2121). */
#define FIRST_CELL 75
#define FIRST_EXTRA_WIDTH 40
#define FIRST_EXTRA_HEIGHT 69
#define FIRST_MIN_WIDTH 210
#define FIRST_MAX_WIDTH 424
#define FIRST_MIN_HEIGHT 201
#define FIRST_MAX_HEIGHT 340

/* Where the next unit starts: 1000 of the one before, as "0.97KB" for 1000 bytes shows. */
#define ATTRIBUTE_HIDDEN 0x02U
#define ATTRIBUTE_DIRECTORY 0x10U
#define UNIT_STEP 1000U
#define UNIT_SIZE 1024U

static uint32_t put_text(char *out, uint32_t at, const char *text)
{
    while (*text != '\0' && at + 1 < FOLDER_TEXT_SIZE) {
        out[at++] = *text++;
    }
    out[at] = '\0';

    return at;
}

static uint32_t put_number(char *out, uint32_t at, uint32_t value, uint32_t width)
{
    char digits[12];
    uint32_t count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0 || count < width);
    while (count != 0 && at + 1 < FOLDER_TEXT_SIZE) {
        out[at++] = digits[--count];
    }
    out[at] = '\0';

    return at;
}

/* A hundredth-unit value with three significant digits, truncated: d.dd, dd.d or ddd. */
static uint32_t put_three(char *out, uint32_t at, uint32_t hundredths)
{
    if (hundredths < 1000) {
        at = put_number(out, at, hundredths / 100, 1);
        at = put_text(out, at, ".");
        return put_number(out, at, hundredths % 100, 2);
    }
    if (hundredths < 10000) {
        at = put_number(out, at, hundredths / 100, 1);
        at = put_text(out, at, ".");
        return put_number(out, at, hundredths % 100 / 10, 1);
    }

    return put_number(out, at, hundredths / 100, 1);
}

void folder_text_size(uint32_t low, uint32_t high, char out[FOLDER_TEXT_SIZE])
{
    uint32_t kilobytes = (high << 22) | (low >> 10);
    uint32_t at = 0;

    out[0] = '\0';
    if (high == 0 && low < UNIT_STEP) {
        at = put_number(out, at, low, 1);
        put_text(out, at, " bytes");
        return;
    }
    if (high == 0 && low < UNIT_STEP * UNIT_SIZE) {
        at = put_three(out, at, low * 100 / UNIT_SIZE);
        put_text(out, at, "KB");
        return;
    }
    if (kilobytes < UNIT_STEP * UNIT_SIZE) {
        at = put_three(out, at, kilobytes * 100 / UNIT_SIZE);
        put_text(out, at, "MB");
        return;
    }

    uint32_t megabytes = kilobytes >> 10;

    at = put_three(out, at, megabytes * 100 / UNIT_SIZE);
    put_text(out, at, "GB");
}

void folder_text_kilobytes(uint32_t low, uint32_t high, char out[FOLDER_TEXT_SIZE])
{
    uint32_t kilobytes = ((high << 22) | (low >> 10)) + ((low & (UNIT_SIZE - 1)) != 0 ? 1 : 0);
    char digits[12];
    uint32_t count = 0;
    uint32_t at = 0;

    do {
        digits[count++] = (char) ('0' + kilobytes % 10);
        kilobytes /= 10;
    } while (kilobytes != 0);
    while (count != 0) {
        out[at++] = digits[--count];
        if (count != 0 && count % 3 == 0) {
            out[at++] = ',';
        }
    }
    out[at] = '\0';
    put_text(out, at, "KB");
}

void folder_text_date(uint32_t year, uint32_t month, uint32_t day, uint32_t hour, uint32_t minute,
                      char out[FOLDER_TEXT_SIZE])
{
    uint32_t at = 0;
    uint32_t twelve = hour % 12 == 0 ? 12 : hour % 12;

    out[0] = '\0';
    at = put_number(out, at, month, 1);
    at = put_text(out, at, "/");
    at = put_number(out, at, day, 1);
    at = put_text(out, at, "/");
    at = put_number(out, at, year % 100, 2);
    at = put_text(out, at, " ");
    at = put_number(out, at, twelve, 1);
    at = put_text(out, at, ":");
    at = put_number(out, at, minute, 2);
    put_text(out, at, hour < 12 ? " AM" : " PM");
}

void folder_text_objects(uint32_t count, uint32_t hidden, bool selected,
                         char out[FOLDER_TEXT_SIZE])
{
    uint32_t at = 0;

    out[0] = '\0';
    at = put_number(out, at, count, 1);
    at = put_text(out, at, selected ? " object(s) selected" : " object(s)");
    if (!selected && hidden != 0) {
        at = put_text(out, at, " (plus ");
        at = put_number(out, at, hidden, 1);
        put_text(out, at, " hidden)");
    }
}

static int32_t clamp(int32_t value, int32_t least, int32_t most)
{
    return value < least ? least : value > most ? most : value;
}

void folder_text_first_size(uint32_t items, int32_t *width, int32_t *height)
{
    uint32_t columns = 0;
    uint32_t rows;

    while (columns * columns < items) {
        columns++;
    }
    rows = columns != 0 ? (items + columns - 1) / columns : 0;
    *width = clamp((int32_t) (FIRST_CELL * columns + FIRST_EXTRA_WIDTH), FIRST_MIN_WIDTH,
                   FIRST_MAX_WIDTH);
    *height = clamp((int32_t) (FIRST_CELL * rows + FIRST_EXTRA_HEIGHT), FIRST_MIN_HEIGHT,
                    FIRST_MAX_HEIGHT);
}

bool folder_text_hidden(const char *name, uint32_t attributes)
{
    static const char *const types[] = {"dll", "sys", "vxd", "386", "drv"};
    const char *dot = 0;

    if ((attributes & ATTRIBUTE_HIDDEN) != 0) {
        return true;
    }
    if ((attributes & ATTRIBUTE_DIRECTORY) != 0) {
        return false;
    }
    for (const char *at = name; *at != '\0'; at++) {
        if (*at == '.') {
            dot = at;
        }
    }
    for (uint32_t type = 0; dot != 0 && type < sizeof(types) / sizeof(types[0]); type++) {
        uint32_t index = 0;

        while (index < 3 && (dot[1 + index] | 0x20) == types[type][index]) {
            index++;
        }
        if (index == 3 && dot[4] == '\0') {
            return true;
        }
    }

    return false;
}

typedef struct
{
    uint32_t id;
    const char *text;
} FolderHelp;

/*
 * By the ids of Explorer's menus (SW11, SW12, SW18): the rows a folder window
 * has but an item's verbs, whose ids depend on the item.
 */
static const FolderHelp helps[] = {
    {28688, "Makes a shortcut to the selected item."},
    {28689, "Moves the selected items to the Recycle Bin."},
    {28690, "Gives the selected item a new name."},
    {28691, "Shows the selected item's properties."},
    {28696, "Takes the selected items away, to be pasted elsewhere."},
    {28697, "Copies the selected items, to be pasted elsewhere."},
    {28698, "Puts here what was cut or copied."},
    {28699, "Takes back the last change."},
    {28700, "Puts here shortcuts to what was copied."},
    {28705, "Selects every item in the window."},
    {28706, "Selects the items not selected, and only those."},
    {28713, "Shows the items as large icons."},
    {28714, "Shows the items as small icons."},
    {28715, "Shows the items in columns of names."},
    {28716, "Shows each item's name, size, type and date."},
    {28721, "Keeps the icons arranged."},
    {28722, "Puts each icon on the nearest place of the grid."},
    {28737, "Opens Help."},
    {29232, "Arranges the icons in this order."},
    {29233, "Arranges the icons in this order."},
    {29234, "Arranges the icons in this order."},
    {29235, "Arranges the icons in this order."},
    {30728, "Formats the selected disk."},
    {30736, "Makes a shortcut to the selected item."},
    {30737, "Moves the selected items to the Recycle Bin."},
    {30738, "Gives the selected item a new name."},
    {30739, "Shows the selected item's properties."},
    {30744, "Takes the selected items away, to be pasted elsewhere."},
    {30745, "Copies the selected items, to be pasted elsewhere."},
    {30755, "Formats the selected disk."},
    {30793, "Makes a new folder here."},
    {30794, "Makes a new, empty text document here."},
    {40993, "Closes the window."},
    {41058, "Shows or hides the toolbar."},
    {41059, "Shows or hides the status bar."},
    {41060, "Changes how the window shows things."},
    {41061, "Reads the folder again."},
    {41218, "Shows the version of Windows."},
};

const char *folder_text_help(uint32_t id)
{
    for (uint32_t index = 0; index < sizeof(helps) / sizeof(helps[0]); index++) {
        if (helps[index].id == id) {
            return helps[index].text;
        }
    }

    return "";
}
