/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _WIN32_H_
#define _WIN32_H_

/*
 * The part of the Windows 95 API our own programs call, declared here as
 * windows.h would, since they are built with no SDK. Every name is one
 * Windows 95 exports; each program's .def files list what it imports.
 */

typedef unsigned long DWORD;
typedef int BOOL;
typedef unsigned short WORD;
typedef unsigned char BYTE;
typedef unsigned int UINT;
typedef long LONG;
typedef void *HANDLE;
typedef HANDLE HWND;
typedef HANDLE HDC;
typedef HANDLE HINSTANCE;
typedef HANDLE HICON;
typedef HANDLE HCURSOR;
typedef HANDLE HBRUSH;
typedef HANDLE HGDIOBJ;
typedef HANDLE HMENU;
typedef HANDLE HACCEL;
typedef unsigned int WPARAM;
typedef long LPARAM;
typedef long LRESULT;
typedef DWORD COLORREF;

#define WINAPI __stdcall
#define TRUE 1
#define FALSE 0
#define INVALID_HANDLE_VALUE ((HANDLE) - 1)
#define HEAP_ZERO_MEMORY 0x00000008UL
#define MAKEINTRESOURCEA(i) ((const char *) (unsigned long) (WORD) (i))

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x00000001UL
#define FILE_SHARE_WRITE 0x00000002UL
#define OPEN_EXISTING 3UL

__declspec(dllimport) HANDLE WINAPI CreateFileA(const char *lpFileName, DWORD dwDesiredAccess,
                                                DWORD dwShareMode, void *lpSecurityAttributes,
                                                DWORD dwCreationDisposition,
                                                DWORD dwFlagsAndAttributes, HANDLE hTemplateFile);
__declspec(dllimport) BOOL WINAPI CloseHandle(HANDLE hObject);
__declspec(dllimport) void WINAPI ExitProcess(UINT uExitCode);
__declspec(dllimport) HINSTANCE WINAPI GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) int WINAPI lstrcmpA(const char *lpString1, const char *lpString2);
__declspec(dllimport) DWORD WINAPI GetConsoleTitleA(char *lpConsoleTitle, DWORD nSize);
__declspec(dllimport) HANDLE WINAPI FindResourceA(HINSTANCE hModule, const char *lpName,
                                                  const char *lpType);
__declspec(dllimport) HANDLE WINAPI LoadResource(HINSTANCE hModule, HANDLE hResInfo);
__declspec(dllimport) void *WINAPI LockResource(HANDLE hResData);
__declspec(dllimport) DWORD WINAPI SizeofResource(HINSTANCE hModule, HANDLE hResInfo);

#define STD_INPUT_HANDLE ((DWORD) - 10)
#define STD_OUTPUT_HANDLE ((DWORD) - 11)
#define INFINITE 0xFFFFFFFFUL

typedef struct
{
    DWORD cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    DWORD dwX;
    DWORD dwY;
    DWORD dwXSize;
    DWORD dwYSize;
    DWORD dwXCountChars;
    DWORD dwYCountChars;
    DWORD dwFillAttribute;
    DWORD dwFlags;
    WORD wShowWindow;
    WORD cbReserved2;
    BYTE *lpReserved2;
    HANDLE hStdInput;
    HANDLE hStdOutput;
    HANDLE hStdError;
} STARTUPINFOA;

typedef struct
{
    HANDLE hProcess;
    HANDLE hThread;
    DWORD dwProcessId;
    DWORD dwThreadId;
} PROCESS_INFORMATION;

typedef DWORD(WINAPI *LPTHREAD_START_ROUTINE)(void *lpParameter);
typedef BOOL(WINAPI *PHANDLER_ROUTINE)(DWORD dwCtrlType);

#define STARTF_USESHOWWINDOW 0x00000001
#define HWND_BROADCAST ((HWND) 0xFFFF)
#define WAIT_TIMEOUT 0x00000102UL
#define FILE_BEGIN 0UL
#define FILE_END 2UL
#define STARTF_USESTDHANDLES 0x00000100

__declspec(dllimport) void WINAPI GetStartupInfoA(STARTUPINFOA *lpStartupInfo);
__declspec(dllimport) DWORD WINAPI GetModuleFileNameA(HINSTANCE hModule, char *lpFilename,
                                                      DWORD nSize);
__declspec(dllimport) char *WINAPI GetEnvironmentStrings(void);

typedef struct
{
    DWORD dwLength;
    DWORD dwMemoryLoad;
    DWORD dwTotalPhys;
    DWORD dwAvailPhys;
    DWORD dwTotalPageFile;
    DWORD dwAvailPageFile;
    DWORD dwTotalVirtual;
    DWORD dwAvailVirtual;
} MEMORYSTATUS;

__declspec(dllimport) void WINAPI GlobalMemoryStatus(MEMORYSTATUS *lpBuffer);
__declspec(dllimport) BOOL WINAPI AllocConsole(void);
__declspec(dllimport) BOOL WINAPI FreeConsole(void);
__declspec(dllimport) DWORD WINAPI GetFileType(HANDLE hFile);

#define FILE_TYPE_CHAR 2

#define CTRL_CLOSE_EVENT 2

#define STD_ERROR_HANDLE ((DWORD) (-12))

#define EXCEPTION_NONCONTINUABLE 0x1
#define EXCEPTION_ACCESS_VIOLATION 0xC0000005UL
#define EXCEPTION_INT_DIVIDE_BY_ZERO 0xC0000094UL
#define EXCEPTION_ILLEGAL_INSTRUCTION 0xC000001DUL

__declspec(dllimport) void WINAPI RaiseException(DWORD dwExceptionCode, DWORD dwExceptionFlags,
                                                 DWORD nNumberOfArguments,
                                                 const DWORD *lpArguments);
__declspec(dllimport) HANDLE WINAPI GetStdHandle(DWORD nStdHandle);
__declspec(dllimport) DWORD WINAPI GetLastError(void);
/* CreateProcessA's flags. */
#define CREATE_NEW_CONSOLE 0x00000010UL

__declspec(dllimport) BOOL WINAPI CreateProcessA(const char *lpApplicationName, char *lpCommandLine,
                                                 void *lpProcessAttributes,
                                                 void *lpThreadAttributes, BOOL bInheritHandles,
                                                 DWORD dwCreationFlags, void *lpEnvironment,
                                                 const char *lpCurrentDirectory,
                                                 STARTUPINFOA *lpStartupInfo,
                                                 PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) DWORD WINAPI WaitForSingleObject(HANDLE hHandle, DWORD dwMilliseconds);
__declspec(dllimport) BOOL WINAPI GetExitCodeProcess(HANDLE hProcess, DWORD *lpExitCode);
__declspec(dllimport) HANDLE WINAPI CreateThread(void *lpThreadAttributes, DWORD dwStackSize,
                                                 LPTHREAD_START_ROUTINE lpStartAddress,
                                                 void *lpParameter, DWORD dwCreationFlags,
                                                 DWORD *lpThreadId);
__declspec(dllimport) DWORD WINAPI GetPrivateProfileStringA(const char *lpAppName,
                                                            const char *lpKeyName,
                                                            const char *lpDefault,
                                                            char *lpReturnedString, DWORD nSize,
                                                            const char *lpFileName);
__declspec(dllimport) BOOL WINAPI ReadFile(HANDLE hFile, void *lpBuffer, DWORD nNumberOfBytesToRead,
                                           DWORD *lpNumberOfBytesRead, void *lpOverlapped);
__declspec(dllimport) BOOL WINAPI GetConsoleMode(HANDLE hConsoleHandle, DWORD *lpMode);
__declspec(dllimport) BOOL WINAPI SetConsoleMode(HANDLE hConsoleHandle, DWORD dwMode);
__declspec(dllimport) BOOL WINAPI WriteConsoleA(HANDLE hConsoleOutput, const void *lpBuffer,
                                                DWORD nNumberOfCharsToWrite,
                                                DWORD *lpNumberOfCharsWritten, void *lpReserved);
__declspec(dllimport) BOOL WINAPI SetConsoleTitleA(const char *lpConsoleTitle);
__declspec(dllimport) BOOL WINAPI SetConsoleCtrlHandler(PHANDLER_ROUTINE HandlerRoutine, BOOL Add);
__declspec(dllimport) HINSTANCE WINAPI LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) HINSTANCE WINAPI LoadLibraryExA(const char *lpLibFileName, HANDLE hFile,
                                                      DWORD dwFlags);
__declspec(dllimport) BOOL WINAPI FreeLibrary(HINSTANCE hLibModule);
__declspec(dllimport) void WINAPI FreeLibraryAndExitThread(HINSTANCE hLibModule, DWORD dwExitCode);
__declspec(dllimport) void *WINAPI GetProcAddress(HINSTANCE hModule, const char *lpProcName);
__declspec(dllimport) void WINAPI Sleep(DWORD dwMilliseconds);
__declspec(dllimport) void WINAPI OutputDebugStringA(const char *lpOutputString);
__declspec(dllimport) BOOL WINAPI CharToOemBuffA(const char *lpszSrc, char *lpszDst,
                                                 DWORD cchDstLength);
__declspec(dllimport) BOOL WINAPI OemToCharBuffA(const char *lpszSrc, char *lpszDst,
                                                 DWORD cchDstLength);
__declspec(dllimport) DWORD WINAPI CharUpperBuffA(char *lpsz, DWORD cchLength);
__declspec(dllimport) DWORD WINAPI CharLowerBuffA(char *lpsz, DWORD cchLength);

typedef short SHORT;

typedef struct
{
    SHORT X;
    SHORT Y;
} COORD;

typedef struct
{
    SHORT Left;
    SHORT Top;
    SHORT Right;
    SHORT Bottom;
} SMALL_RECT;

typedef struct
{
    union
    {
        WORD UnicodeChar;
        char AsciiChar;
    } Char;
    WORD Attributes;
} CHAR_INFO;

typedef struct
{
    COORD dwSize;
    COORD dwCursorPosition;
    WORD wAttributes;
    SMALL_RECT srWindow;
    COORD dwMaximumWindowSize;
} CONSOLE_SCREEN_BUFFER_INFO;

typedef struct
{
    DWORD dwSize;
    BOOL bVisible;
} CONSOLE_CURSOR_INFO;

#define KEY_EVENT 0x0001
#define RIGHT_ALT_PRESSED 0x0001UL
#define LEFT_ALT_PRESSED 0x0002UL
#define RIGHT_CTRL_PRESSED 0x0004UL
#define LEFT_CTRL_PRESSED 0x0008UL
#define SHIFT_PRESSED 0x0010UL
#define NUMLOCK_ON 0x0020UL
#define SCROLLLOCK_ON 0x0040UL
#define CAPSLOCK_ON 0x0080UL
#define ENHANCED_KEY 0x0100UL

typedef struct
{
    BOOL bKeyDown;
    WORD wRepeatCount;
    WORD wVirtualKeyCode;
    WORD wVirtualScanCode;
    union
    {
        WORD UnicodeChar;
        char AsciiChar;
    } uChar;
    DWORD dwControlKeyState;
} KEY_EVENT_RECORD;

#define MOUSE_EVENT 0x0002
#define FROM_LEFT_1ST_BUTTON_PRESSED 0x0001UL
#define RIGHTMOST_BUTTON_PRESSED 0x0002UL
#define MOUSE_MOVED 0x0001UL

typedef struct
{
    COORD dwMousePosition;
    DWORD dwButtonState;
    DWORD dwControlKeyState;
    DWORD dwEventFlags;
} MOUSE_EVENT_RECORD;

typedef struct
{
    WORD EventType;
    union
    {
        KEY_EVENT_RECORD KeyEvent;
        MOUSE_EVENT_RECORD MouseEvent;
    } Event;
} INPUT_RECORD;

__declspec(dllimport) BOOL WINAPI GetConsoleScreenBufferInfo(
    HANDLE hConsoleOutput, CONSOLE_SCREEN_BUFFER_INFO *lpConsoleScreenBufferInfo);
__declspec(dllimport) BOOL WINAPI GetConsoleCursorInfo(HANDLE hConsoleOutput,
                                                       CONSOLE_CURSOR_INFO *lpConsoleCursorInfo);
__declspec(dllimport) BOOL WINAPI ReadConsoleOutputA(HANDLE hConsoleOutput, CHAR_INFO *lpBuffer,
                                                     COORD dwBufferSize, COORD dwBufferCoord,
                                                     SMALL_RECT *lpReadRegion);
__declspec(dllimport) BOOL WINAPI WriteConsoleOutputA(HANDLE hConsoleOutput, const CHAR_INFO *lpBuffer,
                                                      COORD dwBufferSize, COORD dwBufferCoord,
                                                      SMALL_RECT *lpWriteRegion);
__declspec(dllimport) BOOL WINAPI SetConsoleScreenBufferSize(HANDLE hConsoleOutput, COORD dwSize);
__declspec(dllimport) BOOL WINAPI SetConsoleWindowInfo(HANDLE hConsoleOutput, BOOL bAbsolute,
                                                       const SMALL_RECT *lpConsoleWindow);
__declspec(dllimport) BOOL WINAPI SetConsoleCursorInfo(HANDLE hConsoleOutput,
                                                       const CONSOLE_CURSOR_INFO *lpConsoleCursorInfo);
__declspec(dllimport) BOOL WINAPI SetConsoleCursorPosition(HANDLE hConsoleOutput,
                                                           COORD dwCursorPosition);
__declspec(dllimport) BOOL WINAPI ReadConsoleInputA(HANDLE hConsoleInput, INPUT_RECORD *lpBuffer,
                                                    DWORD nLength, DWORD *lpNumberOfEventsRead);
__declspec(dllimport) BOOL WINAPI GetNumberOfConsoleInputEvents(HANDLE hConsoleInput,
                                                                DWORD *lpNumberOfEvents);
__declspec(dllimport) BOOL WINAPI ScrollConsoleScreenBufferA(HANDLE hConsoleOutput,
                                                             const SMALL_RECT *lpScrollRectangle,
                                                             const SMALL_RECT *lpClipRectangle,
                                                             COORD dwDestinationOrigin,
                                                             const CHAR_INFO *lpFill);

/* USER32 and GDI32. */
typedef struct
{
    LONG x;
    LONG y;
} POINT;

typedef struct
{
    LONG left;
    LONG top;
    LONG right;
    LONG bottom;
} RECT;

typedef struct
{
    HWND hwnd;
    UINT message;
    WPARAM wParam;
    LPARAM lParam;
    DWORD time;
    POINT pt;
} MSG;

typedef struct
{
    BYTE fVirt;
    WORD key;
    WORD cmd;
} ACCEL;

