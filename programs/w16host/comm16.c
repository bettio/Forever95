/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * COMMDLG, the common dialogs of 16-bit programs, over our COMDLG32.DLL, which
 * is loaded when a program first asks, as VER loads VERSION.DLL (ADR-891). The
 * words of a 16-bit structure are widened into COMDLG32's; its texts and its
 * buffers are the program's own memory and are used where they lie. The boxes
 * for files are the old-style ones, with short names, handed back in capitals,
 * as Windows 95's COMMDLG does for 16-bit programs. A hook, and an owner told of a
 * box, see the program's structure wherever COMDLG32 shows its own
 * (gui.w16_cdlg).
 */

#include "w16_template.h"
#include "w16_win32.h"

#include "../comdlg32/file_title.h"
#include "dos_calls.h"

/* The errors that are told before COMDLG32 is asked. */
#define CDERR_STRUCTSIZE16 0x0001U
#define CDERR_INITIALIZATION16 0x0002U
#define CDERR_FINDRESFAILURE16 0x0006U

#define RT_DIALOG16 5U
/* The largest Win32 template made from a 16-bit one, as for a program's dialogs (dialog16.c). */
#define TEMPLATE_MAX 16384U

/* OPENFILENAME, by its fields' places. */
#define OFN16_SIZE 72U
#define OFN16_OWNER 4U
#define OFN16_INSTANCE 6U
#define OFN16_FILTER 8U
#define OFN16_CUSTOM_FILTER 12U
#define OFN16_CUSTOM_SIZE 16U
#define OFN16_FILTER_INDEX 20U
#define OFN16_FILE 24U
#define OFN16_FILE_SIZE 28U
#define OFN16_TITLE 32U
#define OFN16_TITLE_SIZE 36U
#define OFN16_FOLDER 40U
#define OFN16_CAPTION 44U
#define OFN16_FLAGS 48U
#define OFN16_NAME_AT 52U
#define OFN16_EXTENSION_AT 54U
#define OFN16_EXTENSION 56U
#define OFN16_DATA 60U
#define OFN16_HOOK 64U
#define OFN16_TEMPLATE 68U

/* CHOOSECOLOR. */
#define CC16_SIZE 32U
#define CC16_OWNER 4U
#define CC16_INSTANCE 6U
#define CC16_RESULT 8U
#define CC16_CUSTOM 12U
#define CC16_FLAGS 16U
#define CC16_DATA 20U
#define CC16_HOOK 24U
#define CC16_TEMPLATE 28U
#define CUSTOM_COLORS_BYTES 64U

/* CHOOSEFONT. */
#define CF16_SIZE 46U
#define CF16_OWNER 4U
#define CF16_DC 6U
#define CF16_FONT 8U
#define CF16_POINTS 12U
#define CF16_FLAGS 14U
#define CF16_COLOR 18U
#define CF16_DATA 22U
#define CF16_HOOK 26U
#define CF16_TEMPLATE 30U
#define CF16_INSTANCE 34U
#define CF16_STYLE 36U
#define CF16_TYPE 40U
#define CF16_LEAST 42U
#define CF16_MOST 44U

/* PRINTDLG, of which only the owner and the flags matter while there is no printer. */
#define PD16_SIZE 52U
#define PD16_OWNER 4U
#define PD16_FLAGS 12U
#define PD32_SIZE 66U
#define PD32_OWNER 4U
#define PD32_FLAGS 20U

/* FINDREPLACE. */
#define FR16_SIZE 36U
#define FR16_OWNER 4U
#define FR16_INSTANCE 6U
#define FR16_FLAGS 8U
#define FR16_FIND 12U
#define FR16_REPLACE 16U
#define FR16_FIND_SIZE 20U
#define FR16_REPLACE_SIZE 22U
#define FR16_DATA 24U
#define FR16_HOOK 28U
#define FR16_TEMPLATE 32U

#define OFN_LONGNAMES 0x00200000UL
#define OFN_NOLONGNAMES 0x00040000UL
#define OFN_EXPLORER 0x00080000UL
#define CF_USESTYLE 0x00000080UL

