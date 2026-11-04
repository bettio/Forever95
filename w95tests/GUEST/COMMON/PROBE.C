/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime, so it formats numbers itself.
 */

#include "PROBE.H"

#define PROBE_LINE_CAP 120
#define PROBE_WINDOWS 8
#define PROBE_ORDER_CAP 256
#define PROBE_ORDER_PER_LINE 16
/*
 * An entry is a comma, a kind and four hex digits. A long phase name leaves
 * room for fewer than sixteen, and the line wraps early rather than being cut.
 */
#define PROBE_ORDER_ENTRY 6
#define PROBE_TEXT_CAP 24

typedef struct ProbeName
{
    HWND window;
    const char *name;
} ProbeName;

typedef struct ProbeOrder
{
    char kind;
    UINT message;
} ProbeOrder;

static const char *probe_id;
static char probe_line[PROBE_LINE_CAP + 2];
static DWORD probe_len;
static int probe_overflow;
static int probe_failed;
static DWORD probe_checks;
static const char *probe_reason;
static ProbeName probe_names[PROBE_WINDOWS];
static DWORD probe_name_count;
static const char *probe_phase_name;
static DWORD probe_index;
static ProbeOrder probe_order[PROBE_ORDER_CAP];
static DWORD probe_order_len;
static int probe_order_overflow;
static DWORD probe_mouse;
static int probe_mouse_traced;
static const void *probe_last_create;

static void probe_putc(char value)
{
    if (probe_len >= PROBE_LINE_CAP) {
        probe_overflow = 1;
        return;
    }
    probe_line[probe_len] = value;
    probe_len++;
}

static void probe_puts(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        probe_putc(text[index]);
    }
}

static void probe_put_u32(DWORD value)
{
    char digits[10];
    int count = 0;

    if (value == 0) {
        probe_putc('0');
        return;
    }
    while (value != 0) {
        digits[count] = (char) ('0' + (value % 10));
        value /= 10;
        count++;
    }
    while (count > 0) {
        count--;
        probe_putc(digits[count]);
    }
}

static void probe_put_s32(long value)
{
    if (value < 0) {
        probe_putc('-');
        probe_put_u32((DWORD) 0 - (DWORD) value);
        return;
    }
    probe_put_u32((DWORD) value);
}

static void probe_put_hex_digits(DWORD value, int digits)
{
    static const char table[] = "0123456789ABCDEF";
    int shift;

    for (shift = (digits - 1) * 4; shift >= 0; shift -= 4) {
        probe_putc(table[(value >> shift) & 0xF]);
    }
}

static void probe_put_hex(DWORD value)
{
    probe_puts("0x");
    probe_put_hex_digits(value, 8);
}

/* Window text is quoted by length, not escaped: a probe only prints names it
 * chose itself, and a '|' or ';' in one would be the probe's own mistake. */
static void probe_put_text(const char *text)
{
    DWORD index;

    for (index = 0; index < PROBE_TEXT_CAP && text[index] != '\0'; index++) {
        char value = text[index];

        if (value == '|' || value == ';' || value < ' ') {
            value = '?';
        }
        probe_putc(value);
    }
}

static void probe_write(void)
{
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD written;

    probe_line[probe_len] = '\r';
    probe_line[probe_len + 1] = '\n';
    WriteFile(out, probe_line, probe_len + 2, &written, NULL);
    probe_len = 0;
}

static void probe_key(const char *key)
{
    probe_putc('|');
    probe_puts(key);
    probe_putc('=');
}

static const char *probe_window_name(HWND window)
{
    DWORD index;

    if (window == NULL) {
        return "null";
    }
    for (index = 0; index < probe_name_count; index++) {
        if (probe_names[index].window == window) {
            return probe_names[index].name;
        }
    }
    return "other";
}

/* A message argument that happens to be one of the probe's windows is named,
 * so that a trace never depends on the value an HWND was given. */
static void probe_put_value(DWORD value)
{
    DWORD index;

    for (index = 0; index < probe_name_count; index++) {
        if ((DWORD) probe_names[index].window == value) {
            probe_puts(probe_names[index].name);
            return;
        }
    }
    probe_put_hex(value);
}

