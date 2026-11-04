/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_gateway.h"
#include "gui_gdi.h"
#include "gui_metrics.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

/*
 * FindTextA's box (ADR-122), as Windows 95 makes it for Notepad (Q24FIND): a
 * modeless dialog of the system's dialog class, owned by the program's
 * window, its controls where Windows 95 put them for its own font, run by
 * the program's message loop through IsDialogMessageA. Each action writes
 * the box's state back into the program's FINDREPLACEA and sends the owner
 * the registered FINDMSGSTRING naming that structure; Cancel, Escape and
 * the close box send FR_DIALOGTERM and then destroy the box.
 *
 * The controls keep Windows 95's pixels, measured for MS Sans Serif 8, and are
 * told that font, as a template's dialog manager tells them. Where the box
 * goes is held to Q24FIND's place relative to the owner's client area
 * (PROVISIONAL).
 */

#define FR_DOWN 0x00000001U
#define FR_WHOLEWORD 0x00000002U
#define FR_MATCHCASE 0x00000004U
#define FR_FINDNEXT 0x00000008U
#define FR_DIALOGTERM 0x00000040U

/* The flags the box decides each time it writes the structure back. */
#define FR_BOX_FLAGS (FR_DOWN | FR_WHOLEWORD | FR_MATCHCASE | FR_FINDNEXT | FR_DIALOGTERM)

/* FINDREPLACEA's fields the box reads and writes, at their offsets. */
#define FINDREPLACE_FLAGS 12U
#define FINDREPLACE_FIND_WHAT 16U
#define FINDREPLACE_FIND_WHAT_LENGTH 24U

#define FINDMSGSTRING "commdlg_FindReplace"

/* The controls, as COMMDLG.H numbers them. */
#define ID_LABEL 0xFFFFU
#define ID_EDIT 0x0480U
#define ID_WHOLE_WORD 0x0410U
#define ID_MATCH_CASE 0x0411U
#define ID_DIRECTION 0x0430U
#define ID_UP 0x0420U
#define ID_DOWN 0x0421U
#define ID_HELP 0x040EU

#define DC_HASDEFID 0x534BU

#define WS_POPUP 0x80000000U
#define WS_CHILD 0x40000000U
#define WS_VISIBLE 0x10000000U
#define WS_CLIPSIBLINGS 0x04000000U
#define WS_CAPTION 0x00C00000U
#define WS_SYSMENU 0x00080000U
#define WS_GROUP 0x00020000U
#define WS_TABSTOP 0x00010000U
#define DS_3DLOOK 0x0004U
#define DS_SETFONT 0x0040U
#define DS_MODALFRAME 0x0080U
#define DS_CONTEXTHELP 0x2000U
#define ES_AUTOHSCROLL 0x0080U
#define BS_AUTOCHECKBOX 0x0003U
#define BS_GROUPBOX 0x0007U
#define BS_AUTORADIOBUTTON 0x0009U

#define WS_EX_DLGMODALFRAME 0x00000001U
#define WS_EX_CLIENTEDGE 0x00000200U
#define WS_EX_CONTEXTHELP 0x00000400U
#define WS_EX_CONTROLPARENT 0x00010000U

#define BM_GETCHECK 0x00F0U
#define BM_SETCHECK 0x00F1U
#define BM_SETSTYLE 0x00F4U

/* Q24FIND's box: 360 by 126, its client 354 by 101. */
#define BOX_STYLE                                                                                  \
    (WS_POPUP | WS_CLIPSIBLINGS | WS_CAPTION | WS_SYSMENU | DS_CONTEXTHELP | DS_MODALFRAME |       \
     DS_SETFONT | DS_3DLOOK)
#define BOX_EX_STYLE (WS_EX_DLGMODALFRAME | WS_EX_CONTEXTHELP | WS_EX_CONTROLPARENT)
#define BOX_CLIENT_WIDTH 354
#define BOX_CLIENT_HEIGHT 101

/*
 * Where the box went from the owner's client area (Q24FIND: 89,182 for
 * 44,63; the 16-colour screen put it on a multiple of 8 across, at 88).
 */
#define BOX_FROM_OWNER_X 45
#define BOX_FROM_OWNER_Y 119

/* MS Sans Serif 8's dialog base units (Q24FIND: MapDialogRect(4,8) is 6,13). */
#define BOX_BASE_X 6
#define BOX_BASE_Y 13

/* What the box's text keeps: Notepad's buffer is 32 bytes. */
#define FIND_TEXT_SIZE 128U

/* One box per process is all a program has asked for (PROVISIONAL). */
#define FIND_BOXES 4U

