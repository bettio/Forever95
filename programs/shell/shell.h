/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * SHELL.EXE, the shell (ADR-220): the desktop, and the taskbar along the
 * screen's bottom with its Start button and menu, a button for each
 * program's window, the notification area and the clock. What its parts
 * share.
 */

#ifndef SHELL_H
#define SHELL_H

#include "win32.h"

/* The taskbar, along the bottom of the screen, whatever its mode (ADR-405). */
#define SHELL_BAR_HEIGHT 28

/* What a change of the screen's mode tells every top-level window (ADR-405). */
#define WM_DISPLAYCHANGE 0x007EU

/* WM_SYSCOMMAND's command, without the bits the system keeps for itself. */
#define SC_COMMAND 0xFFF0U

/* What is inside it, in the bar's own coordinates. */
#define SHELL_BUTTON_TOP 4
#define SHELL_BUTTON_HEIGHT 22
#define SHELL_START_LEFT 2
#define SHELL_START_WIDTH 54
#define SHELL_CLOCK_WIDTH 60
#define SHELL_TASKS_LEFT (SHELL_START_LEFT + SHELL_START_WIDTH + 4)
#define SHELL_TASK_GAP 3
#define SHELL_TASK_WIDTH_MAX 160

/* The screen's size now, and where the taskbar's top is on it. */
int shell_screen_width(void);
int shell_screen_height(void);
int shell_bar_top(void);

/* The work area set again: the screen above the taskbar, less what other bars took. */
void shell_work_area_place(void);

/* The shell's state, kept by shell.c and read by the parts that draw. */
typedef struct
{
    HWND bar;
    HINSTANCE instance;
    /* The Start button's, in its own small drawing, which no larger one scaled comes near. */
    HICON logo;
    HGDIOBJ bold;
    HGDIOBJ normal;
    /* Pushed while the Start menu is open. */
    BOOL start_down;
} Shell;

/* SHELL.EXE's own icons, by their numbers in its resources. */
#define SHELL_ICON_LOGO 1
#define SHELL_LOGO_SIZE 16
#define SHELL_ICON_COMPUTER 2
#define SHELL_ICON_BIN 3
#define SHELL_ICON_PROGRAMS 4
#define SHELL_ICON_DOCUMENTS 5
#define SHELL_ICON_SETTINGS 6
#define SHELL_ICON_HELP 7
#define SHELL_ICON_RUN 8
#define SHELL_ICON_SHUT_DOWN 9
#define SHELL_ICON_FOLDER 10
#define SHELL_ICON_DOCUMENT 11
#define SHELL_ICON_TASKBAR 12
/* The Recycle Bin with something in it. */
#define SHELL_ICON_BIN_FULL 13
#define SHELL_ICON_CONTROL_PANEL 14

/* Windows 95's Start logo and banner, which only a build with its assets holds. */
#define SHELL_BITMAP_LOGO 1
#define SHELL_BITMAP_BANNER 2
/* The folder windows' toolbar strip, in both builds. */
#define SHELL_BITMAP_TOOLBAR 3

/*
 * What a folder window's Help calls the system: its menu item, its box's
 * name and what the box adds. A build with Windows 95's assets has the first
 * two in Windows 95's words, and no third.
 */
#define SHELL_STRING_ABOUT_ITEM 64
#define SHELL_STRING_ABOUT_NAME 65
#define SHELL_STRING_ABOUT_MORE 66
#define SHELL_STRING_ABOUT_SIZE 96

/* The desktop's windows (desktop.c), made over the work area @p work. */
BOOL shell_desktop_make(HINSTANCE instance, const RECT *work);
void shell_desktop_fit(const RECT *work);
HWND shell_desktop(void);

/* The taskbar's windows (tray.c). */
BOOL shell_tray_make(Shell *shell);
void shell_tray_end(void);
void shell_tray_icons_changed(void);
/* No button pressed: the desktop is active (SV3:127). */
void shell_tray_none_active(void);

