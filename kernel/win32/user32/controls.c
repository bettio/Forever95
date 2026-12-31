/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1993 David W. Metcalfe (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

#include "user32.h"

#include "bitmap.h"
#include "gdi32_internal.h"
#include "gui_button.h"
#include "gui_edge.h"
#include "gui_paint.h"
#include "libk.h"
#include "process.h"
#include "shell32.h"
#include "system_dlls.h"
#include "text.h"
#include "user32_code.h"
#include "user32_internal.h"

/*
 * The system's window classes (ADR-082; EDIT, ADR-097, is in edit.c). Their procedures run here, on
 * the thread that owns the window, entered from stubs in USER32's own code, so that a class's
 * procedure is an address a program can call, compare and keep, as it can with Windows 95's. What
 * they send and draw is what Windows 95's did (Q10CHILD, Q11CLICK, Q12BUTN, ADR-085).
 */

#define CONTROLS_LB_DIR 0x018DU
#define CS_VREDRAW 0x0001U
#define CS_HREDRAW 0x0002U
#define CS_PARENTDC 0x0080U
#define CS_SAVEBITS 0x0800U

/* What a dialog keeps in its window: DWL_MSGRESULT, DWL_DLGPROC and DWL_USER, and room. */
#define DLGWINDOWEXTRA 30

/* BUTTON's style was measured (Q12BUTN); STATIC's was not (PROVISIONAL). */
#define STATIC_CLASS_STYLE (CS_DBLCLKS | CS_PARENTDC)
#define BUTTON_CLASS_STYLE (CS_VREDRAW | CS_HREDRAW | CS_DBLCLKS | CS_PARENTDC)
/* EDIT takes double clicks (Q22MEMO dbl_third); the rest of its style was not measured. */
#define EDIT_CLASS_STYLE (CS_DBLCLKS | CS_PARENTDC)

/* LISTBOX takes double clicks (Q28DLG, list_dbl); the rest of its style was not measured. */
#define LISTBOX_CLASS_STYLE (CS_DBLCLKS | CS_PARENTDC)

/* The scroll bar's, the combo box's and its list's styles (Q32SBAR, Q33COMBO: class info). */
#define SCROLLBAR_CLASS_STYLE (CS_VREDRAW | CS_HREDRAW | CS_DBLCLKS | CS_PARENTDC)
#define COMBOBOX_CLASS_STYLE (CS_VREDRAW | CS_HREDRAW | CS_DBLCLKS | CS_PARENTDC)
#define COMBOLBOX_CLASS_STYLE (CS_DBLCLKS | CS_SAVEBITS)

/* GetClassInfoA's cbWndExtra for BUTTON; STATIC's and EDIT's were not measured. */
#define BUTTON_WINDOW_EXTRA 6

/*
 * A button's state, as BM_GETSTATE answers it. While the mouse holds it
 * down Windows 95 also shows two bits of its own, 0x20 and 0x40, whatever
 * the button looks like (Q12BUTN: 0x6C held, 0x68 dragged off).
 */
#define BST_PUSHED 0x0004U
#define BST_FOCUS 0x0008U
#define BUTTON_MOUSE_HELD 0x0060U
/* Space holds the button down; kept above what BM_GETSTATE answers. */
#define BUTTON_KEY_HELD 0x00010000U
/* Set while BM_CLICK's press and release run, so that it does not run again inside them. */
#define BUTTON_IN_CLICK 0x00020000U
#define BUTTON_STATE_VISIBLE 0x0000FFFFU

/* A check box's or a radio button's check, the low two bits of its state. */
#define BST_CHECK_MASK 0x0003U
#define BST_INDETERMINATE 0x0002U

#define BM_GETCHECK 0x00F0U
#define BM_SETCHECK 0x00F1U
#define BM_GETSTATE 0x00F2U
#define BM_SETSTATE 0x00F3U
#define BM_SETSTYLE 0x00F4U
#define BM_CLICK 0x00F5U
#define BM_GETIMAGE 0x00F6U
#define BM_SETIMAGE 0x00F7U
/* A push button showing a picture instead of its text (ADR-220). */
#define BS_ICON 0x00000040U
#define BS_BITMAP 0x00000080U

/* A button's kind, the low four bits of its style. */
#define BUTTON_TYPE_MASK 0x0000000FU
#define BS_CHECKBOX 0x00000002U
#define BS_AUTOCHECKBOX 0x00000003U
#define BS_RADIOBUTTON 0x00000004U
#define BS_3STATE 0x00000005U
#define BS_AUTO3STATE 0x00000006U
#define BS_GROUPBOX 0x00000007U
#define BS_USERBUTTON 0x00000008U
#define BS_AUTORADIOBUTTON 0x00000009U
#define BS_OWNERDRAW 0x0000000BU

#define WS_GROUP 0x00020000U
#define WS_TABSTOP 0x00010000U

/* A static control's kind, the low bits of its style. */
#define STATIC_TYPE_MASK 0x0000001FU
#define SS_CENTER 0x00000001U
#define SS_RIGHT 0x00000002U
#define SS_ICON 0x00000003U
#define SS_BLACKRECT 0x00000004U
#define SS_GRAYRECT 0x00000005U
#define SS_WHITERECT 0x00000006U
#define SS_BLACKFRAME 0x00000007U
#define SS_GRAYFRAME 0x00000008U
#define SS_WHITEFRAME 0x00000009U
#define SS_SIMPLE 0x0000000BU
#define SS_LEFTNOWORDWRAP 0x0000000CU
#define SS_OWNERDRAW 0x0000000DU
#define SS_BITMAP 0x0000000EU
#define SS_ETCHEDHORZ 0x00000010U
#define SS_ETCHEDVERT 0x00000011U
#define SS_ETCHEDFRAME 0x00000012U
#define SS_NOPREFIX 0x00000080U
#define SS_NOTIFY 0x00000100U
#define SS_CENTERIMAGE 0x00000200U
#define SS_SUNKEN 0x00001000U

/* A static's picture, which it keeps in its control state. */
#define STM_SETICON 0x0170U
#define STM_GETICON 0x0171U
#define STM_SETIMAGE 0x0172U
#define STM_GETIMAGE 0x0173U
#define IMAGE_BITMAP 0U
#define IMAGE_ICON 1U
#define IMAGE_CURSOR 2U

/* An etched line is two pixels thick (Q39ODRAW kind). */
#define ETCHED_LINE 2

/* SRCCOPY, as its ternary operation's index. */
#define ROP_SRCCOPY 0xCCU

#define DT_CENTER 0x00000001U
#define DT_RIGHT 0x00000002U
#define DT_WORDBREAK 0x00000010U
#define DT_SINGLELINE 0x00000020U
#define DT_EXPANDTABS 0x00000040U
#define DT_NOPREFIX 0x00000800U
#define DT_EDITCONTROL 0x00002000U

static uint32_t procedure_address(uint32_t offset)
{
    const SysDllImage *user32 = system_dll_named("USER32.dll");

    return user32 != NULL ? sysdll_image_user_code_address(user32, offset) : 0;
}

void user32_register_system_classes(GuiClassTable *classes)
{
    GuiClass entry;

    /*
     * Each class asks for the extra bytes Windows 95's does, which
     * GetClassInfoA tells (Q32SBAR and Q33COMBO, cls); what this window
     * system keeps of its own lives elsewhere, and they stay zero.
     */
    memset(&entry, 0, sizeof(entry));
    entry.style = STATIC_CLASS_STYLE;
    entry.wndproc = procedure_address(USER32_CODE_STATIC_PROC);
    entry.instance = USER32_IMAGE_BASE;
    entry.cursor = user32_arrow_cursor();
    entry.window_extra = 6;
    (void) gui_class_register(classes, GUI_CLASS_SYSTEM, "Static", &entry);

    /* Where Windows 95's button keeps its state (Q12BUTN). */
    entry.style = BUTTON_CLASS_STYLE;
    entry.wndproc = procedure_address(USER32_CODE_BUTTON_PROC);
    entry.window_extra = BUTTON_WINDOW_EXTRA;
    (void) gui_class_register(classes, GUI_CLASS_SYSTEM, "Button", &entry);

    /*
     * An edit's class cursor is the arrow too (Q32SBAR cls); its procedure
     * sets the I-beam itself (user32_edit_cursor).
     */
    entry.window_extra = 6;
    entry.style = EDIT_CLASS_STYLE;
    entry.wndproc = procedure_address(USER32_CODE_EDIT_PROC);
    (void) gui_class_register(classes, GUI_CLASS_SYSTEM, "Edit", &entry);

    /*
     * Under a numbered atom, the template ordinal that names it, so that the
     * atoms programs' classes are given stay Windows 95's (Q07HANDL); the
     * number is not measured (PROVISIONAL).
     */
    entry.style = LISTBOX_CLASS_STYLE;
    entry.wndproc = procedure_address(USER32_CODE_LISTBOX_PROC);
    entry.window_extra = 2;
    (void) gui_class_register_atom(classes, GUI_CLASS_SYSTEM, "ListBox", &entry,
                                   USER32_LISTBOX_ATOM);

    entry.style = SCROLLBAR_CLASS_STYLE;
    entry.wndproc = procedure_address(USER32_CODE_SCROLLBAR_PROC);
    entry.window_extra = 20;
    (void) gui_class_register_atom(classes, GUI_CLASS_SYSTEM, "ScrollBar", &entry,
                                   USER32_SCROLLBAR_ATOM);

    entry.style = COMBOBOX_CLASS_STYLE;
    entry.wndproc = procedure_address(USER32_CODE_COMBOBOX_PROC);
    entry.window_extra = 2;
    (void) gui_class_register_atom(classes, GUI_CLASS_SYSTEM, "ComboBox", &entry,
                                   USER32_COMBOBOX_ATOM);

    /* A combo box's list is a list box in its procedure, which knows it by its combo box. */
    entry.style = COMBOLBOX_CLASS_STYLE;
    entry.wndproc = procedure_address(USER32_CODE_LISTBOX_PROC);
    (void) gui_class_register_atom(classes, GUI_CLASS_SYSTEM, "ComboLBox", &entry,
                                   USER32_COMBOLBOX_ATOM);

    /* The dialog class, which message boxes are made of: the face colour behind them. */
    entry.style = CS_SAVEBITS;
    entry.wndproc = procedure_address(USER32_CODE_DIALOG_PROC);
    entry.background = GUI_COLOR_BTNFACE + 1;
    entry.window_extra = DLGWINDOWEXTRA;
    (void) gui_class_register_atom(classes, GUI_CLASS_SYSTEM, USER32_DIALOG_CLASS, &entry,
                                   USER32_DIALOG_ATOM);

    /* DDEML's hidden windows, an instance's and a conversation's (ADR-208). */
    memset(&entry, 0, sizeof(entry));
    entry.wndproc = procedure_address(USER32_CODE_DDE_PROC);
    entry.instance = USER32_IMAGE_BASE;
    entry.cursor = user32_arrow_cursor();
    (void) gui_class_register_atom(classes, GUI_CLASS_SYSTEM, USER32_DDE_CLASS, &entry,
                                   USER32_DDE_ATOM);
    (void) gui_class_register_atom(classes, GUI_CLASS_SYSTEM, USER32_DDE_CLIENT_CLASS, &entry,
                                   USER32_DDE_CLIENT_ATOM);

    /* The menus' windows, Windows 95's class style (Q82MENU lv2: cs=0x808). */
    entry.style = CS_SAVEBITS | CS_DBLCLKS;
    entry.wndproc = procedure_address(USER32_CODE_MENU_PROC);
    (void) gui_class_register_atom(classes, GUI_CLASS_SYSTEM, USER32_MENU_CLASS, &entry,
                                   USER32_MENU_ATOM);

    /*
     * Alt+Tab's window, which keeps what it covers as the menus' do
     * (PROVISIONAL: its class was not measured). Its procedure is the menus':
     * the window is the system's, so no thread ever calls it.
     */
    entry.style = CS_SAVEBITS;
    (void) gui_class_register_atom(classes, GUI_CLASS_SYSTEM, USER32_SWITCH_CLASS, &entry,
                                   USER32_SWITCH_ATOM);

    /*
     * SHELL32's folder tree, which only the system's boxes make: COMCTL32
     * 4.70's class style, double-clicks expanding (PROVISIONAL: not measured).
     */
    entry.style = CS_DBLCLKS;
    entry.wndproc = procedure_address(USER32_CODE_TREE_PROC);
    entry.unnamed = true;
    (void) gui_class_register_atom(classes, GUI_CLASS_SYSTEM, USER32_TREE_CLASS, &entry,
                                   USER32_TREE_ATOM);

    /* An MDI frame's client window, the application's background behind its children (Q33COMBO). */
    entry.style = 0;
    entry.wndproc = procedure_address(USER32_CODE_MDI_CLIENT_PROC);
    entry.background = GUI_COLOR_APPWORKSPACE + 1;
    entry.window_extra = 22;
    entry.unnamed = false;
    (void) gui_class_register_atom(classes, GUI_CLASS_SYSTEM, USER32_MDI_CLIENT_CLASS, &entry,
                                   USER32_MDI_CLIENT_ATOM);

    /* DDEML's window for a conversation it serves (ADR-813), as its other two. */
    memset(&entry, 0, sizeof(entry));
    entry.wndproc = procedure_address(USER32_CODE_DDE_PROC);
    entry.instance = USER32_IMAGE_BASE;
    entry.cursor = user32_arrow_cursor();
    (void) gui_class_register_atom(classes, GUI_CLASS_SYSTEM, USER32_DDE_SERVER_CLASS, &entry,
                                   USER32_DDE_SERVER_ATOM);
}

/* A control's text, however long, as its window keeps it. */
static const char *window_text_of(const GuiWindow *window)
{
    return gui_window_text(&user32_desktop()->windows, window);
}

/* A text's extent: a face made bold or slanted adds its overhang once. */
static int32_t extent_of(const GfxFace *face, const char *text, uint32_t length)
{
    return length == 0 ? 0 : gfx_text_width(face, text, length, NULL) + gfx_face_overhang(face);
}

/* How wide a label's text is in a face: each '&' that marks a mnemonic, or doubles one, is not. */
static int32_t label_width(const GfxFace *face, const char *text)
{
    char shown[GUI_WINDOW_TITLE_SIZE];
    uint32_t length = 0;

    for (uint32_t index = 0; text[index] != '\0' && length < sizeof(shown); index++) {
        if (text[index] == '&' && text[index + 1] != '\0') {
            index++;
        }
        shown[length++] = text[index];
    }

    return extent_of(face, shown, length);
}

/* The DT_ flags a static's kind is written with, as Windows' STATIC asks DrawTextA. */
static uint32_t static_format(uint32_t style)
{
    uint32_t format;

    switch (style & STATIC_TYPE_MASK) {
    case SS_CENTER:
        format = DT_CENTER | DT_EXPANDTABS | DT_WORDBREAK;
        break;
    case SS_RIGHT:
        format = DT_RIGHT | DT_EXPANDTABS | DT_WORDBREAK;
        break;
    case SS_SIMPLE:
        format = DT_SINGLELINE;
        break;
    case SS_LEFTNOWORDWRAP:
        format = DT_EXPANDTABS;
        break;
    default:
        format = DT_EXPANDTABS | DT_WORDBREAK;
        break;
    }

    return (style & SS_NOPREFIX) != 0 ? format | DT_NOPREFIX : format;
}

static uint32_t static_kind(const GuiWindow *window)
{
    return window->style & STATIC_TYPE_MASK;
}

static RECT client_box(const GuiWindow *window)
{
    RECT box = {0, 0, window->client.right - window->client.left,
                window->client.bottom - window->client.top};

    return box;
}

/*
 * An owner-drawn static asks its parent to draw all of it, its client whole
 * and its item 0, after the colour question (Q39ODRAW show and so_redraw:
 * WM_CTLCOLORSTATIC, then WM_DRAWITEM with ODT_STATIC and ODA_DRAWENTIRE).
 */
static void draw_owner_static(const GuiCall *call, const GuiWindow *window, uint32_t hdc)
{
    DRAWITEMSTRUCT item = {ODT_STATIC,
                           window->id,
                           0,
                           ODA_DRAWENTIRE,
                           (window->style & WS_DISABLED) != 0 ? ODS_DISABLED : 0U,
                           window->hwnd,
                           hdc,
                           client_box(window),
                           0};

    user32_draw_item(call, window->parent, &item);
}

/* A bitmap's picture copied to the screen with its top left at x, y. */
static void draw_picture(GfxSurface *surface, const GuiRegion *visible, int32_t x, int32_t y,
                         const GfxSurface *picture, bool mono, const GuiDc *dc)
{
    GfxSource source = {picture, mono, dc->text_color, dc->background_color, 0};
    GfxRect rect = gfx_rect(x, y, x + (int32_t) picture->width, y + (int32_t) picture->height);

    for (uint32_t index = 0; index < visible->count; index++) {
        RECT piece = visible->rects[index];
        GfxBlt one = {.destination = surface,
                      .rect = rect,
                      .clip = gfx_rect(piece.left, piece.top, piece.right, piece.bottom),
                      .source = &source,
                      .source_dx = -x,
                      .source_dy = -y,
                      .rop = ROP_SRCCOPY};

        gfx_blt(&one);
    }
}

static bool bitmap_is_mono(uint32_t bitmap)
{
    GuiGdiObject object;

    return gui_gdi_find(&user32_desktop()->gdi, bitmap, &object) && object.kind == GuiGdiBitmap &&
           object.bitmap.bits * object.bitmap.planes == 1U;
}

/*
 * A bitmap static copies its bitmap to its top left. Centred, it first fills
 * itself with the colour of the bitmap's top left pixel (Q39ODRAW bmpctr: all
 * 50x30 but the bitmap's own eight grey pixels differ from the face, which
 * leaves which pixel PROVISIONAL: the bitmap's corners are neither grey).
 */
static void draw_static_bitmap(GfxSurface *surface, const GuiRegion *visible,
                               const GuiWindow *window, const GuiDc *dc)
{
    GfxSurface picture;
    uint32_t bitmap = window->control_state;
    bool mono = bitmap_is_mono(bitmap);
    int32_t x = window->client.left;
    int32_t y = window->client.top;

    if (bitmap == 0) {
        return;
    }
    user32_bitmap_pull(bitmap);
    if (!user32_bitmap_surface(bitmap, &picture)) {
        return;
    }
    if ((window->style & SS_CENTERIMAGE) != 0) {
        GfxColor corner = gfx_surface_read(&picture, 0, 0);

        if (mono) {
            corner = gfx_mono_is_white(corner) ? dc->background_color : dc->text_color;
        }
        gui_paint_fill(surface, visible, window->client, corner);
        x += (window->client.right - window->client.left) / 2 - (int32_t) picture.width / 2;
        y += (window->client.bottom - window->client.top) / 2 - (int32_t) picture.height / 2;
    }
    draw_picture(surface, visible, x, y, &picture, mono, dc);
}

/*
 * An icon static fills itself with its brush and draws its icon at its top
 * left, or in its middle with SS_CENTERIMAGE (Q39ODRAW icon: 32x32, all but
 * the icon's own grey pixels drawn).
 */
static void draw_static_icon(GfxSurface *surface, const GuiRegion *visible, const GuiWindow *window,
                             GfxColor fill)
{
    const GfxIconImage *image =
        window->control_state != 0 ? user32_icon_image(window->control_state) : NULL;
    int32_t x = window->client.left;
    int32_t y = window->client.top;

    gui_paint_fill(surface, visible, window->client, fill);
    if (image == NULL) {
        return;
    }
    if ((window->style & SS_CENTERIMAGE) != 0) {
        x += (window->client.right - window->client.left) / 2 - (int32_t) image->width / 2;
        y += (window->client.bottom - window->client.top) / 2 - (int32_t) image->height / 2;
    }
    gui_paint_icon(surface, visible, x, y, image);
}

/*
 * The rectangles and frames are the 3D colours: black the dark shadow, grey
 * the shadow, white the highlight (Q39ODRAW px: blkframe's outline is black;
 * PROVISIONAL for grey and white, which the probe saw only as not the face).
 * A frame is a line round its client, which it leaves as it was inside.
 */
static GfxColor static_shade(uint32_t kind)
{
    switch (kind) {
    case SS_BLACKRECT:
    case SS_BLACKFRAME:
        return gui_system_color(GUI_COLOR_3DDKSHADOW);
    case SS_GRAYRECT:
    case SS_GRAYFRAME:
        return gui_system_color(GUI_COLOR_BTNSHADOW);
    default:
        return gui_system_color(GUI_COLOR_BTNHIGHLIGHT);
    }
}

/*
 * Every etched kind is DrawEdge's EDGE_ETCHED all round its client: a frame
 * is two rings, shadow then highlight (Q39ODRAW px, etchf), and a line
 * across ends its shadow row in highlight, which only the right side drawn
 * over it gives (run 3's shots N13 and C09, the about box's line; Q39ODRAW's
 * lines were only seen as not the face). A line down is taken to be drawn
 * the same way (PROVISIONAL).
 */
static void draw_etched(GfxSurface *surface, const GuiRegion *visible, const GuiWindow *window)
{
    for (uint32_t index = 0; index < visible->count; index++) {
        RECT piece = visible->rects[index];
        GfxRect limit = gfx_rect(piece.left, piece.top, piece.right, piece.bottom);
        RECT rect = window->client;

        (void) gui_edge_draw(surface, &limit, &rect, GUI_BDR_SUNKENOUTER | GUI_BDR_RAISEDINNER,
                             GUI_BF_RECT);
    }
}

static void draw_frame(GfxSurface *surface, const GuiRegion *visible, const GuiWindow *window,
                       GfxColor color)
{
    for (uint32_t index = 0; index < visible->count; index++) {
        RECT piece = visible->rects[index];
        GfxRect limit = gfx_rect(piece.left, piece.top, piece.right, piece.bottom);

        gfx_frame_rect(surface, &limit,
                       gfx_rect(window->client.left, window->client.top, window->client.right,
                                window->client.bottom),
                       color);
    }
}

/* What a control draws, clipped to @p visible, where @p window's client lies on @p surface. */
typedef void (*control_content_t)(GfxSurface *surface, const GuiRegion *visible,
                                  const GuiWindow *window, const GuiDc *dc, GfxColor ground);

typedef struct
{
    control_content_t content;
    /* Drawn once all the rest is, and once only, for it turns pixels round; or NULL. */
    void (*focus)(const GuiWindow *window, const GuiDc *dc);
} ControlDrawing;

/*
 * A control drawn through its DC once its parent has set the DC up: on the
 * screen where the control is; or, where WM_PAINT brought the DC, on whatever
 * that draws on, from its (0, 0) on and within its clip. Every system class
 * does so on Windows 95; some fill more of such a DC there than their own
 * size, which is not done here.
 *
 * Not inlined: asking the parent may run any of its program's code on the
 * caller's stack, where the region and the copy need not lie meanwhile.
 */
__attribute__((noinline)) static void draw_control(const GuiWindow *window, const GuiDc *dc,
                                                   const ControlDrawing *drawing, GfxColor ground,
                                                   bool given)
{
    GuiRegion visible;

    if (!given) {
        GfxSurface *screen = user32_surface();

        if (screen == NULL) {
            return;
        }
        user32_visible(window, dc->clip, &visible);
        user32_draw_begin(&visible);
        drawing->content(screen, &visible, window, dc, ground);
        user32_draw_end();
        if (drawing->focus != NULL) {
            drawing->focus(window, dc);
        }
        return;
    }

    GfxSurface *surface = user32_dc_surface(dc);
    GuiWindow placed = *window;
    User32Parts parts;
    const GuiRegion *part;

    placed.client =
        gui_rect_offset(client_box(window), gui_dc_screen_x(dc, 0), gui_dc_screen_y(dc, 0));

    RECT limit = gui_rect_intersect(dc->clip, placed.client);

    user32_dc_drawing(dc, limit);
    if (surface == NULL || !user32_dc_visible(dc, limit, &visible)) {
        return;
    }
    user32_dc_begin(dc, &visible);
    user32_parts_begin(&parts, dc, &visible);
    while ((part = user32_parts_next(&parts)) != NULL) {
        drawing->content(surface, part, &placed, dc, ground);
    }
    user32_dc_end(dc, &visible, limit);
    if (drawing->focus != NULL) {
        drawing->focus(&placed, dc);
    }
}

static void static_content(GfxSurface *surface, const GuiRegion *visible, const GuiWindow *window,
                           const GuiDc *dc, GfxColor fill)
{
    uint32_t kind = static_kind(window);

    switch (kind) {
    case SS_ICON:
        draw_static_icon(surface, visible, window, fill);
        break;
    case SS_BITMAP:
        draw_static_bitmap(surface, visible, window, dc);
        break;
    case SS_BLACKRECT:
    case SS_GRAYRECT:
    case SS_WHITERECT:
        gui_paint_fill(surface, visible, window->client, static_shade(kind));
        break;
    case SS_BLACKFRAME:
    case SS_GRAYFRAME:
    case SS_WHITEFRAME:
        draw_frame(surface, visible, window, static_shade(kind));
        break;
    case SS_ETCHEDHORZ:
    case SS_ETCHEDVERT:
    case SS_ETCHEDFRAME:
        draw_etched(surface, visible, window);
        break;
    default: {
        const char *text = user32_message_box_text(window->hwnd);
        GfxFace face = user32_window_face(window);

        if (text == NULL) {
            text = window_text_of(window);
        }
        /*
         * SS_SIMPLE draws its line and its ground together, and with no
         * text nothing at all: what its parent drew under it stays, as the
         * Color box's matrix inside its empty sunken static did on Windows 95
         * (run 12's PA34; PROVISIONAL: no probe drew under one).
         */
        if (kind == SS_SIMPLE && text[0] == '\0') {
            break;
        }
        gui_paint_fill(surface, visible, window->client, fill);
        user32_draw_text_face(surface, visible, &face, window->client, text,
                              (uint32_t) strlen(text), static_format(window->style),
                              dc->text_color);
        break;
    }
    }
}

static const ControlDrawing static_drawing = {static_content, NULL};

/*
 * A static control asks its parent for colours with WM_CTLCOLORSTATIC,
 * whatever its kind (Q39ODRAW kinds: fifteen kinds, fifteen questions). A
 * text static fills itself with the brush answered and writes its text as
 * DrawTextA writes it in its font, from its top: at the left, in the middle
 * or at the right as SS_LEFT, SS_CENTER or SS_RIGHT say, broken at words to
 * its width, its mnemonic underlined in place of the '&' unless SS_NOPREFIX
 * says it has none (the Find box's "Fi&nd what:"), in the colours the parent
 * chose, all over its rectangle, with no border (Q10CHILD). The other kinds
 * draw their pictures, rectangles, frames and lines; an owner-drawn one has
 * its parent draw it.
 */
static void draw_static(const GuiCall *call, uint32_t hwnd, uint32_t hdc, bool given)
{
    uint32_t brush = 0;
    const GuiWindow *window = user32_window(hwnd);

    user32_dc_select_window_font(hdc, window);
    if (window != NULL && window->parent != 0) {
        user32_send(call, window->parent, WM_CTLCOLORSTATIC, hdc, hwnd, &brush);
    }

    window = user32_window(hwnd);
    if (window != NULL && static_kind(window) == SS_OWNERDRAW) {
        draw_owner_static(call, window, hdc);
        return;
    }

    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxColor fill;

    if (window == NULL || dc == NULL) {
        return;
    }
    if (!user32_brush_color(dc, brush, &fill)) {
        fill = gui_system_color(GUI_COLOR_BTNFACE);
    }
    draw_control(window, dc, &static_drawing, fill, given);
}

static uint32_t button_type(const GuiWindow *window)
{
    return window != NULL ? window->style & BUTTON_TYPE_MASK : BS_PUSHBUTTON;
}

static bool is_radio(uint32_t type)
{
    return type == BS_RADIOBUTTON || type == BS_AUTORADIOBUTTON;
}

static bool is_three_state(uint32_t type)
{
    return type == BS_3STATE || type == BS_AUTO3STATE;
}

/*
 * An owner-drawn button tells its parent of a double click and does nothing
 * else (Q39ODRAW bo_dbl: BN_DOUBLECLICKED, nothing drawn, no click at the
 * release); so do a radio button and a user button (PROVISIONAL: Windows
 * NT's rule). Every other kind takes it as the press it also is, so two
 * quick clicks are two.
 */
static bool tells_double_click(uint32_t type)
{
    return is_radio(type) || type == BS_OWNERDRAW || type == BS_USERBUTTON;
}

static bool is_check(uint32_t type)
{
    return type == BS_CHECKBOX || type == BS_AUTOCHECKBOX || is_radio(type) || is_three_state(type);
}

/* One that looks and is drawn like a push button, which stays down while it is checked. */
static bool is_push_like(const GuiWindow *window)
{
    return is_check(button_type(window)) && (window->style & GUI_BS_PUSHLIKE) != 0;
}

/*
 * An owner-drawn button asks for colours, then has its parent draw it: all
 * of it for a paint, its focus for a change of focus, its being pushed in or
 * let out for a change of state, with the state it has now (Q39ODRAW
 * bo_press: ODA_FOCUS with ODS_FOCUS, then ODA_SELECT with ODS_SELECTED too;
 * bo_release: ODA_SELECT with ODS_FOCUS).
 */
static void draw_owner_button(const GuiCall *call, uint32_t hwnd, uint32_t hdc, uint32_t action)
{
    const GuiWindow *window = user32_window(hwnd);

    user32_dc_select_window_font(hdc, window);
    if (window != NULL && window->parent != 0) {
        user32_send(call, window->parent, WM_CTLCOLORBTN, hdc, hwnd, NULL);
    }

    window = user32_window(hwnd);
    if (window == NULL) {
        return;
    }

    uint32_t state = window->control_state;
    DRAWITEMSTRUCT item = {ODT_BUTTON,
                           window->id,
                           0,
                           action,
                           ((state & BST_FOCUS) != 0 ? ODS_FOCUS : 0U) |
                               ((state & BST_PUSHED) != 0 ? ODS_SELECTED : 0U) |
                               ((window->style & WS_DISABLED) != 0 ? ODS_DISABLED : 0U),
                           hwnd,
                           hdc,
                           client_box(window),
                           0};

    user32_draw_item(call, window->parent, &item);
}

/*
 * An owner-drawn button's background is the brush its parent answers, laid
 * before the owner draws on it (Q39ODRAW show: two WM_CTLCOLORBTN, then the
 * WM_DRAWITEM). Every other kind draws all of itself when it paints.
 */
static void erase_owner_button(const GuiCall *call, uint32_t hwnd, uint32_t hdc)
{
    uint32_t brush = 0;
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && window->parent != 0) {
        user32_send(call, window->parent, WM_CTLCOLORBTN, hdc, hwnd, &brush);
    }

    window = user32_window(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();

    if (window == NULL || dc == NULL || surface == NULL) {
        return;
    }

    GfxColor fill;
    GuiRegion visible;

    if (!user32_brush_color(dc, brush, &fill)) {
        fill = gui_system_color(GUI_COLOR_BTNFACE);
    }
    user32_visible(window, dc->clip, &visible);
    user32_draw_begin(&visible);
    user32_fill_through(surface, dc, &visible, window->client, fill);
    user32_draw_end();
}

/* Whether a picture suits a button: a bitmap a BS_BITMAP's, an icon a BS_ICON's. */
static bool image_fits(const GuiWindow *window, uint32_t type)
{
    return type == IMAGE_BITMAP ? (window->style & BS_BITMAP) != 0
                                : type == IMAGE_ICON && (window->style & BS_ICON) != 0;
}

/* A button's bitmap, or its icon: a BS_BITMAP one's is a bitmap whatever else its style says. */
static bool button_picture_size(const GuiWindow *window, int32_t *width_out, int32_t *height_out)
{
    if ((window->style & BS_BITMAP) != 0) {
        GfxSurface picture;

        user32_bitmap_pull(window->image);
        if (!user32_bitmap_surface(window->image, &picture)) {
            return false;
        }
        *width_out = (int32_t) picture.width;
        *height_out = (int32_t) picture.height;

        return true;
    }

    const GfxIconImage *icon = user32_icon_image(window->image);

    if (icon == NULL) {
        return false;
    }
    *width_out = (int32_t) icon->width;
    *height_out = (int32_t) icon->height;

    return true;
}

static void draw_button_picture(GfxSurface *surface, const GuiRegion *clip, const GuiWindow *window,
                                const GuiDc *dc, RECT place)
{
    if ((window->style & BS_BITMAP) != 0) {
        GfxSurface picture;

        if (user32_bitmap_surface(window->image, &picture)) {
            draw_picture(surface, clip, place.left, place.top, &picture,
                         bitmap_is_mono(window->image), dc);
        }
        return;
    }

    const GfxIconImage *icon = user32_icon_image(window->image);

    if (icon != NULL) {
        gui_paint_icon(surface, clip, place.left, place.top, icon);
    }
}

/* A button as its geometry knows it, its client from 0, 0. */
static GuiButton button_shape(const GuiWindow *window, const GfxFace *face)
{
    uint32_t type = button_type(window);

    return (GuiButton) {
        .kind = type == BS_GROUPBOX                       ? GuiButtonGroup
                : is_check(type) && !is_push_like(window) ? GuiButtonMarked
                                                          : GuiButtonPush,
        .style = window->style,
        .is_default = type == BS_DEFPUSHBUTTON,
        .before_95 = window->before_95,
        .client = client_box(window),
        .zero_width = extent_of(face, "0", 1),
        .zero_height = gfx_face_height(face),
    };
}

static RECT button_on_screen(const GuiWindow *window, RECT rect)
{
    return gui_rect_offset(rect, window->client.left, window->client.top);
}

/*
 * How the lines of a BS_MULTILINE button are broken and drawn: all from the
 * left, in the middle of a push button too, since its alignment places them as
 * one (PROVISIONAL).
 */
#define BUTTON_LINES (DT_WORDBREAK | DT_EDITCONTROL)

/* A group box's label is one line whatever its style: its box is as wide as that. */
static bool takes_lines(const GuiWindow *window)
{
    return (window->style & GUI_BS_MULTILINE) != 0 && button_type(window) != BS_GROUPBOX;
}

/*
 * Where in its client a button shows its text, or the picture its style has it
 * show instead: one with no picture shows nothing, its text neither
 * (PROVISIONAL). A text is a pixel higher than its lines, and so lies a row
 * above the middle of an even space (Q10CHILD, Q12BUTN, Q16EDIT; run 12's PA13
 * and PA11, Paint's Flip and Rotate and Attributes boxes).
 */
static bool place_button_content(const GuiWindow *window, const GuiButton *button,
                                 const GfxFace *face, RECT *place_out)
{
    const char *text = window_text_of(window);
    int32_t width;
    int32_t height;

    if ((window->style & (BS_ICON | BS_BITMAP)) != 0) {
        if (!button_picture_size(window, &width, &height)) {
            return false;
        }
    } else if (takes_lines(window)) {
        RECT lines = user32_text_rect_face(face, gui_button_lines_box(button), text,
                                           (uint32_t) strlen(text), BUTTON_LINES);

        width = lines.right - lines.left;
        height = lines.bottom - lines.top + 1;
    } else {
        width = label_width(face, text);
        height = gfx_face_height(face) + 1;
    }
    *place_out = gui_button_place(button, width, height);

    return true;
}

/*
 * A button's text or its picture, at @p place on the screen. A disabled
 * one's text is embossed: the highlight a pixel down and right, the shadow
 * over it (Notepad's Find Next, run 3's N08; the folder box's OK, run 9's
 * BF01).
 */
static void draw_button_content(GfxSurface *surface, const GuiRegion *clip, const GuiWindow *window,
                                const GuiDc *dc, const GfxFace *face, RECT place, GfxColor color)
{
    const char *text = window_text_of(window);
    uint32_t length = (uint32_t) strlen(text);
    bool disabled = (window->style & WS_DISABLED) != 0;

    if ((window->style & (BS_ICON | BS_BITMAP)) != 0) {
        draw_button_picture(surface, clip, window, dc, place);
    } else if (!takes_lines(window) && disabled) {
        gui_paint_label_grayed(surface, clip, place.left, place.top, face, text);
    } else if (!takes_lines(window)) {
        gui_paint_label(surface, clip, place.left, place.top, face, text, color);
    } else if (disabled) {
        user32_draw_text_face(surface, clip, face, gui_rect_offset(place, 1, 1), text, length,
                              BUTTON_LINES, gui_system_color(GUI_COLOR_BTNHIGHLIGHT));
        user32_draw_text_face(surface, clip, face, place, text, length, BUTTON_LINES,
                              gui_system_color(GUI_COLOR_BTNSHADOW));
    } else {
        user32_draw_text_face(surface, clip, face, place, text, length, BUTTON_LINES, color);
    }
}

/*
 * A push button is drawn in the system's colours, as Windows 95's ignore the
 * brush, its text cut to inside its edges (PROVISIONAL). Pushed, it shows a
 * pixel further down and right. A check box that looks like one is down while
 * it is checked, but its text only while it is pushed; in its third state the
 * text is gray (Q121PLK).
 */
static void push_content(GfxSurface *surface, const GuiRegion *visible, const GuiWindow *window,
                         const GuiDc *dc, GfxColor ground)
{
    GuiRegion inside;
    GfxFace face = user32_window_face(window);
    GuiButton button = button_shape(window, &face);
    bool pushed = (window->control_state & BST_PUSHED) != 0;
    uint32_t look = (pushed ? GUI_BUTTON_DOWN : 0U) |
                    (button.is_default ? GUI_BUTTON_DEFAULT : 0U) |
                    (button.before_95 ? GUI_BUTTON_BEFORE_95 : 0U);
    uint32_t check = is_push_like(window) ? window->control_state & BST_CHECK_MASK : 0;
    RECT place;
    bool shows = place_button_content(window, &button, &face, &place);

    (void) ground;
    look |= check != 0 ? GUI_BUTTON_CHECKED : 0U;
    gui_region_inside(&inside, visible, button_on_screen(window, gui_button_box(&button)));
    gui_paint_button(surface, visible, window->client, look);
    if (shows) {
        if (pushed) {
            place = gui_rect_offset(place, 1, 1);
        }
        draw_button_content(
            surface, &inside, window, dc, &face, button_on_screen(window, place),
            gui_system_color(check == BST_INDETERMINATE ? GUI_COLOR_GRAYTEXT : GUI_COLOR_BTNTEXT));
    }
    if (shows && (window->control_state & BST_FOCUS) != 0) {
        gui_paint_button_focus(surface, visible, window->client,
                               button_on_screen(window, gui_button_focus(&button, place)), look);
    }
}

/*
 * A check box or a radio button is filled with its parent's brush, its box
 * or circle at one side and its text beside it. With the focus, the text has
 * DrawFocusRect's dots round it, cut to the client: a pixel wider than its
 * extent each side, a pixel above it and two below (Q32SBAR, focus_rect:
 * 13-pixel text in a 16-pixel box has them on its first row and its last).
 */
static void check_content(GfxSurface *surface, const GuiRegion *visible, const GuiWindow *window,
                          const GuiDc *dc, GfxColor ground)
{
    GfxFace face = user32_window_face(window);
    GuiButton button = button_shape(window, &face);
    RECT mark = button_on_screen(window, gui_button_mark(&button));
    RECT place;
    bool shows = place_button_content(window, &button, &face, &place);

    gui_paint_fill(surface, visible, window->client, ground);
    gui_paint_check_mark(surface, visible, mark.left, mark.top, is_radio(button_type(window)),
                         window->control_state & BST_CHECK_MASK,
                         (window->control_state & BST_PUSHED) != 0,
                         (window->style & WS_DISABLED) != 0);
    if (shows) {
        draw_button_content(surface, visible, window, dc, &face, button_on_screen(window, place),
                            dc->text_color);
    }
}

static void check_focus(const GuiWindow *window, const GuiDc *dc)
{
    GfxFace face = user32_window_face(window);
    GuiButton button = button_shape(window, &face);
    RECT place;

    if ((window->control_state & BST_FOCUS) != 0 &&
        place_button_content(window, &button, &face, &place)) {
        user32_draw_focus_rect(dc, button_on_screen(window, gui_button_focus(&button, place)));
    }
}

/*
 * A group box draws only its frame and its label, which sits on the brush;
 * what it encloses is its parent's (the Find box's "Direction" in run 3's
 * shot N08).
 */
static void group_content(GfxSurface *surface, const GuiRegion *visible, const GuiWindow *window,
                          const GuiDc *dc, GfxColor ground)
{
    GfxFace face = user32_window_face(window);
    GuiButton button = button_shape(window, &face);
    RECT place = {0, 0, 0, 0};
    bool shows = place_button_content(window, &button, &face, &place);

    place = button_on_screen(window, place);
    gui_paint_group_frame(surface, visible, window->client, &face, place, ground);
    if (shows) {
        draw_button_content(surface, visible, window, dc, &face, place, dc->text_color);
    }
}

static const ControlDrawing push_drawing = {push_content, NULL};
static const ControlDrawing check_drawing = {check_content, check_focus};
static const ControlDrawing group_drawing = {group_content, NULL};

/*
 * Has the parent set a button's colours, as every control does, and answers
 * the brush it gives: the face's colour for none.
 */
static GfxColor ask_button_ground(const GuiCall *call, uint32_t hwnd, uint32_t hdc,
                                  uint32_t message)
{
    uint32_t brush = 0;
    GfxColor ground;
    const GuiWindow *window = user32_window(hwnd);

    user32_dc_select_window_font(hdc, window);
    if (window != NULL && window->parent != 0) {
        user32_send(call, window->parent, message, hdc, hwnd, &brush);
    }
    if (!user32_brush_color(gui_dc_find(&user32_desktop()->dcs, hdc), brush, &ground)) {
        ground = gui_system_color(GUI_COLOR_BTNFACE);
    }

    return ground;
}

/*
 * A check box, a radio button or a group box asks its parent with
 * WM_CTLCOLORSTATIC, as Windows 95's do (Q18RES), and a push button with
 * WM_CTLCOLORBTN. @p action is what an owner-drawn one tells its parent
 * changed.
 */
static void draw_button_as(const GuiCall *call, uint32_t hwnd, uint32_t hdc, uint32_t action,
                           bool given)
{
    const GuiWindow *asking = user32_window(hwnd);
    uint32_t type = button_type(asking);
    bool on_ground = (is_check(type) && !is_push_like(asking)) || type == BS_GROUPBOX;

    if (type == BS_OWNERDRAW) {
        draw_owner_button(call, hwnd, hdc, action);
        return;
    }

    GfxColor ground =
        ask_button_ground(call, hwnd, hdc, on_ground ? WM_CTLCOLORSTATIC : WM_CTLCOLORBTN);
    const GuiWindow *window = user32_window(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);

    if (window == NULL || dc == NULL) {
        return;
    }
    draw_control(window, dc,
                 type == BS_GROUPBOX ? &group_drawing
                 : on_ground         ? &check_drawing
                                     : &push_drawing,
                 ground, given);
}

static void draw_button(const GuiCall *call, uint32_t hwnd, uint32_t hdc, bool given)
{
    draw_button_as(call, hwnd, hdc, ODA_DRAWENTIRE, given);
}

static void draw_button_focus(const GuiCall *call, uint32_t hwnd, uint32_t hdc, bool given)
{
    draw_button_as(call, hwnd, hdc, ODA_FOCUS, given);
}

static void draw_button_select(const GuiCall *call, uint32_t hwnd, uint32_t hdc, bool given)
{
    draw_button_as(call, hwnd, hdc, ODA_SELECT, given);
}

/* @p given: the DC came with WM_PAINT, and is not one of the control's for the occasion. */
typedef void (*control_draw_t)(const GuiCall *call, uint32_t hwnd, uint32_t hdc, bool given);

/*
 * WM_PAINT's wParam may be a DC, as a program passes that paints a control into
 * a picture of its own, or wraps it and has called BeginPaint itself, as Visual
 * Basic's frames do. The whole control is drawn through it then, it is given
 * back with the font it had, and the window owes what it owed.
 */
static void paint_into(const GuiCall *call, uint32_t hwnd, uint32_t hdc, control_draw_t draw)
{
    GuiDc *dc = gdi32_own_dc(call, hdc);

    if (dc == NULL) {
        return;
    }

    uint32_t font = dc->font;

    draw(call, hwnd, hdc, true);
    dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    if (dc != NULL) {
        dc->font = font;
    }
}

static void paint(const GuiCall *call, uint32_t hwnd, uint32_t given, control_draw_t draw)
{
    PAINTSTRUCT painted;

    if (given != 0) {
        paint_into(call, hwnd, given, draw);
        return;
    }

    uint32_t hdc = user32_begin_paint(call, hwnd, &painted);

    if (hdc != 0) {
        draw(call, hwnd, hdc, false);
        user32_end_paint(call, hdc);
    }
}

/* A control changed redraws itself at once, not from a WM_PAINT (Q10CHILD, Q12BUTN). */
static void draw_now(const GuiCall *call, uint32_t hwnd, control_draw_t draw)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t hdc;

    if (window == NULL || !gui_window_shown(&user32_desktop()->windows, window)) {
        return;
    }

    hdc = user32_control_dc(call, hwnd);
    if (hdc != 0) {
        draw(call, hwnd, hdc, false);
        user32_end_paint(call, hdc);
    }
}

