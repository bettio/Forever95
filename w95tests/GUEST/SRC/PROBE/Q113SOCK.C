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
 * WSOCK32.DLL on a machine with no TCP/IP: what a program that merely starts
 * Winsock, or tries an address, is told. Its calls are found while running, so
 * the program starts where the DLL is missing.
 *
 *   - Q113WSA (/wsa): WSAStartup for each version, as a first and as a second
 *     start, every field of WSADATA, and the count WSACleanup keeps.
 *   - Q113WSOK (/sok): socket() for each family and type, calls given what is
 *     not a socket, and KERNEL32's CreateSocketHandle.
 *   - Q113WSEL (/sel): select with nothing to wait for, timed.
 *   - Q113WNAM (/nam): the name calls, timed, with and without the files
 *     HOSTS, SERVICES and PROTOCOL.
 *   - Q113WTHR (/wth): what a second thread and a second process share.
 *   - Q113WASY (/asy): the calls that answer with a message.
 *   - Q113WBLK (/blk): the blocking hook.
 */

#include "PROBE.H"

#define Q113_MARK 0x5A5A5A5AUL
#define Q113_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))
#define Q113_NONE 0xFFFFFFFFUL
#define Q113_DONE (WM_USER + 5)

typedef struct Q113Wsa
{
    WORD version;
    WORD high;
    char description[257];
    char status[129];
    WORD sockets;
    WORD datagram;
    char *vendor;
} Q113Wsa;

typedef struct Q113Address
{
    short family;
    WORD port;
    DWORD address;
    char zero[8];
} Q113Address;

typedef struct Q113Host
{
    char *name;
    char **aliases;
    short family;
    short length;
    char **addresses;
} Q113Host;

typedef struct Q113Service
{
    char *name;
    char **aliases;
    short port;
    char *protocol;
} Q113Service;

typedef struct Q113Protocol
{
    char *name;
    char **aliases;
    short number;
} Q113Protocol;

typedef struct Q113Set
{
    UINT count;
    DWORD sockets[64];
} Q113Set;

typedef struct Q113Time
{
    long seconds;
    long micro;
} Q113Time;

typedef int(WINAPI *Q113None)(void);
typedef int(WINAPI *Q113One)(DWORD);
typedef int(WINAPI *Q113Two)(DWORD, DWORD);
typedef int(WINAPI *Q113Three)(DWORD, DWORD, DWORD);
typedef int(WINAPI *Q113Four)(DWORD, DWORD, DWORD, DWORD);
typedef int(WINAPI *Q113Five)(DWORD, DWORD, DWORD, DWORD, DWORD);
typedef int(WINAPI *Q113Six)(DWORD, DWORD, DWORD, DWORD, DWORD, DWORD);

/* Every call used, by its number in the table below. */
enum
{
    Q113Startup,
    Q113Cleanup,
    Q113Last,
    Q113SetLast,
    Q113Socket,
    Q113Close,
    Q113Connect,
    Q113Send,
    Q113Recv,
    Q113Bind,
    Q113Listen,
    Q113Accept,
    Q113Shutdown,
    Q113Ioctl,
    Q113GetOption,
    Q113SetOption,
    Q113Select,
    Q113SetHas,
    Q113ByName,
    Q113ByAddress,
    Q113HostName,
    Q113ServByName,
    Q113ServByPort,
    Q113ProtoByName,
    Q113ProtoByNumber,
    Q113ToAddress,
    Q113FromAddress,
    Q113Htons,
    Q113Htonl,
    Q113AsyncSelect,
    Q113AsyncHost,
    Q113AsyncServ,
    Q113CancelAsync,
    Q113SetHook,
    Q113Unhook,
    Q113IsBlocking,
    Q113CancelBlocking,
    Q113Calls
};

static const char *const q113_names[Q113Calls] = {
    "WSAStartup",           "WSACleanup",
    "WSAGetLastError",      "WSASetLastError",
    "socket",               "closesocket",
    "connect",              "send",
    "recv",                 "bind",
    "listen",               "accept",
    "shutdown",             "ioctlsocket",
    "getsockopt",           "setsockopt",
    "select",               "__WSAFDIsSet",
    "gethostbyname",        "gethostbyaddr",
    "gethostname",          "getservbyname",
    "getservbyport",        "getprotobyname",
    "getprotobynumber",     "inet_addr",
    "inet_ntoa",            "htons",
    "htonl",                "WSAAsyncSelect",
    "WSAAsyncGetHostByName", "WSAAsyncGetServByName",
    "WSACancelAsyncRequest", "WSASetBlockingHook",
    "WSAUnhookBlockingHook", "WSAIsBlocking",
    "WSACancelBlockingCall",
};

static FARPROC q113_call[Q113Calls];