typedef struct
{
    DWORD lStructSize;
    HWND hwndOwner;
    HANDLE hInstance;
    const char *lpstrFilter;
    char *lpstrCustomFilter;
    DWORD nMaxCustFilter;
    DWORD nFilterIndex;
    char *lpstrFile;
    DWORD nMaxFile;
    char *lpstrFileTitle;
    DWORD nMaxFileTitle;
    const char *lpstrInitialDir;
    const char *lpstrTitle;
    DWORD Flags;
    WORD nFileOffset;
    WORD nFileExtension;
    const char *lpstrDefExt;
    LPARAM lCustData;
    void *lpfnHook;
    const char *lpTemplateName;
} OPENFILENAMEA;

typedef struct
{
    DWORD lStructSize;
    HWND hwndOwner;
    HANDLE hInstance;
    COLORREF rgbResult;
    COLORREF *lpCustColors;
    DWORD Flags;
    LPARAM lCustData;
    void *lpfnHook;
    const char *lpTemplateName;
} CHOOSECOLORA;

typedef struct
{
    DWORD lStructSize;
    HWND hwndOwner;
    HDC hDC;
    LOGFONTA *lpLogFont;
    int iPointSize;
    DWORD Flags;
    COLORREF rgbColors;
    LPARAM lCustData;
    void *lpfnHook;
    const char *lpTemplateName;
    HANDLE hInstance;
    char *lpszStyle;
    WORD nFontType;
    WORD padding;
    int nSizeMin;
    int nSizeMax;
} CHOOSEFONTA;

typedef struct
{
    DWORD lStructSize;
    HWND hwndOwner;
    HANDLE hInstance;
    DWORD Flags;
    char *lpstrFindWhat;
    char *lpstrReplaceWith;
    WORD wFindWhatLen;
    WORD wReplaceWithLen;
    LPARAM lCustData;
    void *lpfnHook;
    const char *lpTemplateName;
} FINDREPLACEA;

typedef BOOL(WINAPI *BoxProcedure)(void *structure);
typedef HWND(WINAPI *FindProcedure)(void *structure);
typedef DWORD(WINAPI *ErrorProcedure)(void);

typedef struct
{
    bool tried;
    BoxProcedure open;
    BoxProcedure save;
    BoxProcedure color;
    BoxProcedure font;
    BoxProcedure print;
    FindProcedure find;
    FindProcedure replace;
    ErrorProcedure error;
    /* The messages that show a hook COMDLG32's structure. */
    UINT file_ok;
    UINT color_ok;
} Dialogs;

/* One task a process (ADR-276), so one set of calls, loaded once. */
static Dialogs dialogs;

/* What CommDlgExtendedError answers for a call that COMDLG32 was not asked, else 0. */
static uint16_t own_error;

/* A box of the program's that is open. */
typedef struct Box Box;

struct Box
{
    Box *next;
    W16Host *host;
    /* Known from the box's first message on. */
    HWND dialog;
    /* The program's structure, and COMDLG32's. */
    uint32_t far;
    const void *flat;
    /* The program's hook as a 32-bit procedure, 0 when it has none. */
    uint32_t hook;
    /* Writes into the program's structure what COMDLG32 has in @p flat. */
    void (*tell)(const Box *box, const void *flat);
    /* The program's template as Win32's; NULL without one. */
    HANDLE made_template;
};

static Box *boxes;

/* Which of a box's flags say that the program brings a hook, a template by name, and one in memory.
 */
typedef struct
{
    DWORD hook;
    DWORD named;
    DWORD given;
} OwnFlags;

static const OwnFlags file_flags = {0x20UL, 0x40UL, 0x80UL};
static const OwnFlags color_flags = {0x10UL, 0x20UL, 0x40UL};
static const OwnFlags font_flags = {0x08UL, 0x10UL, 0x20UL};
static const OwnFlags find_flags = {0x100UL, 0x200UL, 0x2000UL};

static uint32_t get16(const uint8_t *at)
{
    return at[0] | (uint32_t) at[1] << 8;
}

static uint32_t get32(const uint8_t *at)
{
    return get16(at) | get16(at + 2) << 16;
}

static void put16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static void put32(uint8_t *at, uint32_t value)
{
    put16(at, value);
    put16(at + 2, value >> 16);
}

