/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "sort.h"

#include <stddef.h>

/*
 * Every byte has a weight of one of three kinds. A weighted byte has a
 * primary weight (the letter, digit or symbol it is), a secondary one (its
 * accent) and a tertiary one (its case). A special byte, the hyphen and the
 * apostrophe of the word sort, weighs nothing until two texts are otherwise
 * equal. An ignored byte, a control or an unassigned code, never counts.
 *
 * Measured on Windows 95 (Q25NLS): symbols before digits before letters, an
 * accented letter on its plain one but after it, lower case before upper,
 * hyphens and apostrophes breaking ties only. The order of symbols among
 * themselves and of accents among themselves is Windows NT's as far as it
 * is known here (PROVISIONAL), and ligatures sort on their first letter
 * rather than as two (PROVISIONAL).
 */
typedef enum
{
    SortKindIgnored,
    SortKindSpecial,
    SortKindWeighted
} sort_kind_t;

typedef struct SortWeight
{
    uint8_t kind;
    uint8_t secondary;
    uint8_t tertiary;
    uint8_t special;
    uint16_t primary;
} SortWeight;

#define SYMBOL_FIRST 1U
#define DIGIT_FIRST 200U
#define LETTER_FIRST 300U
/* Thorn and mu come after z. */
#define LETTER_THORN (LETTER_FIRST + 26U * 2U)
#define LETTER_MU (LETTER_THORN + 2U)

/* Accents, as secondary weights; 0 is none. */
enum
{
    AccentNone,
    AccentAcute,
    AccentGrave,
    AccentCircumflex,
    AccentTilde,
    AccentDiaeresis,
    AccentRing,
    AccentCedilla,
    AccentStroke,
    AccentCaron,
    AccentLigature,
    AccentHook,
    AccentOrdinal,
    AccentSuperscript
};

#define SORT_CHUNK 64U

typedef struct AccentedLetter
{
    uint8_t byte;
    char base;
    uint8_t accent;
} AccentedLetter;

/* The symbols in order. Whitespace first, then ASCII's, then 1252's. */
static const uint8_t symbols[] = {
    0x09, 0x0A, 0x0B, 0x0C, 0x0D, ' ',  0xA0, '!',  '"',  '#',  '$',  '%',  '&',  '(',
    ')',  '*',  ',',  '.',  '/',  ':',  ';',  '?',  '@',  '[',  '\\', ']',  '^',  '_',
    '`',  '{',  '|',  '}',  '~',  0xA1, 0xA6, 0xA8, 0xAF, 0xB4, 0xB8, 0xBF, 0x88, 0x98,
    0x91, 0x92, 0x82, 0x93, 0x94, 0x84, 0x8B, 0x9B, 0x96, 0x97, 0x95, 0x85, 0x86, 0x87,
    0x89, 0xB6, 0xA7, 0xA9, 0xAE, 0x99, 0xB0, 0xB7, 0xA2, 0xA3, 0xA4, 0xA5, '+',  0xB1,
    0xAB, 0xBB, '<',  '=',  '>',  0xAC, 0xD7, 0xF7, 0xBC, 0xBD, 0xBE,
};

/* 1252's letters beyond ASCII, upper case where the base is. */
static const AccentedLetter accented[] = {
    {0x83, 'f', AccentHook},       {0x8A, 'S', AccentCaron},     {0x8C, 'O', AccentLigature},
    {0x8E, 'Z', AccentCaron},      {0x9A, 's', AccentCaron},     {0x9C, 'o', AccentLigature},
    {0x9E, 'z', AccentCaron},      {0x9F, 'Y', AccentDiaeresis}, {0xAA, 'a', AccentOrdinal},
    {0xBA, 'o', AccentOrdinal},    {0xC0, 'A', AccentGrave},     {0xC1, 'A', AccentAcute},
    {0xC2, 'A', AccentCircumflex}, {0xC3, 'A', AccentTilde},     {0xC4, 'A', AccentDiaeresis},
    {0xC5, 'A', AccentRing},       {0xC6, 'A', AccentLigature},  {0xC7, 'C', AccentCedilla},
    {0xC8, 'E', AccentGrave},      {0xC9, 'E', AccentAcute},     {0xCA, 'E', AccentCircumflex},
    {0xCB, 'E', AccentDiaeresis},  {0xCC, 'I', AccentGrave},     {0xCD, 'I', AccentAcute},
    {0xCE, 'I', AccentCircumflex}, {0xCF, 'I', AccentDiaeresis}, {0xD0, 'D', AccentStroke},
    {0xD1, 'N', AccentTilde},      {0xD2, 'O', AccentGrave},     {0xD3, 'O', AccentAcute},
    {0xD4, 'O', AccentCircumflex}, {0xD5, 'O', AccentTilde},     {0xD6, 'O', AccentDiaeresis},
    {0xD8, 'O', AccentStroke},     {0xD9, 'U', AccentGrave},     {0xDA, 'U', AccentAcute},
    {0xDB, 'U', AccentCircumflex}, {0xDC, 'U', AccentDiaeresis}, {0xDD, 'Y', AccentAcute},
    {0xDF, 's', AccentLigature},
};

