/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1993, 1994, 1996 Alexandre Julliard (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

#include "user32.h"

#include "gui_dialog.h"
#include "gui_frame.h"
#include "gui_gdi.h"
#include "gui_menu.h"
#include "gui_metrics.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"
#include "vm.h"

/*
 * The dialog manager: dialogs made from DIALOG templates, the dialog class's
 * own procedure (DefDlgProcA), and the modal loop of DialogBoxParamA
 * (ADR-127). What it sends, and in what order, is what Windows 95's sent
 * (Q28DLG); where Q28DLG says nothing it follows Wine's dialog code, whose
 * order Q28DLG matched everywhere it was compared.
 *
 * A dialog's procedure (DLGPROC) is kept in its window at DWL_DLGPROC, where
 * the program can read and replace it. DefDlgProcA clears DWL_MSGRESULT,
 * calls the DLGPROC, and when that answers FALSE does the default; when it
 * answers TRUE the message's answer is DWL_MSGRESULT, except for the few
 * messages whose answer is the DLGPROC's own.
 */

#define WS_TABSTOP 0x00010000U
#define WS_EX_CONTROLPARENT 0x00010000U
#define WS_EX_CLIENTEDGE 0x00000200U

#define DS_ABSALIGN 0x0001U
#define DS_3DLOOK 0x0004U
#define DS_MODALFRAME 0x0080U
#define DS_NOIDLEMSG 0x0100U
#define DS_CONTROL 0x0400U
#define DS_CENTER 0x0800U
#define DS_CONTEXTHELP 0x2000U

#define DWL_MSGRESULT 0U
#define DWL_DLGPROC 4U

#define WM_SETFONT 0x0030U
#define WM_INITDIALOG 0x0110U
#define WM_GETFONT 0x0031U
#define WM_NEXTDLGCTL 0x0028U
#define WM_ENTERIDLE 0x0121U
#define WM_QUERYDRAGICON 0x0037U
#define DM_SETDEFID 0x0401U
#define MSGF_DIALOGBOX 0U
#define BM_GETCHECK 0x00F0U
#define BM_SETSTYLE 0x00F4U

/* A template's x of -32768 is CW_USEDEFAULT, as RC writes it. */
#define TEMPLATE_USE_DEFAULT (-32768)

/*
 * Each dialog being made has its own copy of its template, since a dialog's
 * procedure may make another while the first is still being made.
 */
#define TEMPLATE_SIZE 4096U
#define TEMPLATE_DEPTH 4U

static uint8_t templates[TEMPLATE_DEPTH][TEMPLATE_SIZE];
static uint32_t templates_used;

static uint32_t pack(uint32_t low, uint32_t high)
{
    return (low & 0xFFFFU) | (high << 16);
}

static uint32_t dialog_proc_of(const GuiWindow *window)
{
    return user32_window_extra(window, DWL_DLGPROC);
}

/* A class a template names: a string, or one of the system's by number. */
static bool template_class(const GuiDialogName *name, char *out, uint32_t out_size)
{
    static const char *const system_classes[] = {"BUTTON",  "EDIT",      "STATIC",
                                                 "LISTBOX", "SCROLLBAR", "COMBOBOX"};
    const char *text = name->text;

    if (name->by_id) {
        if (name->id < 0x80U || name->id > 0x85U) {
            return false;
        }
        text = system_classes[name->id - 0x80U];
    }

    if (text[0] == '\0' || strlen(text) >= out_size) {
        return false;
    }

    memcpy(out, text, strlen(text) + 1);

    return true;
}

/*
 * A dialog's controls in template order. In a dialog with DS_3DLOOK a
 * control's WS_BORDER is drawn as a sunken client edge (Q28DLG, the list
 * box). With a font, each control is told it after it is made.
 */
/*
 * A template's text as its window is made with it: read whole from the
 * template's bytes when it is longer than the item read holds (the Acrobat
 * installer's paragraphs, 243 characters), into a run of the text store held
 * for the creation; cut to that only when the store has no room for it.
 */
static const char *whole_name(const uint8_t *bytes, uint32_t size, const GuiDialogName *name,
                              GuiTextRun *run)
{
    GuiTextStore *store = &user32_desktop()->windows.texts;

    if (name->by_id || name->length < GUI_DIALOG_TEXT_SIZE ||
        !gui_text_store_reserve(store, run, name->length + 1U)) {
        return name->text;
    }

    char *whole = gui_text_store_at(store, *run);

    (void) gui_dialog_name_copy(bytes, size, name, whole, name->length + 1U);

    return whole;
}

static void release_name(GuiTextRun *run)
{
    gui_text_store_release(&user32_desktop()->windows.texts, run);
}

/* From Wine's DIALOG_CreateControls32 (user32/dialog.c), changed November 2026. */
static bool create_controls(const GuiCall *call, uint32_t dialog, uint32_t instance,
                            const uint8_t *bytes, const GuiDialogTemplate *header, uint32_t offset,
                            uint32_t size, uint32_t font)
{
    const GuiWindow *window = user32_window(dialog);
    int32_t base_x = window->dialog_base_x;
    int32_t base_y = window->dialog_base_y;
    bool three_d = (window->style & DS_3DLOOK) != 0;

    for (uint32_t index = 0; index < header->count; index++) {
        GuiDialogItem control;
        char class_name[GUI_CLASS_NAME_SIZE];
        GuiTextRun whole = {0, 0};

        if (!gui_dialog_item(header, bytes, size, &offset, &control) ||
            !template_class(&control.window_class, class_name, sizeof(class_name))) {
            return false;
        }

        uint32_t style = control.style;
        uint32_t ex_style = control.ex_style | WS_EX_NOPARENTNOTIFY;
        /*
         * A control named by number is handed 0xFF and the number's two bytes,
         * as Windows 95 hands them (SHOTSPA2's PA15: "\xFF\x72" for an ICON
         * 114), by which a static finds its picture; a number whose low byte is
         * 0 ends the text there (PROVISIONAL).
         */
        char title[4] = {(char) 0xFF, (char) (control.title.id & 0xFFU),
                         (char) ((control.title.id >> 8) & 0xFFU), '\0'};

        if (three_d && (style & WS_BORDER) != 0) {
            style &= ~WS_BORDER;
            ex_style |= WS_EX_CLIENTEDGE;
        }

        User32Create request = {
            .ex_style = ex_style,
            .window_class =
                gui_class_find(&user32_desktop()->classes, call->context.pid, class_name, instance),
            .style = style,
            .x = gui_dialog_x(control.x, base_x),
            .y = gui_dialog_y(control.y, base_y),
            .width = gui_dialog_x(control.cx, base_x),
            .height = gui_dialog_y(control.cy, base_y),
            .parent = dialog,
            /* An extended template's id past 16 bits is cut to them (Q31DLGX, ex_create). */
            .menu = control.id & 0xFFFFU,
            .instance = instance,
            .name = control.title.by_id ? title : whole_name(bytes, size, &control.title, &whole),
            .class_name = class_name,
        };

        uint32_t hwnd = user32_window(dialog) != NULL ? user32_create_window(call, &request) : 0;

        release_name(&whole);

        if (hwnd == 0) {
            return false;
        }
        if (font != 0) {
            user32_send(call, hwnd, WM_SETFONT, font, FALSE, NULL);
        }
    }

    return true;
}

/* Whether @p hwnd is one of the dialog's controls, at any depth. */
static bool is_control_of(uint32_t dialog, uint32_t hwnd)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window = user32_window(hwnd);

    for (window = window != NULL ? gui_window_parent(windows, window) : NULL; window != NULL;
         window = gui_window_parent(windows, window)) {
        if (window->hwnd == dialog) {
            return true;
        }
    }

    return false;
}

