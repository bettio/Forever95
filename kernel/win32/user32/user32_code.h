/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _USER32_CODE_H_
#define _USER32_CODE_H_

/*
 * The code USER32 runs in the program's own mode, after its thunks
 * (user32_code.S): DispatchMessageA asks the kernel what to call, then calls
 * it itself, so a window procedure runs on the thread that dispatched its
 * message and the kernel makes no call into the program for it
 * (documents/02 §12.2, ADR-072). The system classes' window procedures are
 * here too, since a class's procedure has to be an address a program can
 * call; each enters the kernel with its class named (ADR-082).
 * CallWindowProcA only has to call a procedure, so it is here and never
 * enters the kernel. wsprintfA is here because its caller pops its
 * arguments, which no thunk can do for it. Included by assembly, so macros
 * only.
 */

/* Offsets into the code. */
#define USER32_CODE_DISPATCH_MESSAGE 0x00
#define USER32_CODE_STATIC_PROC 0x40
#define USER32_CODE_BUTTON_PROC 0x50
#define USER32_CODE_EDIT_PROC 0x60
#define USER32_CODE_IS_DIALOG_MESSAGE 0x70
#define USER32_CODE_CALL_WINDOW_PROC 0xA0
#define USER32_CODE_DIALOG_PROC 0xC0
#define USER32_CODE_WSPRINTF 0xD0
#define USER32_CODE_LISTBOX_PROC 0xF0
#define USER32_CODE_SCROLLBAR_PROC 0x100
#define USER32_CODE_COMBOBOX_PROC 0x110
#define USER32_CODE_DDE_PROC 0x120
#define USER32_CODE_MENU_PROC 0x130
/*
 * "Windows" and "Desktop", the texts WM_SETTINGCHANGE's lParam names, here
 * because USER32's image is in every process, so a pointer reads alike in
 * each.
 */
#define USER32_CODE_SETTINGS_TEXT 0x140
#define USER32_CODE_DESKTOP_TEXT 0x148
#define USER32_CODE_TREE_PROC 0x150
#define USER32_CODE_MDI_CLIENT_PROC 0x160
#define USER32_CODE_FAKE_DESKTOP_PROC 0x170
#define USER32_CODE_SIZE 0x180

/* wvsprintfA's syscall, which wsprintfA's code enters by number (checked in system.c). */
#define USER32_SYSCALL_WVSPRINTFA 0x1059

/* Which system class a procedure stub names, in ECX. */
#define USER32_CLASS_STATIC 1
#define USER32_CLASS_BUTTON 2
#define USER32_CLASS_EDIT 3
#define USER32_CLASS_DIALOG 4
#define USER32_CLASS_LISTBOX 5
#define USER32_CLASS_SCROLLBAR 6
#define USER32_CLASS_COMBOBOX 7
#define USER32_CLASS_DDE 8
#define USER32_CLASS_MENU 9
#define USER32_CLASS_TREE 10
#define USER32_CLASS_MDI_CLIENT 11
/* SHELL32's window that dims the screen, a class each program that needs it registers. */
#define USER32_CLASS_FAKE_DESKTOP 12

/* The one message DispatchMessageA looks at itself. */
#define USER32_WM_TIMER 0x0113

/* MSG as a program lays it out: hwnd, message, wParam, lParam, time, pt. */
#define USER32_MSG_HWND 0
#define USER32_MSG_MESSAGE 4
#define USER32_MSG_WPARAM 8
#define USER32_MSG_LPARAM 12
#define USER32_MSG_TIME 16

#endif /* _USER32_CODE_H_ */
