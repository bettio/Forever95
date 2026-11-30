/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * FindTextA's and ReplaceTextA's boxes, modeless dialogs from templates laid
 * out as Windows 95's, owned by the program's window and run by its own
 * message loop through IsDialogMessageA (86F:31-289, Q24FIND). The hook is the
 * box's procedure as far as the program can tell: it sees every message first,
 * WM_SETFONT and the edits' notices before its WM_INITDIALOG, which comes last
 * of the box's setup with the caller's own structure. Each action writes the
 * box's state back into that structure and sends the owner the registered
 * FINDMSGSTRING naming it; Cancel, Escape and the close box send
 * FR_DIALOGTERM, and then the box goes.
 *
 * One difference from Windows 95 is kept on purpose: Find Next is grayed
 * while there is nothing to find (notepad-pixels).
 */

#include "comdlg32.h"

#define FINDREPLACE_SIZE 40

#define FR_DOWN 0x00000001UL
#define FR_WHOLEWORD 0x00000002UL
#define FR_MATCHCASE 0x00000004UL
#define FR_FINDNEXT 0x00000008UL
#define FR_REPLACE 0x00000010UL
#define FR_REPLACEALL 0x00000020UL
#define FR_DIALOGTERM 0x00000040UL
#define FR_SHOWHELP 0x00000080UL
#define FR_ENABLEHOOK 0x00000100UL
#define FR_ENABLETEMPLATE 0x00000200UL
#define FR_NOUPDOWN 0x00000400UL
#define FR_NOMATCHCASE 0x00000800UL
#define FR_NOWHOLEWORD 0x00001000UL
#define FR_ENABLETEMPLATEHANDLE 0x00002000UL
#define FR_HIDEUPDOWN 0x00004000UL
#define FR_HIDEMATCHCASE 0x00008000UL
#define FR_HIDEWHOLEWORD 0x00010000UL

/* What the box decides each time it writes the structure back; the rest is the program's. */
#define FR_BOX_FLAGS                                                                               \
    (FR_DOWN | FR_WHOLEWORD | FR_MATCHCASE | FR_FINDNEXT | FR_REPLACE | FR_REPLACEALL |            \
     FR_DIALOGTERM)

#define FRERR_BUFFERLENGTHZERO 0x4001UL

#define FINDMSGSTRING "commdlg_FindReplace"
#define HELPMSGSTRING "commdlg_help"

/* The controls, as dlgs.h numbers them. */
#define CHX1 0x0410
#define CHX2 0x0411
#define GRP1 0x0430
#define RAD1 0x0420
#define RAD2 0x0421
#define PSH_HELP 0x040E
#define EDT2 0x0481
#define PSH_REPLACE 0x0400
#define PSH_REPLACE_ALL 0x0401

#define EM_LIMITTEXT 0x00C5
#define BM_SETSTYLE 0x00F4
#define BS_DEFPUSHBUTTON 0x0001
#define EN_UPDATE 0x0400
#define WM_ACTIVATE 0x0006
#define WM_SETFOCUS 0x0007
#define WM_GETDLGCODE 0x0087
#define WA_INACTIVE 0

#define FIND_BOXES 8

typedef UINT(WINAPI *LPFRHOOKPROC)(HWND, UINT, WPARAM, LPARAM);

typedef struct
{
    DWORD lStructSize;
    HWND hwndOwner;
    HINSTANCE hInstance;
    DWORD Flags;
    char *lpstrFindWhat;
    char *lpstrReplaceWith;
    WORD wFindWhatLen;
    WORD wReplaceWithLen;
    LPARAM lCustData;
    LPFRHOOKPROC lpfnHook;
    const char *lpTemplateName;
} FINDREPLACEA;

typedef struct
{
    HWND box;
    FINDREPLACEA *caller;
    LPFRHOOKPROC hook;
    BOOL replace;
    UINT find_message;
    UINT help_message;
    /* The control that had the focus when the box last lost the activation. */
    HWND saved_focus;
    /* Whether the box has had the focus yet. */
    BOOL focused;
} FindBox;

static CRITICAL_SECTION boxes_lock;
static FindBox boxes[FIND_BOXES];
/* The box being made: its procedure meets it before WM_INITDIALOG says which it is. */
static FindBox *making;

void find_start(void)
{
    InitializeCriticalSection(&boxes_lock);
}

static FindBox *box_of(HWND box)
{
    FindBox *found = NULL;

    EnterCriticalSection(&boxes_lock);
    for (int index = 0; index < FIND_BOXES; index++) {
        if (boxes[index].box == box) {
            found = &boxes[index];
            break;
        }
    }
    if (found == NULL && making != NULL && making->box == 0) {
        making->box = box;
        found = making;
    }
    LeaveCriticalSection(&boxes_lock);

    return found;
}

