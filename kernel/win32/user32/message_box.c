/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1993, 1994, 1996 Alexandre Julliard (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

#include "system_sounds.h"
#include "user32.h"

#include "frames.h"
#include "gui_dialog.h"
#include "gui_frame.h"
#include "gui_gateway.h"
#include "gui_metrics.h"
#include "gui_paint.h"
#include "icon.h"
#include "libk.h"
#include "paging.h"
#include "physmap.h"
#include "process.h"
#include "text.h"
#include "thread.h"
#include "user32_internal.h"

/*
 * MessageBoxA (ADR-107): a dialog of the system's dialog class, its text in
 * a STATIC and a BUTTON for each answer, run modally in the kernel. Its
 * loop is a dialog's: each message is taken as GetMessageA takes it, the
 * box's own keys are the box's as IsDialogMessageA makes them, and
 * everything else is dispatched to its window's procedure on this thread,
 * the owner's timers too (Q21MBOX). It sends its owner no WM_ENTERIDLE
 * (Q20MENU's first run waited for one). The owner is disabled while the box
 * is up and given back its activation and focus afterwards.
 *
 * The box is laid out in dialog units of its font, as create_box says,
 * which is how every box Q21MBOX and SHOTSU measured came out. The icons
 * are pictures of my own, or Windows 95's in a build made with them
 * (FOREVER95_WIN95_ASSETS).
 *
 * The text is the box's own, not its STATIC's 128-byte title: a program's
 * messages run longer (Notepad's "Not enough memory" is 140 bytes). A text
 * longer than the box keeps is cut.
 *
 * The same loop runs the boxes the system makes from templates of its own
 * (user32_system_box, SHELL32's about box): laid out as the dialog manager
 * lays out a template, each control saying its own text, and ended by OK,
 * Esc or the close box. MDI's "Select Window" tells its owner WM_ENTERIDLE,
 * as any other dialog does (Q41MDIB, more).
 */

#define MB_TYPEMASK 0x000FU
#define DS_CENTER 0x0800U
#define MB_ICONMASK 0x00F0U
#define MB_DEFMASK 0x0F00U
/* A Help button after the others. */
#define MB_HELP 0x4000U
/* The program's own icon. */
#define MB_USERICON 0x0080U

#define MB_ICONHAND 0x0010U
#define MB_ICONQUESTION 0x0020U
#define MB_ICONEXCLAMATION 0x0030U
#define MB_ICONASTERISK 0x0040U

#define MB_OK 0x0000U
#define MB_OKCANCEL 0x0001U
#define MB_ABORTRETRYIGNORE 0x0002U
#define MB_YESNOCANCEL 0x0003U
#define MB_YESNO 0x0004U
#define MB_RETRYCANCEL 0x0005U

#define IDABORT 3U
#define IDRETRY 4U
#define IDIGNORE 5U
#define IDYES 6U
#define IDNO 7U
#define IDCLOSE 8U
#define IDHELP 9U

/* A type of the system's own, past any a program's MessageBoxA can give: one button, Close. */
#define BOX_CLOSE_ONLY 0x80000000U

#define DC_HASDEFID 0x534BU

/* What a HELPINFO is about: a window. */
#define HELPINFO_WINDOW 1

#define WS_POPUP 0x80000000U
#define WS_CHILD 0x40000000U
#define WS_VISIBLE 0x10000000U
#define WS_CAPTION 0x00C00000U
#define WS_SYSMENU 0x00080000U
#define WS_TABSTOP 0x00010000U
#define WS_GROUP 0x00020000U
#define DS_ABSALIGN 0x0001U
#define DS_3DLOOK 0x0004U
#define DS_SETFONT 0x0040U
#define DS_MODALFRAME 0x0080U
#define DS_NOIDLEMSG 0x0100U
#define DS_SETFOREGROUND 0x0200U
#define MB_SETFOREGROUND 0x00010000U
#define WS_EX_CONTROLPARENT 0x00010000U
#define STM_SETICON 0x0170U
#define WM_INITDIALOG 0x0110U
#define SS_LEFT 0x0000U
#define SS_ICON 0x0003U
#define IDI_HAND 32513U
#define IDI_QUESTION 32514U
#define IDI_EXCLAMATION 32515U
#define IDI_ASTERISK 32516U
#define IDI_WINLOGO 32517U
#define SS_NOPREFIX 0x0080U
#define SS_EDITCONTROL 0x2000U

/* The text's control id, and the icon's, as Windows 95 numbers them (Q21MBOX; Q86BARE). */
#define MESSAGE_BOX_TEXT_ID 0xFFFFU
#define MESSAGE_BOX_ICON_ID 10U

/* The layout, in dialog units but for the icon's own width (create_box). */
#define BOX_MARGIN 7
#define BOX_ICON 21
#define BOX_ICON_PIXELS 32
#define BOX_ICON_GAP 10
#define BOX_TEXT_TO_BUTTONS 9
#define BOX_BUTTON_WIDTH 50
#define BOX_BUTTON_HEIGHT 14
#define BOX_BUTTON_GAP 4
/* What the caption has beside its words, in pixels: twice as much as one of its buttons takes. */
#define BOX_BESIDE_CAPTION 36
/*
 * How far below the middle of the work area the box goes, in dialog units:
 * the same 5 under Program Manager's whole screen and under Explorer's
 * taskbar, owned or not (Q98SHLE's eight boxes, R11 C2 §9).
 */
#define BOX_LOWER 5

#define DT_WORDBREAK 0x00000010U
#define DT_EDITCONTROL 0x00002000U
#define DT_EXPANDTABS 0x00000040U
#define DT_NOPREFIX 0x00000800U

#define MESSAGE_BOX_TEXT_SIZE 1024U
#define MESSAGE_BOX_CAPTION_SIZE 256U
#define MESSAGE_BOX_BUTTONS 6U
/* A button's kind, its style's low four bits. */
#define BUTTON_KIND 0x0000000FU

/* What MessageBoxIndirectA gives a box beyond its words and its type. */
typedef struct BoxExtras
{
    /* The program's icon. */
    uint32_t icon;
    /* Whom Help calls, 0 for the owner, and about what. */
    uint32_t help_procedure;
    uint32_t help_id;
} BoxExtras;

typedef struct MessageBoxState
{
    /* The box opened after this one, by whichever thread. */
    struct MessageBoxState *next;
    /* The thread whose box it is, which waits in its loop. */
    uint32_t tid;
    uint32_t box;
    uint32_t owner;
    uint32_t ids[MESSAGE_BOX_BUTTONS];
    uint32_t count;
    uint32_t default_id;
    /*
     * A box with only OK numbers it IDCANCEL, and answers IDOK for it
     * (Q21MBOX, mb_ok); its default stays IDOK, the button no button has
     * (Q86ERR, Q99BARE2: def=0x534B0001 with the focus on button 2).
     */
    bool lone_ok;
    /* A key is being taken by the box, whose Enter comes as IDOK. */
    bool takes_key;
    BoxExtras extras;
    /* The icon drawn, or NULL for none. */
    const GfxIconImage *icon;
    bool done;
    uint32_t answer;
    /* A box made from a template, whose controls each say their own text. */
    bool from_template;
    /* What such a box does beyond OK and Cancel, and for whom. */
    const User32BoxHandler *handler;
    void *context;
    /* The text, which its control breaks into lines as DrawTextA does. */
    char text[MESSAGE_BOX_TEXT_SIZE];
    /* The control first focused, when it is not the default button. */
    uint32_t focus_id;
    /* The owner is told WM_ENTERIDLE as nothing waits. */
    bool tells_idle;
} MessageBoxState;

_Static_assert(sizeof(MessageBoxState) <= VM_PAGE_SIZE, "a box is kept in one frame");

/*
 * The boxes open now, the oldest first, each in a frame of its own: a box
 * opens over a box, and every program may have some open at once.
 */
static MessageBoxState *boxes;

static MessageBoxState *state_of(uint32_t box)
{
    for (MessageBoxState *state = boxes; state != NULL; state = state->next) {
        if (state->box != 0 && state->box == box) {
            return state;
        }
    }

    return NULL;
}

static MessageBoxState *take_state(const GuiCall *call)
{
    uint32_t frame;

    if (!gui_op_may_block(call->op) ||
        frame_alloc(paging_kernel_space()->allocator, &frame) != PhysOk) {
        return NULL;
    }

    MessageBoxState *state = phys_to_virt(frame);
    MessageBoxState **last = &boxes;

    while (*last != NULL) {
        last = &(*last)->next;
    }
    state->tid = call->context.tid;
    *last = state;

    return state;
}

/* Takes the box that @p at points to out of the list, and gives its frame back. */
static void drop_state(MessageBoxState **at)
{
    MessageBoxState *state = *at;

    *at = state->next;
    frame_free(paging_kernel_space()->allocator, virt_to_phys_kernel_direct(state));
}

static void give_back_state(MessageBoxState *state)
{
    for (MessageBoxState **at = &boxes; *at != NULL; at = &(*at)->next) {
        if (*at == state) {
            drop_state(at);
            return;
        }
    }
}

void user32_message_boxes_forget_thread(uint32_t tid)
{
    MessageBoxState **at = &boxes;

    while (*at != NULL) {
        if ((*at)->tid == tid) {
            drop_state(at);
        } else {
            at = &(*at)->next;
        }
    }
}

uint32_t user32_message_boxes_live(void)
{
    uint32_t live = 0;

    for (const MessageBoxState *state = boxes; state != NULL; state = state->next) {
        live++;
    }

    return live;
}

bool user32_is_message_box(uint32_t hwnd)
{
    return hwnd != 0 && state_of(hwnd) != NULL;
}

uint32_t user32_message_box_owner(uint32_t hwnd)
{
    const MessageBoxState *state = state_of(hwnd);

    return state != NULL ? state->owner : 0;
}

static const char *button_text(uint32_t id)
{
    switch (id) {
    case IDOK:
        return "OK";
    case IDCANCEL:
        return "Cancel";
    case IDABORT:
        return "&Abort";
    case IDRETRY:
        return "&Retry";
    case IDIGNORE:
        return "&Ignore";
    case IDYES:
        return "&Yes";
    case IDCLOSE:
        return "&Close";
    case IDHELP:
        return "&Help";
    default:
        return "&No";
    }
}

/* The buttons a type asks for, in order. */
static void buttons_of(MessageBoxState *state, uint32_t type)
{
    static const uint32_t sets[][MESSAGE_BOX_BUTTONS + 1] = {
        [MB_OK] = {1, IDCANCEL},
        [MB_OKCANCEL] = {2, IDOK, IDCANCEL},
        [MB_ABORTRETRYIGNORE] = {3, IDABORT, IDRETRY, IDIGNORE},
        [MB_YESNOCANCEL] = {3, IDYES, IDNO, IDCANCEL},
        [MB_YESNO] = {2, IDYES, IDNO},
        [MB_RETRYCANCEL] = {2, IDRETRY, IDCANCEL},
    };
    uint32_t kind = type & MB_TYPEMASK;

    if (kind > MB_RETRYCANCEL) {
        kind = MB_OK;
    }

    state->count = sets[kind][0];
    for (uint32_t index = 0; index < state->count; index++) {
        state->ids[index] = sets[kind][index + 1];
    }
    state->lone_ok = kind == MB_OK;
    if ((type & BOX_CLOSE_ONLY) != 0) {
        state->ids[0] = IDCLOSE;
        state->count = 1;
        state->lone_ok = false;
    }
    if ((type & MB_HELP) != 0) {
        state->ids[state->count++] = IDHELP;
    }

    uint32_t default_index = (type & MB_DEFMASK) >> 8;

    state->default_id = state->ids[default_index < state->count ? default_index : 0];
}

/* The picture an MB_ICON* asks for, a gfx_icon_id_t; -1 for a kind Windows 95 has none for. */
static int32_t picture_of(uint32_t type)
{
    switch (type & MB_ICONMASK) {
    case MB_ICONHAND:
        return GfxIconHand;
    case MB_ICONQUESTION:
        return GfxIconQuestion;
    case MB_ICONEXCLAMATION:
        return GfxIconExclamation;
    case MB_ICONASTERISK:
        return GfxIconAsterisk;
    default:
        return -1;
    }
}

/* The IDI_ resource an MB_ICON* names, which a picture_of picture has. */
static uint32_t icon_id_of(uint32_t type)
{
    switch (type & MB_ICONMASK) {
    case MB_ICONHAND:
        return IDI_HAND;
    case MB_ICONQUESTION:
        return IDI_QUESTION;
    case MB_ICONEXCLAMATION:
        return IDI_EXCLAMATION;
    /*
     * A program's own icon goes by a system one's number as well, not by its
     * own (Q119BOX own icon); which one, the probe could not print
     * (PROVISIONAL).
     */
    case MB_USERICON:
        return IDI_WINLOGO;
    default:
        return IDI_ASTERISK;
    }
}

/* The box's client: the dialog's face, and the icon where the text leaves room for it. */
static void paint_box(const GuiCall *call, uint32_t hwnd, const MessageBoxState *state)
{
    PAINTSTRUCT painted;
    uint32_t hdc = user32_begin_paint(call, hwnd, &painted);

    if (hdc == 0) {
        return;
    }

    const GuiWindow *window = user32_window(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();

    if (window != NULL && dc != NULL && surface != NULL && state->icon != NULL) {
        GuiRegion visible;

        user32_visible(window, dc->clip, &visible);
        user32_draw_begin(&visible);
        gui_paint_icon(surface, &visible,
                       window->client.left + gui_dialog_x(BOX_MARGIN, window->dialog_base_x),
                       window->client.top + gui_dialog_y(BOX_MARGIN, window->dialog_base_y),
                       state->icon);
        user32_draw_end();
    }
    user32_end_paint(call, hdc);
}

/* The text a message box's text control draws, or NULL for any other window. */
const char *user32_message_box_text(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || window->id != MESSAGE_BOX_TEXT_ID) {
        return NULL;
    }

    const MessageBoxState *state = state_of(window->parent);

    return state != NULL && !state->from_template ? state->text : NULL;
}

static uint32_t create_child(const GuiCall *call, uint32_t box, const char *class_name,
                             uint32_t style, uint32_t ex_style, RECT rect, uint32_t id,
                             const char *text)
{
    User32Create request = {
        .ex_style = WS_EX_NOPARENTNOTIFY | ex_style,
        .window_class = gui_class_find_system(&user32_desktop()->classes, class_name),
        .style = WS_CHILD | style,
        .x = rect.left,
        .y = rect.top,
        .width = rect.right - rect.left,
        .height = rect.bottom - rect.top,
        .parent = box,
        .menu = id,
        .instance = USER32_IMAGE_BASE,
        .name = text,
        .class_name = class_name,
    };

    uint32_t hwnd = user32_create_window(call, &request);

    /*
     * Its text and buttons are in MS Sans Serif 8, as Windows 95's message
     * font names it (Q35FONT ncf: message), which is DEFAULT_GUI_FONT's.
     */
    if (hwnd != 0) {
        user32_send(call, hwnd, WM_SETFONT, gui_gdi_stock(GUI_STOCK_DEFAULT_GUI_FONT), FALSE, NULL);
    }

    return hwnd;
}

/* Pixels across as the nearest whole number of dialog units, for base units @p base. */
static int32_t dialog_units(int32_t pixels, int32_t base)
{
    return (4 * pixels + base / 2) / base;
}

/*
 * The box, laid out as Windows 95 builds it, but for some texts with tabs or
 * blanks at a line's end. Across, it is reckoned in pixels,
 * and each place and width is then made the nearest dialog unit of its font,
 * MS Sans Serif 8 (6 by 13), for the dialog that is made of them, which maps
 * them back as MapDialogRect does (asked of Windows 95 on 2026-12-30: 540
 * boxes, one to three buttons, with and without an icon):
 * - the text is as wide as DrawTextA measures it, broken at words where a line
 *   would make the box wider than 5/8 of the screen: at 372 pixels, or 325
 *   beside an icon, on a screen of 640 (PROVISIONAL on any other);
 * - 7 units of margin on both sides, an icon of 32 pixels and 10 units after
 *   it; or, where that is more, as wide as the buttons and the margins, or as
 *   the caption and what is beside it, but no wider than a text could make it;
 * - the buttons 50 units wide and 4 apart in the middle, and the box in the
 *   middle of the screen, halves rounded left; its frame, which this leaves
 *   out, puts it three pixels right of there;
 * - the text's control a pixel wider than the text, rounded up to units.
 *
 * Down, it goes by units (Q21MBOX, SHOTSU): the text a pixel higher than its
 * lines, rounded up; an icon in a square of 21 in the corner and the text level
 * with its middle; the buttons 14 high and 9 below the text or the icon; and
 * the box 5 below where the same rule puts it down the screen. The box is
 * owned by the window it was asked for (Q92RUN errbox: own=ow).
 */
static uint32_t create_box(const GuiCall *call, MessageBoxState *state, uint32_t owner,
                           const char *text, const char *caption, uint32_t type)
{
    GfxFace face = user32_font_face(gui_gdi_stock(GUI_STOCK_DEFAULT_GUI_FONT));
    int32_t base_x = gui_font_base_width(&face);
    int32_t base_y = gfx_face_height(&face);
    int32_t picture = picture_of(type);
    bool icon = (type & MB_ICONMASK) != 0;
    uint32_t length = (uint32_t) strlen(text);

    /* The icon is a control of the box's, not painted by it. */
    state->icon = NULL;
    if (length >= sizeof(state->text)) {
        length = sizeof(state->text) - 1U;
    }
    memcpy(state->text, text, length);
    state->text[length] = '\0';

    uint32_t style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME;
    RECT frame = gui_metrics_adjust(style, 0, (RECT) {0, 0, 0, 0});
    int32_t margin = gui_dialog_x(BOX_MARGIN, base_x);
    int32_t text_left = margin;
    int32_t count = (int32_t) state->count;
    int32_t button_step = gui_dialog_x(BOX_BUTTON_WIDTH + BOX_BUTTON_GAP, base_x);
    int32_t buttons = count * button_step - gui_dialog_x(BOX_BUTTON_GAP, base_x);

    if (icon) {
        text_left += BOX_ICON_PIXELS + gui_dialog_x(BOX_ICON_GAP, base_x);
    }

    /* What is beside the text, and the text no narrower than the buttons ask. */
    int32_t beside = text_left + margin;
    int32_t most = gui_screen_width() * 5 / 8 - (frame.right - frame.left) - beside;
    RECT laid = user32_text_rect_face(&face, (RECT) {0, 0, most, 0}, state->text, length,
                                      DT_WORDBREAK | DT_EDITCONTROL | DT_EXPANDTABS | DT_NOPREFIX);
    int32_t lines = (laid.bottom - laid.top) / base_y;
    int32_t text_width = laid.right - laid.left;

    if (text_width < buttons + 2 * margin - beside) {
        text_width = buttons + 2 * margin - beside;
    }

    GfxFace caption_face = gui_font_interface_face(GuiFontCaption);
    int32_t captioned = gfx_text_width(&caption_face, caption, (uint32_t) strlen(caption), NULL) +
                        gfx_face_overhang(&caption_face) + BOX_BESIDE_CAPTION - beside;

    if (text_width < captioned) {
        text_width = captioned < most ? captioned : most;
    }

    int32_t box_width = text_width + beside;
    /* A pixel more than its lines, rounded up to units; DrawTextA answers 1 for no text. */
    int32_t text_height = lines > 0 ? lines * base_y : 1;
    int32_t text_cy = (8 * (text_height + 1) + base_y - 1) / base_y;
    /*
     * Beside the icon, a line of text is centred on it (Q21MBOX, SHOTSU), two
     * start 2 units below the margin (W34, W35) and more at the margin (B13;
     * three and four lines asked of Windows 95 on 2026-12-30).
     */
    int32_t text_y = icon && text_cy < BOX_ICON - 1
                         ? BOX_MARGIN + (BOX_ICON - text_cy - (lines <= 1 ? 1 : 0)) / 2
                         : BOX_MARGIN;
    int32_t below = text_y + text_cy;

    if (icon && BOX_MARGIN + BOX_ICON > below) {
        below = BOX_MARGIN + BOX_ICON;
    }

    int32_t button_y = below + BOX_TEXT_TO_BUTTONS;
    int32_t cy = button_y + BOX_BUTTON_HEIGHT + BOX_MARGIN;
    RECT work = user32_desktop()->work_area;
    /* The work area's middle in units, rounded up: 148 on the whole screen, 140 on 452. */
    int32_t middle = ((work.top + (work.bottom - work.top) / 2) * 8 + base_y - 1) / base_y;
    RECT client = {0, 0, gui_dialog_x(dialog_units(box_width, base_x), base_x),
                   gui_dialog_y(cy, base_y)};
    RECT outer = gui_metrics_adjust(style, 0, client);
    int32_t width = outer.right - outer.left;
    int32_t height = outer.bottom - outer.top;

    /*
     * A modal frame, whose caption has no icon (Q21MBOX), with a dialog's
     * styles and DS_SETFOREGROUND when MB_SETFOREGROUND asks for it
     * (Q86BARE: 0x94C801C5 and 0x00010101; SHOTSW15's W38: 0x94C803C5).
     */
    User32Create request = {
        .ex_style = WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT,
        .window_class =
            gui_class_find(&user32_desktop()->classes, call->context.pid, USER32_DIALOG_CLASS, 0),
        .style = style | DS_ABSALIGN | DS_3DLOOK | DS_SETFONT | DS_NOIDLEMSG |
                 ((type & MB_SETFOREGROUND) != 0 ? DS_SETFOREGROUND : 0U),
        .x = gui_dialog_x(dialog_units((gui_screen_width() - box_width) / 2, base_x), base_x),
        .y = gui_dialog_y((2 * middle - cy) / 2 + BOX_LOWER, base_y),
        .width = width,
        .height = height,
        .instance = USER32_IMAGE_BASE,
        .name = caption,
        .class_name = USER32_DIALOG_CLASS,
        .parent = owner,
    };
    uint32_t box = user32_create_window(call, &request);
    GuiWindow *window = user32_window(box);

    if (window == NULL) {
        return 0;
    }
    window->dialog_base_x = base_x;
    window->dialog_base_y = base_y;
    /* Only a box with a Help button is told what it is about (Q119BOX question, help). */
    window->help_id = (type & MB_HELP) != 0 ? state->extras.help_id : 0;
    /*
     * MB_OK's and MB_YESNO's boxes show their close box grayed (run 11's
     * Q97U1 and Q97U2; REGEDIT's, R25 and R32), and MB_ABORTRETRYIGNORE's
     * is taken to (PROVISIONAL: never seen); MB_YESNOCANCEL's is not
     * (Notepad's save prompt, run 3's shots).
     */
    uint32_t kind = (type & MB_TYPEMASK) > MB_RETRYCANCEL ? MB_OK : type & MB_TYPEMASK;

    window->close_grayed = kind == MB_OK || kind == MB_YESNO || kind == MB_ABORTRETRYIGNORE;
    /* The box answers WM_GETFONT with the font its controls are told (Q99BARE2 dlgf). */
    window->font = gui_gdi_stock(GUI_STOCK_DEFAULT_GUI_FONT);

    int32_t left = gui_dialog_x(dialog_units(text_left, base_x), base_x);
    int32_t top = gui_dialog_y(text_y, base_y);
    int32_t control_units = (4 * (text_width + 1) + base_x - 1) / base_x;
    RECT text_rect = {left, top, left + gui_dialog_x(control_units, base_x),
                      top + gui_dialog_y(text_cy, base_y)};
    int32_t button_x = (box_width - buttons) / 2;

    /*
     * Its controls in Windows 95's order: the buttons, the first of them
     * starting a group; the icon, a static of its own; the text (Q86BARE,
     * SHOTSB3's B13).
     */
    for (uint32_t index = 0; index < state->count; index++) {
        uint32_t id = state->ids[index];
        int32_t x = gui_dialog_x(dialog_units(button_x, base_x), base_x);
        int32_t y = gui_dialog_y(button_y, base_y);
        RECT button = {x, y, x + gui_dialog_x(BOX_BUTTON_WIDTH, base_x),
                       y + gui_dialog_y(BOX_BUTTON_HEIGHT, base_y)};

        (void) create_child(call, box, "BUTTON",
                            WS_VISIBLE | WS_TABSTOP | (index == 0 ? WS_GROUP : 0U) |
                                (id == state->default_id ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON),
                            0, button, id,
                            state->lone_ok && id == IDCANCEL ? "OK" : button_text(id));
        button_x += button_step;
    }
    if (picture >= 0 || state->extras.icon != 0) {
        int32_t margin_x = gui_dialog_x(BOX_MARGIN, base_x);
        int32_t margin_y = gui_dialog_y(BOX_MARGIN, base_y);
        RECT icon_rect = {margin_x, margin_y, margin_x + 32, margin_y + 32};
        /*
         * The icon's static is named as a template names a resource by
         * number, 0xFF and the id's two bytes (Q99BARE2: "\xFF\x03\x7F" for
         * IDI_EXCLAMATION), and is then given the picture.
         */
        uint32_t named = icon_id_of(type);
        char name[4] = {(char) 0xFF, (char) (named & 0xFFU), (char) (named >> 8), '\0'};
        uint32_t shown = create_child(call, box, "STATIC", WS_VISIBLE | WS_GROUP | SS_ICON, 0,
                                      icon_rect, MESSAGE_BOX_ICON_ID, name);

        if (shown != 0) {
            uint32_t shows = picture >= 0
                                 ? user32_icon_from_system_picture(call, (uint32_t) picture, 32)
                                 : state->extras.icon;

            (void) user32_send(call, shown, STM_SETICON, shows, 0, NULL);
        }
    }
    (void) create_child(call, box, "STATIC",
                        WS_VISIBLE | WS_GROUP | SS_EDITCONTROL | SS_LEFT | SS_NOPREFIX, 0,
                        text_rect, MESSAGE_BOX_TEXT_ID, state->text);

    return box;
}

static bool has_button(const MessageBoxState *state, uint32_t id)
{
    for (uint32_t index = 0; index < state->count; index++) {
        if (state->ids[index] == id) {
            return true;
        }
    }

    return false;
}

/*
 * Help pressed: the program's callback is told of the box and the number it
 * was given (Q119BOX help), or its owner by WM_HELP (PROVISIONAL: no probe
 * left the callback out). The box stays.
 */
static void ask_help(const GuiCall *call, uint32_t hwnd, const MessageBoxState *state)
{
    HELPINFO help = {
        .cbSize = sizeof(help),
        .iContextType = HELPINFO_WINDOW,
        .iCtrlId = IDHELP,
        .hItemHandle = hwnd,
        .dwContextId = state->extras.help_id,
        .MousePos = {user32_desktop()->pointer.x, user32_desktop()->pointer.y},
    };
    uint32_t argument = 0;
    uint32_t answer;

    if (state->extras.help_procedure != 0) {
        (void) gui_gateway_call_procedure_with(call, state->extras.help_procedure, &argument, 1,
                                               &help, sizeof(help), 0, &answer);
    } else if (state->owner != 0) {
        (void) user32_send_with(call, state->owner, WM_HELP, 0, &help, sizeof(help), NULL, NULL);
    }
}

/*
 * A button pressed, or Enter and Esc as the dialog keys make them, reach
 * the box as WM_COMMAND. Esc is IDCANCEL, which only a box with Cancel or
 * with OK alone answers to (Q21MBOX, mb_yesno and mb_calc). An IDOK that a
 * program posts to a box with OK alone names no button of it, and changes
 * nothing (Q119BOX plain); Enter's own is taken wherever the focus is.
 */
uint32_t user32_message_box_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                      uint32_t wparam, uint32_t lparam)
{
    MessageBoxState *state = state_of(hwnd);
    uint32_t answer = 0;

    if (state != NULL && state->handler != NULL && state->handler->message != NULL &&
        state->handler->message(call, hwnd, message, wparam, lparam, state->context, &answer)) {
        return answer;
    }
    state = state_of(hwnd);

    switch (message) {
    case WM_COMMAND:
        if (state != NULL && state->handler != NULL && state->handler->command != NULL &&
            state->handler->command(call, hwnd, wparam & 0xFFFFU, wparam >> 16, state->context)) {
            return 0;
        }
        if (state != NULL && !state->from_template && (wparam & 0xFFFFU) == IDHELP) {
            if (has_button(state, IDHELP)) {
                ask_help(call, hwnd, state);
            }
            return 0;
        }
        if (state != NULL && (has_button(state, wparam & 0xFFFFU) ||
                              (state->takes_key && state->lone_ok && (wparam & 0xFFFFU) == IDOK))) {
            state->answer = state->lone_ok ? IDOK : (wparam & 0xFFFFU);
            state->done = true;
        }
        return 0;
    case WM_PAINT:
        if (state != NULL) {
            paint_box(call, hwnd, state);
            return 0;
        }
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    case DM_GETDEFID:
        return state != NULL ? (state->lone_ok ? IDOK : state->default_id) | (DC_HASDEFID << 16)
                             : 0;
    case WM_GETFONT:
        return user32_window_font(hwnd);
    case WM_CLOSE:
        if (state != NULL && has_button(state, IDCANCEL)) {
            state->answer = state->lone_ok ? IDOK : IDCANCEL;
            state->done = true;
        }
        return 0;
    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}

/* A box is the caller's own window's, or nobody's. */
static uint32_t owner_of(const GuiCall *call, uint32_t owner)
{
    const GuiWindow *owner_window = user32_window(owner);

    return owner_window != NULL && owner_window->owner_tid == call->context.tid ? owner : 0;
}

/*
 * The owner, disabled already, is deactivated as the box is shown, then
 * placed behind the box it owns (Q21MBOX). Once the box has an answer the
 * owner is enabled, and the box's going hands it the foreground back.
 *
 * From Wine's DIALOG_DoDialogBox (user32/dialog.c), changed from November 2026 on.
 */
static uint32_t run_box(GuiCall *call, MessageBoxState *state, uint32_t box, uint32_t owner,
                        bool owner_was_disabled)
{
    state->box = box;
    state->owner = owner;

    user32_show(call, box);
    user32_set_focus(
        call, user32_dialog_item(box, state->focus_id != 0 ? state->focus_id : state->default_id));

    bool told_idle = !state->tells_idle || owner == 0;

    while (!state->done && user32_window(box) != NULL) {
        MSG message;

        if (!user32_take_message(call, &message)) {
            /* A message that another thread sent, answered by now, may have answered the box. */
            if (state->done || user32_window(box) == NULL) {
                continue;
            }
            /* Nothing is waiting: the owner of a box that tells it is told once, as a dialog's. */
            if (!told_idle) {
                told_idle = true;
                user32_send(call, owner, WM_ENTERIDLE, USER32_MSGF_DIALOGBOX, box, NULL);
                continue;
            }
            user32_wait_for_input_or_timer(call);
            continue;
        }
        if (message.message == WM_QUIT) {
            /* It ends the box unanswered and is left for the program's own loop. */
            user32_post_quit(call, message.wParam);
            break;
        }
        told_idle = !state->tells_idle || owner == 0;
        /* What the message filters take, the box never sees (PROVISIONAL). */
        if (user32_filter_message(call, &message, USER32_MSGF_MESSAGEBOX)) {
            continue;
        }

        /* What the box hands back to dispatch it has already translated. */
        state->takes_key = true;
        uint32_t taken = user32_dialog_key(call, box, &message, 0);
        state->takes_key = false;

        if (taken == 1U) {
            continue;
        }
        if (taken == 0U) {
            (void) user32_translate(call, &message);
        }
        (void) user32_dispatch(call, &message);
    }

    uint32_t answer = state->answer;

    if (owner != 0 && !owner_was_disabled) {
        (void) user32_enable_window(call, owner, true);
    }

    GuiWindow *ended = user32_window(box);

    /*
     * The box ends as a dialog does: the foreground goes back to its owner
     * even while the owner is still disabled, as MFC keeps its frame around
     * its "Save changes?" box. Otherwise the window active before took it and
     * rose over the owner, and hiding the owner then repainted nothing it had
     * covered.
     */
    if (ended != NULL) {
        ended->dialog_flags |= GUI_DIALOG_ENDED;
        user32_destroy_window(call, box);
    }
    give_back_state(state);

    return answer;
}

static uint32_t show_box(GuiCall *call, uint32_t owner, const char *text, const char *caption,
                         uint32_t type, const BoxExtras *extras)
{
    MessageBoxState *state = take_state(call);

    if (state == NULL) {
        return 0;
    }

    state->extras = *extras;
    buttons_of(state, type);
    owner = owner_of(call, owner);

    /*
     * The owner is disabled first, which takes its focus (Q21MBOX), before
     * the box is made, as a dialog's is (Q28DLG modal_ok); the box, made
     * hidden, is told WM_INITDIALOG as a dialog is, naming its button with
     * the focus. MFC's programs centre it over their frame then, as they
     * would a dialog of theirs (SHOTSPA PA10, SHOTSWP WP09).
     */
    bool owner_was_disabled = owner != 0 && user32_enable_window(call, owner, false);
    uint32_t box = create_box(call, state, owner, text, caption, type);

    if (box == 0) {
        if (owner != 0 && !owner_was_disabled) {
            (void) user32_enable_window(call, owner, true);
        }
        give_back_state(state);
        return 0;
    }

    uint32_t focus =
        user32_dialog_item(box, state->focus_id != 0 ? state->focus_id : state->default_id);

    (void) user32_send(call, box, WM_INITDIALOG, focus, 0, NULL);
    /* The box sounds as it appears: the scheme's sound for its icon (ADR-390). */
    (void) system_sound_request(type & MB_ICONMASK);

    return run_box(call, state, box, owner, owner_was_disabled);
}

uint32_t user32_message_box(GuiCall *call, uint32_t owner, const char *text, const char *caption,
                            uint32_t type)
{
    static const BoxExtras none;

    return show_box(call, owner, text, caption, type, &none);
}

/*
 * A template's box as the dialog manager makes one (dialog_box.c): its
 * client and its controls in the units of its font, MS Sans Serif 8, its
 * corner from its owner's client, owned by it (Q80RISK dlgo: the Run box's
 * owner is the caller's window, the Shut Down box's the fake desktop), a
 * modal frame with no icon in its caption, and each control told the font.
 *
 * From Wine's DIALOG_CreateIndirect (user32/dialog.c), changed from November 2026 on.
 */
static uint32_t create_from_template(const GuiCall *call, uint32_t owner, const User32Box *layout)
{
    GfxFace face = user32_font_face(gui_gdi_stock(GUI_STOCK_DEFAULT_GUI_FONT));
    int32_t base_x = gui_font_base_width(&face);
    int32_t base_y = gfx_face_height(&face);
    uint32_t ex_style =
        layout->ex_style != 0 ? layout->ex_style : WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT;
    RECT client = {0, 0, gui_dialog_x(layout->cx, base_x), gui_dialog_y(layout->cy, base_y)};
    RECT outer = gui_metrics_adjust(layout->style, ex_style, client);
    const GuiWindow *owner_window = user32_window(owner);
    int32_t x = gui_dialog_x(layout->x, base_x);
    int32_t y = gui_dialog_y(layout->y, base_y);

    /*
     * DS_CENTER takes the middle of the work area (SHOTSB4: the replace box at
     * (452 - 254) / 2 above a taskbar); a box SHELL32 centres itself over its
     * dimmed screen, Shut Down's, takes the screen's (146,129). DS_CENTERMOUSE
     * moves nothing: "Select Window" opens clear of the pointer, which is over
     * the frame's menu bar still (Q41MDIB, more).
     */
    if (layout->centred) {
        RECT area =
            (layout->style & DS_CENTER) != 0 ? user32_desktop()->work_area : gui_screen_rect();

        x = area.left + (area.right - area.left - (outer.right - outer.left)) / 2;
        y = area.top + (area.bottom - area.top - (outer.bottom - outer.top)) / 2;
    } else if (owner_window != NULL) {
        x += owner_window->client.left;
        y += owner_window->client.top;
    }

    User32Create request = {
        .ex_style = ex_style,
        .window_class =
            gui_class_find(&user32_desktop()->classes, call->context.pid, USER32_DIALOG_CLASS, 0),
        .style = layout->style & ~WS_VISIBLE,
        .x = x,
        .y = y,
        .width = outer.right - outer.left,
        .height = outer.bottom - outer.top,
        .parent = owner,
        .instance = USER32_IMAGE_BASE,
        .name = layout->caption,
        .class_name = USER32_DIALOG_CLASS,
    };
    uint32_t box = user32_create_window(call, &request);
    GuiWindow *window = user32_window(box);

    if (window == NULL) {
        return 0;
    }
    window->dialog_base_x = base_x;
    window->dialog_base_y = base_y;
    /* The box answers WM_GETFONT with the font its controls are told (Q99BARE2 dlgf). */
    window->font = gui_gdi_stock(GUI_STOCK_DEFAULT_GUI_FONT);

    uint32_t picture = 0;

    for (uint32_t index = 0; index < layout->count; index++) {
        const User32BoxItem *item = &layout->items[index];
        int32_t left = gui_dialog_x(item->x, base_x);
        int32_t top = gui_dialog_y(item->y, base_y);
        RECT rect = {left, top, left + gui_dialog_x(item->cx, base_x),
                     top + gui_dialog_y(item->cy, base_y)};
        uint32_t shown = (layout->hidden >> index & 1U) != 0 ? 0U : WS_VISIBLE;
        uint32_t control = create_child(call, box, item->class_name, item->style | shown,
                                        item->ex_style, rect, item->id, item->text);

        if (index == layout->icon_item) {
            picture = control;
        }
    }
    if (layout->icon != 0 && picture != 0) {
        user32_send(call, picture, STM_SETICON, layout->icon, 0, NULL);
    }

    return box;
}

/*
 * OK is its default and its focus, unless the layout names others; Enter,
 * Esc and the close box end it as the buttons of a message box with OK and
 * Cancel do, and each of its buttons answers with its own number: Yes, No
 * and Yes to All in SHFileOperationA's confirmations.
 */
uint32_t user32_system_box(GuiCall *call, uint32_t owner, const User32Box *layout)
{
    MessageBoxState *state = take_state(call);

    if (state == NULL) {
        return 0;
    }

    state->from_template = true;
    state->ids[0] = IDOK;
    state->ids[1] = IDCANCEL;
    state->count = 2;
    /*
     * And every push button the template has: Yes, No and Yes to All answer
     * as they are numbered. A radio button or a check box is chosen, not
     * pressed, so its click leaves the box up: the Shut Down box's choices.
     */
    for (uint32_t index = 0; index < layout->count && state->count < MESSAGE_BOX_BUTTONS; index++) {
        const User32BoxItem *item = &layout->items[index];

        if (strcmp(item->class_name, "BUTTON") == 0 &&
            (item->style & BUTTON_KIND) <= BS_DEFPUSHBUTTON && !has_button(state, item->id)) {
            state->ids[state->count++] = item->id;
        }
    }
    state->default_id = layout->default_id != 0 ? layout->default_id : IDOK;
    state->focus_id = layout->focus_id;
    state->icon = layout->painted;
    state->handler = layout->handler;
    state->context = layout->context;
    state->tells_idle = layout->tells_idle;
    owner = owner_of(call, owner);

    bool waits = layout->owner_waits && owner != 0;
    bool owner_was_disabled = waits && user32_enable_window(call, owner, false);
    uint32_t box = create_from_template(call, owner, layout);

    /* Its controls may tell it of their first states while it is made (a tree's selection). */
    state->box = box;
    if (box != 0 && layout->handler != NULL && layout->handler->made != NULL) {
        layout->handler->made(call, box, layout->context);
    }

    if (box != 0 && user32_window(box) != NULL) {
        /* A template's box disables its owner once made, as before its messages were measured. */
        if (!waits) {
            owner_was_disabled = owner != 0 && user32_enable_window(call, owner, false);
        }
        return run_box(call, state, box, owner, owner_was_disabled);
    }
    if (waits && !owner_was_disabled) {
        (void) user32_enable_window(call, owner, true);
    }
    give_back_state(state);

    return 0;
}

/* Only the box's own thread prepares, as only it runs the box's procedure. */
void user32_message_box_prepare(const uint32_t arguments[4])
{
    const MessageBoxState *state = state_of(arguments[0]);
    const GuiWindow *window = user32_window(arguments[0]);
    const Thread *thread = thread_current();

    if (state != NULL && window != NULL && thread != NULL && window->owner_tid == thread->tid &&
        state->handler != NULL && state->handler->prepare != NULL) {
        state->handler->prepare(arguments[0], arguments[1], arguments[2], arguments[3],
                                state->context);
    }
}

void user32_box_end(uint32_t box, uint32_t answer)
{
    MessageBoxState *state = state_of(box);

    if (state != NULL) {
        state->answer = answer;
        state->done = true;
    }
}

/* Its icon and where it stands are MessageBoxA's (PROVISIONAL). */
void user32_fatal_box(const char *text)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpMessageBox);

    (void) user32_message_box(&call, 0, text, "Program Error", MB_ICONHAND | BOX_CLOSE_ONLY);

    gui_gateway_leave(&call);
}

