/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What the Winsock probes leave out of WSOCK32.DLL (ADR-673): every name at
 * Windows 95's ordinal and what each call takes off the stack; the socket
 * calls no probe makes, and three calls that only fail there; the blocking
 * hook that a program finds; sets of sockets and lookups at their edges; the
 * computer's name with characters no network has; more addresses as text; and
 * that a DLL that is freed gives back what it took.
 */

#include "app_support.h"

__declspec(dllimport) int __stdcall FreeLibrary(void *hLibModule);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);
__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);
__declspec(dllimport) long __stdcall RegOpenKeyExA(void *hKey, const char *lpSubKey,
                                                   unsigned long ulOptions,
                                                   unsigned long samDesired, void **phkResult);
__declspec(dllimport) long __stdcall RegSetValueExA(void *hKey, const char *lpValueName,
                                                    unsigned long Reserved, unsigned long dwType,
                                                    const void *lpData, unsigned long cbData);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);

#define ERROR_KEPT 0x4321UL
#define WSAENOTSOCK 10038UL
#define WSANOTINITIALISED 10093UL
#define WINSOCK_1_1 0x0101UL
#define HKEY_LOCAL_MACHINE ((void *) 0x80000002UL)
#define COMPUTER_NAME_KEY "System\\CurrentControlSet\\control\\ComputerName\\ComputerName"
#define KEY_ALL_ACCESS 0x000F003FUL
#define REG_SZ 1UL
#define STARTUP_ORDINAL 115
#define ROOM_SIZE 1024U
#define SOCKET_CALLS_LAST 101
/* More than the 64 words a thread has for DLLs (TLS_MINIMUM_AVAILABLE). */
#define LOADS 100U

/* A set's size as a program compiles it (FD_SETSIZE), its count before it. */
#define SET_SIZE 64

typedef char *(__stdcall *AddressText)(unsigned long in);
typedef int(__stdcall *BlockingHook)(void);
typedef int(__stdcall *Select)(int nfds, void *readfds, void *writefds, void *exceptfds,
                               const void *timeout);

typedef struct SocketSet
{
    unsigned long count;
    unsigned long sockets[SET_SIZE];
} SocketSet;

typedef struct Export
{
    const char *name;
    unsigned short ordinal;
    /* The DWORDs it takes off the stack; the calls of C's convention take none. */
    unsigned short dwords;
} Export;

/* clang-format off: one export to a line. */
static const Export exports[] = {
    {"accept", 1, 3},
    {"bind", 2, 3},
    {"closesocket", 3, 1},
    {"connect", 4, 3},
    {"getpeername", 5, 3},
    {"getsockname", 6, 3},
    {"getsockopt", 7, 5},
    {"htonl", 8, 1},
    {"htons", 9, 1},
    {"inet_addr", 10, 1},
    {"inet_ntoa", 11, 1},
    {"ioctlsocket", 12, 3},
    {"listen", 13, 2},
    {"ntohl", 14, 1},
    {"ntohs", 15, 1},
    {"recv", 16, 4},
    {"recvfrom", 17, 6},
    {"select", 18, 5},
    {"send", 19, 4},
    {"sendto", 20, 6},
    {"setsockopt", 21, 5},
    {"shutdown", 22, 2},
    {"socket", 23, 3},
    {"gethostbyaddr", 51, 3},
    {"gethostbyname", 52, 1},
    {"getprotobyname", 53, 1},
    {"getprotobynumber", 54, 1},
    {"getservbyname", 55, 2},
    {"getservbyport", 56, 2},
    {"gethostname", 57, 2},
    {"WSAAsyncSelect", 101, 4},
    {"WSAAsyncGetHostByAddr", 102, 7},
    {"WSAAsyncGetHostByName", 103, 5},
    {"WSAAsyncGetProtoByNumber", 104, 5},
    {"WSAAsyncGetProtoByName", 105, 5},
    {"WSAAsyncGetServByPort", 106, 6},
    {"WSAAsyncGetServByName", 107, 6},
    {"WSACancelAsyncRequest", 108, 1},
    {"WSASetBlockingHook", 109, 1},
    {"WSAUnhookBlockingHook", 110, 0},
    {"WSAGetLastError", 111, 0},
    {"WSASetLastError", 112, 1},
    {"WSACancelBlockingCall", 113, 0},
    {"WSAIsBlocking", 114, 0},
    {"WSAStartup", 115, 2},
    {"WSACleanup", 116, 0},
    {"__WSAFDIsSet", 151, 2},
    {"WsControl", 1001, 6},
    {"closesockinfo", 1002, 1},
    {"Arecv", 1003, 4},
    {"Asend", 1004, 4},
    {"WSHEnumProtocols", 1005, 0},
    {"inet_network", 1100, 1},
    {"getnetbyname", 1101, 1},
    {"rcmd", 1102, 6},
    {"rexec", 1103, 6},
    {"rresvport", 1104, 0},
    {"sethostname", 1105, 0},
    {"dn_expand", 1106, 0},
    {"WSARecvEx", 1107, 4},
    {"s_perror", 1108, 2},
    {"GetAddressByNameA", 1109, 10},
    {"GetAddressByNameW", 1110, 10},
    {"EnumProtocolsA", 1111, 3},
    {"EnumProtocolsW", 1112, 3},
    {"GetTypeByNameA", 1113, 2},
    {"GetTypeByNameW", 1114, 2},
    {"GetNameByTypeA", 1115, 3},
    {"GetNameByTypeW", 1116, 3},
    {"SetServiceA", 1117, 6},
    {"SetServiceW", 1118, 6},
    {"GetServiceA", 1119, 7},
    {"GetServiceW", 1120, 7},
    {"NPLoadNameSpaces", 1130, 3},
    {"TransmitFile", 1140, 7},
};
/* clang-format on */