static void zero_bytes(void *to, DWORD size)
{
    BYTE *at = (BYTE *) to;

    while (size-- != 0) {
        *at++ = 0;
    }
}

/* Find Next can be pressed only with something to find (ours, by choice). */
static void follow_text(HWND box)
{
    char first[2];

    first[0] = '\0';
    GetDlgItemTextA(box, EDT1, first, sizeof(first));
    EnableWindow(GetDlgItem(box, IDOK), first[0] != '\0');
}

static void hide(HWND box, int id)
{
    HWND control = GetDlgItem(box, id);

    if (control != 0) {
        EnableWindow(control, FALSE);
        ShowWindow(control, SW_HIDE);
    }
}

static void disable(HWND box, int id)
{
    HWND control = GetDlgItem(box, id);

    if (control != 0) {
        EnableWindow(control, FALSE);
    }
}

/*
 * The box set from the structure, as Windows 95 does before the hook's
 * WM_INITDIALOG (86F:32-36, 160-167): each edit's text, which tells the box
 * EN_UPDATE and EN_CHANGE, and an EN_CHANGE of its own with no window; the
 * checks and the direction; then what FR_NO* disables and FR_HIDE* hides,
 * and Help unless FR_SHOWHELP (86F:102-111, 136-145).
 */
static void set_up(HWND box, const FindBox *state)
{
    const FINDREPLACEA *caller = state->caller;
    DWORD flags = caller->Flags;

    SendDlgItemMessageA(box, EDT1, EM_LIMITTEXT, (WPARAM) (caller->wFindWhatLen - 1U), 0);
    SetDlgItemTextA(box, EDT1, caller->lpstrFindWhat);
    SendMessageA(box, WM_COMMAND, (WPARAM) ((EN_CHANGE << 16) | EDT1), 0);
    if (state->replace) {
        if (caller->wReplaceWithLen != 0) {
            SendDlgItemMessageA(box, EDT2, EM_LIMITTEXT, (WPARAM) (caller->wReplaceWithLen - 1U),
                                0);
        }
        SetDlgItemTextA(box, EDT2, caller->lpstrReplaceWith != NULL ? caller->lpstrReplaceWith : "");
        SendMessageA(box, WM_COMMAND, (WPARAM) ((EN_CHANGE << 16) | EDT2), 0);
    }

    CheckDlgButton(box, CHX1, (flags & FR_WHOLEWORD) != 0 ? BST_CHECKED : 0);
    CheckDlgButton(box, CHX2, (flags & FR_MATCHCASE) != 0 ? BST_CHECKED : 0);
    /* Both radio buttons are told, so that only the checked one stays a tab stop. */
    if (!state->replace) {
        CheckDlgButton(box, RAD1, (flags & FR_DOWN) != 0 ? 0 : BST_CHECKED);
        CheckDlgButton(box, RAD2, (flags & FR_DOWN) != 0 ? BST_CHECKED : 0);
    }

    /* The Direction group is hidden and stays enabled (86F:136-145). */
    if ((flags & FR_HIDEUPDOWN) != 0) {
        ShowWindow(GetDlgItem(box, GRP1), SW_HIDE);
        hide(box, RAD1);
        hide(box, RAD2);
    } else if ((flags & FR_NOUPDOWN) != 0) {
        disable(box, RAD1);
        disable(box, RAD2);
    }
    if ((flags & FR_HIDEMATCHCASE) != 0) {
        hide(box, CHX2);
    } else if ((flags & FR_NOMATCHCASE) != 0) {
        disable(box, CHX2);
    }
    if ((flags & FR_HIDEWHOLEWORD) != 0) {
        hide(box, CHX1);
    } else if ((flags & FR_NOWHOLEWORD) != 0) {
        disable(box, CHX1);
    }
    if ((flags & FR_SHOWHELP) == 0) {
        hide(box, PSH_HELP);
    }
}

/*
 * The box's state written back into the program's structure: the texts, as
 * much as their buffers hold, and the flags the box decides, with @p action;
 * the direction stays the program's where the box has none (86F:215-227,
 * 263: Replace keeps FR_DOWN as it was given).
 */
static void write_back(HWND box, const FindBox *state, DWORD action)
{
    FINDREPLACEA *caller = state->caller;
    DWORD flags = caller->Flags & ~FR_BOX_FLAGS;

    if (caller->lpstrFindWhat != NULL && caller->wFindWhatLen != 0) {
        GetDlgItemTextA(box, EDT1, caller->lpstrFindWhat, caller->wFindWhatLen);
    }
    if (state->replace && caller->lpstrReplaceWith != NULL && caller->wReplaceWithLen != 0) {
        GetDlgItemTextA(box, EDT2, caller->lpstrReplaceWith, caller->wReplaceWithLen);
    }
    if (GetDlgItem(box, RAD2) != 0) {
        flags |= IsDlgButtonChecked(box, RAD2) == BST_CHECKED ? FR_DOWN : 0;
    } else {
        flags |= caller->Flags & FR_DOWN;
    }
    flags |= IsDlgButtonChecked(box, CHX1) == BST_CHECKED ? FR_WHOLEWORD : 0;
    flags |= IsDlgButtonChecked(box, CHX2) == BST_CHECKED ? FR_MATCHCASE : 0;
    caller->Flags = flags | action;
}