/* LOGFONTA's fields, by offset. */
#define LF_HEIGHT 0U
#define LF_WEIGHT 16U
#define LF_FACE 28U
#define FW_NORMAL 400

/*
 * A template's font, as the dialog manager makes it: its points at 96 dots
 * an inch, negative, so that they size the character (Q35FONT dlgfont: 8
 * points is -11, 10 is -13, 7 is -9), and its face, normal and ANSI even
 * where an extended template asks for more (Q31DLGX: weight 700 and italic
 * made a plain MS Sans Serif). "8, MS Sans Serif" is DEFAULT_GUI_FONT
 * itself, as Windows 95 sends a dialog of that font the stock object
 * (Q28DLG's 0x10C, Q07HANDL's DEFAULT_GUI_FONT); any other is made for the
 * dialog and goes with it (PROVISIONAL: when Windows 95 deletes it was not
 * measured). With no font: the System font.
 */
static uint32_t template_font(const GuiCall *call, const GuiDialogTemplate *header, bool *made_out)
{
    GuiGdiObjects *gdi = &user32_desktop()->gdi;
    uint32_t stock = gui_gdi_stock(GUI_STOCK_DEFAULT_GUI_FONT);
    uint8_t logfont[GUI_LOGFONT_SIZE];
    GuiFontRequest asked;
    GuiFontRequest dialog;
    int32_t height = -(((int32_t) header->point_size * 96 + 36) / 72);
    int32_t weight = FW_NORMAL;

    *made_out = false;
    if ((header->style & GUI_DS_SETFONT) == 0) {
        return 0;
    }

    memset(logfont, 0, sizeof(logfont));
    memcpy(logfont + LF_HEIGHT, &height, sizeof(height));
    memcpy(logfont + LF_WEIGHT, &weight, sizeof(weight));
    memcpy(logfont + LF_FACE, header->face,
           strlen(header->face) < GUI_LOGFONT_FACE_SIZE ? strlen(header->face)
                                                        : GUI_LOGFONT_FACE_SIZE - 1U);
    gui_gdi_request_of(logfont, &asked);
    if (gui_gdi_font_request(gdi, stock, &dialog) && asked.height == dialog.height &&
        asked.width == dialog.width && asked.weight == dialog.weight &&
        asked.italic == dialog.italic && asked.charset == dialog.charset &&
        libk_strcasecmp(asked.face, dialog.face) == 0) {
        return stock;
    }

    uint32_t made = gui_gdi_create_font(gdi, call->context.pid, logfont);

    *made_out = made != 0;

    return made;
}

/*
 * The focus given to a dialog's control by the dialog manager: an edit's
 * text all selected first, the dialog activated if it is not, and the
 * default frame following (Q28DLG, modeless and modal_ok).
 */
static void focus_control(const GuiCall *call, uint32_t dialog, uint32_t control)
{
    /*
     * A dialog with no control to take the focus takes it itself (Q31DLGX,
     * ind_center), unless it is a control itself (control).
     */
    if (control == 0) {
        const GuiWindow *made = user32_window(dialog);

        if (made != NULL && made->parent == 0 && user32_desktop()->active != dialog) {
            user32_activate(call, dialog, WA_ACTIVE | USER32_ACTIVATE_FOR_FOCUS);
        }

        const GuiWindow *window = user32_window(dialog);

        if (window != NULL && window->parent == 0) {
            user32_set_focus(call, dialog);
        }
        return;
    }
    user32_dialog_first_focus(call, dialog, control);
}

static uint32_t default_button(const GuiCall *call, uint32_t dialog);

