/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_CLIPBOARD_H_
#define _GUI_CLIPBOARD_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The one clipboard of the machine: who has it open, which window owns it,
 * and what it holds. Pure, so the host tests it against Q22MEMO's trace.
 *
 * Text is kept apart: CF_LOCALE and CF_OEMTEXT are offered beside any text,
 * in the order Windows 95 enumerated them (1, 16, 7), and are made from it
 * when asked for, as Windows 95 synthesized them. CF_UNICODETEXT was not
 * offered there, and is not here.
 *
 * Every other format is kept as bytes, in memory the window system takes as
 * they come, in the order it was put there, after the text's (ADR-249): a block's
 * bytes as they were, a bitmap as the packed DIB of its pixels, a palette as
 * its LOGPALETTE. A packed DIB is both CF_DIB and CF_BITMAP, so either one
 * offers the other after the formats put there (PROVISIONAL: Q100CLIP).
 *
 * Opening is per thread: the window named at OpenClipboard becomes the owner
 * only when that thread empties the clipboard, and the owner is told
 * WM_DESTROYCLIPBOARD by whoever empties it next, itself included.
 */

#define GUI_CF_TEXT 1U
#define GUI_CF_BITMAP 2U
#define GUI_CF_METAFILEPICT 3U
#define GUI_CF_OEMTEXT 7U
#define GUI_CF_DIB 8U
#define GUI_CF_PALETTE 9U
#define GUI_CF_LOCALE 16U
#define GUI_CF_ENHMETAFILE 14U

/*
 * How many formats besides the text it holds at once: Windows 95 held 40
 * with no sign of a cap (run 12's Q100CLIP many).
 */
#define GUI_CLIPBOARD_FORMATS 64U

typedef struct GuiClipboardFormat
{
    uint32_t format;
    uint8_t *bytes;
    uint32_t length;
    /* What was taken for the bytes, given back with them. */
    uint32_t room;
} GuiClipboardFormat;

/*
 * Where the formats' bytes go: memory the window system takes for each as it
 * is put there, and that the clipboard gives back once it is replaced or
 * emptied, so that it holds as much as there is memory for, as Windows 95's
 * did (run 12's Q100CLIP big).
 */
typedef struct GuiClipboardMemory
{
    /* Room for @p size bytes, or NULL when there is none. */
    uint8_t *(*take)(void *context, uint32_t size);
    void (*give)(void *context, uint8_t *bytes, uint32_t size);
    void *context;
} GuiClipboardMemory;

/* The locale a synthesized CF_LOCALE names: U.S. English, the only one. */
#define GUI_CLIPBOARD_LOCALE 0x0409U

typedef struct GuiClipboard
{
    bool open;
    uint32_t open_hwnd;
    uint32_t open_pid;
    uint32_t open_tid;
    uint32_t owner;
    bool has_text;
    uint32_t length;
    /* Changes whenever the data does, so a block handed out can be known stale. */
    uint32_t generation;
    /* The text's room, taken by the window system at boot, a NUL kept at its end. */
    char *text;
    uint32_t text_size;
    /* The other formats, in the order they were put there. */
    GuiClipboardFormat formats[GUI_CLIPBOARD_FORMATS];
    uint32_t format_count;
    GuiClipboardMemory memory;
    /* The bytes taken for a format being put there, until it is ended or abandoned. */
    uint8_t *pending;
    uint32_t pending_room;
} GuiClipboard;

void gui_clipboard_init(GuiClipboard *clipboard);

/** @brief Where the formats' bytes are taken from and given back to */
void gui_clipboard_set_memory(GuiClipboard *clipboard, const GuiClipboardMemory *memory);

/** @brief Where the text goes, taken by the window system at boot; with none, text is refused */
void gui_clipboard_set_text_room(GuiClipboard *clipboard, char *room, uint32_t size);

/**
 * @brief Where the opener writes a format's @p length bytes, taken for them,
 *        which gui_clipboard_end_bytes then keeps in place of the format's old
 *        ones, or gui_clipboard_abandon_bytes gives back
 *
 * @return NULL unless the thread has it open and the memory is there
 */
uint8_t *gui_clipboard_begin_bytes(GuiClipboard *clipboard, uint32_t pid, uint32_t tid,
                                   uint32_t format, uint32_t length);

/** @brief Keeps the bytes gui_clipboard_begin_bytes gave a place to */
void gui_clipboard_end_bytes(GuiClipboard *clipboard, uint32_t format, uint32_t length);

/** @brief Gives back the place gui_clipboard_begin_bytes gave, nothing written there kept */
void gui_clipboard_abandon_bytes(GuiClipboard *clipboard);

/**
 * @brief Gives back every format's memory and drops the formats, as an
 *        emptying would but for no opener: what the system holds, let go
 */
void gui_clipboard_release(GuiClipboard *clipboard);

/**
 * @brief A format's bytes, a synthesized one's included (CF_DIB from
 *        CF_BITMAP's and back), or NULL when it is not held
 */
const uint8_t *gui_clipboard_bytes(const GuiClipboard *clipboard, uint32_t format,
                                   uint32_t *length_out);

/**
 * @brief Opens it for a thread; FALSE while another thread has it open
 */
bool gui_clipboard_open(GuiClipboard *clipboard, uint32_t hwnd, uint32_t pid, uint32_t tid);

bool gui_clipboard_is_opener(const GuiClipboard *clipboard, uint32_t pid, uint32_t tid);

/**
 * @brief Closes it; FALSE unless the thread had it open
 */
bool gui_clipboard_close(GuiClipboard *clipboard, uint32_t pid, uint32_t tid);

/**
 * @brief Drops the data and makes the opener's window the owner
 *
 * @param old_owner_out the owner before, which is told WM_DESTROYCLIPBOARD
 * @return FALSE unless the thread has it open
 */
bool gui_clipboard_empty(GuiClipboard *clipboard, uint32_t pid, uint32_t tid,
                         uint32_t *old_owner_out);

/**
 * @brief Where the opener writes new text, which gui_clipboard_end_text takes
 *
 * @return NULL unless the thread has it open
 */
char *gui_clipboard_begin_text(GuiClipboard *clipboard, uint32_t pid, uint32_t tid);

/**
 * @brief Takes the text written, up to its first NUL or length bytes
 */
void gui_clipboard_end_text(GuiClipboard *clipboard, uint32_t length);

bool gui_clipboard_available(const GuiClipboard *clipboard, uint32_t format);

uint32_t gui_clipboard_count(const GuiClipboard *clipboard);

/**
 * @brief The format offered after format, the first for 0, and 0 past the last
 */
uint32_t gui_clipboard_next_format(const GuiClipboard *clipboard, uint32_t format);

/**
 * @brief The bytes a format reads as, NUL included, or 0 when it is not offered
 *
 * Only the length: gui_clipboard_render writes them.
 */
uint32_t gui_clipboard_size(const GuiClipboard *clipboard, uint32_t format);

/**
 * @brief Writes a format's bytes from offset on, at most capacity of them
 *
 * @return how many were written: 0 past the end
 */
uint32_t gui_clipboard_render(const GuiClipboard *clipboard, uint32_t format, uint32_t offset,
                              char *out, uint32_t capacity);

/**
 * @brief A destroyed window owns nothing and has nothing open; the data stays
 */
void gui_clipboard_forget_window(GuiClipboard *clipboard, uint32_t hwnd);

/**
 * @brief A process that ended has nothing open
 */
void gui_clipboard_forget_process(GuiClipboard *clipboard, uint32_t pid);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_CLIPBOARD_H_ */