#define EXPORT_COUNT (sizeof(exports) / sizeof(exports[0]))

static void *output;
static void *winsock;
static unsigned long room[ROOM_SIZE / sizeof(unsigned long)];

static void *found(const char *name)
{
    return GetProcAddress(winsock, name);
}

static void report_number(const char *label, unsigned long value)
{
    char text[11];

    app_dec(value, text);
    app_report(output, label, text);
}

static void report_hex(const char *label, unsigned long value)
{
    char text[9];

    app_hex8(value, text);
    app_report(output, label, text);
}

/*
 * @p call with @p dwords arguments, all of them @p argument: its answer, and
 * how many bytes it left on the stack.
 */
static unsigned long call_with(void *call, unsigned long dwords, const void *argument,
                               unsigned long *left_out)
{
    unsigned long answer = (unsigned long) call;
    unsigned long left = dwords;

    __asm__ __volatile__("movl %%esp, %%esi\n\t"
                         "jecxz 2f\n"
                         "1:\tpushl %%ebx\n\t"
                         "loop 1b\n"
                         "2:\tcall *%%eax\n\t"
                         "movl %%esi, %%ecx\n\t"
                         "subl %%esp, %%ecx\n\t"
                         "movl %%esi, %%esp"
                         : "+a"(answer), "+c"(left)
                         : "b"(argument)
                         : "edx", "esi", "memory", "cc");
    *left_out = left;

    return answer;
}

static void check_ordinals(void)
{
    unsigned long same = 0;

    for (unsigned int index = 0; index < EXPORT_COUNT; index++) {
        void *call = found(exports[index].name);

        if (call != 0 && call == found((const char *) (unsigned long) exports[index].ordinal)) {
            same++;
        }
    }
    report_number("ordinals ", same);
}

/*
 * Every call once, each argument the address of zeroed memory, but for
 * WSAStartup, whose version of 0 is refused before its other argument is
 * looked at. How many balanced the stack, how many left the memory alone, and
 * how many of those on a socket failed with @p refusal.
 */
static void check_calls(const char *balanced_label, const char *unwritten_label,
                        const char *refused_label, unsigned long refusal)
{
    unsigned long balanced = 0;
    unsigned long unwritten = 0;
    unsigned long refused = 0;

    for (unsigned int index = 0; index < EXPORT_COUNT; index++) {
        const Export *export = &exports[index];
        unsigned long left;

        app_fill(room, 0, sizeof(room));
        SetLastError(ERROR_KEPT);

        unsigned long answer = call_with(found(export->name), export->dwords,
                                         export->ordinal == STARTUP_ORDINAL ? 0 : room, &left);

        if (left == 0) {
            balanced++;
        }
        if (app_all_bytes_are(room, 0, sizeof(room))) {
            unwritten++;
        }
        if (export->ordinal <= SOCKET_CALLS_LAST && answer == 0xFFFFFFFFUL &&
            GetLastError() == refusal) {
            refused++;
        }
    }
    report_number(balanced_label, balanced);
    report_number(unwritten_label, unwritten);
    report_number(refused_label, refused);
}