/* The Start button's place, the bar's top being shell_bar_top()'s. */
RECT shell_start_rect(void);

/* The tray's answers to Shell_NotifyIconA and SHAppBarMessage (notify.c). */
LRESULT shell_tray_copydata(const COPYDATASTRUCT *copy);

/* The notification area's icons (notify.c): its window's procedure, their room and their tips. */
LRESULT WINAPI shell_notify_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
int shell_notify_icons_width(void);
int shell_notify_icon_at(int x, int y);
const char *shell_notify_tip(int index);

/* The Start menu's banner, a bitmap @p width by @p height (banner.c). */
HGDIOBJ shell_banner_make(HINSTANCE instance, int width, int height);

/* The Start menu's pictures, made once as the shell starts. */
void shell_start_prepare(Shell *shell);

/* WM_MENUCHAR's answer while the Start menu is open. */
LRESULT shell_start_char(WPARAM wparam, LPARAM lparam);

/* SHELL32's Run box, owned by an invisible window above the Start button (SS4:8-37). */
void shell_run_box(Shell *shell);

/* The Start menu shown above its button; FALSE when Shut Down was chosen. */
BOOL shell_start_menu(Shell *shell);

/* The Start menu's owner-drawn items, measured and drawn for the bar's procedure. */
void shell_start_measure(MEASUREITEMSTRUCT *item);
void shell_start_draw(const Shell *shell, const DRAWITEMSTRUCT *item);

/* Folder windows, each on a thread of its own (folders.c, folder.c; ADR-227). */
/* The desktop folder's names watched, its changes posted to the desktop. */
void shell_desktop_watch(void);

/*
 * @p path's names watched by the shell's watcher thread, each change posted
 * to @p window as @p message, so that its thread waits in GetMessage; the
 * handle given back is for shell_folders_unwatch.
 */
BOOL shell_folders_watch(const char *path, HWND window, UINT message, HANDLE *change);
void shell_folders_unwatch(HANDLE change);

/* Program Manager's DDE server (progman.c, ADR-230): its class, and a partner's WM_DDE_INITIATE. */
BOOL shell_progman_start(HINSTANCE instance);
void shell_progman_initiate(HWND desktop, HWND client, LPARAM names);

BOOL shell_folders_start(HINSTANCE instance);
/* A folder's window opened, or brought up; wait for the window to be there first. */
BOOL shell_folders_open(const char *path, int show, BOOL wait);

/*
 * Whether the Control Panel has something to show: CONTROL.EXE in the
 * Windows folder and @p applet (DESK.CPL, say) in its system folder; the
 * rows that open them are grayed until then ("Show only what works").
 */
BOOL shell_applet_there(const char *applet);
/* A folder's window, or 0 when it has none. */
HWND shell_folders_window(const char *path);
/* What the kernel's SHELL32 sends the desktop (ADR-228). */
LRESULT shell_folders_copydata(const COPYDATASTRUCT *copy);

/*
 * Items' pictures (icons.c): a file's, by its path, when it was last written
 * and its size; a folder's or a drive's with no time, and the open folder's,
 * which a folder's window has. The icon is shared by every item that shows
 * the same picture, at 32 pixels or at 16, until each has released it. A
 * type's is what a file of that name shows, none being read; the one at an
 * index of a file, as a shortcut names it, 0 where there is none. One of the
 * shell's own, by its number, is never released: shell_icon_release leaves
 * alone what no shell_icon_take answered.
 */
void shell_icons_start(HINSTANCE instance);
HICON shell_icon_take(const char *path, const FILETIME *written, DWORD size, BOOL small);
HICON shell_icon_take_open(const char *path, BOOL small);
HICON shell_icon_take_type(const char *path, BOOL small);
HICON shell_icon_take_at(const char *file, int index, BOOL small);
void shell_icon_release(HICON icon);
HICON shell_icon_own(int number, BOOL small);

#endif /* SHELL_H */
