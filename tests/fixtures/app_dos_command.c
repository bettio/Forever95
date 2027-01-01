/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Runs the steps its standard input lists, as the runner of the DOS
 * exploration run D2 ran them on Windows 95, so that its outputs can be held
 * to what Windows 95 wrote. A step is a line "run ID SECONDS FLAGS COMMAND".
 * FLAGS are comma-separated, or "-" for none:
 * - "out" gives the program C:\OUT\ID.OUT as its output and error streams,
 *   and NUL as its input;
 * - "red" gives it ID.OUT and ID.ERR apart;
 * - "in=FILE" gives it FILE as its input, and ID.OUT as with "out";
 * - "cwd=DIR" starts it in DIR;
 * - "path=LIST" gives it, and the steps after it, LIST for a PATH;
 * - "stays" expects it still running at its time, as a window that stays
 *   "Finished" keeps its program: it is ended then, and printed "ID|stayed".
 * Like D2's runner it has no console of its own, so a DOS program gets a
 * window of its own. After each step the runner prints what the program
 * wrote, a line of the file a line of its own: "ID.OUT|" and the line, CR
 * as \r, any other byte below 20h or above 7Eh, and a blank that ends the
 * line, as \xNN; a last line with no LF after it as "ID.OUT>" and its text;
 * the file's size first, "ID.OUT=n". A line past 100 characters as shown
 * goes on in lines of "ID.OUT+", cut between escapes, so that no line
 * printed is cut by the serial log's. Then "ID|exit=n", or "ID|timeout"
 * for a program still running past its time, which is ended. A line "show
 * NAME PATH" prints the file at PATH the same way, as NAME's, as D2's
 * runner kept what batch files wrote (ARGS.TXT). It reports in its exit
 * status (ADR-029): every step started and ended in its time.
 */

#include "app_checks.h"
#include "app_support.h"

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

typedef struct
{
    unsigned long nLength;
    void *lpSecurityDescriptor;
    int bInheritHandle;
} SECURITY_ATTRIBUTES;

__declspec(dllimport) int __stdcall FreeConsole(void);
__declspec(dllimport) int __stdcall SetEnvironmentVariableA(const char *lpName, const char *lpValue);
__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  SECURITY_ATTRIBUTES *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName,
                                                     SECURITY_ATTRIBUTES *lpSecurityAttributes);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define SHARE_ALL 3UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE ((void *) -1)
#define STARTF_USESTDHANDLES 0x00000100UL
#define WAIT_OBJECT_0 0UL
#define TIMEOUT_CODE 0xDEADUL
#define LIST_SIZE 4096UL
#define FILE_SIZE 8192UL
#define TEXT_SIZE 260UL
/* The characters a printed line shows at most, past its "ID.OUT|", under the log's 128. */
#define LINE_SHOWN 100UL
#define OUT_DIR "C:\\OUT\\"

typedef enum
{
    StreamsOwn,
    StreamsTogether,
    StreamsApart
} streams_t;

typedef struct
{
    char id[16];
    unsigned long seconds;
    streams_t streams;
    char input[TEXT_SIZE];
    char directory[TEXT_SIZE];
    char command[TEXT_SIZE];
    int stays;
} Step;

static char list[LIST_SIZE];
static char bytes[FILE_SIZE];
static void *out;

/* The next word of @p from, at most @p size - 1 characters, into @p into. */
static const char *word(const char *from, char *into, unsigned long size)
{
    unsigned long n = 0;

    while (*from == ' ') {
        from++;
    }
    while (*from != '\0' && *from != ' ' && n + 1 < size) {
        into[n++] = *from++;
    }
    into[n] = '\0';
    while (*from == ' ') {
        from++;
    }

    return from;
}

static void copy(char *into, const char *from, unsigned long size)
{
    unsigned long n = 0;

    while (from[n] != '\0' && n + 1 < size) {
        into[n] = from[n];
        n++;
    }
    into[n] = '\0';
}

static int starts(const char *text, const char *prefix)
{
    while (*prefix != '\0') {
        if (*text++ != *prefix++) {
            return 0;
        }
    }

    return 1;
}

