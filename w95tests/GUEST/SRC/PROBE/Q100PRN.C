/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * Printing on a Windows 95 with no printer, as our WINSPOOL.DRV and GDI32
 * answer it (ADR-251, ADR-250): the spooler's calls MFC 3.0 imports, what the
 * screen's driver says of each escape, and the document calls a DC that is
 * no printer's takes. It runs on copy B's boot M, which SHOTS /prune left
 * without a printer and which has restarted since, and says so first.
 *
 *   Q100PRN:
 *     - pre: EnumPrintersA's count of local and default printers, WIN.INI's
 *       [windows] device= and how much its [devices] section holds;
 *     - open: OpenPrinterA for an empty name, a name never installed, the
 *       fax printer the reference image has and a name with defaults asking
 *       for every access;
 *     - escq: Escape(QUERYESCSUPPORT) for every escape from 0 to 65535 on the
 *       screen's DC, and from 0 to 4607 on a memory DC, the escapes answered
 *       listed with their answers; QUERYESCSUPPORT with a 2-byte input;
 *     - kids, in children that end by themselves: the screen's DC of this
 *       process asked from another; escapes other than the query on the
 *       screen's DC; StartDocA, StartPage, EndPage, EndDoc, AbortDoc and
 *       SetAbortProc on the screen's DC and a memory DC; CreateDCA and
 *       CreateICA for a printer that is not there; then, last, the calls with
 *       arguments missing or bad: a NULL and a made-up DC, OpenPrinterA with
 *       no name, with no handle to fill and with a name of 300 characters,
 *       ClosePrinter of NULL and of a
 *       made-up handle, DocumentPropertiesA with no printer handle, with an
 *       output buffer and with no name, Escape with no input.
 *
 * WINSPOOL.DRV's calls are taken with GetProcAddress, as SHOTS takes them,
 * and so is timeGetTime. Every last error is read right after its call, a
 * sentinel set before it, so "k" says the call left it alone. Nothing is
 * changed: no printer is made and no profile string written.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#define P100_ID "Q100PRN"
#define P100_KID "/q100kid"
#define P100_DC_WORD "/dc"
#define P100_KID_DOC 1
#define P100_KID_BAD 2
#define P100_CODE 0x10000000UL
#define P100_SENTINEL 0x7171UL
#define P100_HANDLE_SENTINEL ((HANDLE) 0x5A5A5A5AUL)
#define P100_LATE_MS 30000UL
#define P100_SWEEP_MS 12000UL
#define P100_KID_MS 8000UL
#define P100_LISTED 64
#define P100_NAME "Q100 No Printer"

#define P100_PRINTER_ENUM_DEFAULT 0x00000001UL
#define P100_PRINTER_ENUM_LOCAL 0x00000002UL
#define P100_PRINTER_ALL_ACCESS 0x000F000CUL
#define P100_DM_OUT_BUFFER 2UL

typedef DWORD(WINAPI *P100Clock)(void);
typedef BOOL(WINAPI *P100EnumPrinters)(DWORD flags, LPSTR name, DWORD level, LPBYTE buffer,
                                       DWORD size, LPDWORD needed, LPDWORD returned);
typedef BOOL(WINAPI *P100OpenPrinter)(LPSTR name, LPHANDLE printer, LPVOID defaults);
typedef BOOL(WINAPI *P100ClosePrinter)(HANDLE printer);
typedef LONG(WINAPI *P100DocumentProperties)(HWND window, HANDLE printer, LPSTR device,
                                             LPVOID out, LPVOID in, DWORD mode);

typedef struct P100Bind
{
    FARPROC *slot;
    const char *dll;
    const char *name;
} P100Bind;

static P100EnumPrinters p100_enum_printers;
static P100OpenPrinter p100_open_printer;
static P100ClosePrinter p100_close_printer;
static P100DocumentProperties p100_document_properties;
static P100Clock p100_time_get_time;

static const P100Bind p100_binds[] = {
    {(FARPROC *) &p100_enum_printers, "WINSPOOL.DRV", "EnumPrintersA"},
    {(FARPROC *) &p100_open_printer, "WINSPOOL.DRV", "OpenPrinterA"},
    {(FARPROC *) &p100_close_printer, "WINSPOOL.DRV", "ClosePrinter"},
    {(FARPROC *) &p100_document_properties, "WINSPOOL.DRV", "DocumentPropertiesA"},
    {(FARPROC *) &p100_time_get_time, "WINMM.DLL", "timeGetTime"},
};

