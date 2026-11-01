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
 * and the text it holds. Pure, so the host tests it against Q22MEMO's trace.
 *
 * It holds CF_TEXT only. CF_LOCALE and CF_OEMTEXT are offered beside any text,
 * in the order Windows 95 enumerated them (1, 16, 7), and are made from it
 * when asked for, as Windows 95 synthesized them. CF_UNICODETEXT was not
 * offered there, and is not here.
 *
 * Opening is per thread: the window named at OpenClipboard becomes the owner
 * only when that thread empties the clipboard, and the owner is told
 * WM_DESTROYCLIPBOARD by whoever empties it next, itself included.
 */

#define GUI_CF_TEXT 1U
#define GUI_CF_OEMTEXT 7U
#define GUI_CF_LOCALE 16U

/* The locale a synthesized CF_LOCALE names: U.S. English, the only one. */
#define GUI_CLIPBOARD_LOCALE 0x0409U

#define GUI_CLIPBOARD_TEXT_SIZE 0x10000U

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
    char text[GUI_CLIPBOARD_TEXT_SIZE];
} GuiClipboard;

void gui_clipboard_init(GuiClipboard *clipboard);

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