void probe_begin(const char *id)
{
    probe_id = id;
    probe_len = 0;
    probe_phase_name = "start";
}

void probe_start(const char *tag)
{
    probe_len = 0;
    probe_puts(probe_id);
    probe_putc('|');
    probe_puts(tag);
}

void probe_str(const char *key, const char *value)
{
    probe_key(key);
    probe_put_text(value);
}

void probe_u32(const char *key, DWORD value)
{
    probe_key(key);
    probe_put_u32(value);
}

void probe_s32(const char *key, long value)
{
    probe_key(key);
    probe_put_s32(value);
}

void probe_hex(const char *key, DWORD value)
{
    probe_key(key);
    probe_put_hex(value);
}

void probe_rect(const char *key, const RECT *rect)
{
    probe_key(key);
    probe_put_s32(rect->left);
    probe_putc(',');
    probe_put_s32(rect->top);
    probe_putc(',');
    probe_put_s32(rect->right);
    probe_putc(',');
    probe_put_s32(rect->bottom);
}

void probe_point(const char *key, long x, long y)
{
    probe_key(key);
    probe_put_s32(x);
    probe_putc(',');
    probe_put_s32(y);
}

void probe_window(const char *key, HWND window)
{
    probe_key(key);
    probe_puts(probe_window_name(window));
}

void probe_set(const char *key, const void *pointer)
{
    probe_key(key);
    probe_puts(pointer != NULL ? "set" : "null");
}

void probe_end(void)
{
    probe_write();
}

void probe_name_window(HWND window, const char *name)
{
    DWORD index;

    for (index = 0; index < probe_name_count; index++) {
        if (probe_names[index].window == window) {
            probe_names[index].name = name;
            return;
        }
    }
    if (probe_name_count < PROBE_WINDOWS) {
        probe_names[probe_name_count].window = window;
        probe_names[probe_name_count].name = name;
        probe_name_count++;
    }
}

typedef UINT(WINAPI *ProbeSetErrorMode)(UINT mode);

void probe_no_fault_box(void)
{
    ProbeSetErrorMode set_error_mode =
        (ProbeSetErrorMode) GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "SetErrorMode");

    if (set_error_mode != NULL) {
        set_error_mode(SEM_NOGPFAULTERRORBOX);
    }
}

void probe_forget_windows(DWORD keep)
{
    if (keep < probe_name_count) {
        probe_name_count = keep;
    }
}

static void probe_write_order(void)
{
    DWORD index = 0;
    DWORD chunk = 0;

    while (index < probe_order_len) {
        DWORD count = 0;

        probe_start("order");
        probe_putc('|');
        probe_puts(probe_phase_name);
        probe_putc('|');
        probe_put_u32(chunk);
        probe_putc('|');
        while (index < probe_order_len && count < PROBE_ORDER_PER_LINE &&
               probe_len + PROBE_ORDER_ENTRY <= PROBE_LINE_CAP) {
            if (count != 0) {
                probe_putc(',');
            }
            probe_putc(probe_order[index].kind);
            probe_put_hex_digits(probe_order[index].message, 4);
            index++;
            count++;
        }
        probe_write();
        chunk++;
    }
    if (probe_order_overflow) {
        probe_start("order");
        probe_putc('|');
        probe_puts(probe_phase_name);
        probe_puts("|overflow");
        probe_write();
    }
}

void probe_phase(const char *name)
{
    probe_write_order();
    probe_phase_name = name;
    probe_index = 0;
    probe_order_len = 0;
    probe_order_overflow = 0;
}

void probe_trace_mouse(int enabled)
{
    probe_mouse_traced = enabled;
}

static int probe_is_mouse(UINT message)
{
    if (message == WM_SETCURSOR || message == WM_MOUSEACTIVATE || message == WM_NCHITTEST) {
        return 1;
    }
    if (message >= WM_NCMOUSEMOVE && message <= 0x00A9) {
        return 1;
    }
    return message >= WM_MOUSEFIRST && message <= WM_MOUSELAST;
}

static void probe_trace_head(char kind)
{
    probe_start(probe_phase_name);
    probe_putc('|');
    if (probe_index < 10) {
        probe_putc('0');
    }
    probe_put_u32(probe_index);
    probe_putc('|');
    probe_putc(kind);
    probe_putc('|');
    probe_index++;
}

