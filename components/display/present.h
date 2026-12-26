/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PRESENT_H_
#define _PRESENT_H_

#include <stdint.h>

/* A colour's bits in a screen's pixel: how many, at most 8, and the lowest's place. */
typedef struct
{
    uint8_t size;
    uint8_t position;
} PresentField;

/* A framebuffer as the driver set or adopted it. */
typedef struct
{
    uint8_t *pixels;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    /* 32, 24, 16 or 15: what a pixel is stored in, 15 in two bytes. */
    uint32_t bits_per_pixel;
    PresentField red;
    PresentField green;
    PresentField blue;
} PresentScreen;

/* The desktop the kernel draws: 32 bits a pixel, x8r8g8b8. */
typedef struct
{
    const uint8_t *pixels;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
} PresentDesktop;

/**
 * @brief A rectangle of the desktop onto the screen, in the screen's format
 *
 * Right and bottom exclusive, cut to what both have: the desktop sits at the
 * screen's top left.
 */
/*
 * What a 16-bit buffer's word holds, as an exclusive DirectDraw program draws
 * it (ADR-415): red, green and blue in 5, 6 and 5 bits, or in 5 bits each with the
 * top bit unused, blue lowest.
 */
typedef enum
{
    PresentWords565,
    PresentWords555,
} present_words_t;

#define PRESENT_WORDS 65536U

/* Every 16-bit word as the screen stores it, made once for a screen and a kind of word. */
typedef struct
{
    present_words_t words;
    uint32_t value[PRESENT_WORDS];
} PresentTable;

#define PRESENT_COLOURS 256U

/* What each byte of a 256-colour buffer shows, as the screen stores it. */
typedef struct
{
    uint32_t value[PRESENT_COLOURS];
} PresentColours;

/* A buffer of 16-bit words, or of bytes, rows @c pitch bytes apart. */
typedef struct
{
    const uint8_t *pixels;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
} PresentBuffer;

void present_table_make(PresentTable *table, const PresentScreen *screen, present_words_t words);
void present_words_rect(const PresentScreen *screen, const PresentTable *table,
                        const PresentBuffer *buffer, int32_t left, int32_t top, int32_t right,
                        int32_t bottom);
uint32_t present_words_changed(const PresentScreen *screen, const PresentTable *table,
                               const PresentBuffer *buffer, uint8_t *shown, int32_t left,
                               int32_t top, int32_t right, int32_t bottom, int32_t forced_top,
                               int32_t forced_bottom);

/* The same three for a 256-colour buffer, its bytes looked up in @c colours. */
void present_colours_make(PresentColours *colours, const PresentScreen *screen,
                          const volatile uint32_t *xrgb);
void present_indexes_rect(const PresentScreen *screen, const PresentColours *colours,
                          const PresentBuffer *buffer, int32_t left, int32_t top, int32_t right,
                          int32_t bottom);
uint32_t present_indexes_changed(const PresentScreen *screen, const PresentColours *colours,
                                 const PresentBuffer *buffer, uint8_t *shown, int32_t left,
                                 int32_t top, int32_t right, int32_t bottom, int32_t forced_top,
                                 int32_t forced_bottom);

void present_rect(const PresentScreen *screen, const PresentDesktop *desktop, int32_t left,
                  int32_t top, int32_t right, int32_t bottom);

/**
 * @brief Black where the screen reaches past the desktop, right of it and below it
 */
void present_clear_outside(const PresentScreen *screen, const PresentDesktop *desktop);

#define PRESENT_POINTER_SIZE 32U

/*
 * What the screen is to show where an exclusive program's pointer is, as it
 * stores it: put together here, the buffer first, then the windows above it,
 * then the pointer, and written once. The screen is never read back: a card
 * answers a read far slower than it takes a write.
 */
typedef struct
{
    int32_t left;
    int32_t top;
    uint32_t value[PRESENT_POINTER_SIZE * PRESENT_POINTER_SIZE];
} PresentBox;

void present_box_words(PresentBox *box, const PresentTable *table, const PresentBuffer *buffer,
                       int32_t left, int32_t top);
void present_box_indexes(PresentBox *box, const PresentColours *colours,
                         const PresentBuffer *buffer, int32_t left, int32_t top);
void present_box_desktop(PresentBox *box, const PresentScreen *screen,
                         const PresentDesktop *desktop, int32_t left, int32_t top, int32_t right,
                         int32_t bottom);
void present_box_pointer(PresentBox *box, const PresentScreen *screen, const uint8_t *and_mask,
                         const uint32_t *colours);
void present_box(const PresentScreen *screen, const PresentBuffer *buffer, const PresentBox *box);

/**
 * @brief One desktop pixel as the screen stores it
 */
uint32_t present_pack(const PresentScreen *screen, uint32_t xrgb);

#endif /* _PRESENT_H_ */