typedef struct DialogRequest
{
    uint32_t instance;
    const char *template_name;
    /* A template in the program's memory, for the Indirect calls; 0 for a resource. */
    uint32_t template_address;
    uint32_t parent;
    uint32_t dlgproc;
    uint32_t param;
    /* Whether DialogBoxParamA runs it, and whether it disabled the owner for it. */
    bool modal;
    bool owner_disabled;
} DialogRequest;

/* From Wine's DIALOG_CreateIndirect (user32/dialog.c), changed November 2026. */
static uint32_t make_window(const GuiCall *call, const DialogRequest *request, const uint8_t *bytes,
                            uint32_t size, uint32_t start, GuiDialogTemplate *header,
                            uint32_t *offset_out)
{
    char class_name[GUI_CLASS_NAME_SIZE];
    GuiTextRun whole = {0, 0};

    if (!gui_dialog_header(bytes, size, start, header, offset_out)) {
        return 0;
    }
    if (header->window_class.by_id || header->window_class.text[0] == '\0') {
        memcpy(class_name, USER32_DIALOG_CLASS, sizeof(USER32_DIALOG_CLASS));
    } else if (!template_class(&header->window_class, class_name, sizeof(class_name))) {
        return 0;
    }

    bool made_font = false;
    uint32_t font = template_font(call, header, &made_font);
    GfxFace face = user32_font_face(font);
    int32_t base_x = gui_font_base_width(&face);
    int32_t base_y = gfx_face_height(&face);
    /* Windows 95 gives a 4.0 program's dialogs the 3-D look (Q28DLG, Q28B's style). */
    uint32_t style = header->style | DS_3DLOOK;
    uint32_t ex_style = header->ex_style | WS_EX_CONTROLPARENT;

    if ((style & DS_MODALFRAME) != 0) {
        ex_style |= WS_EX_DLGMODALFRAME;
    }
    /* DS_CONTEXTHELP asks for the caption's question mark (86F: the Find box's 0x00010501). */
    if ((style & DS_CONTEXTHELP) != 0) {
        ex_style |= WS_EX_CONTEXTHELP;
    }
    /* A dialog made to be a control has no caption and no frame of its own (Q31DLGX, control). */
    if ((style & DS_CONTROL) != 0) {
        style &= ~(WS_CAPTION | WS_SYSMENU);
        ex_style &= ~WS_EX_DLGMODALFRAME;
    }

    RECT client = {0, 0, gui_dialog_x(header->cx, base_x), gui_dialog_y(header->cy, base_y)};
    RECT outer = gui_metrics_adjust(style, ex_style, client);
    int32_t x =
        header->x == TEMPLATE_USE_DEFAULT ? GUI_USE_DEFAULT : gui_dialog_x(header->x, base_x);
    int32_t y = gui_dialog_y(header->y, base_y);
    const GuiWindow *parent = user32_window(request->parent);

    /*
     * An owned dialog is placed from its owner's client (Q28DLG, Q28B);
     * DS_CENTER puts one in the middle of the work area, owned or not
     * (Q31DLGX, center): above a taskbar, SHELL32's restore box came at
     * (452 - 254) / 2 (run 11's SHOTSB4).
     */
    if ((style & (DS_CENTER | WS_CHILD)) == DS_CENTER) {
        RECT work = user32_desktop()->work_area;

        x = work.left + (work.right - work.left - (outer.right - outer.left)) / 2;
        y = work.top + (work.bottom - work.top - (outer.bottom - outer.top)) / 2;
    } else if (parent != NULL && x != GUI_USE_DEFAULT && (style & (WS_CHILD | DS_ABSALIGN)) == 0) {
        x += parent->client.left;
        y += parent->client.top;
    }

    uint32_t menu = 0;

    if (header->menu.by_id || header->menu.text[0] != '\0') {
        PeResourceName name = header->menu.by_id ? pe_resource_id(header->menu.id)
                                                 : pe_resource_named(header->menu.text);

        menu = user32_load_menu(call, request->instance, &name);
    }

    User32Create create = {
        .ex_style = ex_style,
        .window_class = gui_class_find(&user32_desktop()->classes, call->context.pid, class_name,
                                       request->instance),
        .style = style & ~WS_VISIBLE,
        .x = x,
        .y = y,
        .width = outer.right - outer.left,
        .height = outer.bottom - outer.top,
        .parent = request->parent,
        .menu = menu,
        .instance = request->instance,
        .name = header->title.by_id ? "" : whole_name(bytes, size, &header->title, &whole),
        .class_name = class_name,
    };
    uint32_t hwnd = user32_create_window(call, &create);

    release_name(&whole);
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        if (menu != 0) {
            gui_menu_destroy(&user32_desktop()->menus, menu);
        }
        if (made_font) {
            (void) gui_gdi_delete(&user32_desktop()->gdi, font, false, NULL, NULL);
        }
        return 0;
    }

    window->dialog_base_x = base_x;
    window->dialog_base_y = base_y;
    window->dialog_flags = GUI_DIALOG_MANAGED | (made_font ? GUI_DIALOG_OWN_FONT : 0U);
    window->font = font;
    user32_set_window_extra(window, DWL_DLGPROC, request->dlgproc);

    return hwnd;
}

/*
 * A dialog from its template, as Windows 95 makes one (Q28DLG): the window,
 * hidden; with a dialog procedure and a font, WM_SETFONT; the controls, each
 * told the font; with a dialog procedure, WM_INITDIALOG naming the first tab
 * stop, and when it answers TRUE and left the focus alone, that control
 * given the focus, which activates the dialog. A template with WS_VISIBLE is
 * then shown. Q18RES's dialog, with no procedure, is told neither message,
 * but its controls are still told the font: the Calculator's display is in
 * MS Sans Serif 8 on Windows 95 (run 3's shot C02).
 */