/* One line of the list: false for anything that is not a step. */
static int parse(const char *line, Step *step)
{
    char verb[8];
    char seconds[12];
    char flags[TEXT_SIZE];
    const char *flag;

    line = word(line, verb, sizeof(verb));
    if (!app_text_equal(verb, "run")) {
        return 0;
    }
    line = word(line, step->id, sizeof(step->id));
    line = word(line, seconds, sizeof(seconds));
    line = word(line, flags, sizeof(flags));
    copy(step->command, line, sizeof(step->command));
    step->seconds = 0;
    for (const char *digit = seconds; *digit >= '0' && *digit <= '9'; digit++) {
        step->seconds = step->seconds * 10UL + (unsigned long) (*digit - '0');
    }
    step->streams = StreamsOwn;
    step->stays = 0;
    step->input[0] = '\0';
    step->directory[0] = '\0';
    flag = flags;
    while (*flag != '\0') {
        char one[TEXT_SIZE];
        unsigned long n = 0;

        while (*flag != '\0' && *flag != ',' && n + 1 < sizeof(one)) {
            one[n++] = *flag++;
        }
        one[n] = '\0';
        if (*flag == ',') {
            flag++;
        }
        if (app_text_equal(one, "out")) {
            step->streams = StreamsTogether;
        } else if (app_text_equal(one, "red")) {
            step->streams = StreamsApart;
        } else if (starts(one, "in=")) {
            copy(step->input, one + 3, sizeof(step->input));
            if (step->streams == StreamsOwn) {
                step->streams = StreamsTogether;
            }
        } else if (app_text_equal(one, "stays")) {
            step->stays = 1;
        } else if (starts(one, "path=")) {
            (void) SetEnvironmentVariableA("PATH", one + 5);
        } else if (starts(one, "cwd=")) {
            copy(step->directory, one + 4, sizeof(step->directory));
        }
    }

    return step->command[0] != '\0';
}

/* C:\OUT\ID and @p extension. */
static void out_path(const Step *step, const char *extension, char *path)
{
    unsigned long at = 0;

    for (const char *from = OUT_DIR; *from != '\0'; from++) {
        path[at++] = *from;
    }
    for (const char *from = step->id; *from != '\0'; from++) {
        path[at++] = *from;
    }
    for (const char *from = extension; *from != '\0'; from++) {
        path[at++] = *from;
    }
    path[at] = '\0';
}

static void *open_for_child(const char *path, int writing)
{
    SECURITY_ATTRIBUTES inherited = {sizeof(SECURITY_ATTRIBUTES), 0, 1};

    return CreateFileA(path, writing ? GENERIC_WRITE : GENERIC_READ, SHARE_ALL, &inherited,
                       writing ? CREATE_ALWAYS : OPEN_EXISTING, 0, 0);
}

static void print(const char *text)
{
    (void) app_write_text(out, text);
}

/* Byte @p i of a line ending at @p end as it is shown: itself, \r, \\ or \xNN; its length. */
static unsigned long shown(unsigned long i, unsigned long end, char *unit)
{
    static const char digits[] = "0123456789ABCDEF";
    unsigned char byte = (unsigned char) bytes[i];

    if (byte == '\r' || byte == '\\') {
        unit[0] = '\\';
        unit[1] = byte == '\r' ? 'r' : '\\';
        unit[2] = '\0';
        return 2;
    }
    if (byte < 0x20U || byte > 0x7EU || (byte == ' ' && i + 1 == end)) {
        unit[0] = '\\';
        unit[1] = 'x';
        unit[2] = digits[byte >> 4];
        unit[3] = digits[byte & 0x0F];
        unit[4] = '\0';
        return 4;
    }
    unit[0] = (char) byte;
    unit[1] = '\0';

    return 1;
}

/* What @p path holds, a line of it a line, after its size; nothing for a file that is not there. */
static void print_file(const char *name, const char *path)
{
    void *file = CreateFileA(path, GENERIC_READ, SHARE_ALL, 0, OPEN_EXISTING, 0, 0);
    unsigned long size = 0;
    char number[11];
    unsigned long at = 0;

    if (file == INVALID_HANDLE) {
        return;
    }
    (void) ReadFile(file, bytes, sizeof(bytes), &size, 0);
    (void) CloseHandle(file);
    app_dec(size, number);
    print(name);
    print("=");
    print(number);
    print("\n");
    while (at < size) {
        unsigned long end = at;

        while (end < size && bytes[end] != '\n') {
            end++;
        }
        unsigned long column = 0;

        print(name);
        print(end < size ? "|" : ">");
        for (unsigned long i = at; i < end; i++) {
            char unit[5];
            unsigned long length = shown(i, end, unit);

            if (column + length > LINE_SHOWN) {
                print("\n");
                print(name);
                print("+");
                column = 0;
            }
            print(unit);
            column += length;
        }
        print("\n");
        at = end + 1;
    }
}