static user_access_result_t copy_text(char *dest, size_t dest_size, const void *text, bool wide)
{
    return wide ? process_user_wide_string(dest, dest_size, text)
                : process_user_string(dest, dest_size, text);
}

/* The strings are the program's and are copied; a NULL caption is "Error", as Windows 95's. */
static LONG box_with_text(DWORD hWnd, const void *lpText, const void *lpCaption, DWORD uType,
                          bool wide)
{
    GuiCall call;
    char text[MESSAGE_BOX_TEXT_SIZE];
    char caption[MESSAGE_BOX_CAPTION_SIZE];
    uint32_t answer = 0;

    gui_gateway_enter(&call, GuiOpMessageBox);

    text[0] = '\0';
    memcpy(caption, "Error", sizeof("Error"));
    /* A text longer than the box keeps is shown cut. */
    if (lpText != NULL && copy_text(text, sizeof(text), lpText, wide) == UserAccessFault) {
        text[0] = '\0';
    }
    if (lpCaption != NULL && copy_text(caption, sizeof(caption), lpCaption, wide) != UserAccessOk) {
        memcpy(caption, "Error", sizeof("Error"));
    }

    answer = user32_message_box(&call, hWnd, text, caption, uType & ~BOX_CLOSE_ONLY);

    gui_gateway_leave(&call);

    return (LONG) answer;
}