static void probe_put_message(UINT message)
{
    const char *name = probe_message_name(message);

    if (name != NULL) {
        probe_puts(name);
    } else if (message >= WM_USER && message < WM_USER + 0x1000) {
        probe_puts("USER+");
        probe_put_hex_digits(message - WM_USER, 3);
    } else {
        probe_put_hex_digits(message, 4);
    }
}

static int probe_is_ctlcolor(UINT message)
{
    return message >= 0x0132 && message <= 0x0138;
}

static void probe_lparam_point(LPARAM lparam)
{
    probe_point("pt", (long) (short) LOWORD(lparam), (long) (short) HIWORD(lparam));
}

static int probe_is_key(UINT message)
{
    return message >= WM_KEYFIRST && message <= 0x0107;
}

/* A key message's lParam packs six fields; split, a trace reads without a
 * table and a changed bit names itself. */
static void probe_key_message(WPARAM wparam, LPARAM lparam)
{
    DWORD bits = (DWORD) lparam;

    probe_key("w");
    probe_put_hex_digits((DWORD) wparam, 4);
    probe_u32("rep", bits & 0xFFFF);
    probe_key("scan");
    probe_put_hex_digits((bits >> 16) & 0xFF, 2);
    probe_u32("ext", (bits >> 24) & 1);
    probe_u32("ctx", (bits >> 29) & 1);
    probe_u32("prev", (bits >> 30) & 1);
    probe_u32("up", (bits >> 31) & 1);
    if (((bits >> 25) & 0xF) != 0) {
        probe_key("rsv");
        probe_put_hex_digits((bits >> 25) & 0xF, 1);
    }
}

static void probe_generic(WPARAM wparam, LPARAM lparam)
{
    probe_key("w");
    probe_put_value((DWORD) wparam);
    probe_key("l");
    probe_put_value((DWORD) lparam);
}

/* The structure does not fit on the trace line, so its strings and pointers
 * follow on a line of their own that carries no index. */
static void probe_create_struct(const CREATESTRUCTA *create)
{
    probe_point("pos", create->x, create->y);
    probe_point("size", create->cx, create->cy);
    probe_hex("style", (DWORD) create->style);
    probe_hex("ex", create->dwExStyle);
    probe_write();
    probe_start("cs");
    if (create->lpszName != NULL) {
        probe_str("name", create->lpszName);
    } else {
        probe_str("name", "null");
    }
    if (HIWORD((DWORD) create->lpszClass) != 0) {
        probe_str("class", create->lpszClass);
    } else {
        probe_hex("class", (DWORD) create->lpszClass);
    }
    probe_set("params", create->lpCreateParams);
    probe_window("parent", create->hwndParent);
    probe_str("cs", probe_last_create == (const void *) create ? "same" : "new");
    probe_last_create = create;
}