#define Q113_CALL0(number) ((Q113None) q113_call[number])()
#define Q113_CALL1(number, a) ((Q113One) q113_call[number])((DWORD) (a))
#define Q113_CALL2(number, a, b) ((Q113Two) q113_call[number])((DWORD) (a), (DWORD) (b))
#define Q113_CALL3(number, a, b, c)                                                                \
    ((Q113Three) q113_call[number])((DWORD) (a), (DWORD) (b), (DWORD) (c))
#define Q113_CALL4(number, a, b, c, d)                                                             \
    ((Q113Four) q113_call[number])((DWORD) (a), (DWORD) (b), (DWORD) (c), (DWORD) (d))
#define Q113_CALL5(number, a, b, c, d, e)                                                          \
    ((Q113Five) q113_call[number])((DWORD) (a), (DWORD) (b), (DWORD) (c), (DWORD) (d),             \
                                   (DWORD) (e))

static DWORD q113_started;

static int q113_load(void)
{
    HMODULE module = LoadLibraryA("WSOCK32.DLL");
    DWORD missing = 0;
    DWORD index;

    for (index = 0; index < Q113Calls; index++) {
        q113_call[index] = module != NULL ? GetProcAddress(module, q113_names[index]) : NULL;
        missing += q113_call[index] == NULL;
    }
    probe_start("dll");
    probe_u32("r", module != NULL);
    probe_u32("missing", missing);
    probe_end();

    return missing == 0;
}

static void q113_arm(void)
{
    SetLastError(Q113_MARK);
    q113_started = GetTickCount();
}