static DWORD p100_started;
static const char *p100_phase_name;
static DWORD p100_phase_start;
static BYTE p100_buffer[4096];
static char p100_long_name[301];
static BYTE p100_devmode[2048];

/* ---- helpers --------------------------------------------------------------------------------- */

static DWORD p100_now(void)
{
    return p100_time_get_time != NULL ? p100_time_get_time() : GetTickCount();
}

static void p100_bind(int quiet)
{
    DWORD index;
    DWORD found = 0;
    DWORD missing = 0;
    const char *first = "-";

    for (index = 0; index < sizeof(p100_binds) / sizeof(p100_binds[0]); index++) {
        const P100Bind *bind = &p100_binds[index];
        HMODULE module = GetModuleHandleA(bind->dll);

        if (module == NULL) {
            module = LoadLibraryA(bind->dll);
        }
        *bind->slot = module != NULL ? GetProcAddress(module, bind->name) : NULL;
        if (*bind->slot != NULL) {
            found++;
        } else {
            if (missing == 0) {
                first = bind->name;
            }
            missing++;
        }
    }
    if (quiet) {
        return;
    }
    probe_start("bind");
    probe_u32("found", found);
    probe_u32("miss", missing);
    probe_str("first", first);
    probe_end();
    probe_start("clk");
    probe_str("src", p100_time_get_time != NULL ? "mm" : "tick");
    probe_end();
}

static void p100_phase_end(void)
{
    if (p100_phase_name == NULL) {
        return;
    }
    probe_start("time");
    probe_str("p", p100_phase_name);
    probe_u32("el", (GetTickCount() - p100_phase_start + 250) / 500);
    probe_end();
    p100_phase_name = NULL;
}

static void p100_phase(const char *name)
{
    p100_phase_end();
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    p100_phase_name = name;
    p100_phase_start = GetTickCount();
}