/*
 * A sunken static has a static edge, which takes a pixel from its client all
 * round before its client is reckoned (Q39ODRAW sunken: the line round all
 * 50x30; PROVISIONAL that it is the extended style, as Wine makes it).
 *
 * From Wine's StaticWndProc_common (user32/static.c), changed November 2026.
 */
static void sink(uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window != NULL && (window->style & SS_SUNKEN) != 0) {
        window->ex_style |= WS_EX_STATICEDGE;
        window->client = user32_client_of(window, window->window);
    }
}

static void resize(const GuiCall *call, uint32_t hwnd, int32_t width, int32_t height)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL) {
        RECT placed = {window->window.left, window->window.top, window->window.left + width,
                       window->window.top + height};

        user32_place_window(call, hwnd, placed, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

/* Whether a picture suits a static: an icon or a cursor an SS_ICON, a bitmap an SS_BITMAP. */
static bool picture_fits(const GuiWindow *window, uint32_t type)
{
    uint32_t kind = window != NULL ? static_kind(window) : 0;

    return kind == SS_ICON ? type == IMAGE_ICON || type == IMAGE_CURSOR
                           : kind == SS_BITMAP && type == IMAGE_BITMAP;
}

/*
 * A static takes a picture and, unless it centres it, becomes the picture's
 * size where it is (Q39ODRAW kind: the icon's 50x30 made 32x32, the
 * bitmap's 16x8, the centred bitmap's kept). The picture it had is answered.
 */
static uint32_t take_picture(const GuiCall *call, uint32_t hwnd, uint32_t picture)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    uint32_t previous = window->control_state;
    int32_t width = 0;
    int32_t height = 0;

    window->control_state = picture;
    if (picture == 0 || (window->style & SS_CENTERIMAGE) != 0) {
        return previous;
    }
    if (static_kind(window) == SS_ICON) {
        const GfxIconImage *image = user32_icon_image(picture);

        if (image != NULL) {
            width = (int32_t) image->width;
            height = (int32_t) image->height;
        }
    } else {
        GfxSurface surface;

        if (user32_bitmap_surface(picture, &surface)) {
            width = (int32_t) surface.width;
            height = (int32_t) surface.height;
        }
    }
    if (width > 0 && height > 0) {
        resize(call, hwnd, width, height);
    }

    return previous;
}

/*
 * As it is made, a picture static loads the picture its text names from the
 * module that made it, and an etched line becomes two pixels thick and two
 * shorter than it was asked, where it is (Q39ODRAW kind: 50x30 made 48x2
 * across and 2x28 down; PROVISIONAL why, which the probe could not see).
 */
static void on_static_create(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t kind = window != NULL ? static_kind(window) : 0;

    if (kind == SS_ICON) {
        (void) take_picture(call, hwnd,
                            user32_static_icon(call, window->instance, window_text_of(window)));
    } else if (kind == SS_BITMAP) {
        (void) take_picture(call, hwnd,
                            user32_static_bitmap(call, window->instance, window_text_of(window)));
    } else if (kind == SS_ETCHEDHORZ) {
        resize(call, hwnd, window->window.right - window->window.left - ETCHED_LINE, ETCHED_LINE);
    } else if (kind == SS_ETCHEDVERT) {
        resize(call, hwnd, ETCHED_LINE, window->window.bottom - window->window.top - ETCHED_LINE);
    }
}

/* STM_SETICON and STM_SETIMAGE: a picture of the static's kind, shown at once. */
static uint32_t set_picture(const GuiCall *call, uint32_t hwnd, uint32_t type, uint32_t picture)
{
    if (!picture_fits(user32_window(hwnd), type)) {
        return 0;
    }

    uint32_t previous = take_picture(call, hwnd, picture);

    draw_now(call, hwnd, draw_static);

    return previous;
}

static uint32_t picture_of(uint32_t hwnd, uint32_t type)
{
    const GuiWindow *window = user32_window(hwnd);

    return picture_fits(window, type) ? window->control_state : 0;
}

static uint32_t static_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                 uint32_t wparam, uint32_t lparam)
{
    switch (message) {
    case WM_NCCREATE:
        sink(hwnd);
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);

    case WM_CREATE:
        on_static_create(call, hwnd);
        return 0;

    case WM_PAINT:
        paint(call, hwnd, wparam, draw_static);
        return 0;

    case WM_ERASEBKGND:
        /* Everything is drawn in WM_PAINT; the erase is answered as done (Q43USER, show: 1). */
        return TRUE;

    case STM_SETICON:
        return set_picture(call, hwnd, IMAGE_ICON, wparam);

    case STM_GETICON:
        return picture_of(hwnd, IMAGE_ICON);

    case STM_SETIMAGE:
        return set_picture(call, hwnd, wparam, lparam);

    case STM_GETIMAGE:
        return picture_of(hwnd, wparam);

    case WM_NCHITTEST: {
        /*
         * A label lets the pointer through to what is under it, but one that
         * notifies its parent takes it (Q49CCB tt_st: the tooltip's static).
         */
        const GuiWindow *window = user32_window(hwnd);

        return window != NULL && (window->style & SS_NOTIFY) != 0 ? HTCLIENT : HTTRANSPARENT;
    }

    case WM_GETDLGCODE:
        return DLGC_STATIC;

    case WM_SETFONT:
        user32_set_window_font(hwnd, wparam, lparam != 0);
        return 0;

    case WM_GETFONT:
        return user32_window_font(hwnd);

    case WM_SETTEXT: {
        uint32_t result = user32_def_window_proc(call, hwnd, message, wparam, lparam);

        draw_now(call, hwnd, draw_static);
        return result;
    }

    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}