static void q113_error(const char *key, DWORD error)
{
    if (error == Q113_MARK) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

/* The answer, Winsock's error, the thread's, and the time in tenths of a second. */
static void q113_line(const char *tag, const char *name, DWORD answer)
{
    DWORD error = GetLastError();
    DWORD wsa = (DWORD) Q113_CALL0(Q113Last);
    DWORD took = GetTickCount() - q113_started;

    probe_start(tag);
    probe_str("f", name);
    if (answer == Q113_NONE) {
        probe_str("r", "-1");
    } else {
        probe_hex("r", answer);
    }
    q113_error("wsa", wsa);
    q113_error("err", error);
    probe_u32("ds", (took + 50) / 100);
}

static void q113_answer(const char *tag, const char *name, DWORD answer)
{
    q113_line(tag, name, answer);
    probe_end();
}

static int q113_start(void)
{
    static Q113Wsa data;

    q113_arm();
    if (Q113_CALL2(Q113Startup, 0x0101, &data) != 0) {
        q113_answer("start", "failed", 1);
        return 0;
    }

    return 1;
}

/* ---- /wsa ------------------------------------------------------------- */

static void q113_text(const char *key, const char *text)
{
    char seen[61];
    DWORD index;

    if (IsBadStringPtrA(text, 60)) {
        probe_str(key, text == NULL ? "null" : "bad");
        return;
    }
    for (index = 0; index < 60 && text[index] != '\0'; index++) {
        seen[index] = (char) (text[index] < ' ' || text[index] == '|' ? '_' : text[index]);
    }
    seen[index] = '\0';
    probe_str(key, seen);
}

static int q113_startup(const char *name, WORD version)
{
    static Q113Wsa data;
    BYTE *bytes = (BYTE *) &data;
    DWORD index;
    DWORD touched = 0;
    DWORD last = 0;
    int answer;

    for (index = 0; index < sizeof(data); index++) {
        bytes[index] = 0xA5;
    }
    q113_arm();
    answer = Q113_CALL2(Q113Startup, version, &data);
    q113_line("up", name, (DWORD) answer);
    probe_hex("ask", version);
    for (index = 0; index < sizeof(data); index++) {
        if (bytes[index] != 0xA5) {
            touched++;
            last = index + 1;
        }
    }
    probe_u32("n", touched);
    probe_u32("last", last);
    probe_end();
    if (touched != 0) {
        probe_start("data");
        probe_hex("v", data.version);
        probe_hex("h", data.high);
        probe_u32("s", data.sockets);
        probe_u32("d", data.datagram);
        if (data.vendor == (char *) 0xA5A5A5A5UL) {
            probe_str("p", "kept");
        } else {
            probe_set("p", data.vendor);
        }
        probe_end();
        probe_start("text");
        q113_text("d", data.description);
        q113_text("s", data.status);
        probe_end();
    }

    return answer;
}

static void q113_cleanup(const char *name)
{
    q113_arm();
    q113_answer("down", name, (DWORD) Q113_CALL0(Q113Cleanup));
}

/* What works whether or not Winsock was started. */
static void q113_works(const char *when)
{
    static char room[64];
    DWORD socket;
    long value = 0;

    probe_phase(when);
    q113_arm();
    socket = (DWORD) Q113_CALL3(Q113Socket, 2, 1, 0);
    q113_answer("do", "socket", socket);
    q113_arm();
    q113_answer("do", "close", (DWORD) Q113_CALL1(Q113Close, Q113_NONE));
    q113_arm();
    q113_answer("do", "ioctl", (DWORD) Q113_CALL3(Q113Ioctl, Q113_NONE, 0x4004667FUL, &value));
    q113_arm();
    q113_answer("do", "select", (DWORD) Q113_CALL5(Q113Select, 0, 0, 0, 0, &value));
    q113_arm();
    q113_answer("do", "hostname", (DWORD) Q113_CALL2(Q113HostName, room, sizeof(room)));
    q113_arm();
    q113_answer("do", "byname", Q113_CALL1(Q113ByName, "127.0.0.1") != 0);
    q113_arm();
    q113_answer("do", "byaddr", Q113_CALL3(Q113ByAddress, "\177\0\0\1", 4, 2) != 0);
    q113_arm();
    q113_answer("do", "service", Q113_CALL2(Q113ServByName, "http", "tcp") != 0);
    q113_arm();
    q113_answer("do", "protocol", Q113_CALL1(Q113ProtoByName, "tcp") != 0);
    q113_arm();
    q113_answer("do", "htons", (DWORD) Q113_CALL1(Q113Htons, 0x1234));
    q113_arm();
    q113_answer("do", "htonl", (DWORD) Q113_CALL1(Q113Htonl, 0x12345678UL));
    q113_arm();
    q113_answer("do", "inet_addr", (DWORD) Q113_CALL1(Q113ToAddress, "1.2.3.4"));
    q113_arm();
    q113_answer("do", "inet_ntoa", Q113_CALL1(Q113FromAddress, 0x04030201UL) != 0);
    q113_arm();
    q113_answer("do", "blocking", (DWORD) Q113_CALL0(Q113IsBlocking));
    q113_arm();
    Q113_CALL1(Q113SetLast, 10044);
    q113_answer("do", "set_last", 0);
}

static void q113_wsa_entry(void)
{
    static const WORD versions[] = {0x0000, 0x0100, 0x0001, 0x0101, 0x0201, 0x0002,
                                    0x0202, 0x0102, 0xFFFF};
    static const char *const names[] = {"0.0", "0.1", "1.0", "1.1", "1.2", "2.0",
                                        "2.2", "2.1", "FF"};
    static const char *const texts[] = {"1.2.3.4", "1.2.3",   "1.2",     "1",        "",
                                        "256.1.1.1", "0x7F.1", "010.1.1.1", "1.2.3.4 x", "1.2.3.4.5",
                                        " 1.2.3.4", "abc",     "255.255.255.255"};
    DWORD index;

    if (!q113_load()) {
        return;
    }
    q113_works("unstarted");
    probe_phase("first");
    q113_cleanup("unstarted");
    for (index = 0; index < Q113_COUNT_OF(versions); index++) {
        if (q113_startup(names[index], versions[index]) == 0) {
            q113_cleanup(names[index]);
        }
    }
    probe_phase("second");
    q113_startup("base", 0x0101);
    for (index = 0; index < Q113_COUNT_OF(versions); index++) {
        if (q113_startup(names[index], versions[index]) == 0) {
            q113_cleanup(names[index]);
        }
    }
    /* Never a NULL WSADATA: Windows 95 lets a program write over the interrupt table. */
    q113_works("started");
    probe_phase("count");
    q113_cleanup("one");
    q113_cleanup("two");
    q113_cleanup("three");
    q113_works("ended");
    probe_phase("addresses");
    for (index = 0; index < Q113_COUNT_OF(texts); index++) {
        q113_arm();
        q113_answer("addr", texts[index], (DWORD) Q113_CALL1(Q113ToAddress, texts[index]));
    }
}

/* ---- /sok ------------------------------------------------------------- */

static void q113_make(const char *name, int family, int type, int protocol)
{
    DWORD socket;

    q113_arm();
    socket = (DWORD) Q113_CALL3(Q113Socket, family, type, protocol);
    if (socket != Q113_NONE) {
        q113_answer("sock", name, 1);
        Q113_CALL1(Q113Close, socket);
        return;
    }
    q113_answer("sock", name, socket);
}

static void q113_given(const char *what, DWORD value)
{
    static char room[16];
    Q113Address address;
    char name[24];
    long number = 0;
    int size = sizeof(number);

    probe_zero(&address, sizeof(address));
    address.family = 2;
    address.port = 0x5000;
    address.address = 0x0100007FUL;
    wsprintfA(name, "%s_connect", what);
    q113_arm();
    q113_answer("bad", name, (DWORD) Q113_CALL3(Q113Connect, value, &address, sizeof(address)));
    wsprintfA(name, "%s_send", what);
    q113_arm();
    q113_answer("bad", name, (DWORD) Q113_CALL4(Q113Send, value, room, 4, 0));
    wsprintfA(name, "%s_recv", what);
    q113_arm();
    q113_answer("bad", name, (DWORD) Q113_CALL4(Q113Recv, value, room, 4, 0));
    wsprintfA(name, "%s_bind", what);
    q113_arm();
    q113_answer("bad", name, (DWORD) Q113_CALL3(Q113Bind, value, &address, sizeof(address)));
    wsprintfA(name, "%s_listen", what);
    q113_arm();
    q113_answer("bad", name, (DWORD) Q113_CALL2(Q113Listen, value, 5));
    wsprintfA(name, "%s_accept", what);
    q113_arm();
    q113_answer("bad", name, (DWORD) Q113_CALL3(Q113Accept, value, 0, 0));
    wsprintfA(name, "%s_shutdown", what);
    q113_arm();
    q113_answer("bad", name, (DWORD) Q113_CALL2(Q113Shutdown, value, 2));
    wsprintfA(name, "%s_ioctl", what);
    q113_arm();
    q113_answer("bad", name, (DWORD) Q113_CALL3(Q113Ioctl, value, 0x4004667FUL, &number));
    wsprintfA(name, "%s_getopt", what);
    q113_arm();
    q113_answer("bad", name,
                (DWORD) Q113_CALL5(Q113GetOption, value, 0xFFFF, 0x1008, &number, &size));
    wsprintfA(name, "%s_setopt", what);
    q113_arm();
    q113_answer("bad", name,
                (DWORD) Q113_CALL5(Q113SetOption, value, 0xFFFF, 0x0004, &number, sizeof(number)));
    wsprintfA(name, "%s_close", what);
    q113_arm();
    q113_answer("bad", name, (DWORD) Q113_CALL1(Q113Close, value));
}

static HANDLE q113_file(const char *path)
{
    return CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, NULL);
}