/*
 * A template in the program's memory has no length: as much is copied as can
 * be read, a page at a time, up to TEMPLATE_SIZE (PROVISIONAL), and the
 * reader refuses one that runs past it. It is put as far into the buffer's
 * first DWORD as its address is into one, so that its items fall on the
 * DWORDs Windows lays them out on.
 */
static bool template_from_memory(uint32_t address, uint8_t *bytes, uint32_t *size_out,
                                 uint32_t *start_out)
{
    uint32_t start = address & 3U;
    uint32_t copied = 0;

    while (start + copied < TEMPLATE_SIZE) {
        uint32_t at = address + copied;
        uint32_t room = VM_PAGE_SIZE - (at & (VM_PAGE_SIZE - 1U));
        uint32_t piece =
            room < TEMPLATE_SIZE - start - copied ? room : TEMPLATE_SIZE - start - copied;

        if (!process_copy_in(bytes + start + copied, (const void *) (uintptr_t) at, piece)) {
            break;
        }
        copied += piece;
    }

    *size_out = start + copied;
    *start_out = start;

    return copied != 0;
}

/* From Wine's DIALOG_CreateIndirect (user32/dialog.c), changed November 2026. */
static uint32_t create_dialog(const GuiCall *call, const DialogRequest *request)
{
    PeResourceData data;
    GuiDialogTemplate header;
    uint32_t offset;
    uint32_t size;
    uint32_t start = 0;

    if (templates_used == TEMPLATE_DEPTH) {
        return 0;
    }

    uint8_t *bytes = templates[templates_used];

    if (request->template_address != 0) {
        if (!template_from_memory(request->template_address, bytes, &size, &start)) {
            return 0;
        }
    } else {
        const uint8_t *found = user32_resource_bytes(request->instance, PE_RESOURCE_DIALOG,
                                                     request->template_name, &data);

        if (found == NULL || data.size > TEMPLATE_SIZE) {
            return 0;
        }
        memcpy(bytes, found, data.size);
        size = data.size;
    }
    templates_used++;

    uint32_t hwnd = make_window(call, request, bytes, size, start, &header, &offset);
    GuiWindow *window = user32_window(hwnd);
    uint32_t font = window != NULL ? window->font : 0;

    if (window != NULL && request->modal) {
        window->dialog_flags |= GUI_DIALOG_MODAL;
    }
    if (window != NULL && request->owner_disabled) {
        window->dialog_flags |= GUI_DIALOG_OWNER_DISABLED;
    }
    if (window != NULL && font != 0 && request->dlgproc != 0) {
        user32_send(call, hwnd, WM_SETFONT, font, 0, NULL);
    }
    if (user32_window(hwnd) != NULL &&
        !create_controls(call, hwnd, request->instance, bytes, &header, offset, size, font)) {
        user32_destroy_window(call, hwnd);
        hwnd = 0;
    }
    templates_used--;

    window = user32_window(hwnd);
    if (window == NULL) {
        return 0;
    }

    /*
     * The default button is the one the template made so, whichever push
     * button the focus later frames, until DM_SETDEFID says otherwise
     * (Q28DLG: DM_GETDEFID named RET with the focus on LOAD).
     */
    const GuiWindow *button = user32_window(default_button(call, hwnd));

    window = user32_window(hwnd);
    if (window != NULL && button != NULL) {
        window->dialog_default_id = button->id & 0xFFFFU;
    }

    if (request->dlgproc != 0) {
        /*
         * A DS_CONTROL dialog, a child put inside another, is given no focus
         * whatever it answers, WS_VISIBLE or not (86T:12-20: the Open box's
         * template child, 0x54000444, hears no BN_CLICKED from its first
         * radio button, and no DM_GETDEFID). Nor is it told a first control:
         * a property page's WM_INITDIALOG carries 0 (Q50CCC pinit; PROVISIONAL:
         * DS_CONTROL decides it, not WS_CHILD or a hidden parent).
         */
        bool inside = (header.style & DS_CONTROL) != 0;
        uint32_t first = inside ? 0 : user32_next_tab_stop(hwnd, 0, false);
        uint32_t answer = 0;

        /*
         * The first tab stop is found again after WM_INITDIALOG, which may
         * have moved it: Solitaire's Options box checks Draw Three there,
         * which makes it the group's tab stop, and Windows 95 gives it the
         * focus (run 4's shot L07), not Draw One, whose focus would click it.
         * After TRUE it takes the focus, and DM_GETDEFID follows, wherever the
         * procedure moved the focus meanwhile, also when it showed the dialog
         * (run 12's Q100CFND dm1 and dl1).
         */
        user32_send(call, hwnd, WM_INITDIALOG, first, request->param, &answer);
        window = user32_window(hwnd);

        if (window != NULL && answer != 0 && !inside &&
            (window->dialog_flags & GUI_DIALOG_ENDED) == 0) {
            focus_control(call, hwnd, user32_next_tab_stop(hwnd, 0, false));
        }
    }

    window = user32_window(hwnd);
    if (window != NULL && (header.style & WS_VISIBLE) != 0 && !window->visible &&
        (window->dialog_flags & GUI_DIALOG_ENDED) == 0) {
        user32_show_window_made(call, hwnd);
    }

    return user32_window(hwnd) != NULL ? hwnd : 0;
}

DWORD WINAPI u32_CreateDialogParamA(DWORD hInstance, const char *lpTemplateName, DWORD hWndParent,
                                    DWORD lpDialogFunc, DWORD dwInitParam)
{
    GuiCall call;
    DialogRequest request = {hInstance,    lpTemplateName, 0,     hWndParent,
                             lpDialogFunc, dwInitParam,    false, false};

    gui_gateway_enter(&call, GuiOpCreateDialog);

    uint32_t hwnd = create_dialog(&call, &request);

    gui_gateway_leave(&call);

    return hwnd;
}