typedef struct
{
    HDC hdc;
    BOOL fErase;
    RECT rcPaint;
    BOOL fRestore;
    BOOL fIncUpdate;
    BYTE rgbReserved[32];
} PAINTSTRUCT;

typedef LRESULT(WINAPI *WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef void(WINAPI *LINEDDAPROC)(int, int, LPARAM);

typedef struct
{
    DWORD biSize;
    LONG biWidth;
    LONG biHeight;
    WORD biPlanes;
    WORD biBitCount;
    DWORD biCompression;
    DWORD biSizeImage;
    LONG biXPelsPerMeter;
    LONG biYPelsPerMeter;
    DWORD biClrUsed;
    DWORD biClrImportant;
} BITMAPINFOHEADER;

typedef struct
{
    BYTE rgbBlue;
    BYTE rgbGreen;
    BYTE rgbRed;
    BYTE rgbReserved;
} RGBQUAD;

typedef struct
{
    BITMAPINFOHEADER bmiHeader;
    RGBQUAD bmiColors[1];
} BITMAPINFO;

#define BI_RGB 0UL
#define DIB_RGB_COLORS 0U

typedef struct
{
    UINT style;
    WNDPROC lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    HINSTANCE hInstance;
    HICON hIcon;
    HCURSOR hCursor;
    HBRUSH hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    POINT ptReserved;
    POINT ptMaxSize;
    POINT ptMaxPosition;
    POINT ptMinTrackSize;
    POINT ptMaxTrackSize;
} MINMAXINFO;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_VSCROLL 0x00200000UL
#define WS_CLIPSIBLINGS 0x04000000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define CBS_DROPDOWNLIST 0x0003UL
#define CBS_OWNERDRAWFIXED 0x0010UL
#define CBS_SORT 0x0100UL
#define CB_ADDSTRING 0x0143
#define CB_SETCURSEL 0x014E
#define CB_SETITEMHEIGHT 0x0153
#define CB_INSERTSTRING 0x014A
#define CBN_CLOSEUP 8
#define CBN_SELENDOK 9
#define WM_SETFONT 0x0030
#define WM_GETFONT 0x0031
#define SW_HIDE 0
#define SW_SHOW 5
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define DEFAULT_GUI_FONT 17
#define COLOR_3DSHADOW 16
#define COLOR_3DHILIGHT 20
#define EDGE_RAISED 0x0005
#define EDGE_ETCHED 0x0006
#define BF_TOP 0x0002
#define BF_SOFT 0x1000
#define MF_UNCHECKED 0x0000U
#define RT_BITMAP MAKEINTRESOURCEA(2)
#define CW_USEDEFAULT ((int) 0x80000000)
#define SW_SHOWNORMAL 1
#define WM_DESTROY 0x0002
#define WM_SETFOCUS 0x0007
#define WM_KILLFOCUS 0x0008
#define WM_PAINT 0x000F
#define WM_CLOSE 0x0010
#define WM_GETMINMAXINFO 0x0024
#define WM_NULL 0x0000
#define WM_KEYDOWN 0x0100
#define WM_KEYUP 0x0101
#define WM_SYSKEYDOWN 0x0104
#define WM_SYSKEYUP 0x0105
#define WM_SYSCOMMAND 0x0112
#define SC_CLOSE 0xF060
#define SC_TASKLIST 0xF130U
#define MF_STRING 0x0000U
#define MF_BYCOMMAND 0x0000U
#define MF_GRAYED 0x0001U
#define MF_DISABLED 0x0002U
#define MF_CHECKED 0x0008U
#define MF_POPUP 0x0010U
#define MF_SEPARATOR 0x0800U
#define IDC_ARROW MAKEINTRESOURCEA(32512)
#define IDC_WAIT MAKEINTRESOURCEA(32514)
#define COLOR_3DFACE 15
#define BLACK_BRUSH 4
#define EDGE_SUNKEN 0x000A
#define BF_RECT 0x000F

__declspec(dllimport) WORD WINAPI RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) HWND WINAPI CreateWindowExA(DWORD dwExStyle, const char *lpClassName,
                                                  const char *lpWindowName, DWORD dwStyle, int x,
                                                  int y, int nWidth, int nHeight, HWND hWndParent,
                                                  HMENU hMenu, HINSTANCE hInstance, void *lpParam);
__declspec(dllimport) BOOL WINAPI AdjustWindowRectEx(RECT *lpRect, DWORD dwStyle, BOOL bMenu,
                                                     DWORD dwExStyle);
__declspec(dllimport) BOOL WINAPI ShowWindow(HWND hWnd, int nCmdShow);
__declspec(dllimport) BOOL WINAPI UpdateWindow(HWND hWnd);
__declspec(dllimport) BOOL WINAPI SetWindowTextA(HWND hWnd, const char *lpString);
__declspec(dllimport) BOOL WINAPI GetMessageA(MSG *lpMsg, HWND hWnd, UINT wMsgFilterMin,
                                              UINT wMsgFilterMax);
__declspec(dllimport) BOOL WINAPI TranslateMessage(const MSG *lpMsg);
__declspec(dllimport) int WINAPI ShowCursor(BOOL bShow);
__declspec(dllimport) BOOL WINAPI FlashWindow(HWND hWnd, BOOL bInvert);
__declspec(dllimport) int WINAPI CombineRgn(HGDIOBJ hrgnDest, HGDIOBJ hrgnSrc1, HGDIOBJ hrgnSrc2,
                                            int fnCombineMode);
__declspec(dllimport) BOOL WINAPI SetRectRgn(HGDIOBJ hrgn, int nLeftRect, int nTopRect,
                                             int nRightRect, int nBottomRect);
__declspec(dllimport) HDC WINAPI CreateICA(const char *lpszDriver, const char *lpszDevice,
                                           const char *lpszOutput, const void *lpdvmInit);
__declspec(dllimport) BOOL WINAPI GetDCOrgEx(HDC hdc, POINT *lpPoint);
/* ExtSelectClipRgn's way to take a region out of what a DC draws in. */
#define RGN_DIFF 4
__declspec(dllimport) int WINAPI ExtSelectClipRgn(HDC hdc, HGDIOBJ hrgn, int mode);
__declspec(dllimport) BOOL WINAPI SetBrushOrgEx(HDC hdc, int nXOrg, int nYOrg, POINT *lppt);
__declspec(dllimport) BOOL WINAPI LineDDA(int nXStart, int nYStart, int nXEnd, int nYEnd,
                                          LINEDDAPROC lpLineFunc, LPARAM lpData);
__declspec(dllimport) HACCEL WINAPI CreateAcceleratorTableA(const ACCEL *lpaccl, int cEntries);
__declspec(dllimport) int WINAPI TranslateAcceleratorA(HWND hWnd, HACCEL hAccTable,
                                                       const MSG *lpMsg);
__declspec(dllimport) LRESULT WINAPI DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) LRESULT WINAPI DefWindowProcA(HWND hWnd, UINT Msg, WPARAM wParam,
                                                    LPARAM lParam);
__declspec(dllimport) void WINAPI PostQuitMessage(int nExitCode);
__declspec(dllimport) BOOL WINAPI InSendMessage(void);
__declspec(dllimport) HCURSOR WINAPI LoadCursorA(HINSTANCE hInstance, const char *lpCursorName);
__declspec(dllimport) HMENU WINAPI GetSystemMenu(HWND hWnd, BOOL bRevert);
__declspec(dllimport) DWORD WINAPI CheckMenuItem(HMENU hMenu, UINT uIDCheckItem, UINT uCheck);
__declspec(dllimport) HICON WINAPI LoadIconA(HINSTANCE hInstance, const char *lpIconName);
__declspec(dllimport) int WINAPI LoadStringA(HINSTANCE hInstance, UINT uID, char *lpBuffer,
                                             int nBufferMax);
__declspec(dllimport) LRESULT WINAPI SendMessageA(HWND hWnd, UINT Msg, WPARAM wParam,
                                                  LPARAM lParam);
__declspec(dllimport) BOOL WINAPI SendNotifyMessageA(HWND hWnd, UINT Msg, WPARAM wParam,
                                                     LPARAM lParam);
__declspec(dllimport) BOOL WINAPI GetWindowRect(HWND hWnd, RECT *lpRect);
__declspec(dllimport) BOOL WINAPI GetClientRect(HWND hWnd, RECT *lpRect);
__declspec(dllimport) BOOL WINAPI SetWindowPos(HWND hWnd, HWND hWndInsertAfter, int X, int Y,
                                               int cx, int cy, UINT uFlags);
__declspec(dllimport) BOOL WINAPI InvalidateRect(HWND hWnd, const RECT *lpRect, BOOL bErase);
__declspec(dllimport) DWORD WINAPI GetSysColor(int nIndex);
__declspec(dllimport) BOOL WINAPI SetSysColors(int cElements, const int *lpaElements,
                                               const DWORD *lpaRgbValues);
__declspec(dllimport) HMENU WINAPI CreatePopupMenu(void);
__declspec(dllimport) BOOL WINAPI AppendMenuA(HMENU hMenu, UINT uFlags, UINT uIDNewItem,
                                              const char *lpNewItem);
__declspec(dllimport) BOOL WINAPI ModifyMenuA(HMENU hMnu, UINT uPosition, UINT uFlags,
                                              UINT uIDNewItem, const char *lpNewItem);