/* Whether a point in the button's client coordinates is on it. */
static bool on_button(uint32_t hwnd, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    int32_t x = (int16_t) (lparam & 0xFFFFU);
    int32_t y = (int16_t) (lparam >> 16);

    return window != NULL && x >= 0 && y >= 0 && x < window->client.right - window->client.left &&
           y < window->client.bottom - window->client.top;
}

static uint32_t button_state(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    return window != NULL ? window->control_state : 0;
}

/* Sets or clears state bits; the caller redraws if the look changed. */
static void set_button_state(uint32_t hwnd, uint32_t bits, bool set)
{
    GuiWindow *window = user32_window(hwnd);

    if (window != NULL) {
        window->control_state = set ? window->control_state | bits : window->control_state & ~bits;
    }
}

/* Pushed in or let out, through BM_SETSTATE, as Windows 95's button does it. */
static void push(const GuiCall *call, uint32_t hwnd, bool pushed)
{
    user32_send(call, hwnd, BM_SETSTATE, pushed ? TRUE : FALSE, 0, NULL);
}

/*
 * A press takes the focus, which draws the focus rectangle, then pushes the
 * button in, and holds the capture so that the button hears where the
 * pointer goes until it is released (Q12BUTN, down).
 */
static uint32_t button_press(const GuiCall *call, uint32_t hwnd)
{
    set_button_state(hwnd, BUTTON_MOUSE_HELD, true);
    user32_set_focus(call, hwnd);
    push(call, hwnd, true);
    user32_desktop()->capture = hwnd;

    return 0;
}