static const Dialogs *box_calls(void)
{
    if (!dialogs.tried) {
        HINSTANCE module = LoadLibraryExA("COMDLG32.DLL", 0, 0);

        dialogs.tried = true;
        if (module != 0) {
            dialogs.open = (BoxProcedure) GetProcAddress(module, "GetOpenFileNameA");
            dialogs.save = (BoxProcedure) GetProcAddress(module, "GetSaveFileNameA");
            dialogs.color = (BoxProcedure) GetProcAddress(module, "ChooseColorA");
            dialogs.font = (BoxProcedure) GetProcAddress(module, "ChooseFontA");
            dialogs.print = (BoxProcedure) GetProcAddress(module, "PrintDlgA");
            dialogs.find = (FindProcedure) GetProcAddress(module, "FindTextA");
            dialogs.replace = (FindProcedure) GetProcAddress(module, "ReplaceTextA");
            dialogs.error = (ErrorProcedure) GetProcAddress(module, "CommDlgExtendedError");
        }
        dialogs.file_ok = RegisterWindowMessageA("commdlg_FileNameOK");
        dialogs.color_ok = RegisterWindowMessageA("commdlg_ColorOK");
    }

    return &dialogs;
}

/* A buffer of the program's; NULL for none, or one its segment does not hold. */
static void *buffer_at(W16Host *host, uint32_t far, uint32_t size)
{
    return far != 0 && size != 0
               ? cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, size, true)
               : NULL;
}

static const char *text_at(W16Host *host, uint32_t far)
{
    uint32_t length = 0;

    return far != 0
               ? cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length)
               : NULL;
}

/* A list of texts with an empty one last; NULL for none, or one its segment ends in. */
static const char *list_at(W16Host *host, uint32_t far)
{
    uint16_t selector = (uint16_t) (far >> 16);
    uint32_t offset = far & DOS_OFFSET_MASK;
    uint32_t length = 0;
    const char *first = far != 0 ? cpu_string_at(host->vm, selector, offset, &length) : NULL;
    const char *at = first;

    while (at != NULL && length != 0) {
        offset += length + 1U;
        at = offset <= DOS_OFFSET_MASK ? cpu_string_at(host->vm, selector, offset, &length) : NULL;
    }

    return at != NULL ? first : NULL;
}

/* The program's structure, in place, when it is as large as it says and COMDLG32 has the call. */
static uint8_t *structure_at(W16Host *host, uint32_t far, uint32_t size, bool has_call)
{
    uint8_t *in = buffer_at(host, far, size);

    own_error = 0;
    if (in == NULL || get32(in) != size) {
        own_error = CDERR_STRUCTSIZE16;
        return NULL;
    }
    if (!has_call) {
        own_error = CDERR_INITIALIZATION16;
        return NULL;
    }

    return in;
}

/* The box a message is for: the one that has the window, or the newest while it has none yet. */
static Box *box_of(HWND dialog)
{
    for (Box *box = boxes; box != NULL; box = box->next) {
        if (box->dialog == dialog) {
            return box;
        }
    }
    if (boxes != NULL && boxes->dialog == NULL) {
        boxes->dialog = dialog;
        return boxes;
    }

    return NULL;
}

/* Every box's hook. */
static UINT WINAPI box_hook(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    const Box *box = box_of(dialog);

    if (box == NULL || box->hook == 0) {
        return 0;
    }
    if (message == WM_INITDIALOG || message == dialogs.file_ok || message == dialogs.color_ok) {
        box->tell(box, message == WM_INITDIALOG ? box->flat : (const void *) lparam);
        lparam = (LPARAM) box->far;
    }

    return ((UINT(WINAPI *)(HWND, UINT, WPARAM, LPARAM))(uintptr_t) box->hook)(dialog, message,
                                                                               wparam, lparam);
}

/*
 * What COMDLG32 shows an owner in a registered message: the program's
 * structure for one of these boxes', brought up to date, anything else as it is.
 */
static uint32_t shown_structure(W16Host *host, uint32_t flat)
{
    (void) host;
    for (const Box *box = boxes; box != NULL; box = box->next) {
        if ((uint32_t) (uintptr_t) box->flat == flat) {
            box->tell(box, box->flat);
            return box->far;
        }
    }

    return flat;
}

static void box_opens(Box *box)
{
    box->next = boxes;
    boxes = box;
    box->host->shown_structure = shown_structure;
}