void probe_trace(char kind, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!probe_mouse_traced && probe_is_mouse(message)) {
        probe_mouse++;
        return;
    }
    if (probe_order_len < PROBE_ORDER_CAP) {
        probe_order[probe_order_len].kind = kind;
        probe_order[probe_order_len].message = message;
        probe_order_len++;
    } else {
        probe_order_overflow = 1;
    }
    probe_trace_head(kind);
    probe_put_message(message);
    probe_putc('|');
    probe_puts(probe_window_name(window));
    switch (message) {
        case WM_NCCREATE:
        case WM_CREATE:
            if (lparam != 0) {
                probe_create_struct((const CREATESTRUCTA *) lparam);
            } else {
                probe_str("cs", "null");
            }
            break;

        case WM_WINDOWPOSCHANGING:
        case WM_WINDOWPOSCHANGED:
            if (lparam != 0) {
                const WINDOWPOS *pos = (const WINDOWPOS *) lparam;

                probe_window("after", pos->hwndInsertAfter);
                probe_point("pos", pos->x, pos->y);
                probe_point("size", pos->cx, pos->cy);
                probe_hex("flags", pos->flags);
            }
            break;

        case WM_NCCALCSIZE:
            probe_u32("w", (DWORD) wparam);
            if (lparam != 0) {
                probe_rect("rc", (const RECT *) lparam);
            }
            break;

        case WM_GETMINMAXINFO:
            probe_set("l", (const void *) lparam);
            break;

        case WM_SIZE:
            probe_u32("w", (DWORD) wparam);
            probe_point("size", (long) LOWORD(lparam), (long) HIWORD(lparam));
            break;

        case WM_MOVE:
            probe_point("pos", (long) (short) LOWORD(lparam), (long) (short) HIWORD(lparam));
            break;

        case WM_ACTIVATE:
            probe_hex("w", (DWORD) wparam);
            probe_window("l", (HWND) lparam);
            break;

        case WM_ACTIVATEAPP:
            probe_u32("w", (DWORD) wparam);
            probe_str("l", lparam != 0 ? "tid" : "0");
            break;

        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            probe_window("w", (HWND) wparam);
            break;

        case WM_ERASEBKGND:
            probe_set("dc", (const void *) wparam);
            break;

        case WM_NCPAINT:
            if (wparam == 1) {
                probe_str("w", "1");
            } else {
                probe_set("rgn", (const void *) wparam);
            }
            break;

        case WM_TIMER:
            probe_u32("id", (DWORD) wparam);
            probe_set("proc", (const void *) lparam);
            break;

        case WM_SETTEXT:
            if (lparam != 0) {
                probe_str("text", (const char *) lparam);
            }
            break;

        case WM_GETTEXT:
            probe_u32("w", (DWORD) wparam);
            break;

        case WM_NCHITTEST:
            probe_lparam_point(lparam);
            break;

        case WM_SETCURSOR:
        case WM_MOUSEACTIVATE:
            probe_window("w", (HWND) wparam);
            probe_s32("hit", (long) (short) LOWORD(lparam));
            probe_key("msg");
            probe_put_message(HIWORD(lparam));
            break;

        case WM_PARENTNOTIFY:
            probe_key("event");
            probe_put_message(LOWORD(wparam));
            probe_u32("id", (DWORD) HIWORD(wparam));
            if (LOWORD(wparam) == WM_CREATE || LOWORD(wparam) == WM_DESTROY) {
                probe_window("l", (HWND) lparam);
            } else {
                probe_lparam_point(lparam);
            }
            break;

        case WM_COMMAND:
            probe_u32("id", (DWORD) LOWORD(wparam));
            probe_u32("code", (DWORD) HIWORD(wparam));
            probe_window("l", (HWND) lparam);
            break;

        case WM_HSCROLL:
        case WM_VSCROLL:
            probe_u32("code", (DWORD) LOWORD(wparam));
            probe_u32("pos", (DWORD) HIWORD(wparam));
            probe_window("l", (HWND) lparam);
            break;

        case 0x0215: /* WM_CAPTURECHANGED, newer than these headers */
            probe_window("l", (HWND) lparam);
            break;

        case 0x0214: /* WM_SIZING */
        case 0x0216: /* WM_MOVING */
            probe_u32("w", (DWORD) wparam);
            if (lparam != 0) {
                probe_rect("rc", (const RECT *) lparam);
            }
            break;

        default:
            if (probe_is_ctlcolor(message)) {
                probe_set("dc", (const void *) wparam);
                probe_window("l", (HWND) lparam);
            } else if (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) {
                probe_u32("keys", (DWORD) wparam);
                probe_lparam_point(lparam);
            } else if (message >= WM_NCMOUSEMOVE && message <= 0x00A9) {
                probe_s32("hit", (long) (short) LOWORD(wparam));
                probe_lparam_point(lparam);
            } else if (probe_is_key(message)) {
                probe_key_message(wparam, lparam);
            } else {
                probe_generic(wparam, lparam);
            }
            break;
    }
    probe_write();
}

void probe_result(UINT message, LRESULT result)
{
    if (!probe_mouse_traced && probe_is_mouse(message)) {
        return;
    }
    probe_trace_head('R');
    probe_put_message(message);
    /* A control's colour answer is a brush, whose value is the system's. */
    if (probe_is_ctlcolor(message)) {
        probe_set("r", (const void *) result);
    } else {
        probe_hex("r", (DWORD) result);
    }
    probe_write();
}