static void q113_kernel_line(const char *name, DWORD answer)
{
    DWORD error = GetLastError();

    probe_start("ksock");
    probe_str("f", name);
    probe_hex("r", answer);
    q113_error("err", error);
    probe_end();
}

static void q113_kernel_socket(const char *path)
{
    typedef HANDLE(WINAPI * Q113Make)(void);
    Q113Make make = (Q113Make) GetProcAddress(GetModuleHandleA("KERNEL32"), "CreateSocketHandle");
    HANDLE file;
    HANDLE socket;
    HANDLE copy = NULL;
    char room[4];
    DWORD count;

    probe_start("make");
    probe_u32("r", make != NULL);
    probe_end();
    if (make == NULL) {
        return;
    }
    file = q113_file(path);
    SetLastError(Q113_MARK);
    socket = make();
    probe_start("ksock");
    probe_str("f", "create");
    probe_u32("r", socket != NULL && socket != INVALID_HANDLE_VALUE);
    /* Beside a file's handle made just before: is it one of the same kind? */
    probe_s32("after", (long) socket - (long) file);
    probe_u32("low", (DWORD) socket & 3);
    probe_end();
    SetLastError(Q113_MARK);
    q113_kernel_line("type", GetFileType(socket));
    SetLastError(Q113_MARK);
    q113_kernel_line("wait", WaitForSingleObject(socket, 0));
    SetLastError(Q113_MARK);
    q113_kernel_line("copy", (DWORD) DuplicateHandle(GetCurrentProcess(), socket,
                                                     GetCurrentProcess(), &copy, 0, FALSE,
                                                     DUPLICATE_SAME_ACCESS));
    SetLastError(Q113_MARK);
    q113_kernel_line("read", (DWORD) ReadFile(socket, room, 1, &count, NULL));
    SetLastError(Q113_MARK);
    q113_kernel_line("write", (DWORD) WriteFile(socket, room, 1, &count, NULL));
    SetLastError(Q113_MARK);
    q113_kernel_line("close", (DWORD) CloseHandle(socket));
    SetLastError(Q113_MARK);
    q113_kernel_line("close2", (DWORD) CloseHandle(socket));
    if (copy != NULL) {
        SetLastError(Q113_MARK);
        q113_kernel_line("copy_type", GetFileType(copy));
        CloseHandle(copy);
    }
    CloseHandle(file);
}