LONG WINAPI u32_MessageBoxA(DWORD hWnd, const char *lpText, const char *lpCaption, DWORD uType)
{
    return box_with_text(hWnd, lpText, lpCaption, uType, false);
}

/*
 * One of the few wide calls that work on Windows 95, whose box is an ANSI one:
 * a character its code page lacks is '?' (PROVISIONAL: no probe called it).
 */
LONG WINAPI u32_MessageBoxW(DWORD hWnd, const WCHAR *lpText, const WCHAR *lpCaption, DWORD uType)
{
    return box_with_text(hWnd, lpText, lpCaption, uType, true);
}

/* A text MessageBoxIndirectA is given: a string, or the number of one of @p instance's. */
static bool text_of(char *dest, uint32_t size, uint32_t instance, uint32_t text)
{
    if (text <= 0xFFFFU) {
        return text != 0 && user32_resource_text(instance, (uint16_t) text, dest, size);
    }

    return process_user_string(dest, size, (const char *) (uintptr_t) text) != UserAccessFault;
}

/*
 * MessageBoxA with an icon of the program's, a number for its help and whom
 * Help calls. A structure of another size, no text and an icon that is not
 * the program's own, a system one with no instance among them, make no box
 * and leave the last error alone (Q119BOX). The language is not looked at
 * (PROVISIONAL).
 */