typedef struct ProbeMessageName
{
    UINT message;
    const char *name;
} ProbeMessageName;

static const ProbeMessageName probe_message_names[] = {
    {0x0001, "CREATE"},
    {0x0002, "DESTROY"},
    {0x0003, "MOVE"},
    {0x0005, "SIZE"},
    {0x0006, "ACTIVATE"},
    {0x0007, "SETFOCUS"},
    {0x0008, "KILLFOCUS"},
    {0x000A, "ENABLE"},
    {0x000B, "SETREDRAW"},
    {0x000C, "SETTEXT"},
    {0x000D, "GETTEXT"},
    {0x000E, "GETTEXTLENGTH"},
    {0x000F, "PAINT"},
    {0x0010, "CLOSE"},
    {0x0011, "QUERYENDSESSION"},
    {0x0012, "QUIT"},
    {0x0013, "QUERYOPEN"},
    {0x0014, "ERASEBKGND"},
    {0x0015, "SYSCOLORCHANGE"},
    {0x0018, "SHOWWINDOW"},
    {0x001C, "ACTIVATEAPP"},
    {0x0020, "SETCURSOR"},
    {0x0021, "MOUSEACTIVATE"},
    {0x001F, "CANCELMODE"},
    {0x0022, "CHILDACTIVATE"},
    {0x0024, "GETMINMAXINFO"},
    {0x0026, "PAINTICON"},
    {0x0027, "ICONERASEBKGND"},
    {0x0028, "NEXTDLGCTL"},
    {0x0030, "SETFONT"},
    {0x0031, "GETFONT"},
    {0x0046, "WINDOWPOSCHANGING"},
    {0x0047, "WINDOWPOSCHANGED"},
    {0x007B, "CONTEXTMENU"},
    {0x007C, "STYLECHANGING"},
    {0x007D, "STYLECHANGED"},
    {0x007F, "GETICON"},
    {0x0080, "SETICON"},
    {0x0081, "NCCREATE"},
    {0x0082, "NCDESTROY"},
    {0x0083, "NCCALCSIZE"},
    {0x0084, "NCHITTEST"},
    {0x0085, "NCPAINT"},
    {0x0086, "NCACTIVATE"},
    {0x0087, "GETDLGCODE"},
    {0x0088, "SYNCPAINT"},
    {0x00A0, "NCMOUSEMOVE"},
    {0x00A1, "NCLBUTTONDOWN"},
    {0x00A2, "NCLBUTTONUP"},
    {0x00A3, "NCLBUTTONDBLCLK"},
    {0x00A4, "NCRBUTTONDOWN"},
    {0x00A5, "NCRBUTTONUP"},
    {0x00A6, "NCRBUTTONDBLCLK"},
    {0x00A7, "NCMBUTTONDOWN"},
    {0x00A8, "NCMBUTTONUP"},
    {0x00A9, "NCMBUTTONDBLCLK"},
    {0x00F0, "BM_GETCHECK"},
    {0x00F1, "BM_SETCHECK"},
    {0x00F2, "BM_GETSTATE"},
    {0x00F3, "BM_SETSTATE"},
    {0x00F4, "BM_SETSTYLE"},
    {0x0100, "KEYDOWN"},
    {0x0101, "KEYUP"},
    {0x0102, "CHAR"},
    {0x0103, "DEADCHAR"},
    {0x0104, "SYSKEYDOWN"},
    {0x0105, "SYSKEYUP"},
    {0x0106, "SYSCHAR"},
    {0x0107, "SYSDEADCHAR"},
    {0x0110, "INITDIALOG"},
    {0x0111, "COMMAND"},
    {0x0112, "SYSCOMMAND"},
    {0x0113, "TIMER"},
    {0x0114, "HSCROLL"},
    {0x0115, "VSCROLL"},
    {0x0116, "INITMENU"},
    {0x0117, "INITMENUPOPUP"},
    {0x011F, "MENUSELECT"},
    {0x0120, "MENUCHAR"},
    {0x0121, "ENTERIDLE"},
    {0x0132, "CTLCOLORMSGBOX"},
    {0x0133, "CTLCOLOREDIT"},
    {0x0134, "CTLCOLORLISTBOX"},
    {0x0135, "CTLCOLORBTN"},
    {0x0136, "CTLCOLORDLG"},
    {0x0137, "CTLCOLORSCROLLBAR"},
    {0x0138, "CTLCOLORSTATIC"},
    {0x0200, "MOUSEMOVE"},
    {0x0201, "LBUTTONDOWN"},
    {0x0202, "LBUTTONUP"},
    {0x0203, "LBUTTONDBLCLK"},
    {0x0204, "RBUTTONDOWN"},
    {0x0205, "RBUTTONUP"},
    {0x0206, "RBUTTONDBLCLK"},
    {0x0207, "MBUTTONDOWN"},
    {0x0208, "MBUTTONUP"},
    {0x0209, "MBUTTONDBLCLK"},
    {0x0210, "PARENTNOTIFY"},
    {0x0211, "ENTERMENULOOP"},
    {0x0212, "EXITMENULOOP"},
    {0x0214, "SIZING"},
    {0x0215, "CAPTURECHANGED"},
    {0x0216, "MOVING"},
    {0x0231, "ENTERSIZEMOVE"},
    {0x0232, "EXITSIZEMOVE"},
    {0x0300, "CUT"},
    {0x0301, "COPY"},
    {0x0302, "PASTE"},
    {0x0303, "CLEAR"},
    {0x0304, "UNDO"},
    {0x0305, "RENDERFORMAT"},
    {0x0306, "RENDERALLFORMATS"},
    {0x0307, "DESTROYCLIPBOARD"},
    {0x030F, "QUERYNEWPALETTE"},
    {0x0311, "PALETTECHANGED"},
};