static void q113_sok_entry(void)
{
    char path[MAX_PATH];
    HANDLE file;
    HANDLE event;

    if (!q113_load() || !q113_start()) {
        return;
    }
    if (GetTempPathA(MAX_PATH - 16, path) == 0) {
        path[0] = '\0';
    }
    lstrcatA(path, "Q113W.TMP");
    probe_phase("socket");
    q113_make("inet_stream", 2, 1, 0);
    q113_make("inet_dgram", 2, 2, 0);
    q113_make("inet_raw", 2, 3, 1);
    q113_make("inet_tcp", 2, 1, 6);
    q113_make("inet_udp", 2, 2, 17);
    q113_make("stream_udp", 2, 1, 17);
    q113_make("inet_type0", 2, 0, 0);
    q113_make("inet_type9", 2, 9, 0);
    q113_make("family0", 0, 1, 0);
    q113_make("family0_tcp", 0, 1, 6);
    q113_make("family6", 6, 1, 0);
    q113_make("family6_spx", 6, 5, 1256);
    q113_make("family17", 17, 1, 0);
    q113_make("family99", 99, 1, 0);
    probe_phase("not_one");
    q113_given("invalid", Q113_NONE);
    q113_given("zero", 0);
    q113_given("odd", 0x1235);
    file = q113_file(path);
    q113_given("file", (DWORD) file);
    q113_kernel_line("file_type", GetFileType(file));
    SetLastError(Q113_MARK);
    q113_kernel_line("file_close", (DWORD) CloseHandle(file));
    event = CreateEventA(NULL, TRUE, FALSE, NULL);
    q113_given("event", (DWORD) event);
    SetLastError(Q113_MARK);
    q113_kernel_line("event_set", (DWORD) SetEvent(event));
    CloseHandle(event);
    probe_phase("kernel");
    q113_kernel_socket(path);
}

/* ---- /sel ------------------------------------------------------------- */

static volatile DWORD q113_returned;
static volatile DWORD q113_returned_error;

static DWORD WINAPI q113_forever(LPVOID argument)
{
    (void) argument;
    SetLastError(Q113_MARK);
    q113_returned = (DWORD) Q113_CALL5(Q113Select, 0, 0, 0, 0, 0);
    q113_returned_error = (DWORD) Q113_CALL0(Q113Last);

    return 0;
}

static void q113_sel_entry(void)
{
    static Q113Set empty[3];
    static Q113Set full;
    char path[MAX_PATH];
    Q113Time none;
    Q113Time tenth;
    Q113Time odd;
    HANDLE thread;
    HANDLE file;
    DWORD tid;

    if (!q113_load() || !q113_start()) {
        return;
    }
    none.seconds = 0;
    none.micro = 0;
    tenth.seconds = 0;
    tenth.micro = 500000;
    odd.seconds = -1;
    odd.micro = 0;
    probe_phase("nothing");
    q113_arm();
    q113_answer("sel", "null_0", (DWORD) Q113_CALL5(Q113Select, 0, 0, 0, 0, &none));
    q113_arm();
    q113_answer("sel", "null_500", (DWORD) Q113_CALL5(Q113Select, 0, 0, 0, 0, &tenth));
    q113_arm();
    q113_answer("sel", "empty_0",
                (DWORD) Q113_CALL5(Q113Select, 0, &empty[0], &empty[1], &empty[2], &none));
    q113_arm();
    q113_answer("sel", "empty_500",
                (DWORD) Q113_CALL5(Q113Select, 0, &empty[0], &empty[1], &empty[2], &tenth));
    q113_arm();
    q113_answer("sel", "minus", (DWORD) Q113_CALL5(Q113Select, 0, 0, 0, 0, &odd));
    probe_phase("wrong");
    full.count = 1;
    full.sockets[0] = Q113_NONE;
    q113_arm();
    q113_answer("sel", "invalid", (DWORD) Q113_CALL5(Q113Select, 0, &full, 0, 0, &none));
    probe_start("left");
    probe_u32("n", full.count);
    probe_end();
    if (GetTempPathA(MAX_PATH - 16, path) == 0) {
        path[0] = '\0';
    }
    lstrcatA(path, "Q113W.TMP");
    file = q113_file(path);
    full.count = 1;
    full.sockets[0] = (DWORD) file;
    q113_arm();
    q113_answer("sel", "file", (DWORD) Q113_CALL5(Q113Select, 0, &full, 0, 0, &none));
    probe_start("left");
    probe_u32("n", full.count);
    probe_u32("has", (DWORD) Q113_CALL2(Q113SetHas, file, &full));
    probe_end();
    CloseHandle(file);
    probe_phase("forever");
    q113_returned = Q113_MARK;
    thread = CreateThread(NULL, 0, q113_forever, NULL, 0, &tid);
    tid = WaitForSingleObject(thread, 3000);
    probe_start("ever");
    probe_hex("w", tid);
    probe_hex("r", q113_returned);
    probe_hex("wsa", q113_returned_error);
    probe_end();
}

/* ---- /nam ------------------------------------------------------------- */