__declspec(dllimport) HDC WINAPI BeginPaint(HWND hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) BOOL WINAPI EndPaint(HWND hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int WINAPI FillRect(HDC hDC, const RECT *lprc, HBRUSH hbr);
__declspec(dllimport) BOOL WINAPI PaintDesktop(HDC hdc);
__declspec(dllimport) BOOL WINAPI DrawEdge(HDC hdc, RECT *qrc, UINT edge, UINT grfFlags);
/*
 * Windows 95's own, which its SDK does not describe: a window's caption drawn
 * in a DC, or as the face of a button (DC_INBUTTON), by which Explorer draws
 * a task's. FALSE where its title did not fit whole.
 */
__declspec(dllimport) BOOL WINAPI DrawCaptionTempA(HWND hwnd, HDC hdc, const RECT *lprect,
                                                   HGDIOBJ hfont, HICON hicon, const char *lpsz,
                                                   UINT fuFlags);
#define DC_ACTIVE 0x0001U
#define DC_ICON 0x0004U
#define DC_TEXT 0x0008U
#define DC_INBUTTON 0x0010U
__declspec(dllimport) HGDIOBJ WINAPI GetStockObject(int fnObject);
__declspec(dllimport) int WINAPI SetDIBitsToDevice(HDC hdc, int XDest, int YDest, DWORD dwWidth,
                                                   DWORD dwHeight, int XSrc, int YSrc,
                                                   UINT uStartScan, UINT cScanLines,
                                                   const void *lpvBits, const BITMAPINFO *lpbmi,
                                                   UINT fuColorUse);
/* What SHELL.EXE adds. */
typedef BOOL(WINAPI *WNDENUMPROC)(HWND, LPARAM);

typedef struct
{
    WORD wYear;
    WORD wMonth;
    WORD wDayOfWeek;
    WORD wDay;
    WORD wHour;
    WORD wMinute;
    WORD wSecond;
    WORD wMilliseconds;
} SYSTEMTIME;

#define HWND_TOP ((HWND) 0)
#define HWND_BOTTOM ((HWND) 1)
#define HWND_TOPMOST ((HWND) (-1))
#define SWP_NOACTIVATE 0x0010U
#define SW_SHOWNOACTIVATE 4
#define SW_RESTORE 9
#define WS_POPUP 0x80000000UL
#define WS_SYSMENU 0x00080000UL
#define WS_EX_TOOLWINDOW 0x00000080UL
#define WS_EX_APPWINDOW 0x00040000UL
#define GWL_EXSTYLE (-20)
#define GW_OWNER 4
#define WM_TIMER 0x0113
#define WM_MOUSEMOVE 0x0200
#define WM_LBUTTONDOWN 0x0201
#define WM_LBUTTONUP 0x0202
#define WM_RBUTTONDOWN 0x0204
#define WM_RBUTTONUP 0x0205
#define MK_LBUTTON 0x0001
#define MK_RBUTTON 0x0002
#define MK_SHIFT 0x0004
#define MK_CONTROL 0x0008
#define MK_MBUTTON 0x0010
#define TPM_LEFTALIGN 0x0000U
#define TPM_BOTTOMALIGN 0x0020U
#define TPM_RETURNCMD 0x0100U
#define DFC_BUTTON 4
#define DFCS_BUTTONPUSH 0x0010U
#define DFCS_PUSHED 0x0200U
#define BDR_SUNKENOUTER 0x0002
#define DI_NORMAL 0x0003U
#define DT_LEFT 0x0000U
#define DT_CENTER 0x0001U
#define DT_VCENTER 0x0004U
#define DT_SINGLELINE 0x0020U
#define DT_END_ELLIPSIS 0x8000U
#define TRANSPARENT 1
#define COLOR_BTNTEXT 18
#define FW_BOLD 700
#define ANSI_CHARSET 0
#define MB_OK 0x0000U
#define MB_ICONSTOP 0x0010U
#define MB_SETFOREGROUND 0x00010000U
#define SPI_SETWORKAREA 47U
#define SPI_SETMOUSE 4U
#define SPI_SETDESKWALLPAPER 20U
#define SPI_SETDESKPATTERN 21U
#define SPI_SETMINIMIZEDMETRICS 44U
/* Introduced in Windows NT 4.0; not in Windows 95. */
#define SPI_GETWHEELSCROLLLINES 104U
#define SPI_SETWHEELSCROLLLINES 105U
#define ARW_BOTTOMLEFT 0
#define ARW_HIDE 8
#define WS_EX_TOPMOST 0x00000008UL
#define IDI_APPLICATION MAKEINTRESOURCEA(32512)
#define GCL_HICON (-14)
#define GCL_HICONSM (-34)
#define MF_OWNERDRAW 0x0100U
#define WM_DRAWITEM 0x002B
#define WM_MEASUREITEM 0x002C
#define ODT_MENU 1
#define ODS_SELECTED 0x0001U
#define COLOR_MENU 4
#define COLOR_MENUTEXT 7
#define COLOR_HIGHLIGHT 13
#define COLOR_HIGHLIGHTTEXT 14

typedef struct
{
    UINT CtlType;
    UINT CtlID;
    UINT itemID;
    UINT itemWidth;
    UINT itemHeight;
    DWORD itemData;
} MEASUREITEMSTRUCT;

typedef struct
{
    UINT CtlType;
    UINT CtlID;
    UINT itemID;
    UINT itemAction;
    UINT itemState;
    HWND hwndItem;
    HDC hDC;
    RECT rcItem;
    DWORD itemData;
} DRAWITEMSTRUCT;
#define SC_MINIMIZE 0xF020
#define SC_RESTORE 0xF120

typedef struct
{
    UINT cbSize;
    int iWidth;
    int iHorzGap;
    int iVertGap;
    int iArrange;
} MINIMIZEDMETRICS;
#define TIME_NOSECONDS 0x00000002UL

__declspec(dllimport) void WINAPI GetLocalTime(SYSTEMTIME *lpSystemTime);
__declspec(dllimport) BOOL WINAPI SetLocalTime(const SYSTEMTIME *lpSystemTime);
__declspec(dllimport) BOOL WINAPI GetComputerNameA(char *lpBuffer, DWORD *nSize);
__declspec(dllimport) int WINAPI GetTimeFormatA(DWORD Locale, DWORD dwFlags,
                                                const SYSTEMTIME *lpTime, const char *lpFormat,
                                                char *lpTimeStr, int cchTime);
__declspec(dllimport) BOOL WINAPI DestroyWindow(HWND hWnd);
__declspec(dllimport) UINT WINAPI SetTimer(HWND hWnd, UINT nIDEvent, UINT uElapse,
                                           void *lpTimerFunc);
__declspec(dllimport) BOOL WINAPI EnumWindows(WNDENUMPROC lpEnumFunc, LPARAM lParam);
__declspec(dllimport) BOOL WINAPI ScrollDC(HDC hDC, int dx, int dy, const RECT *lprcScroll,
                                           const RECT *lprcClip, HGDIOBJ hrgnUpdate,
                                           RECT *lprcUpdate);
__declspec(dllimport) BOOL WINAPI RectInRegion(HGDIOBJ hrgn, const RECT *lprect);
__declspec(dllimport) BOOL WINAPI ShowOwnedPopups(HWND hWnd, BOOL fShow);
__declspec(dllimport) BOOL WINAPI IsMenu(HMENU hMenu);
__declspec(dllimport) int WINAPI ScrollWindowEx(HWND hWnd, int dx, int dy, const RECT *prcScroll,
                                                const RECT *prcClip, HGDIOBJ hrgnUpdate,
                                                RECT *prcUpdate, UINT flags);
__declspec(dllimport) HICON WINAPI CreateCursor(HINSTANCE hInst, int xHotSpot, int yHotSpot,
                                                int nWidth, int nHeight, const void *pvANDPlane,
                                                const void *pvXORPlane);
__declspec(dllimport) BOOL WINAPI EnumThreadWindows(DWORD dwThreadId, WNDENUMPROC lpfn,
                                                    LPARAM lParam);
__declspec(dllimport) BOOL WINAPI EnumChildWindows(HWND hWndParent, WNDENUMPROC lpEnumFunc,
                                                   LPARAM lParam);
__declspec(dllimport) HWND WINAPI GetWindow(HWND hWnd, UINT uCmd);
__declspec(dllimport) BOOL WINAPI IsWindow(HWND hWnd);
__declspec(dllimport) BOOL WINAPI IsWindowVisible(HWND hWnd);
__declspec(dllimport) LONG WINAPI GetWindowLongA(HWND hWnd, int nIndex);
__declspec(dllimport) int WINAPI GetWindowTextA(HWND hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) int WINAPI GetWindowTextLengthA(HWND hWnd);
__declspec(dllimport) HWND WINAPI GetForegroundWindow(void);
__declspec(dllimport) BOOL WINAPI SetForegroundWindow(HWND hWnd);
__declspec(dllimport) BOOL WINAPI IsIconic(HWND hWnd);
__declspec(dllimport) DWORD WINAPI GetClassLongA(HWND hWnd, int nIndex);
__declspec(dllimport) DWORD WINAPI SetClassLongA(HWND hWnd, int nIndex, LONG dwNewLong);
__declspec(dllimport) BOOL WINAPI DestroyIcon(HICON hIcon);
__declspec(dllimport) HANDLE WINAPI CopyImage(HANDLE h, UINT type, int cx, int cy, UINT flags);
__declspec(dllimport) BOOL WINAPI DestroyCursor(HCURSOR hCursor);
__declspec(dllimport) BOOL WINAPI DrawIcon(HDC hDC, int X, int Y, HICON hIcon);

typedef struct
{
    BOOL fIcon;
    DWORD xHotspot;
    DWORD yHotspot;
    HGDIOBJ hbmMask;
    HGDIOBJ hbmColor;
} ICONINFO;

__declspec(dllimport) BOOL WINAPI GetIconInfo(HICON hIcon, ICONINFO *piconinfo);
__declspec(dllimport) HICON WINAPI CreateIconIndirect(const ICONINFO *piconinfo);
__declspec(dllimport) UINT WINAPI ExtractIconExA(const char *lpszFile, int nIconIndex,
                                                 HICON *phiconLarge, HICON *phiconSmall,
                                                 UINT nIcons);
__declspec(dllimport) BOOL WINAPI PostMessageA(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);
__declspec(dllimport) BOOL WINAPI TrackPopupMenu(HMENU hMenu, UINT uFlags, int x, int y,
                                                 int nReserved, HWND hWnd, const RECT *prcRect);
__declspec(dllimport) BOOL WINAPI DestroyMenu(HMENU hMenu);
__declspec(dllimport) HMENU WINAPI LoadMenuIndirectA(const void *lpMenuTemplate);
__declspec(dllimport) BOOL WINAPI SetMenu(HWND hWnd, HMENU hMenu);
__declspec(dllimport) HMENU WINAPI GetMenu(HWND hWnd);
__declspec(dllimport) HMENU WINAPI GetSubMenu(HMENU hMenu, int nPos);
__declspec(dllimport) BOOL WINAPI DrawMenuBar(HWND hWnd);
__declspec(dllimport) UINT WINAPI GetMenuItemID(HMENU hMenu, int nPos);
__declspec(dllimport) UINT WINAPI GetMenuState(HMENU hMenu, UINT uId, UINT uFlags);
__declspec(dllimport) int WINAPI GetMenuStringA(HMENU hMenu, UINT uIDItem, char *lpString,
                                                int cchMax, UINT flags);
__declspec(dllimport) HGDIOBJ WINAPI LoadBitmapA(HINSTANCE hInstance, const char *lpBitmapName);
__declspec(dllimport) BOOL WINAPI SetMenuDefaultItem(HMENU hMenu, UINT uItem, UINT fByPos);
typedef struct
{
    LONG bmType;
    LONG bmWidth;
    LONG bmHeight;
    LONG bmWidthBytes;
    WORD bmPlanes;
    WORD bmBitsPixel;
    void *bmBits;
} BITMAP;
__declspec(dllimport) HGDIOBJ WINAPI CreateBitmapIndirect(const BITMAP *lpbm);
__declspec(dllimport) int WINAPI GetObjectA(HGDIOBJ h, int c, void *pv);

#define LF_FACESIZE 32

typedef struct
{
    LONG lfHeight;
    LONG lfWidth;
    LONG lfEscapement;
    LONG lfOrientation;
    LONG lfWeight;
    BYTE lfItalic;
    BYTE lfUnderline;
    BYTE lfStrikeOut;
    BYTE lfCharSet;
    BYTE lfOutPrecision;
    BYTE lfClipPrecision;
    BYTE lfQuality;
    BYTE lfPitchAndFamily;
    char lfFaceName[LF_FACESIZE];
} LOGFONTA;

#define OBJ_PEN 1
#define OBJ_BRUSH 2
#define OBJ_PAL 5
#define OBJ_FONT 6
#define OBJ_BITMAP 7

typedef struct
{
    UINT lopnStyle;
    POINT lopnWidth;
    COLORREF lopnColor;
} LOGPEN;

typedef struct
{
    UINT lbStyle;
    COLORREF lbColor;
    LONG lbHatch;
} LOGBRUSH;

__declspec(dllimport) HGDIOBJ WINAPI CreateFontIndirectA(const LOGFONTA *lplf);
__declspec(dllimport) DWORD WINAPI GetObjectType(HGDIOBJ h);
__declspec(dllimport) HGDIOBJ WINAPI CreatePen(int iStyle, int cWidth, COLORREF color);
__declspec(dllimport) HGDIOBJ WINAPI CreateRectRgn(int x1, int y1, int x2, int y2);
__declspec(dllimport) int WINAPI SelectClipRgn(HDC hdc, HGDIOBJ hrgn);
__declspec(dllimport) BOOL WINAPI UnrealizeObject(HGDIOBJ h);
__declspec(dllimport) int WINAPI SaveDC(HDC hdc);
__declspec(dllimport) BOOL WINAPI RestoreDC(HDC hdc, int nSavedDC);
__declspec(dllimport) int WINAPI GetDeviceCaps(HDC hdc, int index);
__declspec(dllimport) COLORREF WINAPI GetBkColor(HDC hdc);
__declspec(dllimport) COLORREF WINAPI GetTextColor(HDC hdc);
__declspec(dllimport) int WINAPI GetBkMode(HDC hdc);
__declspec(dllimport) BOOL WINAPI KillTimer(HWND hWnd, UINT uIDEvent);
__declspec(dllimport) HWND WINAPI WindowFromPoint(POINT Point);
__declspec(dllimport) UINT WINAPI GetDoubleClickTime(void);
__declspec(dllimport) int WINAPI GetKeyboardType(int nTypeFlag);
__declspec(dllimport) DWORD WINAPI GetQueueStatus(UINT flags);
__declspec(dllimport) UINT WINAPI MapVirtualKeyA(UINT uCode, UINT uMapType);
__declspec(dllimport) int WINAPI GetKeyNameTextA(LONG lParam, char *lpString, int nSize);
__declspec(dllimport) int WINAPI ToAscii(UINT uVirtKey, UINT uScanCode, const BYTE *lpKeyState, WORD *lpChar,
                                          UINT uFlags);
__declspec(dllimport) HICON WINAPI CopyIcon(HICON hIcon);
__declspec(dllimport) BOOL WINAPI CloseWindow(HWND hWnd);
__declspec(dllimport) UINT WINAPI ArrangeIconicWindows(HWND hWnd);
__declspec(dllimport) BOOL WINAPI HiliteMenuItem(HWND hWnd, HMENU hMenu, UINT uIDHiliteItem, UINT uHilite);
__declspec(dllimport) BOOL WINAPI LockWindowUpdate(HWND hWndLock);
__declspec(dllimport) BOOL WINAPI SetDoubleClickTime(UINT uInterval);
__declspec(dllimport) BOOL WINAPI IsCharLowerA(char ch);
__declspec(dllimport) BOOL WINAPI IsCharAlphaA(char ch);
__declspec(dllimport) LONG WINAPI GetMessageExtraInfo(void);
__declspec(dllimport) DWORD WINAPI GetTickCount(void);
__declspec(dllimport) DWORD WINAPI GetProcessVersion(DWORD dwProcessId);
/* A LARGE_INTEGER, its low half first. */
__declspec(dllimport) BOOL WINAPI QueryPerformanceCounter(DWORD lpPerformanceCount[2]);
__declspec(dllimport) int WINAPI GetDateFormatA(DWORD Locale, DWORD dwFlags,
                                                const SYSTEMTIME *lpDate, const char *lpFormat,
                                                char *lpDateStr, int cchDate);
#define MDITILE_VERTICAL 0x0000U
#define MDITILE_HORIZONTAL 0x0001U
__declspec(dllimport) WORD WINAPI CascadeWindows(HWND hwndParent, UINT wHow, const RECT *lpRect,
                                                 UINT cKids, const HWND *lpKids);
__declspec(dllimport) WORD WINAPI TileWindows(HWND hwndParent, UINT wHow, const RECT *lpRect,
                                              UINT cKids, const HWND *lpKids);
__declspec(dllimport) BOOL WINAPI DrawFrameControl(HDC hdc, RECT *lprc, UINT uType, UINT uState);
__declspec(dllimport) BOOL WINAPI DrawIconEx(HDC hdc, int xLeft, int yTop, HICON hIcon, int cxWidth,
                                             int cyWidth, UINT istepIfAniCur,
                                             HBRUSH hbrFlickerFreeDraw, UINT diFlags);
__declspec(dllimport) int WINAPI DrawTextA(HDC hDC, const char *lpString, int nCount, RECT *lpRect,
                                           UINT uFormat);
__declspec(dllimport) BOOL WINAPI OffsetRect(RECT *lprc, int dx, int dy);
__declspec(dllimport) HBRUSH WINAPI GetSysColorBrush(int nIndex);
__declspec(dllimport) int WINAPI MessageBoxA(HWND hWnd, const char *lpText, const char *lpCaption,
                                             UINT uType);
__declspec(dllimport) int __cdecl wsprintfA(char *lpOut, const char *lpFmt, ...);
__declspec(dllimport) BOOL WINAPI SystemParametersInfoA(UINT uiAction, UINT uiParam, void *pvParam,
                                                        UINT fWinIni);
__declspec(dllimport) HGDIOBJ WINAPI SelectObject(HDC hdc, HGDIOBJ h);
__declspec(dllimport) int WINAPI SetBkMode(HDC hdc, int mode);
__declspec(dllimport) DWORD WINAPI SetTextColor(HDC hdc, DWORD color);
__declspec(dllimport) HGDIOBJ WINAPI CreateFontA(int cHeight, int cWidth, int cEscapement,
                                                 int cOrientation, int cWeight, DWORD bItalic,
                                                 DWORD bUnderline, DWORD bStrikeOut, DWORD iCharSet,
                                                 DWORD iOutPrecision, DWORD iClipPrecision,
                                                 DWORD iQuality, DWORD iPitchAndFamily,
                                                 const char *pszFaceName);

__declspec(dllimport) BOOL WINAPI CreateCaret(HWND hWnd, HANDLE hBitmap, int nWidth, int nHeight);
__declspec(dllimport) BOOL WINAPI DestroyCaret(void);
__declspec(dllimport) BOOL WINAPI SetCaretPos(int X, int Y);
__declspec(dllimport) BOOL WINAPI ShowCaret(HWND hWnd);
__declspec(dllimport) BOOL WINAPI HideCaret(HWND hWnd);

/* Files and folders, list boxes, menus and dialogs, as FILES.EXE first called them (ADR-190). */
#define MAX_PATH 260
#define FILE_ATTRIBUTE_DIRECTORY 0x00000010UL

typedef struct
{
    DWORD dwLowDateTime;
    DWORD dwHighDateTime;
} FILETIME;

typedef struct
{
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD dwReserved0;
    DWORD dwReserved1;
    char cFileName[MAX_PATH];
    char cAlternateFileName[14];
} WIN32_FIND_DATAA;

typedef struct
{
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD dwVolumeSerialNumber;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD nNumberOfLinks;
    DWORD nFileIndexHigh;
    DWORD nFileIndexLow;
} BY_HANDLE_FILE_INFORMATION;

__declspec(dllimport) char *WINAPI GetCommandLineA(void);
__declspec(dllimport) HANDLE WINAPI FindFirstFileA(const char *lpFileName,
                                                   WIN32_FIND_DATAA *lpFindFileData);
__declspec(dllimport) BOOL WINAPI FindNextFileA(HANDLE hFindFile, WIN32_FIND_DATAA *lpFindFileData);
__declspec(dllimport) BOOL WINAPI FindClose(HANDLE hFindFile);
__declspec(dllimport) DWORD WINAPI GetLogicalDrives(void);
__declspec(dllimport) BOOL WINAPI GetDiskFreeSpaceA(const char *lpRootPathName,
                                                    DWORD *lpSectorsPerCluster,
                                                    DWORD *lpBytesPerSector,
                                                    DWORD *lpNumberOfFreeClusters,
                                                    DWORD *lpTotalNumberOfClusters);
__declspec(dllimport) BOOL WINAPI CreateDirectoryA(const char *lpPathName, void *lpSecurity);
__declspec(dllimport) BOOL WINAPI RemoveDirectoryA(const char *lpPathName);
__declspec(dllimport) BOOL WINAPI MoveFileA(const char *lpExistingFileName,
                                            const char *lpNewFileName);
__declspec(dllimport) BOOL WINAPI DeleteFileA(const char *lpFileName);
__declspec(dllimport) BOOL WINAPI FileTimeToLocalFileTime(const FILETIME *lpFileTime,
                                                          FILETIME *lpLocalFileTime);
__declspec(dllimport) DWORD WINAPI SetFilePointer(HANDLE hFile, LONG lDistanceToMove,
                                                  LONG *lpDistanceToMoveHigh, DWORD dwMoveMethod);
__declspec(dllimport) BOOL WINAPI SetEndOfFile(HANDLE hFile);
__declspec(dllimport) BOOL WINAPI FlushFileBuffers(HANDLE hFile);
__declspec(dllimport) void WINAPI GetSystemTimeAsFileTime(FILETIME *lpSystemTimeAsFileTime);
__declspec(dllimport) BOOL WINAPI GetFileTime(HANDLE hFile, FILETIME *lpCreationTime,
                                              FILETIME *lpLastAccessTime,
                                              FILETIME *lpLastWriteTime);
__declspec(dllimport) BOOL WINAPI
GetFileInformationByHandle(HANDLE hFile, BY_HANDLE_FILE_INFORMATION *lpFileInformation);
__declspec(dllimport) BOOL WINAPI SetFileTime(HANDLE hFile, const FILETIME *lpCreationTime,
                                              const FILETIME *lpLastAccessTime,
                                              const FILETIME *lpLastWriteTime);
__declspec(dllimport) BOOL WINAPI LocalFileTimeToFileTime(const FILETIME *lpLocalFileTime,
                                                          FILETIME *lpFileTime);
__declspec(dllimport) BOOL WINAPI FileTimeToDosDateTime(const FILETIME *lpFileTime, WORD *lpFatDate,
                                                        WORD *lpFatTime);
__declspec(dllimport) BOOL WINAPI DosDateTimeToFileTime(WORD wFatDate, WORD wFatTime,
                                                        FILETIME *lpFileTime);
__declspec(dllimport) BOOL WINAPI SetFileAttributesA(const char *lpFileName,
                                                     DWORD dwFileAttributes);
__declspec(dllimport) UINT WINAPI GetWindowsDirectoryA(char *lpBuffer, UINT uSize);
__declspec(dllimport) UINT WINAPI GetSystemDirectoryA(char *lpBuffer, UINT uSize);
__declspec(dllimport) DWORD WINAPI GetProfileStringA(const char *lpAppName, const char *lpKeyName,
                                                     const char *lpDefault, char *lpReturnedString,
                                                     DWORD nSize);
__declspec(dllimport) UINT WINAPI GetProfileIntA(const char *lpAppName, const char *lpKeyName,
                                                 int nDefault);
__declspec(dllimport) UINT WINAPI GetPrivateProfileIntA(const char *lpAppName,
                                                        const char *lpKeyName, int nDefault,
                                                        const char *lpFileName);
__declspec(dllimport) BOOL WINAPI WriteProfileStringA(const char *lpAppName, const char *lpKeyName,
                                                      const char *lpString);
__declspec(dllimport) BOOL WINAPI WritePrivateProfileStringA(const char *lpAppName,
                                                             const char *lpKeyName,
                                                             const char *lpString,
                                                             const char *lpFileName);
__declspec(dllimport) BOOL WINAPI FileTimeToSystemTime(const FILETIME *lpFileTime,
                                                       SYSTEMTIME *lpSystemTime);
__declspec(dllimport) BOOL WINAPI SystemTimeToFileTime(const SYSTEMTIME *lpSystemTime,
                                                       FILETIME *lpFileTime);
__declspec(dllimport) int WINAPI lstrcmpiA(const char *lpString1, const char *lpString2);
__declspec(dllimport) char *WINAPI lstrcpyA(char *lpString1, const char *lpString2);
__declspec(dllimport) char *WINAPI lstrcatA(char *lpString1, const char *lpString2);
__declspec(dllimport) int WINAPI lstrlenA(const char *lpString);

#define WM_SIZE 0x0005
#define WM_SETREDRAW 0x000B
#define WM_VKEYTOITEM 0x002E
#define WM_INITDIALOG 0x0110
#define WM_COMMAND 0x0111
#define WS_EX_CLIENTEDGE 0x00000200UL
#define LBS_NOTIFY 0x0001UL
#define LBS_OWNERDRAWFIXED 0x0010UL
#define LBS_OWNERDRAWVARIABLE 0x0020UL
#define LBS_HASSTRINGS 0x0040UL
#define CBS_HASSTRINGS 0x0200UL
#define LBS_WANTKEYBOARDINPUT 0x0400UL
#define LBS_NOINTEGRALHEIGHT 0x0100UL
#define LB_ADDSTRING 0x0180
#define LB_RESETCONTENT 0x0184
#define LB_SETCURSEL 0x0186
#define LB_GETCURSEL 0x0188
#define LB_GETITEMDATA 0x0199
#define LBN_DBLCLK 2
#define EM_GETSEL 0x00B0
#define EM_SETSEL 0x00B1
#define IDOK 1
#define IDCANCEL 2
#define IDABORT 3
#define IDYES 6
#define MB_YESNO 0x0004U
#define MB_DEFBUTTON2 0x0100U
#define MB_ICONQUESTION 0x0020U
#define VK_BACK 0x08
#define VK_RETURN 0x0D
#define VK_DELETE 0x2E
#define DT_RIGHT 0x0002U
#define DT_CALCRECT 0x0400U
#define COLOR_WINDOW 5
#define COLOR_WINDOWTEXT 8
#define IMAGE_ICON 1
#define LR_SHARED 0x8000U

typedef BOOL(WINAPI *DLGPROC)(HWND, UINT, WPARAM, LPARAM);

#define DWL_DLGPROC 4
#define STM_SETICON 0x0170U

__declspec(dllimport) BOOL WINAPI IsDialogMessageA(HWND hDlg, MSG *lpMsg);
__declspec(dllimport) LONG WINAPI GetDialogBaseUnits(void);
__declspec(dllimport) BOOL WINAPI MapDialogRect(HWND hDlg, RECT *lpRect);
__declspec(dllimport) BOOL WINAPI CheckRadioButton(HWND hDlg, int nIDFirstButton, int nIDLastButton,
                                                   int nIDCheckButton);
__declspec(dllimport) HWND WINAPI GetNextDlgTabItem(HWND hDlg, HWND hCtl, BOOL bPrevious);
__declspec(dllimport) HWND WINAPI GetNextDlgGroupItem(HWND hDlg, HWND hCtl, BOOL bPrevious);

__declspec(dllimport) BOOL WINAPI MoveWindow(HWND hWnd, int X, int Y, int nWidth, int nHeight,
                                             BOOL bRepaint);
__declspec(dllimport) HWND WINAPI SetFocus(HWND hWnd);
__declspec(dllimport) HMENU WINAPI CreateMenu(void);
__declspec(dllimport) HANDLE WINAPI LoadImageA(HINSTANCE hInst, const char *name, UINT type, int cx,
                                               int cy, UINT fuLoad);
__declspec(dllimport) BOOL WINAPI InflateRect(RECT *lprc, int dx, int dy);
__declspec(dllimport) int WINAPI DialogBoxParamA(HINSTANCE hInstance, const char *lpTemplateName,
                                                 HWND hWndParent, DLGPROC lpDialogFunc,
                                                 LPARAM dwInitParam);
__declspec(dllimport) BOOL WINAPI EndDialog(HWND hDlg, int nResult);
__declspec(dllimport) UINT WINAPI GetDlgItemTextA(HWND hDlg, int nIDDlgItem, char *lpString,
                                                  int cchMax);
__declspec(dllimport) BOOL WINAPI SetDlgItemTextA(HWND hDlg, int nIDDlgItem, const char *lpString);
__declspec(dllimport) HWND WINAPI CreateDialogIndirectParamA(HINSTANCE hInstance,
                                                             const void *lpTemplate,
                                                             HWND hWndParent, DLGPROC lpDialogFunc,
                                                             LPARAM dwInitParam);
__declspec(dllimport) BOOL WINAPI IsWindowEnabled(HWND hWnd);
__declspec(dllimport) int WINAPI MapWindowPoints(HWND hWndFrom, HWND hWndTo, POINT *lpPoints,
                                                 UINT cPoints);
__declspec(dllimport) BOOL WINAPI RedrawWindow(HWND hWnd, const RECT *lprcUpdate, HANDLE hrgnUpdate,
                                               UINT flags);
#define RDW_UPDATENOW 0x0100U
#define RDW_ALLCHILDREN 0x0080U
#define RT_DIALOG MAKEINTRESOURCEA(5)
#define RT_RCDATA MAKEINTRESOURCEA(10)
__declspec(dllimport) LRESULT WINAPI SendDlgItemMessageA(HWND hDlg, int nIDDlgItem, UINT Msg,
                                                         WPARAM wParam, LPARAM lParam);
__declspec(dllimport) HINSTANCE WINAPI FindExecutableA(const char *lpFile, const char *lpDirectory,
                                                       char *lpResult);
__declspec(dllimport) HINSTANCE WINAPI ShellExecuteA(HWND hwnd, const char *lpOperation,
                                                     const char *lpFile, const char *lpParameters,
                                                     const char *lpDirectory, int nShowCmd);

/* INIT.EXE's: the registry kept on C: as REGEDIT4 files (ADR-192). */
#define CREATE_ALWAYS 2UL
#define FILE_ATTRIBUTE_NORMAL 0x00000080UL
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_PATH_NOT_FOUND 3UL
#define MEM_COMMIT 0x00001000UL
#define MEM_RESERVE 0x00002000UL
#define MEM_DECOMMIT 0x00004000UL
#define MEM_RELEASE 0x00008000UL
#define PAGE_NOACCESS 0x01UL
#define PAGE_READWRITE 0x04UL
#define PAGE_EXECUTE_READWRITE 0x40UL

/* As big as Windows 95's: what is in it is KERNEL32's. */
typedef struct
{
    DWORD reserved[6];
} CRITICAL_SECTION;

__declspec(dllimport) BOOL WINAPI WriteFile(HANDLE hFile, const void *lpBuffer,
                                            DWORD nNumberOfBytesToWrite,
                                            DWORD *lpNumberOfBytesWritten, void *lpOverlapped);
__declspec(dllimport) DWORD WINAPI GetFileSize(HANDLE hFile, DWORD *lpFileSizeHigh);
__declspec(dllimport) DWORD WINAPI GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) void *WINAPI VirtualAlloc(void *lpAddress, DWORD dwSize,
                                                DWORD flAllocationType, DWORD flProtect);
