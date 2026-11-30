/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * APP.EXE of a W95T test on a disk: it starts the probe from its file in
 * C:\W95T as TSTRUN starts every probe on the guest (GUEST/TOOLS/TSTRUN.C),
 * with the same command line, directory and handles, and ends with the
 * probe's exit code. Its standard input holds the probe's AUTO.LST fields
 * from INPUT on, "INPUT COMMAND [ARGUMENTS]": GRUB would not carry a module
 * line's backslashes through as they are.
 *
 * Lines after the first set registry values before the probe starts, the
 * state the reference machine was in when the probe ran there:
 * "reg ROOT|KEY|NAME|TYPE|HEX", ROOT one of CU, LM and CR, HEX the data.
 * Lines "env NAME=VALUE" set variables in this program's own environment,
 * which the probe inherits as it inherited TSTRUN's there.
 *
 * Built with RUNNER_SHELL it runs the probe under our shell, as the probes of
 * the reference's copy B ran under Explorer (ADR-222): SHELL.EXE starts first
 * and is waited for until its taskbar and desktop show, and it is ended after
 * the probe with the WM_QUIT its own Shut Down gives, or for good after five
 * seconds. A line "cascade N" uses up N of CW_USEDEFAULT's places once the
 * shell is up, as the windows of the session before had there (ADR-231): a
 * probe's first window then takes the place it took on Windows 95.
 */

typedef struct
{
    unsigned long nLength;
    void *lpSecurityDescriptor;
    int bInheritHandle;
} SECURITY_ATTRIBUTES;

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead, void *lpOverlapped);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  SECURITY_ATTRIBUTES *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, SECURITY_ATTRIBUTES *lpProcessAttributes,
    SECURITY_ATTRIBUTES *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);
__declspec(dllimport) int __stdcall SetEnvironmentVariableA(const char *lpName,
                                                          const char *lpValue);

