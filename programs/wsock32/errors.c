/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/* An error in words, for a program that says why a call failed as BSD's perror does. */

#include <stddef.h>

#include "names.h"

typedef struct ErrorWords
{
    int error;
    const char *words;
} ErrorWords;

/*
 * What Windows 95 printed when it was asked for one number after another: C's
 * errors, System V's among them, and Winsock's. w95t.q114per holds 0 to 60 and
 * all of Winsock's; 61 to 152 were asked for by hand in the same run, and
 * winsock.perror holds some of those.
 */
static const ErrorWords known_errors[] = {
    {1, "Not Owner"},
    {2, "No Such file or directory"},
    {3, "No such process"},
    {4, "Interrupted system call"},
    {5, "I/O Error"},
    {6, "No such device or address"},
    {7, "Arg list too long"},
    {8, "Exec format error"},
    {9, "Bad file number"},
    {10, "No children"},
    {11, "Operation would block"},
    {12, "Not enough memory"},
    {13, "Permission denied"},
    {14, "Bad address"},
    {16, "Mount device or directory busy"},
    {17, "File exists"},
    {18, "Cross-device link"},
    {19, "No such device"},
    {20, "Not a directory"},
    {21, "Is a directory"},
    {22, "Invalid argument"},
    {23, "File table overflow"},
    {24, "Too many open files"},
    {25, "Too many open files"},
    {27, "File too large"},
    {28, "No space left on device"},
    {29, "Illegal seek"},
    {30, "Read-only file system"},
    {31, "Too many links"},
    {32, "Broken pipe"},
    {33, "Math argument"},
    {34, "Result too large"},
    {36, "Resource deadlock would occur"},
    {56, "No message of desired type"},
    {57, "Identifier removed"},
    {58, "Channel number out of range"},
    {59, "Level 2 not sychronized"},
    {60, "Level 3 halted"},
    {61, "Level 3 reset"},
    {62, "Link number out of range"},
    {63, "Protocol driver not attached"},
    {64, "No CSI structure available"},
    {65, "Level 2 halted"},
    {66, "Invalid exchange"},
    {67, "Invalid request descriptor"},
    {68, "Exchange full"},
    {69, "No anode"},
    {70, "Invalid request code"},
    {71, "Invalid slot"},
    {73, "Bad font file format"},
    {74, "Device not a stream"},
    {75, "No Data"},
    {76, "Timer expired"},
    {77, "Out of Streams resources"},
    {78, "Machine is not on the network"},
    {79, "Package not installed"},
    {80, "The object is remote"},
    {81, "The link has been severed"},
    {82, "Advertise error"},
    {83, "Srmount error"},
    {84, "Communication error on send"},
    {85, "Protocol error"},
    {86, "Multihop attempted"},
    {87, "Inode is remote"},
    {88, "Cross mount point"},
    {89, "Trying to read unreadable message"},
    {90, "Given log name not unique"},
    {91, "Remote address changed"},
    {92, "Can't access a needed shared library"},
    {93, "Accessing a corrupted shared "},
    {94, "lib section in code file corrupted"},
    {95, "Attempting to link in too many libs"},
    {96, "Attempting to exec a shared library"},
    {100, "Socket operation on non-socket"},
    {101, "Can't assign requested address"},
    {102, "Address already in use"},
    {103, "Address family not supported by protocol family"},
    {104, "Socket type not supported"},
    {105, "Protocol not supported"},
    {106, "No buffer space is available"},
    {107, "Connection timed out"},
    {108, "Socket is already connected"},
    {109, "Socket is not connected"},
    {110, "Bad protocol option"},
    {111, "Connection reset by peer"},
    {112, "Software caused connection abort"},
    {113, "Network is down"},
    {114, "Connection refused"},
    {115, "Host is unreachable"},
    {116, "Protocol is wrong type for socket"},
    {117, "Operation not supported on socket"},
    {118, "IP Subnet table is full"},
    {119, "Subnet module not linked"},
    {120, "Unknown IOCTL call"},
    {121, "Failure in Streams buffer allocation"},
    {122, "ICMP protocol unreachable"},
    {123, "ICMP port unreachable"},
    {124, "ICMP network unreachable"},
    {150, "Invalid Ethernet packet"},
    {151, "Type registration error"},
    {152, "Sockets library not initialized"},

    {10004, "Interrupted system call"},
    {10009, "Bad file number"},
    {10014, "Bad address"},
    {10022, "Invalid argument"},
    {10024, "Too many open files"},
    {10035, "Operation would block"},
    {10036, "Operation now in progress"},
    {10037, "Operation already in progress"},
    {10038, "Socket operation on non-socket"},
    {10039, "Destination address required"},
    {10040, "Message too long"},
    {10041, "Protocol is wrong type for socket"},
    {10042, "Bad protocol option"},
    {10043, "Protocol not supported"},
    {10044, "Socket type not supported"},
    {10045, "Operation not supported on socket"},
    {10046, "Protocol family not supported"},
    {10047, "Address family not supported by protocol family"},
    {10048, "Address already in use"},
    {10049, "Can't assign requested address"},
    {10050, "Network is down"},
    {10051, "ICMP network unreachable"},
    {10052, "Network was reset"},
    {10053, "Software caused connection abort"},
    {10054, "Connection reset by peer"},
    {10055, "No buffer space is supported"},
    {10056, "Socket is already connected"},
    {10057, "Socket is not connected"},
    {10058, "Can't send after socket shutdown"},
    {10059, "Too many references"},
    {10060, "Connection timed out"},
    {10061, "Connection refused"},
    {10062, "Too many levels of symbolic links"},
    {10063, "Name too long"},
    {10064, "Host is down"},
    {10065, "Host is unreachable"},
    {10066, "Directory not empty"},
    {10067, "EPROCLIM returned"},
    {10068, "EUSERS returned"},
    {10069, "Disk quota exceeded"},
    {10070, "ESTALE returned"},
    {10071, "The object is remote"},
    {10091, "System not ready"},
    {10092, "Version is not supported"},
    {11001, "Host not found"},
    {11002, "Try again"},
    {11003, "Non-recoverable error"},
    {11004, "No data record available"},
};

#define FIRST_OF_WINSOCK 10000

static const char *words_of(int error)
{
    for (UINT i = 0; i < sizeof(known_errors) / sizeof(known_errors[0]); i++) {
        if (known_errors[i].error == error) {
            return known_errors[i].words;
        }
    }

    return NULL;
}

static void say(const char *text)
{
    DWORD written;

    (void) WriteFile(GetStdHandle(STD_ERROR_HANDLE), text, text_length(text), &written, 0);
}

/*
 * On standard error: FTP's was still on the screen when its output went to a
 * file. One of Winsock's begins with an arrow, all others with its head alone.
 */
void WINAPI s_perror(const char *text, int error)
{
    const char *words = words_of(error);

    say(words != NULL && error >= FIRST_OF_WINSOCK ? "-> " : "> ");
    say(text != NULL ? text : "");
    say(":");
    say(words != NULL ? words : "Unknown error number");
    say("\n");
}