__declspec(dllimport) BOOL WINAPI VirtualFree(void *lpAddress, DWORD dwSize, DWORD dwFreeType);
__declspec(dllimport) void WINAPI InitializeCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void WINAPI EnterCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void WINAPI LeaveCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void WINAPI DeleteCriticalSection(CRITICAL_SECTION *lpCriticalSection);

typedef HANDLE HKEY;

#define HKEY_LOCAL_MACHINE ((HKEY) 0x80000002UL)
#define HKEY_USERS ((HKEY) 0x80000003UL)
#define HKEY_CURRENT_CONFIG ((HKEY) 0x80000005UL)

__declspec(dllimport) LONG WINAPI RegCreateKeyA(HKEY hKey, const char *lpSubKey, HKEY *phkResult);
__declspec(dllimport) LONG WINAPI RegOpenKeyA(HKEY hKey, const char *lpSubKey, HKEY *phkResult);
__declspec(dllimport) LONG WINAPI RegSetValueExA(HKEY hKey, const char *lpValueName, DWORD Reserved,
                                                 DWORD dwType, const BYTE *lpData, DWORD cbData);
__declspec(dllimport) LONG WINAPI RegDeleteKeyA(HKEY hKey, const char *lpSubKey);
__declspec(dllimport) LONG WINAPI RegDeleteValueA(HKEY hKey, const char *lpValueName);
__declspec(dllimport) LONG WINAPI RegCloseKey(HKEY hKey);
__declspec(dllimport) LONG WINAPI RegEnumKeyA(HKEY hKey, DWORD dwIndex, char *lpName,
                                              DWORD cchName);
__declspec(dllimport) LONG WINAPI RegEnumValueA(HKEY hKey, DWORD dwIndex, char *lpValueName,
                                                DWORD *lpcbValueName, DWORD *lpReserved,
                                                DWORD *lpType, BYTE *lpData, DWORD *lpcbData);
__declspec(dllimport) LONG WINAPI RegFlushKey(HKEY hKey);