static void box_closed(const Box *box)
{
    Box **link = &boxes;

    while (*link != NULL && *link != box) {
        link = &(*link)->next;
    }
    if (*link != NULL) {
        *link = box->next;
    }
    if (box->made_template != NULL) {
        (void) GlobalFree(box->made_template);
    }
}

/* The program's own dialog template, by its name or in memory, as Win32's; NULL for a bad one. */
static HANDLE own_template(W16Host *host, uint16_t instance, uint32_t name, bool given)
{
    uint32_t length = given ? w16_global_size(host->global, instance) : 0U;
    const uint8_t *in = given
                            ? cpu_host_at(host->vm, w16_global_selector(instance), 0, length, false)
                            : w16_resource_bytes(host, instance, RT_DIALOG16, name, &length, NULL);
    HANDLE made = in != NULL ? GlobalAlloc(GMEM_MOVEABLE, TEMPLATE_MAX) : NULL;
    void *out = made != NULL ? GlobalLock(made) : NULL;
    W16DialogFound found;
    bool written = out != NULL && w16_dialog_template(in, length, out, TEMPLATE_MAX, &found) != 0;

    if (out != NULL) {
        (void) GlobalUnlock(made);
    }
    if (made != NULL && !written) {
        (void) GlobalFree(made);
        made = NULL;
    }

    return made;
}

/*
 * The hook and the template a program brings, by its @p flags: COMDLG32's
 * flags for them, a template always one in memory; false when the program's
 * template is none.
 */
static bool own_parts(Box *box, DWORD *flags, const OwnFlags *bits, uint16_t instance,
                      uint32_t name, uint32_t hook)
{
    bool given = (*flags & bits->given) != 0;

    if ((*flags & bits->hook) != 0 && hook != 0) {
        box->hook = w16_proc32(box->host, hook, W16ProcDialog);
    }
    if (given || (*flags & bits->named) != 0) {
        box->made_template = own_template(box->host, instance, name, given);
        if (box->made_template == NULL) {
            own_error = CDERR_FINDRESFAILURE16;
            return false;
        }
        *flags = (*flags & ~bits->named) | bits->given;
    }
    *flags |= bits->hook;

    return true;
}

/* A box's flags for the program: COMDLG32's, but its own three as it gave them. */
static void put_flags(uint8_t *at, DWORD flags, const OwnFlags *bits)
{
    DWORD own = bits->hook | bits->named | bits->given;

    put32(at, (flags & ~own) | (get32(at) & own));
}

static void tell_file(const Box *box, const void *flat)
{
    const OPENFILENAMEA *ofn = flat;
    uint8_t *in = buffer_at(box->host, box->far, OFN16_SIZE);

    if (in == NULL) {
        return;
    }
    if (ofn->lpstrFile != NULL) {
        DWORD length = 0;

        while (length < ofn->nMaxFile && ofn->lpstrFile[length] != '\0') {
            length++;
        }
        (void) CharUpperBuffA(ofn->lpstrFile, length);
    }
    put32(in + OFN16_FILTER_INDEX, ofn->nFilterIndex);
    put_flags(in + OFN16_FLAGS,
              (ofn->Flags & ~OFN_LONGNAMES) | (get32(in + OFN16_FLAGS) & OFN_LONGNAMES),
              &file_flags);
    put16(in + OFN16_NAME_AT, ofn->nFileOffset);
    put16(in + OFN16_EXTENSION_AT, ofn->nFileExtension);
}