typedef struct FindBox
{
    uint32_t box;
    uint32_t owner;
    uint32_t pid;
    /* The program's FINDREPLACEA. */
    uint32_t address;
    /* The control that had the focus when the box last lost the foreground. */
    uint32_t saved_focus;
} FindBox;

static FindBox boxes[FIND_BOXES];

typedef struct FindControl
{
    const char *class_name;
    uint32_t id;
    const char *text;
    RECT rect;
    uint32_t style;
} FindControl;

/* Q24FIND's controls, in their order, in the box's client coordinates. */
static const FindControl controls[] = {
    {"Static", ID_LABEL, "Fi&nd what:", {6, 13, 69, 26}, WS_VISIBLE},
    {"Edit", ID_EDIT, NULL, {71, 11, 263, 31}, WS_VISIBLE | WS_GROUP | WS_TABSTOP | ES_AUTOHSCROLL},
    /* Hidden and disabled: FR_HIDEWHOLEWORD, which Notepad asks for. */
    {"Button",
     ID_WHOLE_WORD,
     "Match &whole word only",
     {6, 42, 156, 62},
     WS_DISABLED | WS_GROUP | WS_TABSTOP | BS_AUTOCHECKBOX},
    {"Button",
     ID_MATCH_CASE,
     "Match &case",
     {6, 68, 102, 88},
     WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX},
    {"Button", ID_DIRECTION, "Direction", {161, 42, 263, 88}, WS_VISIBLE | BS_GROUPBOX},
    {"Button", ID_UP, "&Up", {167, 62, 205, 82}, WS_VISIBLE | WS_GROUP | BS_AUTORADIOBUTTON},
    {"Button", ID_DOWN, "&Down", {207, 62, 260, 82}, WS_VISIBLE | WS_TABSTOP | BS_AUTORADIOBUTTON},
    {"Button",
     IDOK,
     "&Find Next",
     {273, 8, 348, 31},
     WS_VISIBLE | WS_GROUP | WS_TABSTOP | BS_DEFPUSHBUTTON},
    {"Button",
     IDCANCEL,
     "Cancel",
     {273, 37, 348, 60},
     WS_VISIBLE | WS_GROUP | WS_TABSTOP | BS_PUSHBUTTON},
    /* Hidden and disabled: no FR_SHOWHELP. */
    {"Button", ID_HELP, "&Help", {273, 73, 348, 96}, WS_DISABLED | WS_GROUP | WS_TABSTOP},
};

#define CONTROL_COUNT (sizeof(controls) / sizeof(controls[0]))

static FindBox *box_of(uint32_t hwnd)
{
    for (uint32_t index = 0; index < FIND_BOXES; index++) {
        if (boxes[index].box != 0 && boxes[index].box == hwnd) {
            return &boxes[index];
        }
    }

    return NULL;
}

bool user32_is_find_box(uint32_t hwnd)
{
    return hwnd != 0 && box_of(hwnd) != NULL;
}

/* Whether @p hwnd is one of the box's controls. */
static bool on_box(uint32_t box, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    return window != NULL && window->parent == box;
}

static uint32_t checked(const GuiCall *call, uint32_t box, uint32_t id)
{
    uint32_t check = 0;

    user32_send(call, user32_dialog_item(box, id), BM_GETCHECK, 0, 0, &check);

    return check;
}

/*
 * The box's state written back into the program's structure: the text, as
 * much as its buffer holds, and the flags the box decides, with @p action;
 * the others are the program's (Q24FIND fr lines).
 */
static bool write_back(const GuiCall *call, const FindBox *state, uint32_t action)
{
    uint32_t flags;
    uint32_t find_what;
    uint16_t length;
    const uint8_t *base = (const uint8_t *) (uintptr_t) state->address;

    if (!process_copy_in(&flags, base + FINDREPLACE_FLAGS, sizeof(flags)) ||
        !process_copy_in(&find_what, base + FINDREPLACE_FIND_WHAT, sizeof(find_what)) ||
        !process_copy_in(&length, base + FINDREPLACE_FIND_WHAT_LENGTH, sizeof(length))) {
        return false;
    }

    const GuiWindow *edit = user32_window(user32_dialog_item(state->box, ID_EDIT));

    if (edit != NULL && length > 0) {
        char text[FIND_TEXT_SIZE];
        uint32_t size = strlen(edit->title);

        if (size > (uint32_t) length - 1U) {
            size = (uint32_t) length - 1U;
        }
        if (size > sizeof(text) - 1U) {
            size = sizeof(text) - 1U;
        }
        memcpy(text, edit->title, size);
        text[size] = '\0';
        (void) process_copy_out((void *) (uintptr_t) find_what, text, size + 1U);
    }

    flags &= ~FR_BOX_FLAGS;
    flags |= action;
    if (checked(call, state->box, ID_DOWN) != 0) {
        flags |= FR_DOWN;
    }
    if (checked(call, state->box, ID_MATCH_CASE) != 0) {
        flags |= FR_MATCHCASE;
    }
    if (checked(call, state->box, ID_WHOLE_WORD) != 0) {
        flags |= FR_WHOLEWORD;
    }

    return process_copy_out((void *) (uintptr_t) (state->address + FINDREPLACE_FLAGS), &flags,
                            sizeof(flags));
}