/* A list's "show NAME PATH": the file printed as a step's are, under NAME; false for another line. */
static int show(const char *line)
{
    char verb[8];
    char name[16];
    char path[TEXT_SIZE];

    line = word(line, verb, sizeof(verb));
    if (!app_text_equal(verb, "show")) {
        return 0;
    }
    line = word(line, name, sizeof(name));
    copy(path, line, sizeof(path));
    print_file(name, path);

    return 1;
}

/* One step: false when it could not start or ran past its time. */
static int run(Step *step)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    char out_name[TEXT_SIZE];
    char err_name[TEXT_SIZE];
    void *input = INVALID_HANDLE;
    void *output = INVALID_HANDLE;
    void *error = INVALID_HANDLE;
    unsigned long code = 0;
    int started;
    int ended = 0;
    char number[11];

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    out_path(step, ".OUT", out_name);
    out_path(step, ".ERR", err_name);
    if (step->streams != StreamsOwn) {
        input = open_for_child(step->input[0] != '\0' ? step->input : "NUL", 0);
        output = open_for_child(out_name, 1);
        error = step->streams == StreamsApart ? open_for_child(err_name, 1) : output;
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdInput = input;
        startup.hStdOutput = output;
        startup.hStdError = error;
    }
    started = CreateProcessA(0, step->command, 0, 0, step->streams != StreamsOwn, 0, 0,
                             step->directory[0] != '\0' ? step->directory : 0, &startup,
                             &process);
    if (started) {
        ended = WaitForSingleObject(process.hProcess, step->seconds * 1000UL) == WAIT_OBJECT_0;
        if (!ended) {
            (void) TerminateProcess(process.hProcess, TIMEOUT_CODE);
            (void) WaitForSingleObject(process.hProcess, 5000UL);
        }
        (void) GetExitCodeProcess(process.hProcess, &code);
        (void) CloseHandle(process.hThread);
        (void) CloseHandle(process.hProcess);
    }
    if (input != INVALID_HANDLE) {
        (void) CloseHandle(input);
    }
    if (error != INVALID_HANDLE && error != output) {
        (void) CloseHandle(error);
    }
    if (output != INVALID_HANDLE) {
        (void) CloseHandle(output);
    }
    if (step->streams != StreamsOwn) {
        char name[24];
        unsigned long n = 0;

        while (step->id[n] != '\0' && n + 5 < sizeof(name)) {
            name[n] = step->id[n];
            n++;
        }
        copy(&name[n], ".OUT", 5);
        print_file(name, out_name);
        if (step->streams == StreamsApart) {
            copy(&name[n], ".ERR", 5);
            print_file(name, err_name);
        }
    }
    print(step->id);
    if (!started) {
        print("|not_started\n");
    } else if (!ended) {
        print(step->stays ? "|stayed\n" : "|timeout\n");
    } else {
        app_dec(code, number);
        print("|exit=");
        print(number);
        print("\n");
    }

    return started && (ended || step->stays);
}

void mainCRTStartup(void);

void mainCRTStartup(void)
{
    void *in = GetStdHandle(STD_INPUT_HANDLE);
    unsigned long size = 0;
    unsigned long at = 0;
    int all = 1;
    int any = 0;

    out = GetStdHandle(STD_OUTPUT_HANDLE);
    (void) FreeConsole();
    (void) CreateDirectoryA("C:\\OUT", 0);
    (void) ReadFile(in, list, sizeof(list) - 1, &size, 0);
    list[size] = '\0';
    while (at < size) {
        static char line[LIST_SIZE];
        static Step step;
        unsigned long n = 0;

        while (at < size && list[at] != '\n' && list[at] != '\r' && n + 1 < sizeof(line)) {
            line[n++] = list[at++];
        }
        line[n] = '\0';
        while (at < size && (list[at] == '\n' || list[at] == '\r')) {
            at++;
        }
        if (show(line)) {
            any = 1;
        } else if (parse(line, &step)) {
            any = 1;
            all = run(&step) && all;
        }
    }
    ExitProcess(APP_CHECKS_STATUS(any && all ? APP_DOS_COMMAND_STEPS : 0));
}