/* Under the capture, the button is pushed in only while the pointer is on it. */
static uint32_t button_track(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    bool pushed = (button_state(hwnd) & BST_PUSHED) != 0;

    if (user32_desktop()->capture == hwnd && on_button(hwnd, lparam) != pushed) {
        push(call, hwnd, !pushed);
    }

    return 0;
}

/*
 * An automatic radio button clicked checks itself and unchecks the rest of
 * its group: each control of the group is asked what it is, from the button
 * round, as GetNextDlgGroupItem walks it, and each radio button is told
 * whether it is the one, checked or not before (Q31DLGX, arr_down1).
 */
static void check_in_group(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t parent = window != NULL ? window->parent : 0;
    uint32_t member = hwnd;

    for (uint32_t step = 0; step < GUI_WINDOW_CAPACITY && member != 0; step++) {
        uint32_t code = 0;

        user32_send(call, member, WM_GETDLGCODE, 0, 0, &code);
        if ((code & DLGC_RADIOBUTTON) != 0) {
            user32_send(call, member, BM_SETCHECK, member == hwnd ? 1U : 0U, 0, NULL);
        }
        member = parent != 0 ? user32_next_group_item(parent, member, false) : 0;
        if (member == hwnd) {
            return;
        }
    }
}

/* What an automatic check box or radio button does to itself when clicked. */
static void check_clicked(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t type = button_type(window);
    uint32_t check = window != NULL ? window->control_state & BST_CHECK_MASK : 0;

    if (type == BS_AUTOCHECKBOX) {
        user32_send(call, hwnd, BM_SETCHECK, check == 0 ? 1U : 0U, 0, NULL);
    } else if (type == BS_AUTO3STATE) {
        user32_send(call, hwnd, BM_SETCHECK, (check + 1U) % 3U, 0, NULL);
    } else if (type == BS_AUTORADIOBUTTON) {
        check_in_group(call, hwnd);
    }
}