static int p100_too_late(const char *phase)
{
    if (GetTickCount() - p100_started < P100_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

static void p100_absent(const char *name)
{
    probe_start("absent");
    probe_str("f", name);
    probe_end();
}

static void p100_arm(void)
{
    SetLastError(P100_SENTINEL);
}

static void p100_err(const char *key, DWORD error)
{
    if (error == P100_SENTINEL) {
        probe_str(key, "k");
    } else {
        probe_u32(key, error);
    }
}

static void p100_copy(char *to, const char *from, DWORD cap)
{
    DWORD index;

    for (index = 0; from[index] != '\0' && index + 1 < cap; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static const char *p100_handle_name(HANDLE handle)
{
    if (handle == NULL) {
        return "null";
    }
    return handle == P100_HANDLE_SENTINEL ? "kept" : "set";
}

/* ---- pre: is there a printer at all ---------------------------------------------------------- */

static void p100_count_line(const char *label, DWORD flags)
{
    DWORD needed = P100_SENTINEL;
    DWORD returned = P100_SENTINEL;
    DWORD error;
    BOOL answer;

    p100_arm();
    answer = p100_enum_printers(flags, NULL, 1, p100_buffer, sizeof(p100_buffer), &needed,
                                &returned);
    error = GetLastError();
    probe_start("pre");
    probe_str("w", label);
    probe_u32("ok", (DWORD) answer);
    probe_u32("n", returned);
    probe_u32("need", needed);
    p100_err("e", error);
    probe_end();
}

/* A section's keys, as GetProfileStringA lists them: how many and how many bytes. */
static void p100_section_line(const char *section)
{
    DWORD length = GetProfileStringA(section, NULL, "", (LPSTR) p100_buffer, sizeof(p100_buffer));
    DWORD keys = 0;
    DWORD index;

    for (index = 0; index < length; index++) {
        if (p100_buffer[index] == '\0') {
            keys++;
        }
    }
    probe_start("ini");
    probe_str("s", section);
    probe_u32("len", length);
    probe_u32("keys", keys);
    probe_end();
}

static void p100_pre(void)
{
    char device[128];
    DWORD length;

    p100_phase("pre");
    if (p100_enum_printers != NULL) {
        p100_count_line("local", P100_PRINTER_ENUM_LOCAL);
        p100_count_line("default", P100_PRINTER_ENUM_DEFAULT);
    } else {
        p100_absent("EnumPrintersA");
    }
    length = GetProfileStringA("windows", "device", "", device, sizeof(device));
    probe_start("ini");
    probe_str("s", "device");
    probe_u32("len", length);
    probe_str("v", device);
    probe_end();
    p100_section_line("devices");
    p100_section_line("PrinterPorts");
}

/* ---- open: OpenPrinterA with no printer ------------------------------------------------------ */

static void p100_open_line(const char *label, LPSTR name, LPVOID defaults)
{
    HANDLE printer = P100_HANDLE_SENTINEL;
    DWORD error;
    DWORD close_error = 0;
    BOOL answer;
    BOOL closed = FALSE;
    const char *got;

    p100_arm();
    answer = p100_open_printer(name, &printer, defaults);
    error = GetLastError();
    got = p100_handle_name(printer);
    if (answer && printer != NULL && printer != P100_HANDLE_SENTINEL &&
        p100_close_printer != NULL) {
        p100_arm();
        closed = p100_close_printer(printer);
        close_error = GetLastError();
    }
    probe_start("open");
    probe_str("c", label);
    probe_u32("r", (DWORD) answer);
    probe_str("h", got);
    p100_err("e", error);
    if (answer) {
        probe_u32("close", (DWORD) closed);
        p100_err("ce", close_error);
    }
    probe_end();
}

static void p100_open(void)
{
    LPVOID defaults[3];

    p100_phase("open");
    if (p100_open_printer == NULL) {
        p100_absent("OpenPrinterA");
        return;
    }
    p100_open_line("empty", "", NULL);
    p100_open_line("never", P100_NAME, NULL);
    p100_open_line("fax", "Microsoft Fax", NULL);
    /* PRINTER_DEFAULTSA: pDatatype, pDevMode, DesiredAccess. */
    defaults[0] = NULL;
    defaults[1] = NULL;
    defaults[2] = (LPVOID) P100_PRINTER_ALL_ACCESS;
    p100_open_line("access", P100_NAME, defaults);
}

/* ---- escq: what the screen's driver says of each escape -------------------------------------- */

/* Every escape from 0 to @p last asked of @p dc; the answered ones listed, the rest summed. */
static void p100_sweep(const char *label, HDC dc, DWORD last)
{
    DWORD number;
    DWORD answered = 0;
    DWORD crc = 0;
    DWORD started = p100_now();
    DWORD cut = 0;
    int asked;
    int answer;

    for (number = 0; number <= last; number++) {
        asked = (int) number;
        answer = Escape(dc, QUERYESCSUPPORT, sizeof(asked), (LPCSTR) &asked, NULL);
        if (answer != 0) {
            DWORD pair[2];

            pair[0] = number;
            pair[1] = (DWORD) answer;
            crc = probe_crc32(crc, pair, sizeof(pair));
            if (answered < P100_LISTED) {
                probe_start("escq");
                probe_str("dc", label);
                probe_u32("n", number);
                probe_s32("r", (long) answer);
                probe_end();
            }
            answered++;
        }
        if ((number & 0xFF) == 0xFF && p100_now() - started > P100_SWEEP_MS) {
            cut = number + 1;
            break;
        }
    }
    probe_start("escs");
    probe_str("dc", label);
    probe_u32("last", last);
    probe_u32("nz", answered);
    probe_hex("crc", crc);
    probe_u32("cut", cut);
    probe_u32("el", (p100_now() - started + 50) / 100 * 100);
    probe_end();
}

static void p100_escapes(void)
{
    HDC screen;
    HDC memory;
    short two_bytes = QUERYESCSUPPORT;
    int answer;
    DWORD error;

    p100_phase("escq");
    screen = GetDC(NULL);
    if (screen == NULL) {
        p100_absent("GetDC");
        return;
    }
    p100_arm();
    answer = Escape(screen, QUERYESCSUPPORT, sizeof(two_bytes), (LPCSTR) &two_bytes, NULL);
    error = GetLastError();
    probe_start("esc2");
    probe_s32("r", (long) answer);
    p100_err("e", error);
    probe_end();
    p100_sweep("scr", screen, 0xFFFF);
    memory = CreateCompatibleDC(screen);
    if (memory != NULL && !p100_too_late("memdc")) {
        p100_sweep("mem", memory, 4607);
    }
    if (memory != NULL) {
        DeleteDC(memory);
    }
    ReleaseDC(NULL, screen);
}

/* ---- the children ---------------------------------------------------------------------------- */

static BOOL CALLBACK p100_abort(HDC dc, int code)
{
    (void) dc;
    (void) code;
    return TRUE;
}

/* One escape's answer, the last error after it, and the first word of its output. */
static void p100_escape_line(const char *tag, const char *label, HDC dc, int number, int in_size,
                             LPCSTR in, LPVOID out)
{
    DWORD error;
    int answer;

    p100_arm();
    answer = Escape(dc, number, in_size, in, out);
    error = GetLastError();
    probe_start(tag);
    probe_str("c", label);
    probe_s32("n", (long) number);
    probe_s32("r", (long) answer);
    p100_err("e", error);
    if (out != NULL) {
        probe_hex("o", *(DWORD *) out);
    }
    probe_end();
}

static void p100_doc_line(const char *dc_label, const char *call, int answer, DWORD error)
{
    probe_start("doc");
    probe_str("dc", dc_label);
    probe_str("f", call);
    probe_s32("r", (long) answer);
    p100_err("e", error);
    probe_end();
}

/* The document calls, in the order a program printing a page makes them, then AbortDoc. */
static void p100_document(const char *label, HDC dc)
{
    DOCINFOA document;
    DWORD error;
    int answer;

    probe_zero(&document, sizeof(document));
    document.cbSize = sizeof(document);
    document.lpszDocName = "Q100";
    document.lpszOutput = NULL;
    p100_arm();
    answer = SetAbortProc(dc, p100_abort);
    error = GetLastError();
    p100_doc_line(label, "abortproc", answer, error);
    p100_arm();
    answer = StartDocA(dc, &document);
    error = GetLastError();
    p100_doc_line(label, "startdoc", answer, error);
    p100_arm();
    answer = StartPage(dc);
    error = GetLastError();
    p100_doc_line(label, "startpage", answer, error);
    p100_arm();
    answer = EndPage(dc);
    error = GetLastError();
    p100_doc_line(label, "endpage", answer, error);
    p100_arm();
    answer = EndDoc(dc);
    error = GetLastError();
    p100_doc_line(label, "enddoc", answer, error);
    p100_arm();
    answer = AbortDoc(dc);
    error = GetLastError();
    p100_doc_line(label, "abortdoc", answer, error);
}

static void p100_make_line(const char *label, HDC made, DWORD error)
{
    probe_start("mkdc");
    probe_str("c", label);
    probe_str("h", made == NULL ? "null" : "set");
    p100_err("e", error);
    probe_end();
    if (made != NULL) {
        DeleteDC(made);
    }
}

/*
 * The screen's DC of the parent asked here, then escapes other than the
 * query and the document calls on this child's own screen DC and a memory
 * DC, then DCs for a printer that is not there.
 */
static void p100_kid_doc(HDC parent_dc)
{
    static const int asked[5] = {QUERYESCSUPPORT, GETPHYSPAGESIZE, GETTECHNOLOGY, QUERYDIBSUPPORT,
                                 4321};
    HDC screen;
    HDC memory;
    HDC made;
    DWORD out[16];
    DWORD error;
    BITMAPINFOHEADER header;
    int number;
    int index;

    for (index = 0; index < 5; index++) {
        number = asked[index];
        p100_escape_line("escx", "parent", parent_dc, QUERYESCSUPPORT, sizeof(number),
                         (LPCSTR) &number, NULL);
    }
    screen = GetDC(NULL);
    if (screen == NULL) {
        ExitProcess(P100_CODE | 0xEE);
    }
    for (index = 0; index < 5; index++) {
        number = asked[index];
        p100_escape_line("escx", "own", screen, QUERYESCSUPPORT, sizeof(number), (LPCSTR) &number,
                         NULL);
    }
    out[0] = 0xEEEEEEEEUL;
    p100_escape_line("escn", "newframe", screen, NEWFRAME, 0, NULL, NULL);
    out[0] = 0xEEEEEEEEUL;
    p100_escape_line("escn", "nextband", screen, NEXTBAND, 0, NULL, out);
    number = 0;
    out[0] = 0xEEEEEEEEUL;
    p100_escape_line("escn", "colortab", screen, GETCOLORTABLE, sizeof(number), (LPCSTR) &number,
                     out);
    out[0] = 0xEEEEEEEEUL;
    p100_escape_line("escn", "physsize", screen, GETPHYSPAGESIZE, 0, NULL, out);
    out[0] = 0xEEEEEEEEUL;
    p100_escape_line("escn", "offset", screen, GETPRINTINGOFFSET, 0, NULL, out);
    out[0] = 0xEEEEEEEEUL;
    p100_escape_line("escn", "scaling", screen, GETSCALINGFACTOR, 0, NULL, out);
    number = 1;
    out[0] = 0xEEEEEEEEUL;
    p100_escape_line("escn", "copies", screen, SETCOPYCOUNT, sizeof(number), (LPCSTR) &number,
                     out);
    out[0] = 0xEEEEEEEEUL;
    p100_escape_line("escn", "tech", screen, GETTECHNOLOGY, 0, NULL, out);
    probe_zero(&header, sizeof(header));
    header.biSize = sizeof(header);
    header.biWidth = 8;
    header.biHeight = 8;
    header.biPlanes = 1;
    header.biBitCount = 32;
    header.biCompression = BI_RGB;
    out[0] = 0xEEEEEEEEUL;
    p100_escape_line("escn", "dibsupp", screen, QUERYDIBSUPPORT, sizeof(header), (LPCSTR) &header,
                     out);
    p100_escape_line("escn", "unknown", screen, 4321, 0, NULL, NULL);
    p100_document("scr", screen);
    memory = CreateCompatibleDC(screen);
    if (memory != NULL) {
        p100_document("mem", memory);
        DeleteDC(memory);
    }
    ReleaseDC(NULL, screen);
    p100_arm();
    made = CreateDCA(NULL, P100_NAME, NULL, NULL);
    error = GetLastError();
    p100_make_line("dc", made, error);
    p100_arm();
    made = CreateICA(NULL, P100_NAME, NULL, NULL);
    error = GetLastError();
    p100_make_line("ic", made, error);
    ExitProcess(P100_CODE | P100_KID_DOC);
}

static void p100_bad_line(const char *label, long answer, DWORD error, const char *extra)
{
    probe_start("bad");
    probe_str("c", label);
    probe_s32("r", answer);
    p100_err("e", error);
    if (extra != NULL) {
        probe_str("x", extra);
    }
    probe_end();
}

/*
 * Arguments missing or made up, the riskiest last: each line is written as
 * soon as its call returns, so a call that ends this child shows by the
 * lines after it missing.
 */
static void p100_kid_bad(void)
{
    HANDLE printer;
    HDC screen;
    DWORD error;
    DWORD index;
    LONG answer;
    int number = QUERYESCSUPPORT;

    p100_arm();
    answer = Escape(NULL, QUERYESCSUPPORT, sizeof(number), (LPCSTR) &number, NULL);
    error = GetLastError();
    p100_bad_line("escnull", answer, error, NULL);
    p100_arm();
    answer = Escape((HDC) 0x1234, QUERYESCSUPPORT, sizeof(number), (LPCSTR) &number, NULL);
    error = GetLastError();
    p100_bad_line("escmade", answer, error, NULL);
    if (p100_open_printer != NULL) {
        printer = P100_HANDLE_SENTINEL;
        p100_arm();
        answer = p100_open_printer(NULL, &printer, NULL);
        error = GetLastError();
        p100_bad_line("opennull", answer, error, p100_handle_name(printer));
        if (answer && printer != NULL && printer != P100_HANDLE_SENTINEL &&
            p100_close_printer != NULL) {
            p100_close_printer(printer);
        }
        p100_arm();
        answer = p100_open_printer(P100_NAME, NULL, NULL);
        error = GetLastError();
        p100_bad_line("openout", answer, error, NULL);
        for (index = 0; index + 1 < sizeof(p100_long_name); index++) {
            p100_long_name[index] = (char) ('A' + index % 26);
        }
        p100_long_name[sizeof(p100_long_name) - 1] = '\0';
        printer = P100_HANDLE_SENTINEL;
        p100_arm();
        answer = p100_open_printer(p100_long_name, &printer, NULL);
        error = GetLastError();
        p100_bad_line("openlong", answer, error, p100_handle_name(printer));
        if (answer && printer != NULL && printer != P100_HANDLE_SENTINEL &&
            p100_close_printer != NULL) {
            p100_close_printer(printer);
        }
    }
    if (p100_close_printer != NULL) {
        p100_arm();
        answer = p100_close_printer(NULL);
        error = GetLastError();
        p100_bad_line("closenull", answer, error, NULL);
        p100_arm();
        answer = p100_close_printer(P100_HANDLE_SENTINEL);
        error = GetLastError();
        p100_bad_line("closemade", answer, error, NULL);
    }
    if (p100_document_properties != NULL) {
        p100_arm();
        answer = p100_document_properties(NULL, NULL, P100_NAME, NULL, NULL, 0);
        error = GetLastError();
        p100_bad_line("dpsize", answer, error, NULL);
        p100_devmode[0] = 0xEE;
        p100_arm();
        answer = p100_document_properties(NULL, NULL, P100_NAME, p100_devmode, NULL,
                                          P100_DM_OUT_BUFFER);
        error = GetLastError();
        p100_bad_line("dpout", answer, error, p100_devmode[0] == 0xEE ? "kept" : "written");
        p100_arm();
        answer = p100_document_properties(NULL, NULL, NULL, NULL, NULL, 0);
        error = GetLastError();
        p100_bad_line("dpnull", answer, error, NULL);
    }
    screen = GetDC(NULL);
    if (screen != NULL) {
        p100_arm();
        answer = Escape(screen, QUERYESCSUPPORT, sizeof(number), NULL, NULL);
        error = GetLastError();
        p100_bad_line("noinput", answer, error, NULL);
        ReleaseDC(NULL, screen);
    }
    ExitProcess(P100_CODE | P100_KID_BAD);
}

static void p100_kid(DWORD role)
{
    probe_begin(P100_ID);
    p100_bind(1);
    if (role == P100_KID_DOC) {
        p100_kid_doc((HDC) probe_argument_hex(P100_DC_WORD));
    }
    if (role == P100_KID_BAD) {
        p100_kid_bad();
    }
    ExitProcess(P100_CODE | 0xFF);
}

/* Starts this program as child @p role, with the parent's screen DC named in hexadecimal. */
static void p100_kid_run(DWORD role, const char *label, HDC dc)
{
    PROCESS_INFORMATION process;
    char arguments[48];
    DWORD length;
    DWORD code = 0;
    int killed = 0;
    BOOL spawned;

    p100_copy(arguments, P100_KID " 0 " P100_DC_WORD " ", sizeof(arguments));
    length = (DWORD) lstrlenA(P100_KID " 0");
    arguments[length - 1] = (char) ('0' + role);
    length = (DWORD) lstrlenA(arguments);
    probe_format_hex(arguments, length, (DWORD) dc);
    spawned = probe_spawn_self(arguments, &process);
    if (spawned) {
        if (WaitForSingleObject(process.hProcess, P100_KID_MS) != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, 3000);
            killed = 1;
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    probe_start("kid");
    probe_str("c", label);
    probe_u32("spawned", (DWORD) spawned);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
}

static void p100_kids(void)
{
    HDC screen;

    p100_phase("kids");
    screen = GetDC(NULL);
    p100_kid_run(P100_KID_DOC, "doc", screen);
    if (screen != NULL) {
        ReleaseDC(NULL, screen);
    }
    if (!p100_too_late("bad")) {
        p100_kid_run(P100_KID_BAD, "bad", NULL);
    }
}

/* ---- the entry ------------------------------------------------------------------------------- */

void w95t_entry(void)
{
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    p100_started = GetTickCount();
    if (probe_has_argument(P100_KID)) {
        p100_kid(probe_argument_hex(P100_KID));
    }
    probe_begin(P100_ID);
    probe_in_init(P100_ID);
    probe_env("start");
    p100_bind(0);
    p100_pre();
    p100_open();
    p100_escapes();
    if (!p100_too_late("kids")) {
        p100_kids();
    }
    p100_phase_end();
    probe_env("end");
    probe_finish();
}