/* A dialog's own procedure answers these itself: its answer is the message's. */
/* From Wine's USER_DefDlgProcA (user32/defdlg.c), changed November 2026. */
static bool answers_itself(uint32_t message)
{
    return (message >= WM_CTLCOLORMSGBOX && message <= WM_CTLCOLORSTATIC) ||
           message == WM_COMPAREITEM || message == WM_VKEYTOITEM || message == WM_CHARTOITEM ||
           message == WM_QUERYDRAGICON || message == WM_INITDIALOG;
}

/* The control a dialog keeps for when it is active again. */
static void save_focus(GuiWindow *window)
{
    uint32_t focus = user32_desktop()->focus;

    if (is_control_of(window->hwnd, focus)) {
        window->dialog_focus = focus;
    }
}

/*
 * A dialog losing the activation keeps its focus, and its buttons lose the
 * default frame, which the focus brings back (Q31DLGX, arr_destroy).
 */
static void deactivate(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);
    uint32_t focus = user32_desktop()->focus;

    if (window == NULL || !is_control_of(hwnd, focus)) {
        return;
    }
    save_focus(window);
    user32_dialog_remove_default(call, hwnd, focus);
}

/*
 * Only a control the dialog had is given back: a dialog activated before it
 * ever had one leaves the focus to whoever gives it (Q28DLG, modeless: the
 * first control takes it after WM_ACTIVATE, not inside it).
 */
static void restore_focus(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || (window->dialog_flags & GUI_DIALOG_ENDED) != 0) {
        return;
    }

    uint32_t focus = window->dialog_focus;

    if (focus != 0 && is_control_of(hwnd, focus) && user32_desktop()->focus != focus) {
        user32_dialog_move_focus(call, hwnd, focus);
    }
}

/*
 * A dialog given the focus with no control to give it back to gives it to
 * its first tab stop: a modeless dialog shown from its WM_INITDIALOG while
 * its owner had the focus hears WM_SETFOCUS, and its edit then has the
 * focus whatever it answered (run 12's Q100CFND dl1, dl2 and dl4). MFC 3.0's
 * sheet gives WordPad's Options page the focus so, and the page's checked
 * radio button shows the dotted frame (WP19).
 */
/* From Wine's DEFDLG_RestoreFocus (user32/defdlg.c), changed December 2026. */
static void first_focus(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || (window->dialog_flags & GUI_DIALOG_ENDED) != 0 ||
        user32_desktop()->focus != hwnd) {
        return;
    }

    uint32_t first = user32_next_tab_stop(hwnd, 0, false);

    if (first != 0 && is_control_of(hwnd, first)) {
        user32_dialog_move_focus(call, hwnd, first);
    }
}

/* The push button with BS_DEFPUSHBUTTON, as WM_GETDLGCODE tells it, or 0. */
static uint32_t default_button(const GuiCall *call, uint32_t dialog)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *parent = user32_window(dialog);

    for (uint32_t depth = 0; parent != NULL; depth++) {
        const GuiWindow *child = gui_window_child_at(windows, parent, depth);
        uint32_t code = 0;

        if (child == NULL) {
            return 0;
        }

        uint32_t hwnd = child->hwnd;

        user32_send(call, hwnd, WM_GETDLGCODE, 0, 0, &code);
        if ((code & DLGC_DEFPUSHBUTTON) != 0) {
            return hwnd;
        }
        parent = user32_window(dialog);
    }

    return 0;
}

/* From Wine's DEFDLG_Proc (user32/defdlg.c), changed November 2026. */
static uint32_t get_default_id(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || (window->dialog_flags & GUI_DIALOG_ENDED) != 0) {
        return 0;
    }
    if (window->dialog_default_id != 0) {
        return pack(window->dialog_default_id, DC_HASDEFID);
    }

    const GuiWindow *button = user32_window(default_button(call, hwnd));

    return button != NULL ? pack(button->id, DC_HASDEFID) : 0;
}

/*
 * The old default button, as DM_GETDEFID names it, loses its frame and the
 * new one gains it; Windows 95 asks the dialog first, through its own
 * procedure (Q28DLG, set_defid).
 */
/* From Wine's DEFDLG_SetDefId (user32/defdlg.c), changed November 2026. */
static uint32_t set_default_id(const GuiCall *call, uint32_t hwnd, uint32_t id)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL || (window->dialog_flags & GUI_DIALOG_ENDED) != 0) {
        return FALSE;
    }

    uint32_t old = 0;

    user32_send(call, hwnd, DM_GETDEFID, 0, 0, &old);
    window = user32_window(hwnd);
    if (window == NULL) {
        return FALSE;
    }
    window->dialog_default_id = id & 0xFFFFU;

    uint32_t old_button = (old >> 16) == DC_HASDEFID ? user32_dialog_item(hwnd, old & 0xFFFFU) : 0;
    uint32_t new_button = user32_dialog_item(hwnd, id & 0xFFFFU);

    /* Both are restyled, and both repaint, whatever their frames were (Q28DLG, set_defid). */
    if (old_button != 0 && old_button != new_button) {
        user32_send(call, old_button, BM_SETSTYLE, BS_PUSHBUTTON, TRUE, NULL);
    }
    if (new_button != 0) {
        user32_send(call, new_button, BM_SETSTYLE, BS_DEFPUSHBUTTON, TRUE, NULL);
    }

    return TRUE;
}

/* The background: the brush WM_CTLCOLORDLG names, or the default one (Q28DLG). */
/* From Wine's DEFDLG_Proc (user32/defdlg.c), changed November 2026. */
static uint32_t erase(const GuiCall *call, uint32_t hwnd, uint32_t hdc)
{
    uint32_t brush = 0;

    user32_send(call, hwnd, WM_CTLCOLORDLG, hdc, hwnd, &brush);
    if (brush == 0) {
        brush = user32_def_window_proc(call, hwnd, WM_CTLCOLORDLG, hdc, hwnd);
    }

    return user32_erase_with(call, hwnd, hdc, brush) ? TRUE : FALSE;
}