/* COMDLG32.DLL's: the old-style Open box (ADR-209). */
#define LOWORD(l) ((WORD) ((DWORD) (l) & 0xFFFFU))
#define HIWORD(l) ((WORD) (((DWORD) (l) >> 16) & 0xFFFFU))
#define MAKELONG(a, b) ((LONG) (((WORD) (a)) | (((DWORD) ((WORD) (b))) << 16)))
#define MAKEWPARAM(l, h) ((WPARAM) MAKELONG(l, h))
#define MAKELPARAM(l, h) ((LPARAM) MAKELONG(l, h))
#define WM_SETREDRAW 0x000B
#define WM_SETTEXT 0x000C
#define WM_NCDESTROY 0x0082
#define WM_GETDLGCODE 0x0087
#define DLGC_WANTARROWS 0x0001
#define LB_ERR (-1)
#define LB_INSERTSTRING 0x0181
#define LB_GETTEXT 0x0189
#define LB_GETTEXTLEN 0x018A
#define LB_GETCOUNT 0x018B
#define LB_FINDSTRINGEXACT 0x01A2
#define LBN_SELCHANGE 1
#define CB_ERR (-1)
#define CB_GETCURSEL 0x0147
#define CB_GETLBTEXT 0x0148
#define CB_GETLBTEXTLEN 0x0149
#define CB_RESETCONTENT 0x014B
#define CB_GETITEMDATA 0x0150
#define CB_SETITEMDATA 0x0151
#define CB_FINDSTRING 0x014C
#define CBN_SELCHANGE 1
#define ODT_LISTBOX 2
#define ODT_COMBOBOX 3
#define ODS_FOCUS 0x0010U
#define ODS_COMBOBOXEDIT 0x1000U
#define BST_CHECKED 1U
#define MB_ICONEXCLAMATION 0x0030U
#define FILE_ATTRIBUTE_READONLY 0x00000001UL
#define FILE_ATTRIBUTE_HIDDEN 0x00000002UL
#define DRIVE_REMOVABLE 2U
#define DRIVE_FIXED 3U
#define DRIVE_REMOTE 4U
#define DRIVE_CDROM 5U
#define DRIVE_RAMDISK 6U

typedef struct
{
    LONG cx;
    LONG cy;
} SIZE;

__declspec(dllimport) BOOL WINAPI MoveToEx(HDC hdc, int x, int y, POINT *lppt);
__declspec(dllimport) BOOL WINAPI GetCurrentPositionEx(HDC hdc, POINT *lppt);
__declspec(dllimport) BOOL WINAPI LineTo(HDC hdc, int x, int y);
__declspec(dllimport) BOOL WINAPI ExtTextOutA(HDC hdc, int x, int y, UINT options,
                                              const RECT *lprect, const char *lpString, UINT c,
                                              const int *lpDx);
__declspec(dllimport) BOOL WINAPI GetTextExtentPointA(HDC hdc, const char *lpString, int c,
                                                      SIZE *lpsz);
__declspec(dllimport) int WINAPI GetTextFaceA(HDC hdc, int c, char *lpName);
__declspec(dllimport) WORD WINAPI GlobalDeleteAtom(WORD nAtom);
__declspec(dllimport) WORD WINAPI GlobalFindAtomA(const char *lpString);
__declspec(dllimport) int WINAPI SetScrollPos(HWND hWnd, int nBar, int nPos, BOOL bRedraw);
__declspec(dllimport) int WINAPI GetScrollPos(HWND hWnd, int nBar);
__declspec(dllimport) BOOL WINAPI SetScrollRange(HWND hWnd, int nBar, int nMinPos, int nMaxPos,
                                                 BOOL bRedraw);
__declspec(dllimport) BOOL WINAPI GetScrollRange(HWND hWnd, int nBar, int *lpMinPos, int *lpMaxPos);
__declspec(dllimport) BOOL WINAPI ShowScrollBar(HWND hWnd, int wBar, BOOL bShow);
__declspec(dllimport) HWND WINAPI GetLastActivePopup(HWND hWnd);
__declspec(dllimport) BOOL WINAPI UnregisterClassA(const char *lpClassName, HINSTANCE hInstance);
__declspec(dllimport) BOOL WINAPI WaitMessage(void);
__declspec(dllimport) BOOL WINAPI ScrollWindow(HWND hWnd, int XAmount, int YAmount,
                                               const RECT *lpRect, const RECT *lpClipRect);
__declspec(dllimport) BOOL WINAPI InsertMenuA(HMENU hMenu, UINT uPosition, UINT uFlags,
                                              UINT uIDNewItem, const char *lpNewItem);
__declspec(dllimport) BOOL WINAPI RemoveMenu(HMENU hMenu, UINT uPosition, UINT uFlags);
__declspec(dllimport) LONG WINAPI GetMenuCheckMarkDimensions(void);
__declspec(dllimport) BOOL WINAPI InvalidateRgn(HWND hWnd, HGDIOBJ hRgn, BOOL bErase);
__declspec(dllimport) BOOL WINAPI ValidateRgn(HWND hWnd, HGDIOBJ hRgn);
__declspec(dllimport) HWND WINAPI ChildWindowFromPoint(HWND hWndParent, POINT Point);
__declspec(dllimport) HWND WINAPI ChildWindowFromPointEx(HWND hWndParent, POINT Point, UINT uFlags);
__declspec(dllimport) BOOL WINAPI PatBlt(HDC hdc, int x, int y, int w, int h, DWORD rop);
__declspec(dllimport) BOOL WINAPI StretchBlt(HDC hdcDest, int xDest, int yDest, int wDest,
                                             int hDest, HDC hdcSrc, int xSrc, int ySrc, int wSrc,
                                             int hSrc, DWORD rop);
__declspec(dllimport) BOOL WINAPI Rectangle(HDC hdc, int left, int top, int right, int bottom);
__declspec(dllimport) BOOL WINAPI Ellipse(HDC hdc, int left, int top, int right, int bottom);
__declspec(dllimport) BOOL WINAPI RoundRect(HDC hdc, int left, int top, int right, int bottom,
                                            int width, int height);
__declspec(dllimport) BOOL WINAPI Polygon(HDC hdc, const POINT *apt, int cpt);
__declspec(dllimport) BOOL WINAPI Polyline(HDC hdc, const POINT *apt, int cpt);
__declspec(dllimport) int WINAPI SetROP2(HDC hdc, int rop2);
__declspec(dllimport) int WINAPI SetStretchBltMode(HDC hdc, int mode);
__declspec(dllimport) UINT WINAPI SetTextAlign(HDC hdc, UINT align);
__declspec(dllimport) UINT WINAPI GetTextAlign(HDC hdc);
__declspec(dllimport) COLORREF WINAPI GetNearestColor(HDC hdc, COLORREF color);
__declspec(dllimport) BOOL WINAPI ExtFloodFill(HDC hdc, int nXStart, int nYStart, COLORREF crColor,
                                               UINT fuFillType);
__declspec(dllimport) int WINAPI SetMapMode(HDC hdc, int mode);
__declspec(dllimport) int WINAPI GetMapMode(HDC hdc);
__declspec(dllimport) int WINAPI GetClipBox(HDC hdc, RECT *lprect);
__declspec(dllimport) int WINAPI IntersectClipRect(HDC hdc, int left, int top, int right,
                                                   int bottom);
__declspec(dllimport) int WINAPI ExcludeClipRect(HDC hdc, int left, int top, int right, int bottom);
__declspec(dllimport) BOOL WINAPI RectVisible(HDC hdc, const RECT *lprect);
__declspec(dllimport) BOOL WINAPI PtVisible(HDC hdc, int x, int y);
__declspec(dllimport) HGDIOBJ WINAPI CreateHatchBrush(int iHatch, COLORREF color);
__declspec(dllimport) int WINAPI MulDiv(int nNumber, int nNumerator, int nDenominator);

typedef struct
{
    LONG tmHeight;
    LONG tmAscent;
    LONG tmDescent;
    LONG tmInternalLeading;
    LONG tmExternalLeading;
    LONG tmAveCharWidth;
    LONG tmMaxCharWidth;
    LONG tmWeight;
    LONG tmOverhang;
    LONG tmDigitizedAspectX;
    LONG tmDigitizedAspectY;
    BYTE tmFirstChar;
    BYTE tmLastChar;
    BYTE tmDefaultChar;
    BYTE tmBreakChar;
    BYTE tmItalic;
    BYTE tmUnderlined;
    BYTE tmStruckOut;
    BYTE tmPitchAndFamily;
    BYTE tmCharSet;
} TEXTMETRICA;

__declspec(dllimport) HWND WINAPI GetDlgItem(HWND hDlg, int nIDDlgItem);
__declspec(dllimport) int WINAPI DialogBoxIndirectParamA(HINSTANCE hInstance,
                                                         const void *hDialogTemplate,
                                                         HWND hWndParent, DLGPROC lpDialogFunc,
                                                         LPARAM dwInitParam);
__declspec(dllimport) UINT WINAPI RegisterWindowMessageA(const char *lpString);
__declspec(dllimport) BOOL WINAPI EnableWindow(HWND hWnd, BOOL bEnable);
__declspec(dllimport) BOOL WINAPI CheckDlgButton(HWND hDlg, int nIDButton, UINT uCheck);
__declspec(dllimport) UINT WINAPI IsDlgButtonChecked(HWND hDlg, int nIDButton);
__declspec(dllimport) HWND WINAPI GetFocus(void);
__declspec(dllimport) HDC WINAPI GetDC(HWND hWnd);
__declspec(dllimport) HDC WINAPI GetWindowDC(HWND hWnd);
__declspec(dllimport) int WINAPI ReleaseDC(HWND hWnd, HDC hDC);
__declspec(dllimport) BOOL WINAPI DrawFocusRect(HDC hDC, const RECT *lprc);
__declspec(dllimport) int WINAPI GetLocaleInfoA(DWORD Locale, DWORD LCType, char *lpLCData,
                                                int cchData);
__declspec(dllimport) char *WINAPI CharLowerA(char *lpsz);
__declspec(dllimport) char *WINAPI CharUpperA(char *lpsz);
__declspec(dllimport) BOOL WINAPI TextOutA(HDC hdc, int x, int y, const char *lpString, int c);
__declspec(dllimport) BOOL WINAPI GetTextMetricsA(HDC hdc, TEXTMETRICA *lptm);
__declspec(dllimport) BOOL WINAPI GetTextExtentPoint32A(HDC hdc, const char *lpString, int c,
                                                        SIZE *psizl);
__declspec(dllimport) DWORD WINAPI GetCurrentDirectoryA(DWORD nBufferLength, char *lpBuffer);
__declspec(dllimport) DWORD WINAPI GetEnvironmentVariableA(const char *lpName, char *lpBuffer,
                                                           DWORD nSize);
__declspec(dllimport) BOOL WINAPI SetCurrentDirectoryA(const char *lpPathName);
__declspec(dllimport) UINT WINAPI GetDriveTypeA(const char *lpRootPathName);
__declspec(dllimport) BOOL WINAPI GetVolumeInformationA(
    const char *lpRootPathName, char *lpVolumeNameBuffer, DWORD nVolumeNameSize,
    DWORD *lpVolumeSerialNumber, DWORD *lpMaximumComponentLength, DWORD *lpFileSystemFlags,
    char *lpFileSystemNameBuffer, DWORD nFileSystemNameSize);
__declspec(dllimport) void WINAPI SetLastError(DWORD dwErrCode);
__declspec(dllimport) void *WINAPI GlobalLock(HANDLE hMem);
__declspec(dllimport) BOOL WINAPI GlobalUnlock(HANDLE hMem);
__declspec(dllimport) DWORD WINAPI GetCurrentThreadId(void);
__declspec(dllimport) HANDLE WINAPI GetCurrentThread(void);
#define THREAD_PRIORITY_TIME_CRITICAL 15
__declspec(dllimport) BOOL WINAPI SetThreadPriority(HANDLE hThread, int nPriority);
__declspec(dllimport) BOOL WINAPI IsBadReadPtr(const void *lp, UINT ucb);
__declspec(dllimport) BOOL WINAPI IsBadWritePtr(void *lp, UINT ucb);
__declspec(dllimport) BOOL WINAPI IsBadCodePtr(const void *lpfn);
__declspec(dllimport) char *WINAPI lstrcpynA(char *lpString1, const char *lpString2,
                                             int iMaxLength);
__declspec(dllimport) DWORD WINAPI GetFullPathNameA(const char *lpFileName, DWORD nBufferLength,
                                                    char *lpBuffer, char **lpFilePart);

/* What the views library (programs/views) calls beside the rest (ADR-219). */
__declspec(dllimport) BOOL WINAPI SetCursorPos(int X, int Y);
__declspec(dllimport) BOOL WINAPI PeekMessageA(MSG *lpMsg, HWND hWnd, UINT wMsgFilterMin,
                                               UINT wMsgFilterMax, UINT wRemoveMsg);
__declspec(dllimport) DWORD WINAPI GetPixel(HDC hdc, int x, int y);
__declspec(dllimport) DWORD WINAPI SetPixel(HDC hdc, int x, int y, DWORD color);
__declspec(dllimport) HDC WINAPI CreateCompatibleDC(HDC hdc);
__declspec(dllimport) HGDIOBJ WINAPI CreateCompatibleBitmap(HDC hdc, int cx, int cy);
__declspec(dllimport) BOOL WINAPI DeleteDC(HDC hdc);
__declspec(dllimport) BOOL WINAPI DeleteObject(HGDIOBJ ho);
__declspec(dllimport) HBRUSH WINAPI CreateSolidBrush(DWORD color);
__declspec(dllimport) HBRUSH WINAPI CreatePatternBrush(HGDIOBJ hbm);
__declspec(dllimport) DWORD WINAPI SetBkColor(HDC hdc, DWORD color);
__declspec(dllimport) LONG WINAPI SetWindowLongA(HWND hWnd, int nIndex, LONG dwNewLong);
__declspec(dllimport) HWND WINAPI GetParent(HWND hWnd);
__declspec(dllimport) int WINAPI GetDlgCtrlID(HWND hWnd);
__declspec(dllimport) HWND WINAPI SetCapture(HWND hWnd);
__declspec(dllimport) BOOL WINAPI ReleaseCapture(void);
__declspec(dllimport) DWORD WINAPI GetWindowThreadProcessId(HWND hWnd, DWORD *lpdwProcessId);
__declspec(dllimport) DWORD WINAPI GetCurrentProcessId(void);
__declspec(dllimport) HANDLE WINAPI GetCurrentProcess(void);
typedef struct
{
    DWORD nLength;
    void *lpSecurityDescriptor;
    BOOL bInheritHandle;
} SECURITY_ATTRIBUTES;
#define DUPLICATE_SAME_ACCESS 0x00000002UL
__declspec(dllimport) BOOL WINAPI DuplicateHandle(HANDLE hSourceProcessHandle, HANDLE hSourceHandle,
                                                  HANDLE hTargetProcessHandle,
                                                  HANDLE *lpTargetHandle, DWORD dwDesiredAccess,
                                                  BOOL bInheritHandle, DWORD dwOptions);
__declspec(dllimport) HCURSOR WINAPI SetCursor(HCURSOR hCursor);
__declspec(dllimport) HCURSOR WINAPI GetCursor(void);
__declspec(dllimport) HWND WINAPI GetCapture(void);
__declspec(dllimport) BOOL WINAPI ScreenToClient(HWND hWnd, POINT *lpPoint);
__declspec(dllimport) BOOL WINAPI ClientToScreen(HWND hWnd, POINT *lpPoint);
__declspec(dllimport) int WINAPI GetSystemMetrics(int nIndex);
__declspec(dllimport) short WINAPI GetKeyState(int nVirtKey);