/* The owner told of an action, by the message every common dialog's owner registers. */
static void tell_owner(const GuiCall *call, uint32_t box, uint32_t action)
{
    FindBox *state = box_of(box);

    if (state == NULL || !write_back(call, state, action)) {
        return;
    }

    user32_send(call, state->owner, user32_register_message(FINDMSGSTRING), 0, state->address,
                NULL);
}

/* The box goes after its owner has heard it is going (Q24FIND, cancel). */
static void terminate(const GuiCall *call, uint32_t box)
{
    tell_owner(call, box, FR_DIALOGTERM);

    FindBox *state = box_of(box);

    if (state != NULL) {
        memset(state, 0, sizeof(*state));
    }
    if (user32_window(box) != NULL) {
        (void) user32_destroy_window(call, box);
        user32_pointer_moved_under();
    }
}

/* Find Next can be pressed only with something to find (Q24FIND, type). */
static void follow_text(const GuiCall *call, uint32_t box)
{
    const GuiWindow *edit = user32_window(user32_dialog_item(box, ID_EDIT));
    bool has_text = edit != NULL && edit->title[0] != '\0';
    const GuiWindow *find_next = user32_window(user32_dialog_item(box, IDOK));

    if (find_next != NULL && ((find_next->style & WS_DISABLED) == 0) != has_text) {
        (void) user32_enable_window(call, find_next->hwnd, has_text);
    }
}

/* The first control Tab stops at, its text all selected if it has any. */
static void focus_first(const GuiCall *call, uint32_t box)
{
    uint32_t edit = user32_dialog_item(box, ID_EDIT);

    user32_send(call, edit, EM_SETSEL, 0, 0xFFFFFFFFU, NULL);
    user32_set_focus(call, edit);
}

/*
 * The box keeps which control had the focus while it is not active, and
 * gives it back when it is again; the window that has the focus then is
 * asked what it is first, as a dialog moving the focus asks (Q24FIND,
 * refocus). Either way the default button is styled again, which redraws
 * it from its next WM_PAINT (Q24FIND, owner and refocus).
 */
static void activated(const GuiCall *call, uint32_t box, bool active)
{
    FindBox *state = box_of(box);
    uint32_t focus = user32_desktop()->focus;

    if (state == NULL) {
        return;
    }

    if (!active) {
        state->saved_focus = on_box(box, focus) ? focus : 0;
    } else if (state->saved_focus != 0 && on_box(box, state->saved_focus)) {
        if (focus != 0 && !on_box(box, focus)) {
            user32_send(call, focus, WM_GETDLGCODE, 0, 0, NULL);
        }
        user32_set_focus(call, state->saved_focus);
    } else {
        focus_first(call, box);
    }

    user32_send(call, user32_dialog_item(box, IDOK), BM_SETSTYLE, BS_DEFPUSHBUTTON, TRUE, NULL);
}

