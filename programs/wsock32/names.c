/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * The names Winsock knows, on a PC without a network (ADR-673): its own, and
 * no other's (Q113WNAM).
 */

#include "winsock.h"

#define ERROR_FILE_NOT_FOUND 2UL
#define MAX_COMPUTERNAME_LENGTH 15

__declspec(dllimport) BOOL WINAPI GetComputerNameA(char *lpBuffer, DWORD *nSize);

/* What a network's names allow stays, in lower case; anything else is a '-' (PROVISIONAL). */
static char name_character(char character)
{
    if (character >= 'A' && character <= 'Z') {
        return (char) (character + ('a' - 'A'));
    }
    if ((character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') ||
        character == '.') {
        return character;
    }

    return '-';
}

/*
 * The computer's name. It succeeds with the error Windows 95 leaves when it
 * finds no domain to put behind the name. Room for the name without its end is
 * too little (PROVISIONAL).
 */
int WINAPI gethostname(char *name, int namelen)
{
    char own[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD size = sizeof(own);
    int length = 0;

    if (winsock_enter() == 0) {
        return SOCKET_ERROR;
    }
    if (!GetComputerNameA(own, &size)) {
        own[0] = '\0';
    }
    while (own[length] != '\0') {
        length++;
    }
    if (namelen <= length) {
        SetLastError(WSAEFAULT);
        return SOCKET_ERROR;
    }
    for (int index = 0; index < length; index++) {
        name[index] = name_character(own[index]);
    }
    name[length] = '\0';
    SetLastError(ERROR_FILE_NOT_FOUND);

    return 0;
}

/* Without a network no name has an address, not even "localhost", an address in digits or none. */
void *WINAPI gethostbyname(const char *name)
{
    (void) name;
    if (winsock_enter() != 0) {
        SetLastError(WSANO_DATA);
    }

    return 0;
}

/* Windows 95 looks in the file HOSTS as well, which is not read yet. */
void *WINAPI gethostbyaddr(const char *addr, int len, int type)
{
    (void) len;
    if (winsock_enter() != 0) {
        SetLastError(addr != 0 && type != AF_INET ? WSANO_RECOVERY : WSANO_DATA);
    }

    return 0;
}

/* Ends the wait for a name that a message was to bring: none is ever open, and 0 is no error. */
int WINAPI WSACancelAsyncRequest(HANDLE hAsyncTaskHandle)
{
    if (winsock_enter() == 0) {
        return SOCKET_ERROR;
    }
    if (hAsyncTaskHandle != 0) {
        SetLastError(WSAEINVAL);
        return SOCKET_ERROR;
    }

    return 0;
}