/* What DefDlgProcA does for a message the DLGPROC did not take. */
/* From Wine's DEFDLG_Proc (user32/defdlg.c), changed November 2026. */
static uint32_t dialog_default(const GuiCall *call, uint32_t hwnd, uint32_t message,
                               uint32_t wparam, uint32_t lparam)
{
    GuiWindow *window = user32_window(hwnd);

    switch (message) {
    case WM_ERASEBKGND:
        return erase(call, hwnd, wparam);
    case WM_SHOWWINDOW:
        if (wparam == 0) {
            save_focus(window);
        }
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    case WM_ACTIVATE:
        if ((wparam & 0xFFFFU) != WA_INACTIVE) {
            restore_focus(call, hwnd);
        } else {
            deactivate(call, hwnd);
        }
        return 0;
    case WM_SETFOCUS:
        restore_focus(call, hwnd);
        first_focus(call, hwnd);
        return 0;
    case DM_SETDEFID:
        return set_default_id(call, hwnd, wparam);
    case DM_GETDEFID:
        return get_default_id(call, hwnd);
    /*
     * The focus moved as Tab moves it, to the window LOWORD(lParam) names or
     * to the tab stop wParam says, the default frame following; a hidden
     * window is given it too, and a disabled one refuses it (Q31DLGX, ndc_*).
     * The answer is TRUE.
     */
    case WM_NEXTDLGCTL: {
        uint32_t next = (lparam & 0xFFFFU) != 0
                            ? wparam
                            : user32_next_tab_stop(hwnd, user32_desktop()->focus, wparam != 0);

        if (next != 0 && is_control_of(hwnd, next)) {
            user32_dialog_move_focus(call, hwnd, next);
        }
        return TRUE;
    }
    case WM_GETFONT:
        return window->font;
    case WM_CLOSE: {
        /* Posted, with the Cancel button if there is one (Q28DLG, close and modal_close). */
        MSG cancel = {
            hwnd, WM_COMMAND, pack(IDCANCEL, BN_CLICKED), user32_dialog_item(hwnd, IDCANCEL),
            0,    {0, 0}};

        (void) user32_post(call, &cancel);
        return 0;
    }
    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}

/* From Wine's USER_DefDlgProcA (user32/defdlg.c), changed November 2026. */
uint32_t user32_dialog_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                 uint32_t wparam, uint32_t lparam)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    uint32_t dlgproc = dialog_proc_of(window);
    uint32_t result = 0;

    user32_set_window_extra(window, DWL_MSGRESULT, 0);
    if (dlgproc != 0) {
        uint32_t arguments[4] = {hwnd, message, wparam, lparam};

        if (!gui_gateway_call_back(call, dlgproc, arguments, NULL, 0, 0, NULL, &result)) {
            process_abort("dialog procedure depth");
        }
    }

    window = user32_window(hwnd);
    if (result == 0 && window != NULL) {
        return dialog_default(call, hwnd, message, wparam, lparam);
    }
    if (answers_itself(message)) {
        return result;
    }

    return window != NULL ? user32_window_extra(window, DWL_MSGRESULT) : 0;
}

DWORD WINAPI u32_DefDlgProcA(DWORD hDlg, DWORD Msg, DWORD wParam, DWORD lParam)
{
    GuiCall call;
    uint32_t result = 0;

    gui_gateway_enter(&call, gui_op_for_procedure(Msg, false, GuiOpDefWindowProc));

    const GuiWindow *window = user32_window(hDlg);

    if (window != NULL && window->owner_tid == call.context.tid) {
        result = user32_dialog_procedure(&call, hDlg, Msg, wParam, lParam);
    }

    gui_gateway_leave(&call);

    return result;
}

/*
 * EndDialog as Windows 95 ends a dialog (Q28DLG, modal_ok): the result is
 * kept, an owner the dialog disabled is enabled at once, a control's focus
 * moves to the dialog, and the dialog is hidden without WM_SHOWWINDOW,
 * handing the activation on. A modal dialog is destroyed by its loop, which
 * sees it ended; a modeless one stays, hidden. Any window can be ended so,
 * the dialog manager's or not (PROVISIONAL for the others).
 */
/* From Wine's EndDialog (user32/dialog.c), changed November 2026. */
BOOL WINAPI u32_EndDialog(DWORD hDlg, LONG nResult)
{
    GuiCall call;
    BOOL ended = FALSE;

    gui_gateway_enter(&call, GuiOpShowWindow);

    GuiWindow *window = user32_window(hDlg);

    if (window != NULL && window->owner_tid == call.context.tid) {
        window->dialog_result = (uint32_t) nResult;
        window->dialog_flags |= GUI_DIALOG_ENDED;

        uint32_t owner = window->owner_hwnd;
        bool enable_owner = (window->dialog_flags & GUI_DIALOG_OWNER_DISABLED) != 0;

        window->dialog_flags &= ~GUI_DIALOG_OWNER_DISABLED;
        if (enable_owner && owner != 0) {
            (void) user32_enable_window(&call, owner, true);
        }
        if (is_control_of(hDlg, user32_desktop()->focus)) {
            user32_set_focus(&call, hDlg);
        }
        user32_hide_quietly(&call, hDlg);
        ended = TRUE;
    }

    gui_gateway_leave(&call);

    return ended;
}