static void tell_clicked(const GuiCall *call, uint32_t hwnd, uint32_t parent, uint32_t command)
{
    if (parent != 0 && user32_window(hwnd) != NULL) {
        user32_send(call, parent, WM_COMMAND, command, hwnd, NULL);
    }
}

/* Space's click: the button checks itself, then tells its parent. */
static void click(const GuiCall *call, uint32_t hwnd, uint32_t parent, uint32_t command)
{
    check_clicked(call, hwnd);
    tell_clicked(call, hwnd, parent, command);
}

/*
 * A release lets the button out, an automatic one checks itself, the
 * capture goes back, and only then, if it was let go of over the button, is
 * the parent told it was clicked, with its id and BN_CLICKED (Q12BUTN, up and
 * up_out; Q31DLGX, arr_down1).
 */
static uint32_t button_release(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || user32_desktop()->capture != hwnd) {
        return 0;
    }

    bool pushed = (window->control_state & BST_PUSHED) != 0;
    bool clicked = pushed && on_button(hwnd, lparam);
    uint32_t parent = window->parent;
    uint32_t command = (window->id & 0xFFFFU) | ((uint32_t) BN_CLICKED << 16);

    if (pushed) {
        push(call, hwnd, false);
    }
    if (clicked) {
        check_clicked(call, hwnd);
    }
    set_button_state(hwnd, BUTTON_MOUSE_HELD, false);
    user32_release_capture(call);

    if (clicked) {
        tell_clicked(call, hwnd, parent, command);
    }

    return 0;
}

