/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Icons and cursors as a program uses them: the system's loaded and
 * described, its own made from bitmaps and from bits, copied at other sizes,
 * loaded at other sizes, destroyed, given to window classes, which make a
 * small icon from an icon, and drawn. It leaves an icon and its classes' small icons
 * for its end to give back. One bit per rule that held, with the app_checks
 * signature (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    unsigned long cbSize;
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
    void *hIconSm;
} WNDCLASSEXA;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    int fIcon;
    unsigned long xHotspot;
    unsigned long yHotspot;
    void *hbmMask;
    void *hbmColor;
} ICONINFO;

typedef struct
{
    long bmType;
    long bmWidth;
    long bmHeight;
    long bmWidthBytes;
    unsigned short bmPlanes;
    unsigned short bmBitsPixel;
    void *bmBits;
} BITMAP;

#define IMAGE_BITMAP 0
#define IMAGE_ICON 1
#define IMAGE_CURSOR 2
#define LR_COPYRETURNORG 0x0004
#define LR_COPYDELETEORG 0x0008
#define LR_LOADFROMFILE 0x0010
#define LR_DEFAULTSIZE 0x0040
#define LR_COPYFROMRESOURCE 0x4000
#define LR_SHARED 0x8000
#define GCL_HICON (-14)
#define GCL_HICONSM (-34)
#define BLACKNESS 0x00000042UL
#define WHITENESS 0x00FF0062UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define COLOR_WINDOW 5
#define OBM_CLOSE 32754
#define WHITE 0x00FFFFFFUL
#define GREEN 0x00008000UL
#define RED 0x000000FFUL
#define DI_MASK 1
#define DI_IMAGE 2
#define DI_NORMAL 3
#define DI_COMPAT 4
#define DI_DEFAULTSIZE 8

#define IDI_APPLICATION ((const char *) 32512)
#define IDI_WINLOGO ((const char *) 32517)
#define IDC_ARROW ((const char *) 32512)
#define IDC_SIZE ((const char *) 32640)
#define IDC_ICON ((const char *) 32641)
#define IDC_HELP ((const char *) 32651)

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall LoadIconA(void *hInstance, const char *lpIconName);
__declspec(dllimport) void *__stdcall LoadCursorA(void *hInstance, const char *lpCursorName);
__declspec(dllimport) void *__stdcall LoadImageA(void *hInst, const char *name, unsigned int type,
                                                 int cx, int cy, unsigned int fuLoad);
__declspec(dllimport) void *__stdcall CopyImage(void *h, unsigned int type, int cx, int cy,
                                                unsigned int flags);
__declspec(dllimport) void *__stdcall CreateIconIndirect(const ICONINFO *piconinfo);
__declspec(dllimport) void *__stdcall CreateIcon(void *hInstance, int nWidth, int nHeight,
                                                 unsigned char cPlanes, unsigned char cBitsPixel,
                                                 const unsigned char *lpbANDbits,
                                                 const unsigned char *lpbXORbits);
__declspec(dllimport) int __stdcall GetIconInfo(void *hIcon, ICONINFO *piconinfo);
__declspec(dllimport) int __stdcall DestroyIcon(void *hIcon);
__declspec(dllimport) int __stdcall DestroyCursor(void *hCursor);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) unsigned short __stdcall RegisterClassExA(const WNDCLASSEXA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned long wParam, long lParam);
__declspec(dllimport) unsigned long __stdcall GetClassLongA(void *hWnd, int nIndex);
__declspec(dllimport) unsigned long __stdcall SetClassLongA(void *hWnd, int nIndex,
                                                            long dwNewLong);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) void *__stdcall CreateBitmap(int nWidth, int nHeight, unsigned int cPlanes,
                                                   unsigned int cBitsPerPel, const void *lpvBits);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth,
                                           int nHeight, unsigned long dwRop);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) int __stdcall GetObjectA(void *hgdiobj, int cbBuffer, void *lpvObject);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall DrawIcon(void *hDC, int X, int Y, void *hIcon);