/*
 * DialogBoxParamA's loop (Q28DLG, modal_ok): the owner is disabled before
 * the dialog is made; the dialog is shown once WM_INITDIALOG has been
 * answered, unless it ended there; then messages are read, the dialog's keys
 * taken and the rest dispatched, and each time nothing is waiting the owner
 * is told WM_ENTERIDLE. When EndDialog has been called the dialog is
 * destroyed and its result answered. A WM_QUIT ends it unanswered (-1) and
 * is left for the program's own loop.
 */
/* From Wine's DIALOG_DoDialogBox (user32/dialog.c), changed November 2026. */
static uint32_t run_dialog(GuiCall *call, const DialogRequest *asked)
{
    DialogRequest request = *asked;
    const GuiWindow *parent = user32_window(request.parent);
    const GuiWindow *root =
        parent != NULL ? gui_window_root(&user32_desktop()->windows, parent) : NULL;
    uint32_t owner = root != NULL && root->owner_tid == call->context.tid ? root->hwnd : 0;
    bool disabled_owner = false;

    if (owner != 0 && (root->style & WS_DISABLED) == 0) {
        (void) user32_enable_window(call, owner, false);
        disabled_owner = true;
    }
    request.parent = owner;
    request.modal = true;
    request.owner_disabled = disabled_owner;

    uint32_t hwnd = create_dialog(call, &request);
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        if (disabled_owner) {
            (void) user32_enable_window(call, owner, true);
        }
        return 0xFFFFFFFFU;
    }
    /*
     * A box its procedure gave no focus is shown, then its first control
     * takes the focus as the dialog manager gives it, the default button
     * asked after. PROVISIONAL, and known to differ: Windows 95 gives such a
     * box no focus at all (run 12's Q100CFND dm4).
     */
    if ((window->dialog_flags & GUI_DIALOG_ENDED) == 0 && !window->visible) {
        user32_show_window(call, hwnd);
        window = user32_window(hwnd);
        if (window != NULL && (window->dialog_flags & GUI_DIALOG_ENDED) == 0 &&
            user32_desktop()->active == hwnd && user32_desktop()->focus != hwnd &&
            !is_control_of(hwnd, user32_desktop()->focus)) {
            focus_control(call, hwnd, user32_next_tab_stop(hwnd, 0, false));
        }
    }

    bool told_idle = false;
    uint32_t result = 0xFFFFFFFFU;

    for (;;) {
        window = user32_window(hwnd);
        if (window == NULL) {
            break;
        }
        if ((window->dialog_flags & GUI_DIALOG_ENDED) != 0) {
            result = window->dialog_result;
            break;
        }

        MSG message;

        if (!user32_take_message(call, &message)) {
            if (!told_idle && owner != 0 && (window->style & DS_NOIDLEMSG) == 0) {
                told_idle = true;
                user32_send(call, owner, WM_ENTERIDLE, MSGF_DIALOGBOX, hwnd, NULL);
                continue;
            }
            if (!user32_get_message(call, &message)) {
                user32_post_quit(call, message.wParam);
                break;
            }
        } else if (message.message == WM_QUIT) {
            user32_post_quit(call, message.wParam);
            break;
        }
        told_idle = false;

        /* What the message filters take, the dialog never sees (PROVISIONAL). */
        if (user32_filter_message(call, &message, USER32_MSGF_DIALOGBOX)) {
            continue;
        }

        /* What the dialog hands back to dispatch it has already translated. */
        uint32_t taken = user32_dialog_key(call, hwnd, &message, 0);

        if (taken == 1U) {
            continue;
        }
        if (taken == 0U) {
            (void) user32_translate(call, &message);
        }
        (void) user32_dispatch(call, &message);
    }

    window = user32_window(hwnd);
    if (window != NULL && (window->dialog_flags & GUI_DIALOG_OWNER_DISABLED) != 0) {
        window->dialog_flags &= ~GUI_DIALOG_OWNER_DISABLED;
        (void) user32_enable_window(call, owner, true);
    }
    if (window != NULL) {
        user32_destroy_window(call, hwnd);
    }

    return result;
}

LONG WINAPI u32_DialogBoxParamA(DWORD hInstance, const char *lpTemplateName, DWORD hWndParent,
                                DWORD lpDialogFunc, DWORD dwInitParam)
{
    GuiCall call;
    DialogRequest request = {hInstance,    lpTemplateName, 0,     hWndParent,
                             lpDialogFunc, dwInitParam,    false, false};
    uint32_t result = 0xFFFFFFFFU;

    gui_gateway_enter(&call, GuiOpDialogBox);

    if (gui_op_may_block(call.op)) {
        result = run_dialog(&call, &request);
    }

    gui_gateway_leave(&call);

    return (LONG) result;
}

/* The same, from a template the program built in its own memory. */
DWORD WINAPI u32_CreateDialogIndirectParamA(DWORD hInstance, DWORD lpTemplate, DWORD hWndParent,
                                            DWORD lpDialogFunc, DWORD dwInitParam)
{
    GuiCall call;
    DialogRequest request = {hInstance,    NULL,        lpTemplate, hWndParent,
                             lpDialogFunc, dwInitParam, false,      false};

    gui_gateway_enter(&call, GuiOpCreateDialog);

    uint32_t hwnd = lpTemplate != 0 ? create_dialog(&call, &request) : 0;

    gui_gateway_leave(&call);

    return hwnd;
}

LONG WINAPI u32_DialogBoxIndirectParamA(DWORD hInstance, DWORD lpTemplate, DWORD hWndParent,
                                        DWORD lpDialogFunc, DWORD dwInitParam)
{
    GuiCall call;
    DialogRequest request = {hInstance,    NULL,        lpTemplate, hWndParent,
                             lpDialogFunc, dwInitParam, false,      false};
    uint32_t result = 0xFFFFFFFFU;

    gui_gateway_enter(&call, GuiOpDialogBox);

    if (lpTemplate != 0 && gui_op_may_block(call.op)) {
        result = run_dialog(&call, &request);
    }

    gui_gateway_leave(&call);

    return (LONG) result;
}