/*
 * Space is the keyboard's click: its press pushes the button in and its
 * release lets it out and tells the parent, as a click let go over it does;
 * Enter does nothing to a push button (Q13KEYS, button). A repeat, or a
 * press while the mouse holds the button, changes nothing. Whether Space
 * takes the capture too is not observable here (PROVISIONAL: it does not).
 */
static uint32_t button_key_down(const GuiCall *call, uint32_t hwnd, uint32_t wparam,
                                uint32_t lparam)
{
    uint32_t state = button_state(hwnd);

    if (wparam == VK_SPACE && (lparam & GUI_KEY_PREVIOUS) == 0 &&
        (state & (BUTTON_MOUSE_HELD | BUTTON_KEY_HELD)) == 0) {
        set_button_state(hwnd, BUTTON_KEY_HELD, true);
        push(call, hwnd, true);
    }

    return 0;
}

static uint32_t button_key_up(const GuiCall *call, uint32_t hwnd, uint32_t wparam)
{
    const GuiWindow *window = user32_window(hwnd);

    if (wparam != VK_SPACE || window == NULL || (window->control_state & BUTTON_KEY_HELD) == 0) {
        return 0;
    }

    uint32_t parent = window->parent;
    uint32_t command = (window->id & 0xFFFFU) | ((uint32_t) BN_CLICKED << 16);

    set_button_state(hwnd, BUTTON_KEY_HELD, false);
    push(call, hwnd, false);
    click(call, hwnd, parent, command);

    return 0;
}