__declspec(dllimport) int __stdcall DrawIconEx(void *hdc, int xLeft, int yTop, void *hIcon,
                                               int cxWidth, int cyWidth, unsigned int istep,
                                               void *hbrFlickerFreeDraw, unsigned int diFlags);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);

/* CreateIcon with its two BYTEs as the whole words a compiler may push. */
typedef void *(__stdcall *create_icon_words_fn)(void *hInstance, int nWidth, int nHeight,
                                                unsigned long cPlanes, unsigned long cBitsPixel,
                                                const unsigned char *lpbANDbits,
                                                const unsigned char *lpbXORbits);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *screen;
static void *memory;

/* Rows 0 to 7 clear, the rest opaque; XOR bytes 0xF0 0xF0 0x0F 0x0F a row. */
static unsigned char and_bits[128];
static unsigned char xor_bits[128];

static void fill_bits(void)
{
    int index;

    for (index = 0; index < 128; index++) {
        and_bits[index] = (unsigned char) ((index / 4) < 8 ? 0xFF : 0x00);
        xor_bits[index] = (unsigned char) ((index % 4) < 2 ? 0xF0 : 0x0F);
    }
}

/* Whether a bitmap is width by height at a depth; it is deleted after. */
static int bitmap_is(void *bitmap, long width, long height, unsigned short bits)
{
    BITMAP shape;
    int read;
    int same;

    if (bitmap == 0) {
        return 0;
    }
    CALL(read = GetObjectA(bitmap, sizeof(shape), &shape));
    same = read != 0 && shape.bmWidth == width && shape.bmHeight == height &&
           (bits == 0 || shape.bmBitsPixel == bits);
    CALL(DeleteObject(bitmap));

    return same;
}

/*
 * Whether an icon is width by height (a cursor's mask twice as tall, no
 * colour), with its hot spot at x, y.
 */
static int icon_is(void *icon, int is_icon, long width, long height, unsigned long x,
                   unsigned long y)
{
    ICONINFO info;
    int got;
    int ok;

    CALL(got = GetIconInfo(icon, &info));
    if (!got) {
        return 0;
    }
    ok = (info.fIcon != 0) == (is_icon != 0) && info.xHotspot == x && info.yHotspot == y;
    if (info.hbmColor == 0) {
        ok = bitmap_is(info.hbmMask, width, 2 * height, 1) && ok;
    } else {
        ok = bitmap_is(info.hbmMask, width, height, 1) && ok;
        ok = bitmap_is(info.hbmColor, width, height, 32) && ok;
    }

    return ok;
}

/* The system's own: fixed handles, IDC_SIZE and IDC_ICON none, and never destroyed. */
static unsigned long check_system(void)
{
    void *application;
    void *again;
    void *logo;
    void *arrow;
    void *size;
    void *icon;
    void *help;
    void *shared;
    int destroyed;
    int ok;

    CALL(application = LoadIconA(0, IDI_APPLICATION));
    CALL(again = LoadIconA(0, IDI_APPLICATION));
    CALL(logo = LoadIconA(0, IDI_WINLOGO));
    CALL(arrow = LoadCursorA(0, IDC_ARROW));
    CALL(size = LoadCursorA(0, IDC_SIZE));
    CALL(icon = LoadCursorA(0, IDC_ICON));
    CALL(help = LoadCursorA(0, IDC_HELP));
    CALL(shared = LoadImageA(0, IDC_ARROW, IMAGE_CURSOR, 0, 0, LR_SHARED | LR_DEFAULTSIZE));
    ok = application != 0 && application == again && logo != 0 && logo != application &&
         arrow != 0 && size == 0 && icon == 0 && help != 0 && shared == arrow;
    ok = icon_is(application, 1, 32, 32, 16, 16) && ok;
    ok = icon_is(arrow, 0, 32, 32, 0, 0) && ok;
    ok = icon_is(help, 0, 32, 32, 5, 7) && ok;
    CALL(destroyed = DestroyIcon(application));
    ok = !destroyed && icon_is(application, 1, 32, 32, 16, 16) && ok;

    return ok ? APP_GUI_ICONS_SYSTEM : 0;
}