static SortWeight table[256];
static bool table_ready;

static void set_letter(uint8_t byte, char base, uint8_t accent)
{
    bool upper = base >= 'A' && base <= 'Z';
    char lower = upper ? (char) (base - 'A' + 'a') : base;

    table[byte].kind = SortKindWeighted;
    table[byte].primary = (uint16_t) (LETTER_FIRST + (uint32_t) (lower - 'a') * 2U);
    table[byte].secondary = accent;
    table[byte].tertiary = upper ? 1U : 0U;
}

static void build_table(void)
{
    for (uint32_t index = 0; index < sizeof(symbols); index++) {
        table[symbols[index]].kind = SortKindWeighted;
        table[symbols[index]].primary = (uint16_t) (SYMBOL_FIRST + index);
    }
    for (uint32_t digit = 0; digit < 10; digit++) {
        table['0' + digit].kind = SortKindWeighted;
        table['0' + digit].primary = (uint16_t) (DIGIT_FIRST + digit);
    }
    table[0xB9] = table['1'];
    table[0xB2] = table['2'];
    table[0xB3] = table['3'];
    table[0xB9].secondary = table[0xB2].secondary = table[0xB3].secondary = AccentSuperscript;

    for (char letter = 'a'; letter <= 'z'; letter++) {
        set_letter((uint8_t) letter, letter, AccentNone);
        set_letter((uint8_t) (letter - 'a' + 'A'), (char) (letter - 'a' + 'A'), AccentNone);
    }
    for (uint32_t index = 0; index < sizeof(accented) / sizeof(accented[0]); index++) {
        const AccentedLetter *letter = &accented[index];

        set_letter(letter->byte, letter->base, letter->accent);
        /* 1252's lower-case accented letters sit 0x20 above their capitals. */
        if (letter->byte >= 0xC0 && letter->byte <= 0xDD) {
            set_letter((uint8_t) (letter->byte + 0x20U), (char) (letter->base - 'A' + 'a'),
                       letter->accent);
        }
    }
    set_letter(0xFF, 'y', AccentDiaeresis);

    table[0xDE].kind = table[0xFE].kind = SortKindWeighted;
    table[0xDE].primary = table[0xFE].primary = LETTER_THORN;
    table[0xDE].tertiary = 1;
    table[0xB5].kind = SortKindWeighted;
    table[0xB5].primary = LETTER_MU;

    table['-'].kind = SortKindSpecial;
    table['-'].special = 1;
    table['\''].kind = SortKindSpecial;
    table['\''].special = 2;
    table[0xAD].kind = SortKindSpecial;
    table[0xAD].special = 3;

    table_ready = true;
}

/* What a byte weighs under the flags: the string sort makes the specials symbols. */
static SortWeight weight_of(uint8_t byte, uint32_t flags)
{
    SortWeight weight;

    if (!table_ready) {
        build_table();
    }
    weight = table[byte];

    if (weight.kind == SortKindSpecial && (flags & SORT_STRING_SORT) != 0) {
        weight.kind = SortKindWeighted;
        weight.primary = (uint16_t) (SYMBOL_FIRST + sizeof(symbols) + weight.special);
    }
    if ((flags & SORT_IGNORE_SYMBOLS) != 0 &&
        (weight.kind == SortKindSpecial ||
         (weight.kind == SortKindWeighted && weight.primary < DIGIT_FIRST))) {
        weight.kind = SortKindIgnored;
    }

    return weight;
}