static void q113_host(const char *name, const Q113Host *host)
{
    DWORD aliases = 0;
    DWORD addresses = 0;

    q113_line("host", name, host != NULL);
    if (host != NULL) {
        while (host->aliases[aliases] != NULL) {
            aliases++;
        }
        while (host->addresses[addresses] != NULL) {
            addresses++;
        }
        probe_u32("a", aliases);
        probe_u32("n", addresses);
        probe_u32("fam", (DWORD) host->family);
        probe_u32("len", (DWORD) host->length);
        probe_hex("ip", addresses != 0 ? *(const DWORD *) host->addresses[0] : 0);
        q113_text("name", host->name);
    }
    probe_end();
}

static void q113_by_name(const char *label, const char *name)
{
    q113_arm();
    q113_host(label, (const Q113Host *) Q113_CALL1(Q113ByName, name));
}

static void q113_name_calls(void)
{
    char own[256];
    const Q113Service *service;
    const Q113Protocol *protocol;
    DWORD index;

    for (index = 0; index < sizeof(own); index++) {
        own[index] = '#';
    }
    q113_arm();
    q113_answer("mine", "size_0", (DWORD) Q113_CALL2(Q113HostName, own, 0));
    q113_arm();
    q113_answer("mine", "size_1", (DWORD) Q113_CALL2(Q113HostName, own, 1));
    probe_start("held");
    probe_hex("b", (BYTE) own[0]);
    probe_end();
    q113_arm();
    q113_answer("mine", "size_256", (DWORD) Q113_CALL2(Q113HostName, own, sizeof(own)));
    /* The machine's name is the image's own: only that there is one, and its case. */
    own[sizeof(own) - 1] = '\0';
    probe_start("held");
    probe_u32("any", own[0] != '#' && own[0] != '\0');
    probe_u32("lower", own[0] >= 'a' && own[0] <= 'z');
    probe_end();
    q113_by_name("null", NULL);
    q113_by_name("empty", "");
    q113_by_name("localhost", "localhost");
    q113_by_name("LOCALHOST", "LOCALHOST");
    q113_by_name("address", "127.0.0.1");
    q113_by_name("odd_address", "1.2.3");
    q113_by_name("unknown", "q113unknown");
    q113_by_name("dotted", "www.q113unknown.test");
    q113_by_name("listed", "q113listed");
    q113_by_name("alias", "q113alias");
    q113_arm();
    q113_host("by_loopback",
              (const Q113Host *) Q113_CALL3(Q113ByAddress, "\177\0\0\1", 4, 2));
    q113_arm();
    q113_host("by_listed", (const Q113Host *) Q113_CALL3(Q113ByAddress, "\012\1\2\3", 4, 2));
    q113_arm();
    q113_host("by_family", (const Q113Host *) Q113_CALL3(Q113ByAddress, "\177\0\0\1", 4, 6));
    q113_arm();
    protocol = (const Q113Protocol *) Q113_CALL1(Q113ProtoByName, "tcp");
    q113_line("prot", "tcp", protocol != NULL);
    if (protocol != NULL) {
        probe_u32("n", (DWORD) protocol->number);
        q113_text("name", protocol->name);
    }
    probe_end();
    q113_arm();
    protocol = (const Q113Protocol *) Q113_CALL1(Q113ProtoByNumber, 17);
    q113_line("prot", "seventeen", protocol != NULL);
    if (protocol != NULL) {
        q113_text("name", protocol->name);
    }
    probe_end();
    /*
     * Last: Windows 95 packs a servent, its protocol's name at offset 10, so what
     * the header's structure reads at 12 is no pointer (p=bad).
     */
    q113_arm();
    service = (const Q113Service *) Q113_CALL2(Q113ServByName, "http", "tcp");
    q113_line("serv", "http", service != NULL);
    if (service != NULL) {
        probe_hex("port", (WORD) service->port);
        q113_text("p", service->protocol);
    }
    probe_end();
    q113_arm();
    service = (const Q113Service *) Q113_CALL2(Q113ServByPort, 0x5000, 0);
    q113_line("serv", "port80", service != NULL);
    if (service != NULL) {
        q113_text("n", service->name);
    }
    probe_end();
}

static const char *const q113_system_files[3][2] = {
    {"HOSTS", "127.0.0.1 localhost\r\n10.1.2.3 q113listed q113alias # one\r\n"},
    {"SERVICES", "http 80/tcp www\r\ndomain 53/udp\r\n"},
    {"PROTOCOL", "tcp 6 TCP\r\nudp 17 UDP\r\n"},
};