uint32_t user32_find_box_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                   uint32_t wparam, uint32_t lparam)
{
    switch (message) {
    case WM_COMMAND: {
        uint32_t id = wparam & 0xFFFFU;
        uint32_t code = wparam >> 16;
        const GuiWindow *find_next = user32_window(user32_dialog_item(hwnd, IDOK));

        if (id == IDOK && find_next != NULL && (find_next->style & WS_DISABLED) == 0) {
            tell_owner(call, hwnd, FR_FINDNEXT);
        } else if (id == IDCANCEL) {
            terminate(call, hwnd);
        } else if (id == ID_EDIT && code == EN_CHANGE) {
            follow_text(call, hwnd);
        }
        return 0;
    }
    case WM_CLOSE:
        terminate(call, hwnd);
        return 0;
    case WM_ACTIVATE:
        activated(call, hwnd, (wparam & 0xFFFFU) != WA_INACTIVE);
        return 0;
    case WM_SETFOCUS:
        focus_first(call, hwnd);
        return 0;
    case DM_GETDEFID:
        return IDOK | (DC_HASDEFID << 16);
    case WM_GETFONT:
        return user32_window_font(hwnd);
    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}

static uint32_t create_control(const GuiCall *call, uint32_t box, const FindControl *control,
                               const char *text)
{
    User32Create request = {
        .ex_style = WS_EX_NOPARENTNOTIFY | (control->id == ID_EDIT ? WS_EX_CLIENTEDGE : 0),
        .window_class =
            gui_class_find(&user32_desktop()->classes, call->context.pid, control->class_name),
        .style = WS_CHILD | control->style,
        .x = control->rect.left,
        .y = control->rect.top,
        .width = control->rect.right - control->rect.left,
        .height = control->rect.bottom - control->rect.top,
        .parent = box,
        .menu = control->id,
        .instance = USER32_IMAGE_BASE,
        .name = text,
        .class_name = control->class_name,
    };
    uint32_t hwnd = user32_create_window(call, &request);

    if (hwnd != 0) {
        user32_send(call, hwnd, WM_SETFONT, user32_window_font(box), FALSE, NULL);
    }

    return hwnd;
}

static uint32_t create_box(const GuiCall *call, uint32_t owner, const char *text)
{
    const GuiWindow *owner_window = user32_window(owner);

    if (owner_window == NULL) {
        return 0;
    }

    RECT client = {0, 0, BOX_CLIENT_WIDTH, BOX_CLIENT_HEIGHT};
    RECT outer = gui_metrics_adjust(BOX_STYLE, BOX_EX_STYLE, client);
    User32Create request = {
        .ex_style = BOX_EX_STYLE,
        .window_class =
            gui_class_find(&user32_desktop()->classes, call->context.pid, USER32_DIALOG_CLASS),
        .style = BOX_STYLE,
        .x = owner_window->client.left + BOX_FROM_OWNER_X,
        .y = owner_window->client.top + BOX_FROM_OWNER_Y,
        .width = outer.right - outer.left,
        .height = outer.bottom - outer.top,
        .parent = owner,
        .instance = USER32_IMAGE_BASE,
        .name = "Find",
        .class_name = USER32_DIALOG_CLASS,
    };
    uint32_t box = user32_create_window(call, &request);
    GuiWindow *window = user32_window(box);

    if (window == NULL) {
        return 0;
    }

    /* The template's font, "8, MS Sans Serif", is DEFAULT_GUI_FONT's (Q24FIND box_font). */
    window->dialog_base_x = BOX_BASE_X;
    window->dialog_base_y = BOX_BASE_Y;
    window->font = gui_gdi_stock(GUI_STOCK_DEFAULT_GUI_FONT);

    for (uint32_t index = 0; index < CONTROL_COUNT; index++) {
        const FindControl *control = &controls[index];

        if (create_control(call, box, control, control->id == ID_EDIT ? text : control->text) ==
            0) {
            (void) user32_destroy_window(call, box);
            return 0;
        }
    }

    return box;
}

/*
 * The box is made hidden, set from the structure, then shown, which
 * activates it and gives the focus to its text with the text selected
 * (Q24FIND, create and second); its controls are painted before FindTextA
 * returns, as Windows 95 updates a dialog it shows. The pointer hears of the
 * box coming and going, as it hears of anything that moves under it.
 */
uint32_t user32_find_box(const GuiCall *call, uint32_t address, const User32FindRequest *request)
{
    FindBox *state = NULL;

    for (uint32_t index = 0; index < FIND_BOXES && state == NULL; index++) {
        if (boxes[index].box == 0 || user32_window(boxes[index].box) == NULL) {
            state = &boxes[index];
        }
    }
    if (state == NULL || request->find_what_length == 0) {
        return 0;
    }

    char text[FIND_TEXT_SIZE];
    uint32_t limit = request->find_what_length - 1U;

    text[0] = '\0';
    if (process_user_string(text, sizeof(text), (const char *) (uintptr_t) request->find_what) ==
        UserAccessFault) {
        return 0;
    }
    if (strlen(text) > limit) {
        text[limit] = '\0';
    }

    uint32_t box = create_box(call, request->owner, text);

    if (box == 0) {
        return 0;
    }

    memset(state, 0, sizeof(*state));
    state->box = box;
    state->owner = request->owner;
    state->pid = call->context.pid;
    state->address = address;

    user32_send(call, user32_dialog_item(box, ID_EDIT), EM_LIMITTEXT, limit, 0, NULL);
    user32_send(call, user32_dialog_item(box, ID_MATCH_CASE), BM_SETCHECK,
                (request->flags & FR_MATCHCASE) != 0 ? 1U : 0U, 0, NULL);
    user32_send(call, user32_dialog_item(box, (request->flags & FR_DOWN) != 0 ? ID_DOWN : ID_UP),
                BM_SETCHECK, 1, 0, NULL);
    follow_text(call, box);

    user32_show(call, box);
    user32_update_family(call, box);
    user32_pointer_moved_under();

    return user32_window(box) != NULL ? box : 0;
}