/* GetOpenFileName(lpofn) and GetSaveFileName(lpofn). */
static cpu_next_t file_box(W16Host *host, GuestRegs *regs, BoxProcedure call)
{
    uint32_t far = w16_arg32(host, regs, 0);
    const uint8_t *in = structure_at(host, far, OFN16_SIZE, call != NULL);
    OPENFILENAMEA ofn = {sizeof(ofn)};
    Box box = {NULL, host, NULL, far, &ofn, 0, tell_file, NULL};
    BOOL answer = FALSE;

    if (in != NULL) {
        ofn.hwndOwner = (HWND) (uintptr_t) w16_window32(host, (uint16_t) get16(in + OFN16_OWNER));
        ofn.lpstrFilter = list_at(host, get32(in + OFN16_FILTER));
        ofn.nMaxCustFilter = get32(in + OFN16_CUSTOM_SIZE);
        ofn.lpstrCustomFilter =
            buffer_at(host, get32(in + OFN16_CUSTOM_FILTER), ofn.nMaxCustFilter);
        ofn.nFilterIndex = get32(in + OFN16_FILTER_INDEX);
        ofn.nMaxFile = get32(in + OFN16_FILE_SIZE);
        ofn.lpstrFile = buffer_at(host, get32(in + OFN16_FILE), ofn.nMaxFile);
        ofn.nMaxFileTitle = get32(in + OFN16_TITLE_SIZE);
        ofn.lpstrFileTitle = buffer_at(host, get32(in + OFN16_TITLE), ofn.nMaxFileTitle);
        ofn.lpstrInitialDir = text_at(host, get32(in + OFN16_FOLDER));
        ofn.lpstrTitle = text_at(host, get32(in + OFN16_CAPTION));
        ofn.lpstrDefExt = text_at(host, get32(in + OFN16_EXTENSION));
        ofn.lCustData = (LPARAM) get32(in + OFN16_DATA);
        ofn.Flags = get32(in + OFN16_FLAGS) & ~OFN_EXPLORER;
        if ((ofn.Flags & OFN_LONGNAMES) == 0) {
            ofn.Flags |= OFN_NOLONGNAMES;
        }
        ofn.lpfnHook = box_hook;
        if (own_parts(&box, &ofn.Flags, &file_flags, (uint16_t) get16(in + OFN16_INSTANCE),
                      get32(in + OFN16_TEMPLATE), get32(in + OFN16_HOOK))) {
            ofn.hInstance = box.made_template;
            if (ofn.lpstrFile != NULL) {
                (void) CharUpperA(ofn.lpstrFile);
            }
            box_opens(&box);
            answer = call(&ofn);
            if (answer && ofn.lpstrFileTitle != NULL) {
                (void) CharUpperA(ofn.lpstrFileTitle);
            }
            tell_file(&box, &ofn);
        }
        box_closed(&box);
    }
    w16_set_ax(regs, answer ? 1U : 0U);

    return CpuGoOn;
}

cpu_next_t cd16_GetOpenFileName(W16Host *host, GuestRegs *regs)
{
    return file_box(host, regs, box_calls()->open);
}

cpu_next_t cd16_GetSaveFileName(W16Host *host, GuestRegs *regs)
{
    return file_box(host, regs, box_calls()->save);
}

static void tell_color(const Box *box, const void *flat)
{
    const CHOOSECOLORA *cc = flat;
    uint8_t *in = buffer_at(box->host, box->far, CC16_SIZE);

    if (in != NULL) {
        put32(in + CC16_RESULT, cc->rgbResult);
        put_flags(in + CC16_FLAGS, cc->Flags, &color_flags);
    }
}

/* ChooseColor(lpcc). */
cpu_next_t cd16_ChooseColor(W16Host *host, GuestRegs *regs)
{
    BoxProcedure call = box_calls()->color;
    uint32_t far = w16_arg32(host, regs, 0);
    const uint8_t *in = structure_at(host, far, CC16_SIZE, call != NULL);
    CHOOSECOLORA cc = {sizeof(cc)};
    Box box = {NULL, host, NULL, far, &cc, 0, tell_color, NULL};
    BOOL answer = FALSE;

    if (in != NULL) {
        cc.hwndOwner = (HWND) (uintptr_t) w16_window32(host, (uint16_t) get16(in + CC16_OWNER));
        cc.rgbResult = get32(in + CC16_RESULT);
        cc.lpCustColors = buffer_at(host, get32(in + CC16_CUSTOM), CUSTOM_COLORS_BYTES);
        cc.Flags = get32(in + CC16_FLAGS);
        cc.lCustData = (LPARAM) get32(in + CC16_DATA);
        cc.lpfnHook = box_hook;
        if (own_parts(&box, &cc.Flags, &color_flags, (uint16_t) get16(in + CC16_INSTANCE),
                      get32(in + CC16_TEMPLATE), get32(in + CC16_HOOK))) {
            cc.hInstance = box.made_template;
            box_opens(&box);
            answer = call(&cc);
            tell_color(&box, &cc);
        }
        box_closed(&box);
    }
    w16_set_ax(regs, answer ? 1U : 0U);

    return CpuGoOn;
}