static void *made_icon;
static void *made_cursor;
static void *made_mono;

/* Made from bitmaps and from bits: the pixels copied, an icon's hot spot its middle. */
static unsigned long check_create(void)
{
    ICONINFO info;
    void *mask = 0;
    void *color = 0;
    void *old;
    void *cursor_mask;
    void *eight;
    void *littered;
    create_icon_words_fn create_icon_words = (create_icon_words_fn) CreateIcon;
    int ok;
    int got;

    CALL(mask = CreateBitmap(32, 32, 1, 1, and_bits));
    CALL(color = CreateCompatibleBitmap(screen, 32, 32));
    CALL(old = SelectObject(memory, color));
    CALL(PatBlt(memory, 0, 0, 32, 32, BLACKNESS));
    CALL(PatBlt(memory, 4, 4, 8, 8, WHITENESS));
    CALL(SelectObject(memory, old));
    info.fIcon = 1;
    info.xHotspot = 3;
    info.yHotspot = 9;
    info.hbmMask = mask;
    info.hbmColor = color;
    CALL(made_icon = CreateIconIndirect(&info));
    CALL(DeleteObject(mask));
    CALL(DeleteObject(color));
    ok = made_icon != 0 && icon_is(made_icon, 1, 32, 32, 16, 16);

    /* Read the made icon's pixels back through GetIconInfo's bitmaps. */
    CALL(got = GetIconInfo(made_icon, &info));
    if (got && info.hbmColor != 0) {
        CALL(old = SelectObject(memory, info.hbmColor));
        ok = ok && GetPixel(memory, 5, 5) == WHITE && GetPixel(memory, 0, 0) == 0;
        CALL(SelectObject(memory, info.hbmMask));
        ok = ok && GetPixel(memory, 0, 0) == WHITE && GetPixel(memory, 0, 10) == 0;
        CALL(SelectObject(memory, old));
        CALL(DeleteObject(info.hbmMask));
        CALL(DeleteObject(info.hbmColor));
    } else {
        ok = 0;
    }

    CALL(cursor_mask = CreateBitmap(32, 64, 1, 1, 0));
    info.fIcon = 0;
    info.xHotspot = 5;
    info.yHotspot = 7;
    info.hbmMask = cursor_mask;
    info.hbmColor = 0;
    CALL(made_cursor = CreateIconIndirect(&info));
    CALL(DeleteObject(cursor_mask));
    ok = made_cursor != 0 && icon_is(made_cursor, 0, 32, 32, 5, 7) && ok;

    CALL(made_mono = CreateIcon(0, 32, 32, 1, 1, and_bits, xor_bits));
    ok = made_mono != 0 && icon_is(made_mono, 1, 32, 32, 16, 16) && ok;
    CALL(eight = CreateIcon(0, 32, 32, 1, 8, and_bits, xor_bits));
    ok = eight == 0 && ok;

    /* The planes and the depth are BYTEs, whatever else the caller pushed with them. */
    CALL(littered = create_icon_words(0, 32, 32, 0x00200001UL, 0xABCDEF01UL, and_bits, xor_bits));
    ok = littered != 0 && icon_is(littered, 1, 32, 32, 16, 16) && ok;
    CALL(DestroyIcon(littered));

    return ok ? APP_GUI_ICONS_CREATE : 0;
}