static void q113_nam_entry(void)
{
    char path[MAX_PATH];
    int made[3];
    DWORD index;

    if (!q113_load() || !q113_start()) {
        return;
    }
    probe_phase("bare");
    q113_name_calls();
    probe_phase("files");
    for (index = 0; index < 3; index++) {
        HANDLE file;
        DWORD written;
        const char *text = q113_system_files[index][1];

        GetWindowsDirectoryA(path, MAX_PATH - 16);
        lstrcatA(path, "\\");
        lstrcatA(path, q113_system_files[index][0]);
        file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        made[index] = file != INVALID_HANDLE_VALUE;
        if (made[index]) {
            WriteFile(file, text, (DWORD) lstrlenA(text), &written, NULL);
            CloseHandle(file);
        }
    }
    probe_start("made");
    probe_u32("hosts", (DWORD) made[0]);
    probe_u32("services", (DWORD) made[1]);
    probe_u32("protocol", (DWORD) made[2]);
    probe_end();
    q113_name_calls();
    for (index = 0; index < 3; index++) {
        if (made[index]) {
            GetWindowsDirectoryA(path, MAX_PATH - 16);
            lstrcatA(path, "\\");
            lstrcatA(path, q113_system_files[index][0]);
            DeleteFileA(path);
        }
    }
}

/* ---- /wth ------------------------------------------------------------- */

typedef struct Q113Share
{
    char *text;
    DWORD socket;
    DWORD error;
    DWORD own_error;
    int cleanup;
} Q113Share;

static DWORD WINAPI q113_second(LPVOID argument)
{
    Q113Share *share = (Q113Share *) argument;

    share->own_error = (DWORD) Q113_CALL0(Q113Last);
    share->socket = (DWORD) Q113_CALL3(Q113Socket, 2, 1, 0);
    share->error = (DWORD) Q113_CALL0(Q113Last);
    share->text = (char *) Q113_CALL1(Q113FromAddress, 0x08070605UL);
    share->cleanup = Q113_CALL0(Q113Cleanup);

    return 0;
}

static void q113_wth_entry(void)
{
    static Q113Share share;
    PROCESS_INFORMATION child;
    const char *mine;
    HANDLE thread;
    DWORD tid;
    DWORD code = Q113_MARK;

    if (!q113_load()) {
        return;
    }
    probe_phase("thread");
    q113_startup("first", 0x0101);
    q113_startup("second", 0x0101);
    Q113_CALL1(Q113SetLast, 10044);
    mine = (const char *) Q113_CALL1(Q113FromAddress, 0x04030201UL);
    thread = CreateThread(NULL, 0, q113_second, &share, 0, &tid);
    WaitForSingleObject(thread, 5000);
    CloseHandle(thread);
    probe_start("both");
    probe_u32("mine", (DWORD) Q113_CALL0(Q113Last));
    probe_u32("theirs", share.own_error);
    probe_u32("after", share.error);
    probe_hex("sock", share.socket == Q113_NONE ? 1 : 0);
    probe_s32("down", share.cleanup);
    probe_u32("same_text", mine == share.text);
    q113_text("text", mine);
    probe_end();
    q113_cleanup("two");
    q113_cleanup("three");
    probe_phase("process");
    q113_startup("again", 0x0101);
    if (probe_spawn_self("/kidsock", &child)) {
        WaitForSingleObject(child.hProcess, 8000);
        GetExitCodeProcess(child.hProcess, &code);
        CloseHandle(child.hThread);
        CloseHandle(child.hProcess);
    }
    probe_start("child");
    probe_u32("code", code);
    probe_end();
    q113_cleanup("again");
}

/* A second process with no start of its own: its cleanup's error is its exit code. */
static void q113_kid(void)
{
    HMODULE module = LoadLibraryA("WSOCK32.DLL");

    if (module == NULL) {
        ExitProcess(1);
    }
    q113_call[Q113Cleanup] = GetProcAddress(module, "WSACleanup");
    q113_call[Q113Last] = GetProcAddress(module, "WSAGetLastError");
    Q113_CALL0(Q113Cleanup);
    ExitProcess((UINT) Q113_CALL0(Q113Last));
}

/* ---- /asy ------------------------------------------------------------- */

static HANDLE q113_request;

static void q113_wait_message(HWND window, const char *name)
{
    DWORD start = GetTickCount();
    DWORD count = 0;
    MSG message;

    do {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == Q113_DONE) {
                probe_start("done");
                probe_str("f", name);
                probe_u32("h", message.hwnd == window);
                probe_u32("same", (HANDLE) message.wParam == q113_request);
                probe_hex("l", (DWORD) message.lParam);
                probe_end();
                count++;
            }
            DispatchMessageA(&message);
        }
        Sleep(10);
    } while (count == 0 && GetTickCount() - start < 4000);
    if (count == 0) {
        probe_start("done");
        probe_str("f", name);
        probe_str("h", "never");
        probe_end();
    }
}