static void tell_font(const Box *box, const void *flat)
{
    const CHOOSEFONTA *cf = flat;
    uint8_t *in = buffer_at(box->host, box->far, CF16_SIZE);
    uint8_t *font =
        in != NULL ? buffer_at(box->host, get32(in + CF16_FONT), W16_LOGFONT_BYTES) : NULL;

    if (in != NULL) {
        put16(in + CF16_POINTS, (uint32_t) cf->iPointSize);
        put32(in + CF16_COLOR, cf->rgbColors);
        put16(in + CF16_TYPE, cf->nFontType);
        put_flags(in + CF16_FLAGS, cf->Flags, &font_flags);
    }
    if (font != NULL) {
        w16_logfont_to16(cf->lpLogFont, font);
    }
}

/* ChooseFont(lpcf). */
cpu_next_t cd16_ChooseFont(W16Host *host, GuestRegs *regs)
{
    BoxProcedure call = box_calls()->font;
    uint32_t far = w16_arg32(host, regs, 0);
    const uint8_t *in = structure_at(host, far, CF16_SIZE, call != NULL);
    const uint8_t *font16 =
        in != NULL ? buffer_at(host, get32(in + CF16_FONT), W16_LOGFONT_BYTES) : NULL;
    LOGFONTA font = {0};
    CHOOSEFONTA cf = {sizeof(cf)};
    Box box = {NULL, host, NULL, far, &cf, 0, tell_font, NULL};
    BOOL answer = FALSE;

    if (in != NULL) {
        if (font16 != NULL) {
            w16_logfont_to32(font16, &font);
        }
        cf.hwndOwner = (HWND) (uintptr_t) w16_window32(host, (uint16_t) get16(in + CF16_OWNER));
        cf.hDC = (HDC) (uintptr_t) w16_object32(host, W16HandleDc, (uint16_t) get16(in + CF16_DC));
        cf.lpLogFont = &font;
        cf.iPointSize = (int16_t) get16(in + CF16_POINTS);
        cf.Flags = get32(in + CF16_FLAGS);
        cf.rgbColors = get32(in + CF16_COLOR);
        cf.lCustData = (LPARAM) get32(in + CF16_DATA);
        cf.lpszStyle = (cf.Flags & CF_USESTYLE) != 0
                           ? buffer_at(host, get32(in + CF16_STYLE), LF_FACESIZE)
                           : NULL;
        cf.nFontType = (WORD) get16(in + CF16_TYPE);
        cf.nSizeMin = (int16_t) get16(in + CF16_LEAST);
        cf.nSizeMax = (int16_t) get16(in + CF16_MOST);
        cf.lpfnHook = box_hook;
        if (own_parts(&box, &cf.Flags, &font_flags, (uint16_t) get16(in + CF16_INSTANCE),
                      get32(in + CF16_TEMPLATE), get32(in + CF16_HOOK))) {
            cf.hInstance = box.made_template;
            box_opens(&box);
            answer = call(&cf);
            tell_font(&box, &cf);
        }
        box_closed(&box);
    }
    w16_set_ax(regs, answer ? 1U : 0U);

    return CpuGoOn;
}

/* PrintDlg(lppd). STAND-IN: with no printer nothing comes back but the error. */
cpu_next_t cd16_PrintDlg(W16Host *host, GuestRegs *regs)
{
    BoxProcedure call = box_calls()->print;
    const uint8_t *in = structure_at(host, w16_arg32(host, regs, 0), PD16_SIZE, call != NULL);
    uint8_t printer[PD32_SIZE] = {PD32_SIZE};
    BOOL answer = FALSE;

    if (in != NULL) {
        put32(printer + PD32_OWNER, w16_window32(host, (uint16_t) get16(in + PD16_OWNER)));
        put32(printer + PD32_FLAGS, get32(in + PD16_FLAGS));
        answer = call(printer);
    }
    w16_set_ax(regs, answer ? 1U : 0U);

    return CpuGoOn;
}

/* A Find or Replace box, which stays open after the call, with the structure COMDLG32 reads. */
typedef struct FindBox FindBox;

struct FindBox
{
    FindBox *next;
    Box box;
    HWND window;
    FINDREPLACEA fr;
};

static FindBox *find_boxes;