/* Copies at another size, the original kept unless asked otherwise. */
static unsigned long check_copy(void)
{
    ICONINFO info;
    void *small;
    void *same;
    void *copy;
    void *system_small;
    void *gone;
    void *bitmap;
    void *grown;
    int got;
    int ok;

    CALL(small = CopyImage(made_icon, IMAGE_ICON, 16, 16, 0));
    CALL(same = CopyImage(made_icon, IMAGE_ICON, 0, 0, LR_COPYRETURNORG));
    CALL(copy = CopyImage(made_icon, IMAGE_ICON, 0, 0, 0));
    CALL(system_small = CopyImage(LoadIconA(0, IDI_APPLICATION), IMAGE_ICON, 16, 16,
                                  LR_COPYFROMRESOURCE));
    ok = small != 0 && small != made_icon && icon_is(small, 1, 16, 16, 8, 8) &&
         same == made_icon && copy != 0 && copy != made_icon && icon_is(copy, 1, 32, 32, 16, 16) &&
         system_small != 0 && icon_is(system_small, 1, 16, 16, 8, 8);

    CALL(gone = CopyImage(copy, IMAGE_ICON, 0, 0, LR_COPYDELETEORG));
    CALL(got = GetIconInfo(copy, &info));
    ok = gone != 0 && !got && icon_is(gone, 1, 32, 32, 16, 16) && ok;

    CALL(bitmap = CreateBitmap(4, 4, 1, 1, 0));
    CALL(grown = CopyImage(bitmap, IMAGE_BITMAP, 8, 8, 0));
    CALL(DeleteObject(bitmap));
    ok = bitmap_is(grown, 8, 8, 1) && ok;

    CALL(DestroyIcon(small));
    CALL(DestroyIcon(system_small));
    CALL(DestroyIcon(gone));

    return ok ? APP_GUI_ICONS_COPY : 0;
}

/* The system's pictures loaded at other sizes, shared or not, and no files. */
static unsigned long check_load(void)
{
    void *application;
    void *shared;
    void *small;
    void *small_again;
    void *small_shared;
    void *small_shared_again;
    void *file;
    void *small_cursor;
    void *close;
    int ok;

    CALL(application = LoadIconA(0, IDI_APPLICATION));
    CALL(shared = LoadImageA(0, IDI_APPLICATION, IMAGE_ICON, 0, 0, LR_SHARED | LR_DEFAULTSIZE));
    CALL(small = LoadImageA(0, IDI_APPLICATION, IMAGE_ICON, 16, 16, 0));
    CALL(small_again = LoadImageA(0, IDI_APPLICATION, IMAGE_ICON, 16, 16, 0));
    CALL(small_shared = LoadImageA(0, IDI_APPLICATION, IMAGE_ICON, 16, 16, LR_SHARED));
    CALL(small_shared_again = LoadImageA(0, IDI_APPLICATION, IMAGE_ICON, 16, 16, LR_SHARED));
    CALL(file = LoadImageA(0, "C:\\ICON.ICO", IMAGE_ICON, 0, 0, LR_LOADFROMFILE));
    CALL(small_cursor = LoadImageA(0, IDC_ARROW, IMAGE_CURSOR, 16, 16, 0));
    CALL(close = LoadImageA(0, (const char *) OBM_CLOSE, IMAGE_BITMAP, 0, 0, 0));
    ok = shared == application && small != 0 && small != application &&
         icon_is(small, 1, 16, 16, 8, 8) && small_again != 0 && small_again != small &&
         small_shared != 0 && small_shared == small_shared_again && file == 0 &&
         small_cursor != 0 && icon_is(small_cursor, 0, 16, 16, 0, 0) && close != 0;
    CALL(DestroyIcon(small));
    CALL(DestroyIcon(small_again));
    CALL(DestroyCursor(small_cursor));
    CALL(DeleteObject(close));

    return ok ? APP_GUI_ICONS_LOAD : 0;
}

/* The caller's own go, and say TRUE again; nothing else does. */
static unsigned long check_destroy(void)
{
    ICONINFO info;
    int first;
    int second;
    int bogus;
    int cursor;
    int got;

    CALL(first = DestroyIcon(made_mono));
    CALL(second = DestroyIcon(made_mono));
    CALL(bogus = DestroyIcon((void *) 0x1234));
    CALL(cursor = DestroyCursor(made_cursor));
    CALL(got = GetIconInfo(made_mono, &info));

    return first && second && !bogus && cursor && !got ? APP_GUI_ICONS_DESTROY : 0;
}