static void tell_owner(HWND box, const FindBox *state, DWORD action)
{
    write_back(box, state, action);
    SendMessageA(state->caller->hwndOwner, state->find_message, 0, (LPARAM) state->caller);
}

/* The owner hears that the box is going, and then it goes (Q24FIND, cancel). */
static void terminate(HWND box, FindBox *state)
{
    tell_owner(box, state, FR_DIALOGTERM);
    EnterCriticalSection(&boxes_lock);
    zero_bytes(state, sizeof(*state));
    LeaveCriticalSection(&boxes_lock);
    DestroyWindow(box);
}

static BOOL on_box(HWND box, HWND window)
{
    return window != 0 && GetParent(window) == box;
}

/* The first control Tab stops at, the edit, given the focus with its text all selected. */
static void focus_first(HWND box)
{
    HWND edit = GetDlgItem(box, EDT1);

    SendMessageA(edit, EM_SETSEL, 0, -1);
    SetFocus(edit);
}

/*
 * The box keeps which control had the focus while it is not active, and
 * gives it back when it is again, the window that has the focus then asked
 * what it is first, as a dialog moving the focus asks (Q24FIND, refocus);
 * with none kept, the edit takes it, its text all selected, as a box whose
 * message box went (gui.notepad_find_up). Either way the default button is
 * styled again, which redraws it from its next WM_PAINT (Q24FIND, owner and
 * refocus).
 */
static BOOL activated(HWND box, FindBox *state, BOOL active)
{
    HWND focus = GetFocus();

    if (!active) {
        state->saved_focus = on_box(box, focus) ? focus : 0;
    } else if (on_box(box, state->saved_focus)) {
        if (focus != 0 && !on_box(box, focus)) {
            SendMessageA(focus, WM_GETDLGCODE, 0, 0);
        }
        SetFocus(state->saved_focus);
    } else if (state->focused) {
        focus_first(box);
    }
    SendDlgItemMessageA(box, IDOK, BM_SETSTYLE, BS_DEFPUSHBUTTON, TRUE);

    return TRUE;
}

static BOOL command(HWND box, FindBox *state, int id, int code)
{
    switch (id) {
    case IDOK:
        if (IsWindowEnabled(GetDlgItem(box, IDOK))) {
            tell_owner(box, state, FR_FINDNEXT);
        }
        return TRUE;
    case PSH_REPLACE:
        tell_owner(box, state, FR_REPLACE);
        return TRUE;
    case PSH_REPLACE_ALL:
        tell_owner(box, state, FR_REPLACEALL);
        return TRUE;
    case IDCANCEL:
        terminate(box, state);
        return TRUE;
    case PSH_HELP:
        SendMessageA(state->caller->hwndOwner, state->help_message, (WPARAM) box,
                     (LPARAM) state->caller);
        return TRUE;
    case EDT1:
        if (code == EN_CHANGE) {
            follow_text(box);
        }
        return FALSE;
    default:
        return FALSE;
    }
}

static BOOL WINAPI find_procedure(HWND box, UINT message, WPARAM wparam, LPARAM lparam)
{
    FindBox *state = box_of(box);
    UINT taken;

    if (state == NULL) {
        return FALSE;
    }
    /*
     * The box takes no focus as it is made, whatever the hook answers: the
     * focus comes when it is shown, which activates it, and is handed from
     * the box to the edit (86F:37-42: SHOWWINDOW, ACTIVATE, SETFOCUS).
     */
    if (message == WM_INITDIALOG) {
        set_up(box, state);
        if (state->hook != NULL) {
            state->hook(box, message, wparam, lparam);
        }
        return FALSE;
    }
    if (state->hook != NULL) {
        taken = state->hook(box, message, wparam, lparam);
        if (taken != 0) {
            return (BOOL) taken;
        }
        /* The hook may have closed the box. */
        state = box_of(box);
        if (state == NULL || state->caller == NULL) {
            return TRUE;
        }
    }

    switch (message) {
    case WM_COMMAND:
        return command(box, state, (int) (wparam & 0xFFFFU), (int) (wparam >> 16));
    case WM_CLOSE:
        terminate(box, state);
        return TRUE;
    case WM_ACTIVATE:
        return activated(box, state, (wparam & 0xFFFFU) != WA_INACTIVE);
    case WM_SETFOCUS:
        state->focused = TRUE;
        focus_first(box);
        return TRUE;
    default:
        return FALSE;
    }
}