/*
 * The item's text read back through WM_GETTEXT, as GetDlgItemInt reads it:
 * spaces before, then a '-' only when signed, then digits and nothing more.
 * A number that does not fit is 0; one followed by anything else keeps its
 * value but is not translated; '+' is not a sign (Q28DLG, items).
 */
static uint32_t parse_int(const char *text, bool is_signed, bool *translated_out)
{
    const char *at = text;
    bool negative = false;
    uint64_t value = 0;
    uint64_t limit = is_signed ? 0x7FFFFFFFULL : 0xFFFFFFFFULL;

    *translated_out = false;
    while (*at == ' ') {
        at++;
    }
    if (is_signed && *at == '-') {
        negative = true;
        limit = 0x80000000ULL;
        at++;
    }
    if (*at < '0' || *at > '9') {
        return 0;
    }
    while (*at >= '0' && *at <= '9') {
        value = value * 10U + (uint64_t) (*at - '0');
        if (value > limit) {
            return 0;
        }
        at++;
    }

    uint32_t result = negative ? (uint32_t) (0U - (uint32_t) value) : (uint32_t) value;

    *translated_out = *at == '\0';

    return result;
}

#define ITEM_TEXT_SIZE 32U

UINT WINAPI u32_GetDlgItemInt(DWORD hDlg, LONG nIDDlgItem, BOOL *lpTranslated, BOOL bSigned)
{
    GuiCall call;
    char text[ITEM_TEXT_SIZE];
    uint32_t text_address = 0;
    uint32_t value = 0;
    bool translated = false;

    gui_gateway_enter(&call, GuiOpDialogItem);

    uint32_t hwnd = user32_dialog_item(hDlg, (uint32_t) nIDDlgItem & 0xFFFFU);

    memset(text, 0, sizeof(text));
    if (hwnd != 0 && user32_text_kept_only(&call, hwnd)) {
        /* Another process's item is read as it is kept, nothing sent (Q100DLGX gdi). */
        const char *kept = user32_kept_text(hwnd);
        size_t length = strlen(kept);

        memcpy(text, kept, length < sizeof(text) - 1 ? length : sizeof(text) - 1);
        value = parse_int(text, bSigned != FALSE, &translated);
    } else if (hwnd != 0 &&
               user32_send_with(&call, hwnd, WM_GETTEXT, sizeof(text) - 1, text, sizeof(text),
                                &text_address, NULL) &&
               process_copy_in(text, (const void *) (uintptr_t) text_address, sizeof(text))) {
        text[sizeof(text) - 1] = '\0';
        value = parse_int(text, bSigned != FALSE, &translated);
    }
    if (lpTranslated != NULL) {
        BOOL answer = translated ? TRUE : FALSE;

        (void) process_copy_out(lpTranslated, &answer, sizeof(answer));
    }

    gui_gateway_leave(&call);

    return value;
}

BOOL WINAPI u32_SetDlgItemInt(DWORD hDlg, LONG nIDDlgItem, UINT uValue, BOOL bSigned)
{
    GuiCall call;
    char text[ITEM_TEXT_SIZE];
    char digits[ITEM_TEXT_SIZE];
    uint32_t length = 0;
    uint32_t value = uValue;
    BOOL told = FALSE;

    gui_gateway_enter(&call, GuiOpDialogItem);

    if (bSigned != FALSE && (int32_t) uValue < 0) {
        text[length++] = '-';
        value = 0U - uValue;
    }

    uint32_t count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10U);
        value /= 10U;
    } while (value != 0);
    while (count > 0) {
        text[length++] = digits[--count];
    }
    text[length] = '\0';

    uint32_t hwnd = user32_dialog_item(hDlg, (uint32_t) nIDDlgItem & 0xFFFFU);

    if (hwnd != 0 && user32_text_kept_only(&call, hwnd)) {
        /* Another process's item keeps the number as its text alone (Q100DLGX sdi). */
        user32_keep_text(hwnd, text);
        told = TRUE;
    } else if (hwnd != 0 &&
               user32_send_with(&call, hwnd, WM_SETTEXT, 0, text, length + 1, NULL, NULL)) {
        told = TRUE;
    }

    gui_gateway_leave(&call);

    return told;
}

UINT WINAPI u32_IsDlgButtonChecked(DWORD hDlg, LONG nIDButton)
{
    GuiCall call;
    uint32_t checked = 0;

    gui_gateway_enter(&call, GuiOpDialogItem);

    uint32_t hwnd = user32_dialog_item(hDlg, (uint32_t) nIDButton & 0xFFFFU);

    /* Sent as SendMessageA sends, to another process's button too (Q100DLGX ck1). */
    if (hwnd == 0 || !user32_send_any(&call, hwnd, BM_GETCHECK, 0, 0, &checked)) {
        checked = 0;
    }

    gui_gateway_leave(&call);

    return checked;
}

DWORD WINAPI u32_GetNextDlgGroupItem(DWORD hDlg, DWORD hCtl, BOOL bPrevious)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    uint32_t next =
        user32_window(hDlg) != NULL ? user32_next_group_item(hDlg, hCtl, bPrevious != FALSE) : 0;

    gui_gateway_leave(&call);

    return next;
}

DWORD WINAPI u32_GetNextDlgTabItem(DWORD hDlg, DWORD hCtl, BOOL bPrevious)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    uint32_t next =
        user32_window(hDlg) != NULL ? user32_next_tab_stop(hDlg, hCtl, bPrevious != FALSE) : 0;

    gui_gateway_leave(&call);

    return next;
}