__declspec(dllimport) UINT WINAPI WinExec(const char *lpCmdLine, UINT uCmdShow);
/* SHELL32's #181, by its ordinal only, as Windows 95 exports it (ADR-216). */
__declspec(dllimport) LONG WINAPI RegisterShellHook(HWND hwnd, DWORD fn);

__declspec(dllimport) BOOL WINAPI GetCursorPos(POINT *lpPoint);
__declspec(dllimport) BOOL WINAPI WinHelpA(HWND hWndMain, const char *lpszHelp, UINT uCommand,
                                           DWORD dwData);
__declspec(dllimport) BOOL WINAPI BitBlt(HDC hdc, int x, int y, int cx, int cy, HDC hdcSrc, int x1,
                                         int y1, DWORD rop);
/* SHELL32's Run box (#61) and Shut Down box (#60), by their ordinals only, as Windows 95's. */
__declspec(dllimport) void WINAPI RunFileDlg(HWND hwndOwner, HICON hIcon, const char *lpszDir,
                                             const char *lpszTitle, const char *lpszDescription,
                                             UINT uFlags);
__declspec(dllimport) void WINAPI ExitWindowsDialog(HWND hwndOwner);

#define COLOR_BTNSHADOW 16
#define SPI_GETWORKAREA 48U
#define COLOR_GRAYTEXT 17
#define COLOR_BTNHIGHLIGHT 20

#define WM_COPYDATA 0x004AU
#define WM_SETTINGCHANGE 0x001AU

/* What WM_COPYDATA's lParam points at. */
typedef struct
{
    DWORD dwData;
    DWORD cbData;
    void *lpData;
} COPYDATASTRUCT;

#define WM_NOTIFY 0x004EU

/* What WM_NOTIFY's lParam points at: who tells, and what. */
typedef struct
{
    HWND hwndFrom;
    UINT idFrom;
    UINT code;
} NMHDR;

#define NM_CLICK ((UINT) - 2)
#define NM_DBLCLK ((UINT) - 3)
#define NM_RETURN ((UINT) - 4)
#define NM_RCLICK ((UINT) - 5)

/* The process heap, for what a program keeps that grows. */
__declspec(dllimport) HANDLE WINAPI GetProcessHeap(void);
__declspec(dllimport) void *WINAPI HeapAlloc(HANDLE hHeap, DWORD dwFlags, DWORD dwBytes);
__declspec(dllimport) void *WINAPI HeapReAlloc(HANDLE hHeap, DWORD dwFlags, void *lpMem,
                                               DWORD dwBytes);
__declspec(dllimport) BOOL WINAPI HeapFree(HANDLE hHeap, DWORD dwFlags, void *lpMem);
__declspec(dllimport) DWORD WINAPI HeapSize(HANDLE hHeap, DWORD dwFlags, const void *lpMem);

/* A DLL's own word per thread. */
#define TLS_OUT_OF_INDEXES 0xFFFFFFFFUL
__declspec(dllimport) DWORD WINAPI TlsAlloc(void);
__declspec(dllimport) void *WINAPI TlsGetValue(DWORD dwTlsIndex);
__declspec(dllimport) BOOL WINAPI TlsSetValue(DWORD dwTlsIndex, void *lpTlsValue);
__declspec(dllimport) BOOL WINAPI TlsFree(DWORD dwTlsIndex);

#define DLL_PROCESS_DETACH 0UL
#define DLL_PROCESS_ATTACH 1UL
#define DLL_THREAD_DETACH 3UL

/* Scroll bars of a window's own. */
typedef struct
{
    UINT cbSize;
    UINT fMask;
    int nMin;
    int nMax;
    UINT nPage;
    int nPos;
    int nTrackPos;
} SCROLLINFO;

#define SB_HORZ 0
#define SB_VERT 1
#define SB_LINEUP 0
#define SB_LINEDOWN 1
#define SB_PAGEUP 2
#define SB_PAGEDOWN 3
#define SB_THUMBPOSITION 4
#define SB_THUMBTRACK 5
#define SB_TOP 6
#define SB_BOTTOM 7
#define SIF_RANGE 0x0001U
#define SIF_PAGE 0x0002U
#define SIF_POS 0x0004U
#define SIF_TRACKPOS 0x0010U
#define SIF_ALL 0x0017U
#define WM_VSCROLL 0x0115
#define WS_VSCROLL 0x00200000UL

__declspec(dllimport) int WINAPI SetScrollInfo(HWND hwnd, int fnBar, const SCROLLINFO *lpsi,
                                               BOOL fRedraw);
__declspec(dllimport) BOOL WINAPI GetScrollInfo(HWND hwnd, int fnBar, SCROLLINFO *lpsi);

#define GWL_WNDPROC (-4)
#define GWL_HWNDPARENT (-8)
#define GWL_ID (-12)

__declspec(dllimport) BOOL WINAPI GetClassInfoA(HINSTANCE hInstance, const char *lpClassName,
                                                WNDCLASSA *lpWndClass);
__declspec(dllimport) int WINAPI GetClassNameA(HWND hWnd, char *lpClassName, int nMaxCount);
__declspec(dllimport) WORD WINAPI GetWindowWord(HWND hWnd, int nIndex);
__declspec(dllimport) WORD WINAPI SetWindowWord(HWND hWnd, int nIndex, WORD wNewWord);
__declspec(dllimport) BOOL WINAPI IsRectEmpty(const RECT *lprc);
__declspec(dllimport) BOOL WINAPI IntersectRect(RECT *lprcDst, const RECT *lprcSrc1,
                                                const RECT *lprcSrc2);
__declspec(dllimport) BOOL WINAPI UnionRect(RECT *lprcDst, const RECT *lprcSrc1,
                                            const RECT *lprcSrc2);
__declspec(dllimport) BOOL WINAPI SubtractRect(RECT *lprcDst, const RECT *lprcSrc1,
                                               const RECT *lprcSrc2);
__declspec(dllimport) BOOL WINAPI EqualRect(const RECT *lprc1, const RECT *lprc2);
__declspec(dllimport) HWND WINAPI FindWindowA(const char *lpClassName, const char *lpWindowName);
__declspec(dllimport) HWND WINAPI FindWindowExA(HWND hwndParent, HWND hwndChildAfter,
                                                const char *lpszClass, const char *lpszWindow);
__declspec(dllimport) HWND WINAPI SetParent(HWND hWndChild, HWND hWndNewParent);
__declspec(dllimport) BOOL WINAPI IsZoomed(HWND hWnd);
__declspec(dllimport) BOOL WINAPI IsChild(HWND hWndParent, HWND hWnd);
__declspec(dllimport) BOOL WINAPI BringWindowToTop(HWND hWnd);
__declspec(dllimport) HWND WINAPI GetActiveWindow(void);
__declspec(dllimport) HWND WINAPI SetActiveWindow(HWND hWnd);
__declspec(dllimport) HWND WINAPI GetDesktopWindow(void);
__declspec(dllimport) HWND WINAPI GetTopWindow(HWND hWnd);
__declspec(dllimport) BOOL WINAPI MessageBeep(UINT uType);
#define WM_CHAR 0x0102
#define VK_ESCAPE 0x1B
#define EN_CHANGE 0x0300

__declspec(dllimport) LRESULT WINAPI CallWindowProcA(WNDPROC lpPrevWndFunc, HWND hWnd, UINT Msg,
                                                     WPARAM wParam, LPARAM lParam);

#define VK_F2 0x71
#define CREATE_NEW 1

/* SHELL32's file calls, as Windows 95 exports them. */
typedef struct
{
    HICON hIcon;
    int iIcon;
    DWORD dwAttributes;
    char szDisplayName[MAX_PATH];
    char szTypeName[80];
} SHFILEINFOA;

#define SHGFI_ICON 0x0100U
#define SHGFI_DISPLAYNAME 0x0200U
#define SHGFI_TYPENAME 0x0400U
#define SHGFI_LARGEICON 0x0000U

/* SHFILEOPSTRUCTA, which Windows 95 reads packed into 30 bytes. */
#pragma pack(push, 1)
typedef struct
{
    HWND hwnd;
    UINT wFunc;
    const char *pFrom;
    const char *pTo;
    WORD fFlags;
    BOOL fAnyOperationsAborted;
    void *hNameMappings;
    const char *lpszProgressTitle;
} SHFILEOPSTRUCTA;
#pragma pack(pop)

#define FO_DELETE 3U
#define FOF_ALLOWUNDO 0x0040U

#define CSIDL_DESKTOPDIRECTORY 0x0010

__declspec(dllimport) void WINAPI SHAddToRecentDocs(UINT uFlags, const void *pv);

/* ChooseColorA's box: its window's state as a property, its numbers and its grids. */

#define RGB(r, g, b)                                                                               \
    ((COLORREF) (((BYTE) (r)) | ((WORD) ((BYTE) (g)) << 8) | (((DWORD) (BYTE) (b)) << 16)))
#define GetRValue(rgb) ((BYTE) (rgb))
#define GetGValue(rgb) ((BYTE) (((WORD) (rgb)) >> 8))
#define GetBValue(rgb) ((BYTE) ((rgb) >> 16))

__declspec(dllimport) BOOL WINAPI SetPropA(HWND hWnd, const char *lpString, HANDLE hData);
__declspec(dllimport) HANDLE WINAPI GetPropA(HWND hWnd, const char *lpString);
__declspec(dllimport) HANDLE WINAPI RemovePropA(HWND hWnd, const char *lpString);
typedef BOOL(WINAPI *PROPENUMPROCEXA)(HWND hWnd, char *lpszString, HANDLE hData, DWORD dwData);
__declspec(dllimport) int WINAPI EnumPropsExA(HWND hWnd, PROPENUMPROCEXA lpEnumFunc, LPARAM lParam);
__declspec(dllimport) LRESULT WINAPI DefDlgProcA(HWND hDlg, UINT Msg, WPARAM wParam, LPARAM lParam);
__declspec(dllimport) BOOL WINAPI SetDlgItemInt(HWND hDlg, int nIDDlgItem, UINT uValue,
                                                BOOL bSigned);
__declspec(dllimport) UINT WINAPI GetDlgItemInt(HWND hDlg, int nIDDlgItem, BOOL *lpTranslated,
                                                BOOL bSigned);
__declspec(dllimport) BOOL WINAPI PtInRect(const RECT *lprc, POINT pt);
__declspec(dllimport) int WINAPI FrameRect(HDC hDC, const RECT *lprc, HBRUSH hbr);
__declspec(dllimport) BOOL WINAPI ValidateRect(HWND hWnd, const RECT *lpRect);
__declspec(dllimport) BOOL WINAPI GetUpdateRect(HWND hWnd, RECT *lpRect, BOOL bErase);
__declspec(dllimport) BOOL WINAPI InvertRect(HDC hDC, const RECT *lprc);

/* The message filters COMDLG32's Open box watches F4 with. */
typedef HANDLE HHOOK;
typedef LRESULT(WINAPI *HOOKPROC)(int code, WPARAM wParam, LPARAM lParam);

__declspec(dllimport) HHOOK WINAPI SetWindowsHookExA(int idHook, HOOKPROC lpfn, HINSTANCE hmod,
                                                     DWORD dwThreadId);
__declspec(dllimport) BOOL WINAPI UnhookWindowsHookEx(HHOOK hhk);
__declspec(dllimport) LRESULT WINAPI CallNextHookEx(HHOOK hhk, int nCode, WPARAM wParam,
                                                    LPARAM lParam);
__declspec(dllimport) void *WINAPI ILCreateFromPath(const char *pszPath);
__declspec(dllimport) DWORD WINAPI SHGetFileInfoA(const char *pszPath, DWORD dwFileAttributes,
                                                  SHFILEINFOA *psfi, UINT cbFileInfo, UINT uFlags);
__declspec(dllimport) int WINAPI SHFileOperationA(SHFILEOPSTRUCTA *lpFileOp);
__declspec(dllimport) LONG WINAPI SHGetSpecialFolderLocation(HWND hwndOwner, int nFolder,
                                                             void **ppidl);
__declspec(dllimport) BOOL WINAPI SHGetPathFromIDListA(const void *pidl, char *pszPath);
__declspec(dllimport) void WINAPI SHFree(void *pv);

/* What the folder windows add (ADR-227). */
#define WM_CREATE 0x0001U
#define GWL_STYLE (-16)
#define SHGFI_SMALLICON 0x0001U
#define SHGFI_ICONLOCATION 0x1000U
#define SHGFI_OPENICON 0x0002U
#define SHGFI_USEFILEATTRIBUTES 0x0010U
#define QS_KEY 0x0001U
#define QS_MOUSEBUTTON 0x0004U
#define QS_SENDMESSAGE 0x0040U
#define WAIT_OBJECT_0 0x00000000UL
#define PM_NOREMOVE 0x0000U
#define PM_NOYIELD 0x0002U
#define MF_ENABLED 0x0000U
#define MF_BYPOSITION 0x0400U
#define WM_INITMENUPOPUP 0x0117U
#define WM_MENUSELECT 0x011FU
#define WM_EXITMENULOOP 0x0212U
#define HELP_FINDER 0x000BU
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_CAPITAL 0x14
#define VK_SPACE 0x20
#define VK_SNAPSHOT 0x2C
#define VK_NUMLOCK 0x90
#define VK_SCROLL 0x91
#define MB_OKCANCEL 0x0001U

/* What WM_CREATE's lParam points at. */
typedef struct
{
    void *lpCreateParams;
    HINSTANCE hInstance;
    HMENU hMenu;
    HWND hwndParent;
    int cy;
    int cx;
    int y;
    int x;
    LONG style;
    const char *lpszName;
    const char *lpszClass;
    DWORD dwExStyle;
} CREATESTRUCTA;

/* Program Manager's DDE, which the shell serves (ADR-230). */
#define WM_DDE_INITIATE 0x03E0U
#define WM_DDE_TERMINATE 0x03E1U
#define WM_DDE_ACK 0x03E4U
#define WM_DDE_DATA 0x03E5U
#define WM_DDE_REQUEST 0x03E6U
#define WM_DDE_EXECUTE 0x03E8U
#define DDE_FACK 0x8000U
#define GMEM_MOVEABLE 0x0002U
#define GMEM_DDESHARE 0x2000U
#define CF_TEXT 1U
#define SW_MINIMIZE 6
#define SW_SHOWMINNOACTIVE 7

