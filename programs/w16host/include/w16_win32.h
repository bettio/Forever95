/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What W16HOST's USER and GDI files share on their Win32 side (ADR-283):
 * the handles an entry's arguments name, widened, and RECT16s. Only files
 * built into W16HOST.EXE include it; the host's tests never do.
 */
#ifndef _W16HOST_W16_WIN32_H_
#define _W16HOST_W16_WIN32_H_

#include "w16_handlers.h"
#include "win32.h"

/* The window the 16-bit handle at @p at among the entry's arguments names. */
HWND w16_hwnd_arg(W16Host *host, GuestRegs *regs, uint32_t at);

/* The DC the 16-bit handle at @p at among the entry's arguments names. */
HDC w16_hdc_arg(W16Host *host, GuestRegs *regs, uint32_t at);

/* A name or an atom (MAKEINTATOM: no selector); NULL for a far NULL or a bad pointer. */
const char *w16_name_at(W16Host *host, uint32_t far);

/* Whether a window is one of this program's. */
bool w16_is_own_window(HWND hwnd);

/* A window made: it answers the instance it was asked for with, whichever of its module's names. */
void w16_window_made(W16Host *host, HWND hwnd, uint16_t instance);

/* The class a name or an atom means to USER32's module @p module, when 16-bit code registered it:
 * its own, or one for everybody; and a library's, taken away with it (class16.c). */
W16Class *w16_class_named(W16Host *host, uint32_t class_far, uint32_t module);
void w16_classes_forget(W16Host *host, uint32_t module);

/*
 * A call into 16-bit code that another thread asks for, kept until the
 * program's own makes it (late16.c).
 */
typedef struct W16Late
{
    struct W16Late *next;
    bool waits;
    /* Makes it, on the program's thread and on the 16-bit stack that @p stack names. */
    void (*make)(W16Host *host, const GuestRegs *stack, struct W16Late *late);
} W16Late;

/** @brief Ready for such calls, from the program's thread before the first; false without a window. */
bool w16_late_ready(W16Host *host);

/** @brief Has @p call made at the next chance, once however often it is asked; from any thread. */
void w16_late_ask(W16Late *call);

/** @brief What the threads share is changed between these two. */
void w16_late_lock(void);
void w16_late_unlock(void);

/** @brief A message of the late calls' own window made, and removed unless @p taken; false for another. */
bool w16_late_message(MSG *message, bool taken);

/* Whether @p message is what is left of a key that a WH_KEYBOARD hook kept back: once (hook16.c). */
bool w16_kept_back(const MSG *message);

/* WINMM.DLL's @p name; NULL when there is none, as on a PC with no sound (mci16.c). */
void *w16_winmm_call(const char *name);

/* The RECT16 at @p far, widened; false for a bad pointer. */
bool w16_read_rect(W16Host *host, uint32_t far, RECT *rect);

/* LOGFONT16 and TEXTMETRIC16, in bytes, and each to or from GDI32's (gdi16.c, draw16.c). */
#define W16_LOGFONT_BYTES 50U
#define W16_TEXTMETRIC_BYTES 31U
void w16_logfont_to32(const uint8_t *in, LOGFONTA *font);
void w16_logfont_to16(const LOGFONTA *font, uint8_t *out);
void w16_metrics_to16(const TEXTMETRICA *metrics, uint8_t *out);

/* @p rect as a RECT16 at @p far. */
void w16_write_rect(W16Host *host, uint32_t far, const RECT *rect);

/* The menu the MENU resource @p name_far of the module @p instance names, made; NULL for none. */
HMENU w16_load_menu(W16Host *host, uint16_t instance, uint32_t name_far);

/* The same named by a text of the host's, or with NULL by @p number. */
HMENU w16_load_menu_called(W16Host *host, uint16_t instance, const char *name, uint16_t number);

/*
 * The icon or cursor a resource of the module @p instance names, made once;
 * with no instance an IDI_ or IDC_ number, the system's own (icon16.c).
 */
HICON w16_load_icon(W16Host *host, uint16_t instance, uint32_t name_far, bool cursor);

/* EM_GETHANDLE and EM_SETHANDLE for EDIT's own procedure, whose text is no block of the program's
 * (edit16.c); false for any other message. */
bool w16_edit_handle(W16Host *host, HWND hwnd, uint32_t message, uint32_t wparam, uint32_t *answer);

/* A setting of WIN.INI's [intl] as KERNEL32's locale has it (intl16.c); false for anything else. */
bool w16_country_setting(const char *file, const char *section, const char *key, char *out,
                         uint32_t size);

/* The blocks of edit boxes that are gone go too. */
void w16_edit_sweep(W16Host *host);

/* The thread of @p task (message16.c): any number but this task's is a process's; 0 for none that has
 * a window. */
DWORD w16_thread_of(const W16Host *host, uint16_t task);

/* What a default procedure does after USER32's for a message that draws the caption: a window with
 * no icon is asked for one (icon16.c). */
void w16_ask_icon(HWND hwnd, uint32_t message);

/* MSG16 at @p far as MSG; false when its message cannot be converted (message16.c). */
bool w16_read_msg(W16Host *host, uint32_t far, MSG *msg);

/* A loop is about to dispatch @p msg: a hook is not shown it (message16.c). */
void w16_dispatches(W16Host *host, const MSG *msg);

/* A window's procedure was changed: a WH_CALLWNDPROC hook sees what it is sent all the same
 * (hook16.c). */
void w16_watch_window(HWND hwnd);

/*
 * A message 16-bit code sends or posts, converted, its answer in DX:AX:
 * HWND_BROADCAST's to USER32's own; one that cannot be converted, or a post
 * whose parameters point, ends the task naming it (message16.c).
 */
cpu_next_t w16_send(W16Host *host, GuestRegs *regs, const W16Message *message, bool post);

#endif /* _W16HOST_W16_WIN32_H_ */