typedef struct Cursor
{
    const SortText *text;
    uint32_t index;
    uint32_t chunk_start;
    uint32_t chunk_count;
    bool failed;
    uint8_t chunk[SORT_CHUNK];
} Cursor;

static void cursor_start(Cursor *cursor, const SortText *text)
{
    cursor->text = text;
    cursor->index = 0;
    cursor->chunk_start = 0;
    cursor->chunk_count = 0;
    cursor->failed = false;
}

static bool cursor_byte(Cursor *cursor, uint8_t *out)
{
    uint32_t index = cursor->index;

    if (index < cursor->chunk_start || index >= cursor->chunk_start + cursor->chunk_count) {
        uint32_t count = cursor->text->length - index;

        if (count > SORT_CHUNK) {
            count = SORT_CHUNK;
        }
        if (!cursor->text->read(cursor->text->context, index, cursor->chunk, count)) {
            cursor->failed = true;
            return false;
        }
        cursor->chunk_start = index;
        cursor->chunk_count = count;
    }
    *out = cursor->chunk[index - cursor->chunk_start];

    return true;
}

/* The next byte of a kind, its weight and where it is; false at the end or on a read failing. */
static bool cursor_next(Cursor *cursor, uint32_t flags, uint8_t kind, SortWeight *weight,
                        uint32_t *position)
{
    while (cursor->index < cursor->text->length) {
        uint8_t byte;

        if (!cursor_byte(cursor, &byte)) {
            return false;
        }
        *weight = weight_of(byte, flags);
        *position = cursor->index;
        cursor->index++;
        if (weight->kind == kind) {
            return true;
        }
    }

    return false;
}

typedef enum
{
    LevelPrimary,
    LevelSecondary,
    LevelTertiary,
    LevelSpecial
} sort_level_t;

static uint32_t level_value(const SortWeight *weight, uint32_t position, sort_level_t level)
{
    switch (level) {
    case LevelPrimary:
        return weight->primary;
    case LevelSecondary:
        return weight->secondary;
    case LevelTertiary:
        return weight->tertiary;
    default:
        /* An earlier special sorts first, then the lighter one. */
        return (position << 8) | weight->special;
    }
}

static sort_result_t compare_level(const SortText *first, const SortText *second, uint32_t flags,
                                   sort_level_t level)
{
    uint8_t kind = level == LevelSpecial ? SortKindSpecial : SortKindWeighted;
    Cursor left;
    Cursor right;

    cursor_start(&left, first);
    cursor_start(&right, second);

    for (;;) {
        SortWeight left_weight;
        SortWeight right_weight;
        uint32_t left_position;
        uint32_t right_position;
        bool left_more = cursor_next(&left, flags, kind, &left_weight, &left_position);
        bool right_more = cursor_next(&right, flags, kind, &right_weight, &right_position);

        if (left.failed || right.failed) {
            return SortUnreadable;
        }
        if (!left_more || !right_more) {
            if (left_more == right_more) {
                return SortEqual;
            }
            return left_more ? SortGreater : SortLess;
        }

        uint32_t left_value = level_value(&left_weight, left_position, level);
        uint32_t right_value = level_value(&right_weight, right_position, level);

        if (left_value != right_value) {
            return left_value < right_value ? SortLess : SortGreater;
        }
    }
}

sort_result_t sort_compare(const SortText *first, const SortText *second, uint32_t flags)
{
    static const sort_level_t levels[] = {LevelPrimary, LevelSecondary, LevelTertiary,
                                          LevelSpecial};

    for (uint32_t index = 0; index < sizeof(levels) / sizeof(levels[0]); index++) {
        sort_level_t level = levels[index];
        sort_result_t result;

        if ((level == LevelSecondary && (flags & SORT_IGNORE_NONSPACE) != 0) ||
            (level == LevelTertiary && (flags & SORT_IGNORE_CASE) != 0)) {
            continue;
        }
        result = compare_level(first, second, flags, level);
        if (result != SortEqual) {
            return result;
        }
    }

    return SortEqual;
}