/* The memory of the boxes that were closed since the last call. */
static void forget_closed(void)
{
    FindBox **link = &find_boxes;

    while (*link != NULL) {
        FindBox *found = *link;

        if (IsWindow(found->window)) {
            link = &found->next;
            continue;
        }
        *link = found->next;
        box_closed(&found->box);
        (void) HeapFree(GetProcessHeap(), 0, found);
    }
}

static void tell_find(const Box *box, const void *flat)
{
    const FINDREPLACEA *fr = flat;
    uint8_t *in = buffer_at(box->host, box->far, FR16_SIZE);

    if (in != NULL) {
        put_flags(in + FR16_FLAGS, fr->Flags, &find_flags);
    }
}

/* FindText(lpfr) and ReplaceText(lpfr): the box's window. */
static cpu_next_t find_box(W16Host *host, GuestRegs *regs, FindProcedure call)
{
    uint32_t far = w16_arg32(host, regs, 0);
    const uint8_t *in = structure_at(host, far, FR16_SIZE, call != NULL);
    FindBox *made;

    w16_set_ax(regs, 0);
    forget_closed();
    made = in != NULL ? HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*made)) : NULL;
    if (made == NULL) {
        return CpuGoOn;
    }
    made->fr.lStructSize = sizeof(made->fr);
    made->fr.hwndOwner = (HWND) (uintptr_t) w16_window32(host, (uint16_t) get16(in + FR16_OWNER));
    made->fr.Flags = get32(in + FR16_FLAGS);
    made->fr.wFindWhatLen = (WORD) get16(in + FR16_FIND_SIZE);
    made->fr.lpstrFindWhat = buffer_at(host, get32(in + FR16_FIND), made->fr.wFindWhatLen);
    made->fr.wReplaceWithLen = (WORD) get16(in + FR16_REPLACE_SIZE);
    made->fr.lpstrReplaceWith = buffer_at(host, get32(in + FR16_REPLACE), made->fr.wReplaceWithLen);
    made->fr.lCustData = (LPARAM) get32(in + FR16_DATA);
    made->fr.lpfnHook = box_hook;
    made->box = (Box) {NULL, host, NULL, far, &made->fr, 0, tell_find, NULL};
    if (own_parts(&made->box, &made->fr.Flags, &find_flags, (uint16_t) get16(in + FR16_INSTANCE),
                  get32(in + FR16_TEMPLATE), get32(in + FR16_HOOK))) {
        made->fr.hInstance = made->box.made_template;
        box_opens(&made->box);
        made->window = call(&made->fr);
    }
    /* One that was not made goes with the closed ones. */
    made->next = find_boxes;
    find_boxes = made;
    w16_set_ax(regs, w16_window16(host, (uint32_t) (uintptr_t) made->window));

    return CpuGoOn;
}

cpu_next_t cd16_FindText(W16Host *host, GuestRegs *regs)
{
    return find_box(host, regs, box_calls()->find);
}

cpu_next_t cd16_ReplaceText(W16Host *host, GuestRegs *regs)
{
    return find_box(host, regs, box_calls()->replace);
}

cpu_next_t cd16_CommDlgExtendedError(W16Host *host, GuestRegs *regs)
{
    ErrorProcedure call = box_calls()->error;

    (void) host;
    w16_set_dx_ax(regs, own_error != 0 || call == NULL ? own_error : call());

    return CpuGoOn;
}

/*
 * GetFileTitle(lpszFile, lpszTitle, cbBuf): the name after a path's folders,
 * 0 when it fits, else the size it needs; a negative number for what is no
 * file's path. COMDLG32's asks the shell how a 4.0 program is to show the
 * name, which 16-bit programs are not asked about.
 */
cpu_next_t cd16_GetFileTitle(W16Host *host, GuestRegs *regs)
{
    uint32_t size = w16_arg16(host, regs, 0);
    char *title = buffer_at(host, w16_arg32(host, regs, 2), size);
    const char *path = text_at(host, w16_arg32(host, regs, 6));
    int32_t answer = path != NULL ? file_title_start(path, (uint32_t) lstrlenA(path))
                                  : FILE_TITLE_INVALID_CHARACTER;

    if (answer >= 0) {
        const char *name = path + answer;

        answer = lstrlenA(name) + 1;
        if (title != NULL && (uint32_t) answer <= size) {
            (void) lstrcpyA(title, name);
            answer = 0;
        }
    }
    w16_set_ax(regs, (uint16_t) answer);

    return CpuGoOn;
}