LONG WINAPI u32_MessageBoxIndirectA(const MSGBOXPARAMSA *lpMsgBoxParams)
{
    GuiCall call;
    MSGBOXPARAMSA given;
    char text[MESSAGE_BOX_TEXT_SIZE];
    char caption[MESSAGE_BOX_CAPTION_SIZE];

    if (!process_copy_in(&given, lpMsgBoxParams, sizeof(given)) || given.cbSize != sizeof(given)) {
        return 0;
    }

    BoxExtras extras = {.help_procedure = given.lpfnMsgBoxCallback,
                        .help_id = given.dwContextHelpId};

    if ((given.dwStyle & MB_ICONMASK) == MB_USERICON) {
        uint32_t error = thread_last_error();

        if (given.hInstance != 0) {
            extras.icon = u32_LoadIconA(given.hInstance, (const char *) (uintptr_t) given.lpszIcon);
        }
        thread_set_last_error(error);
        if (extras.icon == 0) {
            return 0;
        }
    }

    gui_gateway_enter(&call, GuiOpMessageBox);

    uint32_t answer = 0;

    if (text_of(text, sizeof(text), given.hInstance, given.lpszText)) {
        if (!text_of(caption, sizeof(caption), given.hInstance, given.lpszCaption)) {
            memcpy(caption, "Error", sizeof("Error"));
        }
        answer = show_box(&call, given.hwndOwner, text, caption, given.dwStyle & ~BOX_CLOSE_ONLY,
                          &extras);
    }

    gui_gateway_leave(&call);

    return (LONG) answer;
}

/* The language changes nothing: the boxes have the system's own words (PROVISIONAL). */
LONG WINAPI u32_MessageBoxExA(DWORD hWnd, const char *lpText, const char *lpCaption, DWORD uType,
                              DWORD wLanguageId)
{
    (void) wLanguageId;

    return u32_MessageBoxA(hWnd, lpText, lpCaption, uType);
}