static unsigned long start(void)
{
    int(__stdcall *startup)(unsigned long, void *) =
        (int(__stdcall *)(unsigned long, void *)) found("WSAStartup");

    return (unsigned long) startup(WINSOCK_1_1, room);
}

static void check_failures(void)
{
    static const char *const names[] = {"sethostname", "rexec", "TransmitFile"};
    static const unsigned long dwords[] = {0, 6, 7};

    for (unsigned int index = 0; index < sizeof(names) / sizeof(names[0]); index++) {
        unsigned long left;

        SetLastError(ERROR_KEPT);
        app_write_text(output, names[index]);
        report_hex(" ", call_with(found(names[index]), dwords[index], room, &left));
        report_number("with ", GetLastError());
    }
}

static void check_cancel(const char *label)
{
    int(__stdcall *cancel)(void) = (int(__stdcall *)(void)) found("WSACancelBlockingCall");

    SetLastError(ERROR_KEPT);
    report_hex(label, (unsigned long) cancel());
    report_number("cancel left ", GetLastError());
}

/* The hook a thread has at first, which the program that sets its own gets to call. */
static void check_hook(void)
{
    BlockingHook(__stdcall *set)(BlockingHook) =
        (BlockingHook(__stdcall *)(BlockingHook)) found("WSASetBlockingHook");
    BlockingHook first = set(0);

    report_number("first hook ", (unsigned long) first());
    set(first);
}

/* A set is looked at by the low 16 bits of its count, and for errors as for the rest. */
static void check_sets(void)
{
    static SocketSet set = {0x10000UL, {1, 2, 3}};
    Select wait = (Select) found("select");
    int(__stdcall *is_set)(unsigned long, const void *) =
        (int(__stdcall *)(unsigned long, const void *)) found("__WSAFDIsSet");

    report_hex("65536 sockets ", (unsigned long) wait(0, &set, 0, 0, 0));
    report_number("first of 65536 ", (unsigned long) is_set(1, &set));
    set.count = 2;
    SetLastError(ERROR_KEPT);
    report_hex("two for errors ", (unsigned long) wait(0, 0, 0, &set, 0));
    report_number("two left ", GetLastError());
    report_number("second of two ", (unsigned long) is_set(2, &set));
    report_number("third of two ", (unsigned long) is_set(3, &set));
}

/* A family there is no network for is told apart only when there is an address. */
static void check_by_address(void)
{
    static const unsigned char address[] = {1, 2, 3, 4};
    void *(__stdcall *by_address)(const void *, int, int) =
        (void *(__stdcall *)(const void *, int, int)) found("gethostbyaddr");

    by_address(address, sizeof(address), 5);
    report_number("by an address ", GetLastError());
    by_address(0, sizeof(address), 5);
    report_number("by no address ", GetLastError());
}

/* The name as a network may show it, and whether its end needs room too. */
static void check_name(void)
{
    static const char name[] = "My PC_No.7-@Z`{";
    int(__stdcall *host_name)(char *, int) = (int(__stdcall *)(char *, int)) found("gethostname");
    void *key;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, COMPUTER_NAME_KEY, 0, KEY_ALL_ACCESS, &key) == 0) {
        RegSetValueExA(key, "ComputerName", 0, REG_SZ, name, sizeof(name));
        RegCloseKey(key);
    }
    app_fill(room, 0, sizeof(room));
    report_hex("no room for its end ", (unsigned long) host_name((char *) room, sizeof(name) - 1));
    report_number("with ", GetLastError());
    app_report(output, "name ", (const char *) room);
    report_hex("room ", (unsigned long) host_name((char *) room, sizeof(name)));
    app_report(output, "name ", (const char *) room);
}