/*
 * The template: the caller's by name in its module (FR_ENABLETEMPLATE), the
 * caller's own in hInstance (FR_ENABLETEMPLATEHANDLE), or this DLL's.
 * PROVISIONAL: no caller's template for these boxes was measured.
 */
static const void *template_of(const FINDREPLACEA *caller, BOOL replace)
{
    HANDLE found;
    HANDLE loaded;

    if ((caller->Flags & FR_ENABLETEMPLATEHANDLE) != 0) {
        return (const void *) caller->hInstance;
    }
    if ((caller->Flags & FR_ENABLETEMPLATE) != 0) {
        found = FindResourceA(caller->hInstance, caller->lpTemplateName, RT_DIALOG);
    } else {
        found = FindResourceA(comdlg32_instance,
                              MAKEINTRESOURCEA(replace ? REPLACEDLGORD : FINDDLGORD), RT_DIALOG);
    }
    loaded = found != 0 ? LoadResource((caller->Flags & FR_ENABLETEMPLATE) != 0
                                           ? caller->hInstance
                                           : comdlg32_instance,
                                       found)
                        : 0;

    return loaded != 0 ? LockResource(loaded) : NULL;
}

/*
 * The structure's checks, in Windows 95's order, each answered with NULL and
 * the last error as it was (86F:266-287): its size, the owner, the text's
 * buffer, the hook.
 */
static DWORD refusal(const FINDREPLACEA *caller)
{
    if (caller == NULL || caller->lStructSize != FINDREPLACE_SIZE) {
        return CDERR_STRUCTSIZE;
    }
    if (!IsWindow(caller->hwndOwner)) {
        return CDERR_DIALOGFAILURE;
    }
    if (caller->wFindWhatLen == 0 || caller->lpstrFindWhat == NULL) {
        return FRERR_BUFFERLENGTHZERO;
    }
    if ((caller->Flags & FR_ENABLEHOOK) != 0 && caller->lpfnHook == NULL) {
        return CDERR_NOHOOK;
    }

    return 0;
}

static HWND run_box(FINDREPLACEA *caller, BOOL replace)
{
    DWORD left = GetLastError();
    DWORD refused = refusal(caller);
    const void *dialog;
    FindBox *state = NULL;
    HWND box;

    if (refused != 0) {
        comdlg32_error = refused;
        SetLastError(left);
        return 0;
    }
    dialog = template_of(caller, replace);
    if (dialog == NULL) {
        comdlg32_error = (caller->Flags & FR_ENABLETEMPLATEHANDLE) != 0 ? CDERR_NOHINSTANCE
                                                                         : CDERR_FINDRESFAILURE;
        SetLastError(left);
        return 0;
    }

    EnterCriticalSection(&boxes_lock);
    for (int index = 0; index < FIND_BOXES && state == NULL; index++) {
        if (boxes[index].box == 0 || !IsWindow(boxes[index].box)) {
            state = &boxes[index];
        }
    }
    if (state != NULL) {
        zero_bytes(state, sizeof(*state));
        state->caller = caller;
        state->hook = (caller->Flags & FR_ENABLEHOOK) != 0 ? caller->lpfnHook : NULL;
        state->replace = replace;
        state->find_message = RegisterWindowMessageA(FINDMSGSTRING);
        state->help_message = RegisterWindowMessageA(HELPMSGSTRING);
        making = state;
    }
    LeaveCriticalSection(&boxes_lock);
    if (state == NULL) {
        comdlg32_error = CDERR_DIALOGFAILURE;
        SetLastError(left);
        return 0;
    }

    box = CreateDialogIndirectParamA(comdlg32_instance, dialog, caller->hwndOwner, find_procedure,
                                     (LPARAM) caller);
    EnterCriticalSection(&boxes_lock);
    making = NULL;
    if (box == 0) {
        zero_bytes(state, sizeof(*state));
    }
    LeaveCriticalSection(&boxes_lock);
    if (box == 0) {
        comdlg32_error = CDERR_DIALOGFAILURE;
        SetLastError(left);
        return 0;
    }

    /* Shown and painted, its controls too, before the program has it (Q24FIND). */
    ShowWindow(box, SW_SHOWNORMAL);
    RedrawWindow(box, NULL, 0, RDW_UPDATENOW | RDW_ALLCHILDREN);
    comdlg32_error = 0;
    SetLastError(left);

    return box;
}

HWND WINAPI FindTextA(void *lpfr)
{
    return run_box((FINDREPLACEA *) lpfr, FALSE);
}

HWND WINAPI ReplaceTextA(void *lpfr)
{
    return run_box((FINDREPLACEA *) lpfr, TRUE);
}