static void *window_of(const char *class_name)
{
    void *window;

    CALL(window = CreateWindowExA(0, class_name, class_name, WS_OVERLAPPEDWINDOW, 10, 10, 200, 100,
                                  0, 0, GetModuleHandleA(0), 0));

    return window;
}

/* A class's small icon: its own, or one made from its icon at SM_CXSMICON. */
static unsigned long check_class(void)
{
    WNDCLASSEXA extended;
    WNDCLASSA plain;
    void *application;
    void *small;
    void *made;
    void *own;
    void *bare;
    void *remade;
    void *window;
    unsigned short atom;
    int ok = 1;

    CALL(application = LoadIconA(0, IDI_APPLICATION));
    CALL(small = LoadImageA(0, IDI_WINLOGO, IMAGE_ICON, 16, 16, 0));

    extended.cbSize = sizeof(extended);
    extended.style = 0;
    extended.lpfnWndProc = (void *) DefWindowProcA;
    extended.cbClsExtra = 0;
    extended.cbWndExtra = 0;
    extended.hInstance = GetModuleHandleA(0);
    extended.hIcon = application;
    extended.hCursor = 0;
    extended.hbrBackground = (void *) (COLOR_WINDOW + 1);
    extended.lpszMenuName = 0;
    extended.lpszClassName = "F95_ICONS_MADE";
    extended.hIconSm = 0;
    CALL(atom = RegisterClassExA(&extended));
    window = window_of("F95_ICONS_MADE");
    ok = atom != 0 && window != 0;
    CALL(made = (void *) GetClassLongA(window, GCL_HICONSM));
    ok = ok && made != 0 && made != application && icon_is(made, 1, 16, 16, 8, 8);

    extended.lpszClassName = "F95_ICONS_OWN";
    extended.hIconSm = small;
    CALL(atom = RegisterClassExA(&extended));
    window = window_of("F95_ICONS_OWN");
    CALL(own = (void *) GetClassLongA(window, GCL_HICONSM));
    ok = ok && atom != 0 && own == small;

    plain.style = 0;
    plain.lpfnWndProc = (void *) DefWindowProcA;
    plain.cbClsExtra = 0;
    plain.cbWndExtra = 0;
    plain.hInstance = GetModuleHandleA(0);
    plain.hIcon = 0;
    plain.hCursor = 0;
    plain.hbrBackground = (void *) (COLOR_WINDOW + 1);
    plain.lpszMenuName = 0;
    plain.lpszClassName = "F95_ICONS_BARE";
    CALL(atom = RegisterClassA(&plain));
    window = window_of("F95_ICONS_BARE");
    CALL(bare = (void *) GetClassLongA(window, GCL_HICONSM));
    ok = ok && atom != 0 && bare == 0;

    /* A new icon for a class whose small icon was made: made again, from it. */
    plain.hIcon = application;
    plain.lpszClassName = "F95_ICONS_PLAIN";
    CALL(atom = RegisterClassA(&plain));
    window = window_of("F95_ICONS_PLAIN");
    CALL(made = (void *) GetClassLongA(window, GCL_HICONSM));
    CALL(SetClassLongA(window, GCL_HICON, (long) LoadIconA(0, IDI_WINLOGO)));
    CALL(remade = (void *) GetClassLongA(window, GCL_HICONSM));
    ok = ok && atom != 0 && made != 0 && remade != 0 && remade != made &&
         icon_is(remade, 1, 16, 16, 8, 8);

    return ok ? APP_GUI_ICONS_CLASS : 0;
}

static void green(void *dc, void *brush)
{
    RECT all = {0, 0, 48, 48};

    CALL(FillRect(dc, &all, brush));
}