const char *probe_message_name(UINT message)
{
    DWORD index;

    for (index = 0; index < sizeof(probe_message_names) / sizeof(probe_message_names[0]); index++) {
        if (probe_message_names[index].message == message) {
            return probe_message_names[index].name;
        }
    }
    return NULL;
}

void probe_check(int condition, const char *label)
{
    probe_checks++;
    if (!condition && !probe_failed) {
        probe_failed = (int) probe_checks;
        probe_reason = label;
    }
}

void probe_zero(void *memory, DWORD size)
{
    char *bytes = (char *) memory;
    DWORD index;

    for (index = 0; index < size; index++) {
        bytes[index] = 0;
    }
}

static const char *probe_find_argument(const char *word)
{
    const char *command = GetCommandLineA();
    DWORD index;

    if (command == NULL) {
        return NULL;
    }
    for (index = 0; command[index] != '\0'; index++) {
        DWORD length = 0;

        while (word[length] != '\0' && command[index + length] == word[length]) {
            length++;
        }
        if (word[length] == '\0') {
            return command + index + length;
        }
    }
    return NULL;
}

int probe_has_argument(const char *word)
{
    return probe_find_argument(word) != NULL;
}

DWORD probe_argument_hex(const char *word)
{
    const char *text = probe_find_argument(word);
    DWORD value = 0;

    if (text == NULL) {
        return 0;
    }
    while (*text == ' ') {
        text++;
    }
    for (;;) {
        char digit = *text;

        if (digit >= '0' && digit <= '9') {
            value = (value << 4) | (DWORD) (digit - '0');
        } else if (digit >= 'A' && digit <= 'F') {
            value = (value << 4) | (DWORD) (digit - 'A' + 10);
        } else {
            return value;
        }
        text++;
    }
}

void probe_exit(UINT status)
{
    probe_phase("end");
    probe_start("mouse");
    probe_u32("n", probe_mouse);
    probe_write();
    ExitProcess(status);
}

void probe_finish(void)
{
    UINT status = 0;

    probe_phase("end");
    probe_start("mouse");
    probe_u32("n", probe_mouse);
    probe_write();
    probe_len = 0;
    probe_puts("W95T|");
    probe_puts(probe_id);
    if (probe_overflow) {
        probe_puts("|FAIL|reason=overflow");
        status = 3;
    } else if (probe_failed) {
        probe_puts("|FAIL|check=");
        probe_put_u32((DWORD) probe_failed);
        probe_puts("|reason=");
        probe_puts(probe_reason);
        status = 1;
    } else {
        probe_puts("|PASS");
    }
    probe_write();
    ExitProcess(status);
}