/* Losing the focus with Space held lets the button out, with no click (PROVISIONAL). */
static void button_let_go(const GuiCall *call, uint32_t hwnd)
{
    if ((button_state(hwnd) & BUTTON_KEY_HELD) != 0) {
        set_button_state(hwnd, BUTTON_KEY_HELD, false);
        push(call, hwnd, false);
    }
}

/*
 * A push button made the default or not: the style changes and, when asked,
 * the button is invalidated to be drawn from its next WM_PAINT (Q16EDIT,
 * tab2).
 */
static uint32_t button_set_style(uint32_t hwnd, uint32_t style, bool redraw)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    window->style = (window->style & ~BUTTON_TYPE_MASK) | (style & BUTTON_TYPE_MASK);
    if (redraw) {
        user32_invalidate(window, window->window, true, false);
        user32_queue_changed(window->owner_tid);
    }

    return 0;
}

/*
 * Only a three-state button keeps 2; any other check box or radio button
 * reads any non-zero check as 1 (Q18RES). A push button keeps nothing.
 */
static uint32_t button_set_check(const GuiCall *call, uint32_t hwnd, uint32_t check)
{
    GuiWindow *window = user32_window(hwnd);
    uint32_t type = button_type(window);

    if (!is_check(type)) {
        return 0;
    }

    uint32_t kept = is_three_state(type) ? (check > 2U ? 2U : check) : (check != 0 ? 1U : 0U);

    /*
     * A radio button is a tab stop while it is checked, and only then, so
     * that Tab reaches a group at its checked button (Q31DLGX, ndc_next).
     */
    if (is_radio(type)) {
        window->style = kept != 0 ? window->style | WS_TABSTOP : window->style & ~WS_TABSTOP;
    }

    if ((window->control_state & BST_CHECK_MASK) != kept) {
        window->control_state = (window->control_state & ~BST_CHECK_MASK) | kept;
        draw_now(call, hwnd, draw_button);
    }

    return 0;
}

/*
 * A button takes its focus rectangle off at once (Q12BUTN; Q31DLGX,
 * arr_down1), and is left to be drawn again from its next WM_PAINT too
 * (Q24FIND, after Match case and Up lose the focus; Q31DLGX, arr_down1 and
 * arr_edit).
 */
static void lose_focus_look(const GuiCall *call, uint32_t hwnd)
{
    draw_now(call, hwnd, draw_button_focus);

    GuiWindow *window = user32_window(hwnd);

    if (window != NULL) {
        user32_invalidate(window, window->window, true, false);
        user32_queue_changed(window->owner_tid);
    }
}

/* BM_SETIMAGE: a picture of the button's kind, shown at once; the one it had is answered. */
static uint32_t set_button_image(const GuiCall *call, uint32_t hwnd, uint32_t type, uint32_t image)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL || !image_fits(window, type)) {
        return 0;
    }

    uint32_t previous = window->image;

    window->image = image;
    draw_now(call, hwnd, draw_button);

    return previous;
}

static uint32_t button_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                 uint32_t wparam, uint32_t lparam)
{
    switch (message) {
    case WM_PAINT:
        paint(call, hwnd, wparam, draw_button);
        return 0;

    case WM_ERASEBKGND:
        /* The face is drawn with the rest of the button (Q12BUTN answers 1). */
        if (button_type(user32_window(hwnd)) == BS_OWNERDRAW) {
            erase_owner_button(call, hwnd, wparam);
        }
        return TRUE;

    case WM_NCHITTEST:
        /* A group box lets the pointer through to the buttons it holds. */
        if (button_type(user32_window(hwnd)) == BS_GROUPBOX) {
            return HTTRANSPARENT;
        }
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);

    case WM_SETTEXT: {
        uint32_t result = user32_def_window_proc(call, hwnd, message, wparam, lparam);

        draw_now(call, hwnd, draw_button);
        return result;
    }

    case WM_SETFONT:
        user32_set_window_font(hwnd, wparam, lparam != 0);
        return 0;

    case WM_GETFONT:
        return user32_window_font(hwnd);

    /*
     * Enabled or disabled, it draws itself again at once, as Wine's
     * button does (CALC's radio buttons and check boxes grayed while its
     * error shows, run 4's shot C15).
     */
    case WM_ENABLE:
        draw_now(call, hwnd, draw_button);
        return 0;

    /*
     * A radio button given the focus while not checked, other than by a
     * press, tells its parent it was clicked, and checks nothing (Q31DLGX,
     * arr_down1 and ndc_next).
     */
    case WM_SETFOCUS: {
        set_button_state(hwnd, BST_FOCUS, true);
        draw_now(call, hwnd, draw_button_focus);

        const GuiWindow *window = user32_window(hwnd);

        if (window != NULL && is_radio(button_type(window)) &&
            (window->control_state & (BST_CHECK_MASK | BUTTON_MOUSE_HELD)) == 0) {
            tell_clicked(call, hwnd, window->parent,
                         (window->id & 0xFFFFU) | ((uint32_t) BN_CLICKED << 16));
        }
        return 0;
    }

    case WM_KILLFOCUS:
        button_let_go(call, hwnd);
        set_button_state(hwnd, BST_FOCUS, false);
        lose_focus_look(call, hwnd);
        return 0;

    /*
     * A press and a release at its corner, sent to itself so that a
     * subclass hears them, once at a time (Q24FIND, Alt+U; Q31DLGX, arr_down1).
     */
    case BM_CLICK:
        if ((button_state(hwnd) & BUTTON_IN_CLICK) == 0) {
            set_button_state(hwnd, BUTTON_IN_CLICK, true);
            user32_send(call, hwnd, WM_LBUTTONDOWN, 0, 0, NULL);
            user32_send(call, hwnd, WM_LBUTTONUP, 0, 0, NULL);
            set_button_state(hwnd, BUTTON_IN_CLICK, false);
        }
        return 0;

    case BM_GETSTATE:
        return button_state(hwnd) & BUTTON_STATE_VISIBLE;

    case BM_SETIMAGE:
        return set_button_image(call, hwnd, wparam, lparam);

    case BM_GETIMAGE: {
        const GuiWindow *window = user32_window(hwnd);

        return window != NULL && image_fits(window, wparam) ? window->image : 0;
    }

    case WM_GETDLGCODE: {
        const GuiWindow *window = user32_window(hwnd);
        uint32_t type = button_type(window);

        if (type == BS_GROUPBOX) {
            return DLGC_STATIC;
        }
        if (is_check(type)) {
            return DLGC_BUTTON | (is_radio(type) ? DLGC_RADIOBUTTON : 0);
        }
        /*
         * An owner-drawn button is no push button to a dialog, which never
         * makes it the default (PROVISIONAL: Wine's answer).
         */
        if (type == BS_OWNERDRAW) {
            return DLGC_BUTTON;
        }

        return DLGC_BUTTON | (type == BS_DEFPUSHBUTTON ? DLGC_DEFPUSHBUTTON : DLGC_UNDEFPUSHBUTTON);
    }

    case BM_GETCHECK:
        return is_check(button_type(user32_window(hwnd))) ? button_state(hwnd) & BST_CHECK_MASK : 0;

    case BM_SETCHECK:
        return button_set_check(call, hwnd, wparam);

    case BM_SETSTYLE:
        return button_set_style(hwnd, wparam, lparam != 0);

    case BM_SETSTATE:
        set_button_state(hwnd, BST_PUSHED, wparam != 0);
        draw_now(call, hwnd, draw_button_select);
        return 0;

    case WM_LBUTTONDBLCLK:
        if (tells_double_click(button_type(user32_window(hwnd)))) {
            const GuiWindow *window = user32_window(hwnd);

            if (window != NULL && window->parent != 0) {
                user32_send(call, window->parent, WM_COMMAND,
                            (window->id & 0xFFFFU) | (BN_DOUBLECLICKED << 16), hwnd, NULL);
            }
            return 0;
        }
        return button_press(call, hwnd);

    case WM_LBUTTONDOWN:
        return button_press(call, hwnd);

    case WM_MOUSEMOVE:
        return button_track(call, hwnd, lparam);

    case WM_LBUTTONUP:
        return button_release(call, hwnd, lparam);

    case WM_CAPTURECHANGED:
        set_button_state(hwnd, BUTTON_MOUSE_HELD, false);
        return 0;

    case WM_KEYDOWN:
        return button_key_down(call, hwnd, wparam, lparam);

    case WM_KEYUP:
        return button_key_up(call, hwnd, wparam);

    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}

/*
 * A procedure serves only its own thread's windows, as every window
 * procedure runs on the thread that owns the window; anything else is
 * answered 0. A press on a frame or a system command may run a modal loop,
 * a press on a text box's own scroll bar among them, which blocks, as it
 * does from DefWindowProcA; so does a text box's context menu, and a press
 * on a scroll bar control, which tracks the pointer in the same loop.
 */