/*
 * Windows' script and weight for each letter, a to z (Latin is script 0x0E).
 * Q53GAME's key for "Abéz" holds a, b, e and z; the rest are Windows NT's
 * values as far as they are known here (PROVISIONAL), and so are digits
 * (script 0x0C) and symbols (script 0x07, in this table's order).
 */
#define SCRIPT_SYMBOL 0x07U
#define SCRIPT_DIGIT 0x0CU
#define SCRIPT_LATIN 0x0EU
#define KEY_SEPARATOR 0x01U
#define KEY_PLAIN 0x02U
#define KEY_UPPER 0x12U

static const uint8_t letter_weights[26] = {
    0x02, 0x09, 0x0A, 0x1A, 0x21, 0x23, 0x25, 0x2C, 0x32, 0x35, 0x36, 0x48, 0x51,
    0x70, 0x7C, 0x7E, 0x89, 0x8A, 0x91, 0x99, 0x9F, 0xA2, 0xA4, 0xA7, 0xA8, 0xA9,
};

/*
 * An accent's weight in the key, plain being 2. The fit of "Abéz"'s key
 * length says acute is one byte that is not 2; which byte, and the rest, are
 * Windows NT's as far as they are known here (PROVISIONAL).
 */
static const uint8_t accent_weights[] = {
    [AccentNone] = KEY_PLAIN,     [AccentAcute] = 0x0E,
    [AccentGrave] = 0x0F,         [AccentCircumflex] = 0x12,
    [AccentTilde] = 0x13,         [AccentDiaeresis] = 0x13,
    [AccentRing] = 0x1A,          [AccentCedilla] = 0x1C,
    [AccentStroke] = 0x21,        [AccentCaron] = 0x1E,
    [AccentLigature] = KEY_PLAIN, [AccentHook] = KEY_PLAIN,
    [AccentOrdinal] = KEY_PLAIN,  [AccentSuperscript] = KEY_PLAIN,
};

uint32_t sort_key(const uint8_t *text, uint32_t length, uint8_t *out)
{
    uint32_t written = 0;
    uint32_t accents_end;
    uint32_t cases_end;

    if (!table_ready) {
        build_table();
    }

    for (uint32_t i = 0; i < length; i++) {
        const SortWeight *weight = &table[text[i]];

        if (weight->kind != SortKindWeighted) {
            continue;
        }
        if (weight->primary >= LETTER_FIRST && weight->primary < LETTER_THORN) {
            out[written++] = SCRIPT_LATIN;
            out[written++] = letter_weights[(weight->primary - LETTER_FIRST) / 2U];
        } else if (weight->primary >= DIGIT_FIRST && weight->primary < LETTER_FIRST) {
            out[written++] = SCRIPT_DIGIT;
            out[written++] = (uint8_t) (0x03U + 2U * (weight->primary - DIGIT_FIRST));
        } else {
            out[written++] = weight->primary < DIGIT_FIRST ? SCRIPT_SYMBOL : SCRIPT_LATIN;
            out[written++] = (uint8_t) weight->primary;
        }
    }

    out[written++] = KEY_SEPARATOR;
    accents_end = written;
    for (uint32_t i = 0; i < length; i++) {
        const SortWeight *weight = &table[text[i]];

        if (weight->kind == SortKindWeighted) {
            out[written++] = accent_weights[weight->secondary];
            if (out[written - 1] != KEY_PLAIN) {
                accents_end = written;
            }
        }
    }
    written = accents_end;

    out[written++] = KEY_SEPARATOR;
    cases_end = written;
    for (uint32_t i = 0; i < length; i++) {
        const SortWeight *weight = &table[text[i]];

        if (weight->kind == SortKindWeighted) {
            out[written++] = weight->tertiary != 0 ? KEY_UPPER : KEY_PLAIN;
            if (out[written - 1] != KEY_PLAIN) {
                cases_end = written;
            }
        }
    }
    written = cases_end;

    out[written++] = KEY_SEPARATOR;
    out[written++] = KEY_SEPARATOR;
    out[written++] = 0;

    return written;
}