static void check_addresses(void)
{
    static const char *const texts[] = {
        "0x1.0X2.03.4", "08.1.1.1",      "1.2.65535", "1.2.65536",       "1.16777215",
        "1.16777216",   "4294967295",    "1..2",      "1.2.3.4\n",       "1.2.3.4\t5",
        "1.2.3.256",    "0xfF.0.0.0xAb", "0xG",       "1.2.3.4;",        "256.1",
        "1.",           "1.2.3.",        "1.256.3",   "255.255.255.255", "4.3.2.1\r",
    };
    unsigned long(__stdcall *address)(const char *) =
        (unsigned long(__stdcall *)(const char *)) found("inet_addr");
    unsigned long(__stdcall *network)(const char *) =
        (unsigned long(__stdcall *)(const char *)) found("inet_network");
    char label[40];

    for (unsigned int index = 0; index < sizeof(texts) / sizeof(texts[0]); index++) {
        unsigned long length = 0;

        label[length++] = 'a';
        label[length++] = ' ';
        for (const char *text = texts[index]; *text != '\0'; text++) {
            label[length++] = (char) (*text < ' ' ? '_' : *text);
        }
        label[length++] = ' ';
        label[length] = '\0';
        report_hex(label, address(texts[index]));
    }
    report_hex("n 1.2.3.4 ", network("1.2.3.4"));
    report_hex("n 1.2 ", network("1.2"));
    report_hex("n 256.1 ", network("256.1"));
    report_hex("n 1.2.3.4.5 ", network("1.2.3.4.5"));
}

static void check_orders(void)
{
    static const unsigned long addresses[] = {0x00000000UL, 0xFFFFFFFFUL, 0x63096409UL,
                                              0x0A6E0A0AUL};
    unsigned long(__stdcall *swap)(unsigned long) =
        (unsigned long(__stdcall *)(unsigned long)) found("ntohl");
    unsigned short(__stdcall *swap_short)(unsigned long) =
        (unsigned short(__stdcall *)(unsigned long)) found("ntohs");
    AddressText text = (AddressText) found("inet_ntoa");

    report_hex("ntohl ", swap(0x12345678UL));
    report_hex("ntohs ", swap_short(0xABCD1234UL));
    for (unsigned int index = 0; index < sizeof(addresses) / sizeof(addresses[0]); index++) {
        app_report(output, "text ", text(addresses[index]));
    }
}

/*
 * The heap gives a load what the one before it gave back, the thread's own
 * memory too. The names asked for with a message hold the library until each
 * is looked up, so that comes first.
 */
static void check_loads(void)
{
    char *first = 0;
    unsigned long loaded = 0;
    unsigned long same = 0;

    while (GetModuleHandleA("WSOCK32.DLL") != 0) {
        Sleep(10);
    }
    for (unsigned int round = 0; round < LOADS; round++) {
        winsock = LoadLibraryA("WSOCK32.DLL");
        if (winsock == 0) {
            break;
        }

        char *text = ((AddressText) found("inet_ntoa"))(0);

        if (start() == 0) {
            loaded++;
        }
        if (round == 0) {
            first = text;
        }
        if (text == first) {
            same++;
        }
        FreeLibrary(winsock);
    }
    report_number("loaded and started ", loaded);
    report_number("in the same memory ", same);
}

void mainCRTStartup(void)
{
    output = GetStdHandle(STD_OUTPUT_HANDLE);
    winsock = LoadLibraryA("WSOCK32.DLL");
    if (winsock == 0) {
        app_report(output, "no ", "WSOCK32.DLL");
        ExitProcess(1);
    }

    check_ordinals();
    check_calls("unstarted, balanced ", "unstarted, unwritten ", "unstarted, refused ",
                WSANOTINITIALISED);
    check_cancel("unstarted cancel ");
    report_number("start ", start());
    check_calls("started, balanced ", "started, unwritten ", "started, refused ", WSAENOTSOCK);
    check_failures();
    start();
    check_cancel("started cancel ");
    check_hook();
    check_sets();
    check_by_address();
    check_name();
    check_addresses();
    check_orders();
    FreeLibrary(winsock);
    check_loads();

    ExitProcess(0);
}