__declspec(dllimport) HANDLE WINAPI GlobalAlloc(UINT uFlags, DWORD dwBytes);
__declspec(dllimport) WORD WINAPI GlobalAddAtomA(const char *lpString);
__declspec(dllimport) BOOL WINAPI InitAtomTable(DWORD nSize);
__declspec(dllimport) WORD WINAPI AddAtomA(const char *lpString);
__declspec(dllimport) WORD WINAPI FindAtomA(const char *lpString);
__declspec(dllimport) WORD WINAPI DeleteAtom(WORD nAtom);
__declspec(dllimport) UINT WINAPI GetAtomNameA(WORD nAtom, char *lpBuffer, int nSize);
__declspec(dllimport) UINT WINAPI GlobalGetAtomNameA(WORD nAtom, char *lpBuffer, int nSize);
__declspec(dllimport) LPARAM WINAPI PackDDElParam(UINT msg, UINT uiLo, UINT uiHi);

/* What keeps the folder windows and the desktop current (ADR-227). */
#define FILE_NOTIFY_CHANGE_FILE_NAME 0x00000001UL
#define FILE_NOTIFY_CHANGE_DIR_NAME 0x00000002UL
#define QS_ALLINPUT 0x00FFU
#define WAIT_FAILED 0xFFFFFFFFUL
#define PM_REMOVE 0x0001U
#define WM_QUIT 0x0012U
#define VK_F5 0x74

__declspec(dllimport) HANDLE WINAPI FindFirstChangeNotificationA(const char *lpPathName,
                                                                 BOOL bWatchSubtree,
                                                                 DWORD dwNotifyFilter);
__declspec(dllimport) BOOL WINAPI FindNextChangeNotification(HANDLE hChangeHandle);
__declspec(dllimport) BOOL WINAPI FindCloseChangeNotification(HANDLE hChangeHandle);
__declspec(dllimport) DWORD WINAPI WaitForMultipleObjects(DWORD nCount, const HANDLE *lpHandles,
                                                          BOOL bWaitAll, DWORD dwMilliseconds);

/* GetDiskFreeSpaceExA's counts, low half first. */
typedef struct
{
    DWORD LowPart;
    DWORD HighPart;
} ULARGE_INTEGER;

__declspec(dllimport) DWORD WINAPI GetShortPathNameA(const char *lpszLongPath, char *lpszShortPath,
                                                     DWORD cchBuffer);
__declspec(dllimport) HANDLE WINAPI CreateEventA(void *lpEventAttributes, BOOL bManualReset,
                                                 BOOL bInitialState, const char *lpName);
__declspec(dllimport) HANDLE WINAPI OpenEventA(DWORD dwDesiredAccess, BOOL bInheritHandle,
                                               const char *lpName);
__declspec(dllimport) BOOL WINAPI SetEvent(HANDLE hEvent);
__declspec(dllimport) BOOL WINAPI ResetEvent(HANDLE hEvent);

#define EVENT_MODIFY_STATE 0x00000002UL
#define SYNCHRONIZE 0x00100000UL
__declspec(dllimport) BOOL WINAPI GetDiskFreeSpaceExA(const char *lpDirectoryName,
                                                      ULARGE_INTEGER *lpFreeBytesAvailableToCaller,
                                                      ULARGE_INTEGER *lpTotalNumberOfBytes,
                                                      ULARGE_INTEGER *lpTotalNumberOfFreeBytes);
__declspec(dllimport) DWORD WINAPI WaitForInputIdle(HANDLE hProcess, DWORD dwMilliseconds);
__declspec(dllimport) DWORD WINAPI MsgWaitForMultipleObjects(DWORD nCount, const HANDLE *pHandles,
                                                             BOOL fWaitAll, DWORD dwMilliseconds,
                                                             DWORD dwWakeMask);
__declspec(dllimport) BOOL WINAPI CheckMenuRadioItem(HMENU hmenu, UINT idFirst, UINT idLast,
                                                     UINT idCheck, UINT uFlags);
__declspec(dllimport) BOOL WINAPI EnableMenuItem(HMENU hMenu, UINT uIDEnableItem, UINT uEnable);
__declspec(dllimport) int WINAPI GetMenuItemCount(HMENU hMenu);
__declspec(dllimport) BOOL WINAPI DeleteMenu(HMENU hMenu, UINT uPosition, UINT uFlags);
__declspec(dllimport) int WINAPI ShellAboutA(HWND hWnd, const char *szApp, const char *szOtherStuff,
                                             HICON hIcon);

/* What the folder windows keep of themselves (streams.c). */
#define HKEY_CURRENT_USER ((HKEY) 0x80000001UL)
#define SW_SHOWMINIMIZED 2
#define SW_SHOWMAXIMIZED 3

typedef struct
{
    UINT length;
    UINT flags;
    UINT showCmd;
    POINT ptMinPosition;
    POINT ptMaxPosition;
    RECT rcNormalPosition;
} WINDOWPLACEMENT;

__declspec(dllimport) LONG WINAPI RegQueryValueExA(HKEY hKey, const char *lpValueName,
                                                   DWORD *lpReserved, DWORD *lpType, BYTE *lpData,
                                                   DWORD *lpcbData);
__declspec(dllimport) BOOL WINAPI GetWindowPlacement(HWND hWnd, WINDOWPLACEMENT *lpwndpl);
__declspec(dllimport) BOOL WINAPI SetWindowPlacement(HWND hWnd, const WINDOWPLACEMENT *lpwndpl);
__declspec(dllimport) BOOL WINAPI EnableScrollBar(HWND hWnd, UINT wSBflags, UINT wArrows);

/* The blocks OLE32's streams and lock bytes keep their bytes in. */
#define GMEM_SHARE 0x2000U
__declspec(dllimport) HANDLE WINAPI GlobalReAlloc(HANDLE hMem, DWORD dwBytes, UINT uFlags);
__declspec(dllimport) DWORD WINAPI GlobalSize(HANDLE hMem);
__declspec(dllimport) HANDLE WINAPI GlobalFree(HANDLE hMem);

/* What OLE32's data objects and clipboard handle. */
#define CF_BITMAP 2U
#define CF_METAFILEPICT 3U
#define CF_DIB 8U
#define CF_PALETTE 9U
#define CF_ENHMETAFILE 14U
#define WM_DESTROYCLIPBOARD 0x0307U
#define SRCCOPY 0x00CC0020UL
#define SRCAND 0x008800C6UL
#define SRCINVERT 0x00660046UL
__declspec(dllimport) HANDLE WINAPI CreateBitmap(int nWidth, int nHeight, UINT nPlanes,
                                                 UINT nBitCount, const void *lpBits);
__declspec(dllimport) UINT WINAPI GetPaletteEntries(HANDLE hpal, UINT iStart, UINT cEntries,
                                                    void *pPalEntries);
__declspec(dllimport) UINT WINAPI SetPaletteEntries(HANDLE hpal, UINT iStart, UINT cEntries, const void *lppe);
__declspec(dllimport) BOOL WINAPI AnimatePalette(HANDLE hpal, UINT iStartIndex, UINT cEntries, const void *ppe);
__declspec(dllimport) BOOL WINAPI ResizePalette(HANDLE hpal, UINT nEntries);
__declspec(dllimport) UINT WINAPI SetSystemPaletteUse(HDC hdc, UINT uUsage);
__declspec(dllimport) UINT WINAPI GetSystemPaletteUse(HDC hdc);
__declspec(dllimport) HBRUSH WINAPI CreateDIBPatternBrushPt(const void *lpPackedDIB, UINT iUsage);
__declspec(dllimport) BOOL WINAPI GetBrushOrgEx(HDC hdc, POINT *lppt);
__declspec(dllimport) BOOL WINAPI SetTextJustification(HDC hdc, int nBreakExtra, int nBreakCount);
__declspec(dllimport) int WINAPI SetTextCharacterExtra(HDC hdc, int nCharExtra);
__declspec(dllimport) HANDLE WINAPI CreatePalette(const void *plpal);
__declspec(dllimport) UINT WINAPI GetNearestPaletteIndex(HANDLE hpal, COLORREF color);
__declspec(dllimport) UINT WINAPI GetSystemPaletteEntries(HDC hdc, UINT iStart, UINT cEntries,
                                                          void *pPalEntries);
__declspec(dllimport) HANDLE WINAPI SelectPalette(HDC hdc, HANDLE hPal, BOOL bForceBkgd);
__declspec(dllimport) UINT WINAPI RealizePalette(HDC hdc);
__declspec(dllimport) HGDIOBJ WINAPI CreateDIBitmap(HDC hdc, const BITMAPINFOHEADER *pbmih,
                                                    DWORD flInit, const void *pjBits,
                                                    const BITMAPINFO *pbmi, UINT iUsage);

/* A metafile picture's block: its mapping mode, its size, and the metafile. */
typedef struct
{
    LONG mm;
    LONG xExt;
    LONG yExt;
    HANDLE hMF;
} METAFILEPICT;
__declspec(dllimport) HANDLE WINAPI CopyMetaFileA(HANDLE hmfSrc, const char *lpszFile);
__declspec(dllimport) BOOL WINAPI DeleteMetaFile(HANDLE hmf);
__declspec(dllimport) BOOL WINAPI OpenClipboard(HWND hWndNewOwner);
__declspec(dllimport) BOOL WINAPI CloseClipboard(void);
__declspec(dllimport) BOOL WINAPI EmptyClipboard(void);
__declspec(dllimport) HANDLE WINAPI SetClipboardData(UINT uFormat, HANDLE hMem);
__declspec(dllimport) HANDLE WINAPI GetClipboardData(UINT uFormat);
__declspec(dllimport) UINT WINAPI EnumClipboardFormats(UINT format);
__declspec(dllimport) int WINAPI CountClipboardFormats(void);
__declspec(dllimport) BOOL WINAPI IsClipboardFormatAvailable(UINT format);
__declspec(dllimport) UINT WINAPI RegisterClipboardFormatA(const char *lpszFormat);
__declspec(dllimport) HWND WINAPI GetClipboardOwner(void);

/* What our OLE32.DLL keeps of classes, in the registry, and its wide strings. */
#define HKEY_CLASSES_ROOT ((HKEY) 0x80000000UL)
#define ERROR_SUCCESS 0L
#define ERROR_MORE_DATA 234L
#define REG_SZ 1UL
#define CP_ACP 0U
__declspec(dllimport) LONG WINAPI RegQueryValueA(HKEY hKey, const char *lpSubKey, char *lpValue,
                                                 LONG *lpcbValue);
__declspec(dllimport) LONG WINAPI RegSetValueA(HKEY hKey, const char *lpSubKey, DWORD dwType,
                                               const char *lpData, DWORD cbData);
__declspec(dllimport) int WINAPI MultiByteToWideChar(UINT CodePage, DWORD dwFlags,
                                                     const char *lpMultiByteStr, int cbMultiByte,
                                                     unsigned short *lpWideCharStr,
                                                     int cchWideChar);
__declspec(dllimport) int WINAPI WideCharToMultiByte(UINT CodePage, DWORD dwFlags,
                                                     const unsigned short *lpWideCharStr,
                                                     int cchWideChar, char *lpMultiByteStr,
                                                     int cbMultiByte, const char *lpDefaultChar,
                                                     BOOL *lpUsedDefaultChar);

/* Memory two of our programs share, and what DOSVIEW.EXE shows of it. */
#define FILE_MAP_WRITE 0x0002UL
#define FILE_MAP_READ 0x0004UL
#define STARTF_FORCEOFFFEEDBACK 0x00000080
#define SYNCHRONIZE 0x00100000UL
__declspec(dllimport) HANDLE WINAPI CreateFileMappingA(HANDLE hFile, void *lpFileMappingAttributes,
                                                       DWORD flProtect, DWORD dwMaximumSizeHigh,
                                                       DWORD dwMaximumSizeLow, const char *lpName);
__declspec(dllimport) HANDLE WINAPI OpenFileMappingA(DWORD dwDesiredAccess, BOOL bInheritHandle,
                                                     const char *lpName);
__declspec(dllimport) void *WINAPI MapViewOfFile(HANDLE hFileMappingObject, DWORD dwDesiredAccess,
                                                 DWORD dwFileOffsetHigh, DWORD dwFileOffsetLow,
                                                 DWORD dwNumberOfBytesToMap);
__declspec(dllimport) HANDLE WINAPI OpenProcess(DWORD dwDesiredAccess, BOOL bInheritHandle,
                                                DWORD dwProcessId);
__declspec(dllimport) BOOL WINAPI TerminateProcess(HANDLE hProcess, UINT uExitCode);

/* What the 16-bit host takes besides: the calls behind a 16-bit program's own (programs/w16host/). */
#define ERROR_FILE_EXISTS 80UL
#define CS_GLOBALCLASS 0x4000U
#define GWL_HINSTANCE (-6)
#define GCL_MENUNAME (-8)
#define GCL_HBRBACKGROUND (-10)
#define GCL_STYLE (-26)
#define WS_EX_DLGMODALFRAME 0x00000001UL
#define GCL_HCURSOR (-12)
#define GCL_HMODULE (-16)
#define GCL_WNDPROC (-24)
#define GCW_ATOM (-32)
typedef BOOL(WINAPI *GRAYSTRINGPROC)(HDC hdc, LPARAM lpData, int cchData);
__declspec(dllimport) UINT WINAPI GetOEMCP(void);
__declspec(dllimport) DWORD WINAPI GetTempPathA(DWORD nBufferLength, char *lpBuffer);
__declspec(dllimport) BOOL WINAPI GetCaretPos(POINT *lpPoint);
__declspec(dllimport) UINT WINAPI GetCaretBlinkTime(void);
__declspec(dllimport) BOOL WINAPI SetCaretBlinkTime(UINT uMSeconds);
__declspec(dllimport) BOOL WINAPI ClipCursor(const RECT *lpRect);
__declspec(dllimport) short WINAPI GetAsyncKeyState(int vKey);
__declspec(dllimport) BOOL WINAPI GetKeyboardState(BYTE *lpKeyState);
__declspec(dllimport) BOOL WINAPI SetKeyboardState(const BYTE *lpKeyState);
__declspec(dllimport) short WINAPI VkKeyScanA(char ch);
__declspec(dllimport) BOOL WINAPI IsCharAlphaNumericA(char ch);
__declspec(dllimport) BOOL WINAPI GetStringTypeA(DWORD Locale, DWORD dwInfoType, const char *lpSrcStr,
                                                 int cchSrc, WORD *lpCharType);
__declspec(dllimport) DWORD WINAPI GetMessagePos(void);
__declspec(dllimport) LONG WINAPI GetMessageTime(void);
__declspec(dllimport) BOOL WINAPI PostThreadMessageA(DWORD idThread, UINT Msg, WPARAM wParam,
                                                     LPARAM lParam);