static void q113_async(const char *name, HWND window, const char *host, char *room, int size)
{
    q113_arm();
    q113_request = (HANDLE) Q113_CALL5(Q113AsyncHost, window, Q113_DONE, host, room, size);
    q113_answer("async", name, q113_request != NULL);
    if (q113_request != NULL) {
        q113_wait_message(window, name);
    }
}

static void q113_asy_entry(void)
{
    static char room[1024];
    HWND window;

    if (!q113_load() || !q113_start()) {
        return;
    }
    window = CreateWindowExA(0, "STATIC", "", WS_OVERLAPPEDWINDOW, 10, 10, 90, 60, NULL, NULL,
                             GetModuleHandleA(NULL), NULL);
    probe_phase("select");
    q113_arm();
    q113_answer("asel", "invalid",
                (DWORD) Q113_CALL4(Q113AsyncSelect, Q113_NONE, window, Q113_DONE, 1));
    q113_arm();
    q113_answer("asel", "bad_window",
                (DWORD) Q113_CALL4(Q113AsyncSelect, Q113_NONE, 0x1234, Q113_DONE, 1));
    probe_phase("names");
    q113_async("localhost", window, "localhost", room, sizeof(room));
    q113_async("address", window, "127.0.0.1", room, sizeof(room));
    q113_async("unknown", window, "q113unknown", room, sizeof(room));
    q113_async("small", window, "127.0.0.1", room, 4);
    q113_async("bad_window", (HWND) 0x1234, "localhost", room, sizeof(room));
    probe_phase("cancel");
    q113_arm();
    q113_answer("cancel", "bad", (DWORD) Q113_CALL1(Q113CancelAsync, 0x1234));
    q113_arm();
    q113_answer("cancel", "null", (DWORD) Q113_CALL1(Q113CancelAsync, 0));
    q113_arm();
    q113_answer("cancel", "ended", (DWORD) Q113_CALL1(Q113CancelAsync, q113_request));
    DestroyWindow(window);
}

/* ---- /blk ------------------------------------------------------------- */

static volatile DWORD q113_hooked;

static int CALLBACK q113_block(void)
{
    q113_hooked++;

    return 0;
}

static void q113_blk_entry(void)
{
    DWORD first;
    DWORD second;

    if (!q113_load() || !q113_start()) {
        return;
    }
    probe_phase("hook");
    q113_arm();
    first = (DWORD) Q113_CALL1(Q113SetHook, q113_block);
    q113_line("hook", "first", first != 0);
    probe_u32("own", first == (DWORD) q113_block);
    probe_end();
    q113_arm();
    second = (DWORD) Q113_CALL1(Q113SetHook, q113_block);
    q113_line("hook", "second", second != 0);
    probe_u32("own", second == (DWORD) q113_block);
    probe_end();
    q113_arm();
    q113_answer("unhook", "first", (DWORD) Q113_CALL0(Q113Unhook));
    q113_arm();
    q113_answer("unhook", "second", (DWORD) Q113_CALL0(Q113Unhook));
    q113_arm();
    second = (DWORD) Q113_CALL1(Q113SetHook, 0);
    q113_line("hook", "null", second != 0);
    probe_u32("default", second == first);
    probe_end();
    q113_arm();
    q113_answer("unhook", "null", (DWORD) Q113_CALL0(Q113Unhook));
    q113_arm();
    q113_answer("block", "is", (DWORD) Q113_CALL0(Q113IsBlocking));
    q113_arm();
    q113_answer("block", "cancel", (DWORD) Q113_CALL0(Q113CancelBlocking));
    probe_start("called");
    probe_u32("n", q113_hooked);
    probe_end();
}

typedef struct Q113Entry
{
    const char *argument;
    const char *id;
    void (*run)(void);
} Q113Entry;

static const Q113Entry q113_entries[] = {
    {"/wsa", "Q113WSA", q113_wsa_entry},  {"/sok", "Q113WSOK", q113_sok_entry},
    {"/sel", "Q113WSEL", q113_sel_entry}, {"/nam", "Q113WNAM", q113_nam_entry},
    {"/wth", "Q113WTHR", q113_wth_entry}, {"/asy", "Q113WASY", q113_asy_entry},
    {"/blk", "Q113WBLK", q113_blk_entry},
};

void w95t_entry(void)
{
    DWORD index;

    if (probe_has_argument("/kidsock")) {
        q113_kid();
    }
    for (index = 0; index < Q113_COUNT_OF(q113_entries); index++) {
        if (probe_has_argument(q113_entries[index].argument)) {
            break;
        }
    }
    if (index == Q113_COUNT_OF(q113_entries)) {
        index = 0;
    }
    probe_begin(q113_entries[index].id);
    probe_no_fault_box();
    q113_entries[index].run();
    probe_finish();
}