#ifdef RUNNER_SHELL
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall WaitForInputIdle(void *hProcess,
                                                               unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall CreateWindowExA(
    unsigned long dwExStyle, const char *lpClassName, const char *lpWindowName,
    unsigned long dwStyle, int X, int Y, int nWidth, int nHeight, void *hWndParent, void *hMenu,
    void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
#endif

typedef long(__stdcall *RegCreateKeyAFn)(void *hKey, const char *lpSubKey, void **phkResult);
typedef long(__stdcall *RegSetValueExAFn)(void *hKey, const char *lpValueName,
                                          unsigned long Reserved, unsigned long dwType,
                                          const unsigned char *lpData, unsigned long cbData);
typedef long(__stdcall *RegCloseKeyFn)(void *hKey);

#define STD_INPUT_HANDLE ((unsigned long) -10)
#define STD_OUTPUT_HANDLE ((unsigned long) -11)
#define GENERIC_READ 0x80000000UL
#define FILE_SHARE_READ 0x00000001UL
#define OPEN_EXISTING 3UL
#define FILE_ATTRIBUTE_NORMAL 0x00000080UL
#define STARTF_USESTDHANDLES 0x00000100UL
#define SW_SHOWNORMAL 1
#define INFINITE 0xFFFFFFFFUL
#define INVALID_HANDLE_VALUE ((void *) -1)

/* What the runner ends with when it cannot start the probe: the error, marked. */
#define RUNNER_NO_START 0xF9500000UL
/* And when a registry or environment line cannot be set: its number, marked. */
#define RUNNER_NO_PRESET 0xF9510000UL

static const char root[] = "C:\\W95T";

#ifdef RUNNER_SHELL
#define WM_QUIT 0x0012U
#define SHELL_WAIT_MS 30000UL
#define SHELL_POLL_MS 50UL
#define SHELL_END_MS 5000UL
/* What the runner ends with when the shell does not come up. */
#define RUNNER_NO_SHELL 0xF9520000UL
/* And when a place cannot be used up: how many were. */
#define RUNNER_NO_PLACE 0xF9530000UL
#define CW_USEDEFAULT ((int) 0x80000000)
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL

static PROCESS_INFORMATION shell;
static unsigned long places_used;

static int shown(const char *class_name)
{
    unsigned long waited;

    for (waited = 0; waited < SHELL_WAIT_MS; waited += SHELL_POLL_MS) {
        void *window = FindWindowA(class_name, 0);

        if (window != 0 && IsWindowVisible(window)) {
            return 1;
        }
        Sleep(SHELL_POLL_MS);
    }
    return 0;
}

static void start_shell(void)
{
    static char command[] = "SHELL.EXE";
    STARTUPINFOA startup;
    unsigned long i;

    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        ExitProcess(RUNNER_NO_SHELL | GetLastError());
    }
    WaitForInputIdle(shell.hProcess, SHELL_WAIT_MS);
    if (!shown("Shell_TrayWnd") || !shown("Progman")) {
        ExitProcess(RUNNER_NO_SHELL);
    }
}

/*
 * Every top-level window made at CW_USEDEFAULT takes the next place, shown or
 * not, and the shell's own windows keep the places counting (ADR-226), so a
 * window made and destroyed uses one up and leaves nothing behind.
 */
static void use_places(void)
{
    unsigned long used;

    for (used = 0; used < places_used; used++) {
        void *window = CreateWindowExA(0, "STATIC", "", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, 0,
                                       CW_USEDEFAULT, 0, 0, 0, 0, 0);

        if (window == 0) {
            ExitProcess(RUNNER_NO_PLACE | used);
        }
        DestroyWindow(window);
    }
}

static void end_shell(void)
{
    void *tray = FindWindowA("Shell_TrayWnd", 0);

    if (tray != 0) {
        PostMessageA(tray, WM_QUIT, 0, 0);
    }
    if (WaitForSingleObject(shell.hProcess, SHELL_END_MS) != 0) {
        TerminateProcess(shell.hProcess, 0);
        WaitForSingleObject(shell.hProcess, SHELL_END_MS);
    }
    CloseHandle(shell.hThread);
    CloseHandle(shell.hProcess);
}
#endif

/* root, a backslash and @p tail, cut at @p size - 1 bytes. */
static void rooted(char *out, unsigned long size, const char *tail)
{
    unsigned long length = 0;
    const char *c;

    for (c = root; *c != '\0' && length + 1 < size; c++) {
        out[length++] = *c;
    }
    if (length + 1 < size) {
        out[length++] = '\\';
    }
    for (c = tail; *c != '\0' && length + 1 < size; c++) {
        out[length++] = *c;
    }
    out[length] = '\0';
}

static void *open_input(const char *path)
{
    SECURITY_ATTRIBUTES security = {sizeof(SECURITY_ATTRIBUTES), 0, 1};

    return CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, &security, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, 0);
}

static unsigned long strlen_of(const char *text)
{
    unsigned long length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return -1;
}

/* The next field of a registry line, cut at its '|'; NULL when there is none. */
static char *field(char **at)
{
    char *start = *at;

    if (start == 0) {
        return 0;
    }
    while (**at != '\0' && **at != '|') {
        (*at)++;
    }
    if (**at == '|') {
        **at = '\0';
        (*at)++;
    } else {
        *at = 0;
    }
    return start;
}

/* One "reg" line set; 0 when it could not be. */
static int set_value(char *text)
{
    static unsigned char data[1024];
    void *advapi = LoadLibraryA("ADVAPI32.DLL");
    RegCreateKeyAFn create;
    RegSetValueExAFn set;
    RegCloseKeyFn close;
    char *at = text;
    char *root = field(&at);
    char *key_path = field(&at);
    char *name = field(&at);
    char *type = field(&at);
    char *hex = field(&at);
    unsigned long size = 0;
    unsigned long kind = 0;
    void *base;
    void *key = 0;
    long answer;

    if (advapi == 0 || hex == 0) {
        return 0;
    }
    create = (RegCreateKeyAFn) GetProcAddress(advapi, "RegCreateKeyA");
    set = (RegSetValueExAFn) GetProcAddress(advapi, "RegSetValueExA");
    close = (RegCloseKeyFn) GetProcAddress(advapi, "RegCloseKey");
    if (create == 0 || set == 0 || close == 0) {
        return 0;
    }
    base = root[1] == 'U' ? (void *) 0x80000001UL
                          : root[1] == 'M' ? (void *) 0x80000002UL : (void *) 0x80000000UL;
    for (; *type >= '0' && *type <= '9'; type++) {
        kind = kind * 10 + (unsigned long) (*type - '0');
    }
    for (; hex[0] != '\0' && hex[1] != '\0' && size < sizeof(data); hex += 2) {
        if (hex_digit(hex[0]) < 0 || hex_digit(hex[1]) < 0) {
            return 0;
        }
        data[size++] = (unsigned char) (hex_digit(hex[0]) * 16 + hex_digit(hex[1]));
    }
    if (create(base, key_path, &key) != 0) {
        return 0;
    }
    answer = set(key, name[0] != '\0' ? name : 0, 0, kind, data, size);
    close(key);
    return answer == 0;
}