/* What GetUpdateRgn answers for a region with nothing in it; 0 is an error. */
#define NULLREGION 1
__declspec(dllimport) int WINAPI GetUpdateRgn(HWND hWnd, HGDIOBJ hRgn, BOOL bErase);
__declspec(dllimport) HICON WINAPI CreateIcon(HINSTANCE hInstance, int nWidth, int nHeight,
                                              BYTE cPlanes, BYTE cBitsPixel, const BYTE *lpbANDbits,
                                              const BYTE *lpbXORbits);
__declspec(dllimport) LONG WINAPI TabbedTextOutA(HDC hdc, int x, int y, const char *lpString,
                                                 int chCount, int nTabPositions,
                                                 const int *lpnTabStopPositions, int nTabOrigin);
__declspec(dllimport) DWORD WINAPI GetTabbedTextExtentA(HDC hdc, const char *lpString, int chCount,
                                                        int nTabPositions,
                                                        const int *lpnTabStopPositions);
__declspec(dllimport) BOOL WINAPI GrayStringA(HDC hDC, HBRUSH hBrush, GRAYSTRINGPROC lpOutputFunc,
                                              LPARAM lpData, int nCount, int X, int Y, int nWidth,
                                              int nHeight);
__declspec(dllimport) int WINAPI GetClipboardFormatNameA(UINT format, char *lpszFormatName,
                                                         int cchMaxCount);
__declspec(dllimport) HWND WINAPI SetClipboardViewer(HWND hWndNewViewer);
__declspec(dllimport) BOOL WINAPI ChangeClipboardChain(HWND hWndRemove, HWND hWndNewNext);

#define WM_MDICREATE 0x0220U
#define WH_MSGFILTER (-1)
#define WH_KEYBOARD 2
#define WH_GETMESSAGE 3
#define WH_CALLWNDPROC 4
#define WH_CBT 5
#define WH_SYSMSGFILTER 6
/* A hook's code where it has but one, and WH_CBT's for a window that is made. */
#define HC_ACTION 0
#define HC_NOREMOVE 3
#define HCBT_CREATEWND 3
__declspec(dllimport) BOOL WINAPI CallMsgFilterA(MSG *lpMsg, int nCode);
__declspec(dllimport) int WINAPI DlgDirListA(HWND hDlg, char *lpPathSpec, int nIDListBox,
                                             int nIDStaticPath, UINT uFileType);
#define EWX_LOGOFF 0U
#define EWX_SHUTDOWN 1U
#define EWX_REBOOT 2U
__declspec(dllimport) BOOL WINAPI ExitWindowsEx(UINT uFlags, DWORD dwReserved);
#define VK_F10 0x79U
#define KEYEVENTF_EXTENDEDKEY 0x0001UL
#define KEYEVENTF_KEYUP 0x0002UL
__declspec(dllimport) void WINAPI keybd_event(BYTE bVk, BYTE bScan, DWORD dwFlags,
                                              DWORD dwExtraInfo);
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
__declspec(dllimport) void WINAPI mouse_event(DWORD dwFlags, DWORD dx, DWORD dy, DWORD cButtons,
                                             DWORD dwExtraInfo);
__declspec(dllimport) BOOL WINAPI SetMenuItemBitmaps(HMENU hMenu, UINT uPosition, UINT uFlags,
                                                     HGDIOBJ hBitmapUnchecked,
                                                     HGDIOBJ hBitmapChecked);
__declspec(dllimport) LRESULT WINAPI DefFrameProcA(HWND hWnd, HWND hWndMDIClient, UINT uMsg,
                                                   WPARAM wParam, LPARAM lParam);
__declspec(dllimport) LRESULT WINAPI DefMDIChildProcA(HWND hWnd, UINT uMsg, WPARAM wParam,
                                                      LPARAM lParam);
__declspec(dllimport) BOOL WINAPI TranslateMDISysAccel(HWND hWndClient, MSG *lpMsg);
__declspec(dllimport) HANDLE WINAPI BeginDeferWindowPos(int nNumWindows);
__declspec(dllimport) HANDLE WINAPI DeferWindowPos(HANDLE hWinPosInfo, HWND hWnd,
                                                   HWND hWndInsertAfter, int x, int y, int cx,
                                                   int cy, UINT uFlags);
__declspec(dllimport) BOOL WINAPI EndDeferWindowPos(HANDLE hWinPosInfo);

#define INVALID_FILE_SIZE 0xFFFFFFFFUL
typedef HANDLE HMETAFILE;
typedef struct tagHANDLETABLE
{
    HGDIOBJ objectHandle[1];
} HANDLETABLE;
typedef struct tagMETARECORD
{
    DWORD rdSize;
    WORD rdFunction;
    WORD rdParm[1];
} METARECORD;
typedef int(WINAPI *MFENUMPROC)(HDC hdc, HANDLETABLE *lpht, METARECORD *lpMR, int nObj,
                                LPARAM lParam);
__declspec(dllimport) HDC WINAPI CreateMetaFileA(const char *lpszFile);
__declspec(dllimport) HMETAFILE WINAPI CloseMetaFile(HDC hdc);
__declspec(dllimport) UINT WINAPI GetMetaFileBitsEx(HMETAFILE hMF, UINT cbBuffer, void *lpData);
__declspec(dllimport) HMETAFILE WINAPI SetMetaFileBitsEx(UINT cbBuffer, const BYTE *lpData);
__declspec(dllimport) BOOL WINAPI PlayMetaFile(HDC hdc, HMETAFILE hmf);
__declspec(dllimport) BOOL WINAPI EnumMetaFile(HDC hdc, HMETAFILE hmf, MFENUMPROC proc,
                                               LPARAM param);
__declspec(dllimport) BOOL WINAPI PlayMetaFileRecord(HDC hdc, HANDLETABLE *lpHandleTable,
                                                     METARECORD *lpMR, UINT noObjs);

__declspec(dllimport) BOOL WINAPI SetWindowOrgEx(HDC hdc, int x, int y, POINT *lppt);
__declspec(dllimport) BOOL WINAPI SetViewportOrgEx(HDC hdc, int x, int y, POINT *lppt);
__declspec(dllimport) BOOL WINAPI OffsetWindowOrgEx(HDC hdc, int x, int y, POINT *lppt);
__declspec(dllimport) BOOL WINAPI GetWindowOrgEx(HDC hdc, POINT *lppoint);
__declspec(dllimport) BOOL WINAPI SetWindowExtEx(HDC hdc, int x, int y, SIZE *lpsz);
__declspec(dllimport) BOOL WINAPI SetViewportExtEx(HDC hdc, int x, int y, SIZE *lpsz);
__declspec(dllimport) BOOL WINAPI GetWindowExtEx(HDC hdc, SIZE *lpsize);
__declspec(dllimport) BOOL WINAPI GetViewportExtEx(HDC hdc, SIZE *lpsize);
__declspec(dllimport) BOOL WINAPI ScaleViewportExtEx(HDC hdc, int xn, int dx, int yn, int yd,
                                                     SIZE *lpsz);
__declspec(dllimport) HDC WINAPI GetDCEx(HWND hWnd, HGDIOBJ hrgnClip, DWORD flags);
__declspec(dllimport) BOOL WINAPI ScaleWindowExtEx(HDC hdc, int xn, int xd, int yn, int yd,
                                                   SIZE *lpsz);
__declspec(dllimport) BOOL WINAPI OffsetViewportOrgEx(HDC hdc, int x, int y, POINT *lppt);
__declspec(dllimport) BOOL WINAPI GetViewportOrgEx(HDC hdc, POINT *lppoint);
__declspec(dllimport) BOOL WINAPI LPtoDP(HDC hdc, POINT *lppt, int c);
__declspec(dllimport) BOOL WINAPI DPtoLP(HDC hdc, POINT *lppt, int c);
__declspec(dllimport) BOOL WINAPI Arc(HDC hdc, int x1, int y1, int x2, int y2, int x3, int y3,
                                      int x4, int y4);
__declspec(dllimport) BOOL WINAPI Pie(HDC hdc, int left, int top, int right, int bottom, int xr1,
                                      int yr1, int xr2, int yr2);
__declspec(dllimport) int WINAPI GetROP2(HDC hdc);
__declspec(dllimport) int WINAPI GetPolyFillMode(HDC hdc);
__declspec(dllimport) int WINAPI SetPolyFillMode(HDC hdc, int iPolyFillMode);
__declspec(dllimport) int WINAPI GetStretchBltMode(HDC hdc);
__declspec(dllimport) int WINAPI UpdateColors(HDC hdc);
__declspec(dllimport) BOOL WINAPI GetCharWidthA(HDC hdc, UINT iFirstChar, UINT iLastChar,
                                                int *lpBuffer);
__declspec(dllimport) HWND WINAPI WindowFromDC(HDC hDC);
__declspec(dllimport) HGDIOBJ WINAPI GetCurrentObject(HDC hdc, UINT type);
__declspec(dllimport) HGDIOBJ WINAPI CreateRectRgnIndirect(const RECT *lprect);
__declspec(dllimport) HGDIOBJ WINAPI CreateEllipticRgnIndirect(const RECT *lprect);
__declspec(dllimport) BOOL WINAPI FillRgn(HDC hdc, HGDIOBJ hrgn, HBRUSH hbr);
__declspec(dllimport) int WINAPI OffsetRgn(HGDIOBJ hrgn, int x, int y);
__declspec(dllimport) HGDIOBJ WINAPI CreatePolygonRgn(const POINT *lpPoints, int nCount, int fnPolyFillMode);
__declspec(dllimport) HGDIOBJ WINAPI CreatePolyPolygonRgn(const POINT *lpPoints, const int *lpPolyCounts, int nCount,
                                                          int fnPolyFillMode);
__declspec(dllimport) HGDIOBJ WINAPI CreateRoundRectRgn(int x1, int y1, int x2, int y2, int w, int h);
__declspec(dllimport) HGDIOBJ WINAPI CreateEllipticRgn(int x1, int y1, int x2, int y2);
__declspec(dllimport) int WINAPI GetRgnBox(HGDIOBJ hrgn, RECT *lprc);
__declspec(dllimport) BOOL WINAPI PtInRegion(HGDIOBJ hrgn, int x, int y);
__declspec(dllimport) BOOL WINAPI EqualRgn(HGDIOBJ hrgn1, HGDIOBJ hrgn2);
__declspec(dllimport) BOOL WINAPI InvertRgn(HDC hdc, HGDIOBJ hrgn);
__declspec(dllimport) int WINAPI OffsetClipRgn(HDC hdc, int x, int y);
__declspec(dllimport) int WINAPI GetClipRgn(HDC hdc, HGDIOBJ hrgn);
__declspec(dllimport) BOOL WINAPI PolyPolygon(HDC hdc, const POINT *lpPoints, const int *lpPolyCounts, int nCount);
__declspec(dllimport) LONG WINAPI GetBitmapBits(HGDIOBJ hbit, LONG cb, void *lpvBits);
__declspec(dllimport) BOOL WINAPI GetBitmapDimensionEx(HGDIOBJ hbit, SIZE *lpsize);
__declspec(dllimport) BOOL WINAPI SetBitmapDimensionEx(HGDIOBJ hbm, int w, int h, SIZE *lpsz);
__declspec(dllimport) LONG WINAPI SetBitmapBits(HGDIOBJ hbm, DWORD cb, const void *pvBits);
__declspec(dllimport) int WINAPI StretchDIBits(HDC hdc, int xDest, int yDest, int DestWidth,
                                               int DestHeight, int xSrc, int ySrc, int SrcWidth,
                                               int SrcHeight, const void *lpBits,
                                               const BITMAPINFO *lpbmi, UINT iUsage, DWORD rop);
__declspec(dllimport) int WINAPI SetDIBits(HDC hdc, HGDIOBJ hbm, UINT start, UINT cLines,
                                           const void *lpBits, const BITMAPINFO *lpbmi,
                                           UINT ColorUse);
__declspec(dllimport) int WINAPI GetDIBits(HDC hdc, HGDIOBJ hbm, UINT start, UINT cLines,
                                           void *lpvBits, BITMAPINFO *lpbmi, UINT usage);
__declspec(dllimport) HGDIOBJ WINAPI CreateDiscardableBitmap(HDC hdc, int cx, int cy);

#define TRUETYPE_FONTTYPE 0x0004U
typedef int(WINAPI *FONTENUMPROCA)(const LOGFONTA *lpelfe, const TEXTMETRICA *lpntme,
                                   DWORD FontType, LPARAM lParam);
__declspec(dllimport) HDC WINAPI CreateDCA(const char *pwszDriver, const char *pwszDevice,
                                           const char *pszPort, const void *pdm);
__declspec(dllimport) HDC WINAPI ResetDCA(HDC hdc, const void *lpdm);
__declspec(dllimport) int WINAPI Escape(HDC hdc, int iEscape, int cjIn, const char *pvIn,
                                        void *pvOut);
__declspec(dllimport) int WINAPI EndDoc(HDC hdc);
__declspec(dllimport) int WINAPI StartPage(HDC hdc);
__declspec(dllimport) int WINAPI EndPage(HDC hdc);
__declspec(dllimport) int WINAPI AbortDoc(HDC hdc);
__declspec(dllimport) DWORD WINAPI SetMapperFlags(HDC hdc, DWORD flags);
__declspec(dllimport) int WINAPI EnumFontsA(HDC hdc, const char *lpLogfont, FONTENUMPROCA lpProc,
                                            LPARAM lParam);
__declspec(dllimport) int WINAPI EnumFontFamiliesA(HDC hdc, const char *lpLogfont, FONTENUMPROCA lpProc,
                                            LPARAM lParam);

#define TH32CS_SNAPPROCESS 0x00000002UL
typedef struct tagPROCESSENTRY32
{
    DWORD dwSize;
    DWORD cntUsage;
    DWORD th32ProcessID;
    DWORD th32DefaultHeapID;
    DWORD th32ModuleID;
    DWORD cntThreads;
    DWORD th32ParentProcessID;
    LONG pcPriClassBase;
    DWORD dwFlags;
    char szExeFile[260];
} PROCESSENTRY32;
__declspec(dllimport) HANDLE WINAPI CreateToolhelp32Snapshot(DWORD dwFlags, DWORD th32ProcessID);
__declspec(dllimport) BOOL WINAPI Process32First(HANDLE hSnapshot, PROCESSENTRY32 *lppe);
__declspec(dllimport) BOOL WINAPI Process32Next(HANDLE hSnapshot, PROCESSENTRY32 *lppe);

__declspec(dllimport) void WINAPI DragAcceptFiles(HWND hWnd, BOOL fAccept);
__declspec(dllimport) HICON WINAPI ExtractIconA(HINSTANCE hInst, const char *pszExeFileName,
                                                UINT nIconIndex);

#endif /* _WIN32_H_ */