/*
 * The made icon drawn on green: rows 0 to 7 clear, a white square at 4,4
 * to 11,11 on black. A clear pixel shows its image XORed with the green.
 */
static unsigned long check_draw(void)
{
    void *canvas;
    void *mono_canvas;
    void *old;
    void *brush;
    void *red;
    int normal;
    int compat;
    int drawicon;
    int ok;

    CALL(canvas = CreateCompatibleBitmap(screen, 48, 48));
    CALL(brush = CreateSolidBrush(GREEN));
    CALL(red = CreateSolidBrush(RED));
    CALL(old = SelectObject(memory, canvas));

    green(memory, brush);
    CALL(normal = DrawIconEx(memory, 0, 0, made_icon, 0, 0, 0, 0, DI_NORMAL));
    ok = normal && GetPixel(memory, 5, 5) == 0x00FF7FFFUL && GetPixel(memory, 0, 0) == GREEN &&
         GetPixel(memory, 5, 10) == WHITE && GetPixel(memory, 0, 10) == 0 &&
         GetPixel(memory, 40, 40) == GREEN;

    green(memory, brush);
    CALL(DrawIconEx(memory, 0, 0, made_icon, 0, 0, 0, 0, DI_MASK));
    ok = ok && GetPixel(memory, 0, 0) == WHITE && GetPixel(memory, 0, 10) == 0;
    green(memory, brush);
    CALL(DrawIconEx(memory, 0, 0, made_icon, 0, 0, 0, 0, DI_IMAGE));
    ok = ok && GetPixel(memory, 5, 5) == WHITE && GetPixel(memory, 0, 0) == 0;
    green(memory, brush);
    CALL(compat = DrawIconEx(memory, 0, 0, made_icon, 0, 0, 0, 0, DI_COMPAT));
    ok = ok && !compat && GetPixel(memory, 0, 10) == GREEN;

    /* Halved: each pixel the last of its group, rows counted from the bottom. */
    green(memory, brush);
    CALL(DrawIconEx(memory, 0, 0, made_icon, 16, 16, 0, 0, DI_NORMAL));
    ok = ok && GetPixel(memory, 2, 2) == 0x00FF7FFFUL && GetPixel(memory, 2, 6) == 0 &&
         GetPixel(memory, 20, 20) == GREEN;

    green(memory, brush);
    CALL(DrawIconEx(memory, 0, 0, made_icon, 0, 0, 0, red, DI_NORMAL));
    ok = ok && GetPixel(memory, 0, 0) == RED && GetPixel(memory, 5, 10) == WHITE;

    green(memory, brush);
    CALL(drawicon = DrawIcon(memory, 0, 0, LoadIconA(0, IDI_APPLICATION)));
    ok = ok && drawicon && GetPixel(memory, 40, 40) == GREEN;

    CALL(mono_canvas = CreateBitmap(48, 48, 1, 1, 0));
    CALL(SelectObject(memory, mono_canvas));
    CALL(DrawIconEx(memory, 0, 0, made_icon, 0, 0, 0, 0, DI_NORMAL));
    ok = ok && GetPixel(memory, 5, 5) == WHITE && GetPixel(memory, 0, 10) == 0;

    CALL(SelectObject(memory, old));
    CALL(DeleteObject(canvas));
    CALL(DeleteObject(mono_canvas));
    CALL(DeleteObject(brush));
    CALL(DeleteObject(red));

    return ok ? APP_GUI_ICONS_DRAW : 0;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;

    fill_bits();
    CALL(screen = GetDC(0));
    CALL(memory = CreateCompatibleDC(screen));

    bits |= check_system();
    bits |= check_create();
    bits |= check_copy();
    bits |= check_load();
    bits |= check_destroy();
    bits |= check_class();
    bits |= check_draw();
    /* made_icon and the classes' small icons are left for the end of the process. */
    CALL(DeleteDC(memory));
    if (stack_balanced) {
        bits |= APP_GUI_ICONS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