uint32_t user32_class_procedure(uint32_t class_id, uint32_t arguments_address)
{
    GuiCall call;
    uint32_t arguments[4];
    uint32_t result = 0;

    if (!process_copy_in(arguments, (const void *) (uintptr_t) arguments_address,
                         sizeof(arguments))) {
        return 0;
    }

    /* LB_DIR reads a drive first, which nothing under the gateway may wait for. */
    if (class_id == USER32_CLASS_LISTBOX && arguments[1] == CONTROLS_LB_DIR) {
        return user32_list_directory(arguments);
    }
    /* So may a system box, for what its message will show (the folder box's folders). */
    if (class_id == USER32_CLASS_DIALOG) {
        user32_message_box_prepare(arguments);
    }

    /* DDEML's answers a client of another thread's by sending to it, which waits. */
    gui_gateway_enter(&call,
                      class_id == USER32_CLASS_DDE
                          ? GuiOpDde
                          : gui_op_for_procedure(arguments[1], class_id == USER32_CLASS_SCROLLBAR,
                                                 GuiOpClassProcedure));

    const GuiWindow *window = user32_window(arguments[0]);

    if (window != NULL && window->owner_tid == call.context.tid) {
        switch (class_id) {
        case USER32_CLASS_STATIC:
            result =
                static_procedure(&call, arguments[0], arguments[1], arguments[2], arguments[3]);
            break;
        case USER32_CLASS_BUTTON:
            result =
                button_procedure(&call, arguments[0], arguments[1], arguments[2], arguments[3]);
            break;
        case USER32_CLASS_EDIT:
            result = user32_edit_procedure(&call, arguments[0], arguments[1], arguments[2],
                                           arguments[3]);
            break;
        case USER32_CLASS_LISTBOX:
            result = user32_listbox_procedure(&call, arguments[0], arguments[1], arguments[2],
                                              arguments[3]);
            break;
        case USER32_CLASS_SCROLLBAR:
            result = user32_scrollbar_procedure(&call, arguments[0], arguments[1], arguments[2],
                                                arguments[3]);
            break;
        case USER32_CLASS_COMBOBOX:
            result = user32_combo_procedure(&call, arguments[0], arguments[1], arguments[2],
                                            arguments[3]);
            break;
        case USER32_CLASS_DDE:
            result =
                user32_dde_procedure(&call, arguments[0], arguments[1], arguments[2], arguments[3]);
            break;
        case USER32_CLASS_MENU:
            result = user32_menu_window_procedure(&call, arguments[0], arguments[1], arguments[2],
                                                  arguments[3]);
            break;
        case USER32_CLASS_TREE:
            result = user32_tree_procedure(&call, arguments[0], arguments[1], arguments[2],
                                           arguments[3]);
            break;
        case USER32_CLASS_MDI_CLIENT:
            result = user32_mdi_client_procedure(&call, arguments[0], arguments[1], arguments[2],
                                                 arguments[3]);
            break;
        case USER32_CLASS_FAKE_DESKTOP:
            result = shell32_fake_desktop_procedure(&call, arguments[0], arguments[1], arguments[2],
                                                    arguments[3]);
            break;
        case USER32_CLASS_DIALOG:
            if (user32_is_message_box(arguments[0])) {
                result = user32_message_box_procedure(&call, arguments[0], arguments[1],
                                                      arguments[2], arguments[3]);
            } else {
                result = user32_dialog_procedure(&call, arguments[0], arguments[1], arguments[2],
                                                 arguments[3]);
            }
            break;
        default:
            result = user32_def_window_proc(&call, arguments[0], arguments[1], arguments[2],
                                            arguments[3]);
            break;
        }
    }

    gui_gateway_leave(&call);

    return result;
}

/*
 * Another process's window keeps its text where USER holds it, its title,
 * and nothing is sent to it: SetWindowTextA, SetDlgItemTextA and
 * SetDlgItemInt from another process change that text alone, which an edit
 * then does not show, and GetWindowTextA, GetDlgItemTextA and GetDlgItemInt
 * from one read it (Q100DLGX). Its frame is not drawn again (PROVISIONAL).
 */
bool user32_text_kept_only(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    return window != NULL && window->owner_pid != call->context.pid;
}

/*
 * Where USER keeps a window's text, as long as Windows 95 keeps it
 * (Q102WTXT): an EDIT's apart from the box's own, in a run of its own, any
 * other's as the window's own text.
 */
const char *user32_kept_text(uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return "";
    }

    return window->edit_keeps
               ? gui_window_run_text(&user32_desktop()->windows, window->edit_kept_run)
               : window_text_of(window);
}

void user32_keep_text(uint32_t hwnd, const char *text)
{
    GuiWindow *window = user32_window(hwnd);
    uint32_t length = (uint32_t) strlen(text);

    if (window == NULL) {
        return;
    }
    if (!window->edit_keeps) {
        (void) gui_window_text_set(&user32_desktop()->windows, window, text);
        return;
    }
    if (length > GUI_EDIT_TEXT_MOST) {
        length = GUI_EDIT_TEXT_MOST;
    }
    (void) gui_window_run_set(&user32_desktop()->windows, &window->edit_kept_run, text, length);
}

/* The program's string as another process's window keeps it; "" for NULL. */
bool user32_keep_program_text(uint32_t hwnd, const char *lpString)
{
    GuiWindow *window = user32_window(hwnd);
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t most =
        window != NULL && window->edit_keeps ? GUI_EDIT_TEXT_MOST : GUI_WINDOW_TEXT_MOST;
    uint32_t length = 0;
    char *room;

    if (window == NULL) {
        return true;
    }
    if (lpString == NULL) {
        user32_keep_text(hwnd, "");
        return true;
    }
    if (!process_user_string_length(lpString, most, &length)) {
        return false;
    }
    if (length > most && window->edit_keeps) {
        length = most;
    }
    room = window->edit_keeps ? gui_window_run_room(windows, &window->edit_kept_run, length)
                              : gui_window_text_room(windows, window, length);
    if (room == NULL) {
        return true;
    }
    if (length != 0 && !process_copy_in(room, lpString, length)) {
        room[0] = '\0';
        return false;
    }
    room[length] = '\0';

    return true;
}

/*
 * The window is sent WM_SETTEXT with the program's own string. Windows 95's
 * DefWindowProcA answers that with 0 (Q10CHILD), so the answer here is
 * whether the window was told at all. Another thread's window is sent it as
 * SendMessageA sends, waited for (ADR-202; PROVISIONAL for another thread of
 * the caller's own process); another process's keeps the text alone, TRUE.
 */
BOOL WINAPI u32_SetWindowTextA(DWORD hWnd, const char *lpString)
{
    GuiCall call;
    BOOL told;

    gui_gateway_enter(&call, GuiOpSetWindowText);

    if (user32_text_kept_only(&call, hWnd)) {
        told = user32_keep_program_text(hWnd, lpString) ? TRUE : FALSE;
    } else {
        told = user32_send_any(&call, hWnd, WM_SETTEXT, 0, (uint32_t) (uintptr_t) lpString, NULL)
                   ? TRUE
                   : FALSE;
    }

    gui_gateway_leave(&call);

    return told;
}

/*
 * The caller's own window is sent WM_GETTEXT with the program's buffer, as
 * U03TITLE's round trip goes through its procedure; another process's title
 * is copied as it is kept, nothing sent, an edit's too (Q100DLGX); another
 * thread's of this process the same, or an edit's own text (PROVISIONAL).
 * The answer is the length copied, without the NUL.
 */
static uint32_t window_text(const GuiCall *call, uint32_t hWnd, char *lpString, LONG nMaxCount)
{
    uint32_t length = 0;
    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL && nMaxCount > 0) {
        if (window->owner_tid == call->context.tid) {
            if (!user32_send(call, hWnd, WM_GETTEXT, (uint32_t) nMaxCount,
                             (uint32_t) (uintptr_t) lpString, &length)) {
                length = 0;
            }
        } else if (window->owner_pid != call->context.pid ||
                   !user32_memo_copy_out(hWnd, lpString, (uint32_t) nMaxCount, &length)) {
            static const char end = '\0';
            const char *kept = window->owner_pid != call->context.pid ? user32_kept_text(hWnd)
                                                                      : window_text_of(window);

            length = (uint32_t) strlen(kept);
            if (length > (uint32_t) nMaxCount - 1) {
                length = (uint32_t) nMaxCount - 1;
            }
            if (!process_copy_out(lpString, kept, length) ||
                !process_copy_out(lpString + length, &end, 1)) {
                length = 0;
            }
        }
    }

    return length;
}

/*
 * The count is a word, as on Windows 95: a buffer of 70,002 bytes is 4,466
 * (Q102WTXT create_got=4465).
 */
LONG WINAPI u32_GetWindowTextA(DWORD hWnd, char *lpString, LONG nMaxCount)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpGetWindowText);

    uint32_t length = window_text(&call, hWnd, lpString, (LONG) (uint16_t) nMaxCount);

    gui_gateway_leave(&call);

    return (LONG) length;
}

/*
 * GetWindowTextA of the item. A dialog with no such item still gets an empty
 * text in the buffer (PROVISIONAL: not measured).
 */
LONG WINAPI u32_GetDlgItemTextA(DWORD hDlg, LONG nIDDlgItem, char *lpString, LONG nMaxCount)
{
    GuiCall call;
    uint32_t length = 0;
    char nothing = '\0';

    gui_gateway_enter(&call, GuiOpGetWindowText);

    uint32_t hwnd = user32_dialog_item(hDlg, (uint32_t) nIDDlgItem & 0xFFFFU);

    if (hwnd != 0) {
        length = window_text(&call, hwnd, lpString, (LONG) (uint16_t) nMaxCount);
    } else if (nMaxCount > 0) {
        process_copy_out(lpString, &nothing, 1);
    }

    gui_gateway_leave(&call);

    return (LONG) length;
}