void mainCRTStartup(void)
{
    static char text[4096];
    char *line = text;
    unsigned long number = 0;
    char input[260];
    char full[1024];
    char module[260];
    unsigned long got = 0;
    unsigned long i = 0;
    unsigned long code = 0;
    unsigned long split;
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    void *in_handle;
    void *out_handle = GetStdHandle(STD_OUTPUT_HANDLE);
    char *c;

    if (!ReadFile(GetStdHandle(STD_INPUT_HANDLE), text, sizeof(text) - 1, &got, 0)) {
        got = 0;
    }
    text[got] = '\0';
    for (c = text; *c != '\0'; c++) {
        if (*c == '\r' || *c == '\n') {
            *c = '\0';
        }
    }

    /* The registry and environment lines, each after the NUL that ended the one before. */
    for (c = text + strlen_of(text) + 1; c < text + got; c += strlen_of(c) + 1) {
        if (c[0] == 'r' && c[1] == 'e' && c[2] == 'g' && c[3] == ' ') {
            number++;
            if (!set_value(c + 4)) {
                ExitProcess(RUNNER_NO_PRESET | number);
            }
        }
        if (c[0] == 'e' && c[1] == 'n' && c[2] == 'v' && c[3] == ' ') {
            char *value = c + 4;

            while (*value != '\0' && *value != '=') {
                value++;
            }
            number++;
            if (*value != '=') {
                ExitProcess(RUNNER_NO_PRESET | number);
            }
            *value++ = '\0';
            if (!SetEnvironmentVariableA(c + 4, value)) {
                ExitProcess(RUNNER_NO_PRESET | number);
            }
        }
#ifdef RUNNER_SHELL
        if (c[0] == 'c' && c[1] == 'a' && c[2] == 's' && c[3] == 'c' && c[4] == 'a' &&
            c[5] == 'd' && c[6] == 'e' && c[7] == ' ') {
            const char *digit;

            for (digit = c + 8; *digit >= '0' && *digit <= '9'; digit++) {
                places_used = places_used * 10 + (unsigned long) (*digit - '0');
            }
        }
#endif
    }

    /* INPUT: "-" is NUL, as TSTRUN opens it; any other is a file in the root. */
    for (c = line; *c != '\0' && *c != ' ' && i + 1 < sizeof(input); c++) {
        input[i++] = *c;
    }
    input[i] = '\0';
    while (*c == ' ') {
        c++;
    }
    if (input[0] == '-' && input[1] == '\0') {
        in_handle = open_input("NUL");
    } else {
        rooted(full, sizeof(full), input);
        in_handle = open_input(full);
    }

    rooted(full, sizeof(full), c);
    for (split = 0; full[split] != '\0' && full[split] != ' ' && split + 1 < sizeof(module);
         split++) {
        module[split] = full[split];
    }
    module[split] = '\0';

    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.wShowWindow = SW_SHOWNORMAL;
    startup.hStdInput = in_handle;
    startup.hStdOutput = out_handle;
    startup.hStdError = out_handle;

#ifdef RUNNER_SHELL
    start_shell();
    use_places();
#endif
    if (!CreateProcessA(module, full, 0, 0, 1, 0, 0, root, &startup, &process)) {
        ExitProcess(RUNNER_NO_START | GetLastError());
    }
    WaitForSingleObject(process.hProcess, INFINITE);
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    if (in_handle != INVALID_HANDLE_VALUE) {
        CloseHandle(in_handle);
    }
#ifdef RUNNER_SHELL
    end_shell();
#endif
    ExitProcess(code);
}
