/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#include "names.h"

_Static_assert(__builtin_offsetof(HostAnswer, addresses) == 16U, "as Windows 95 has them");
_Static_assert(__builtin_offsetof(HostAnswer, aliases) == 160U, "as Windows 95 has them");
_Static_assert(__builtin_offsetof(HostAnswer, room) == HOST_LISTS_SIZE, "as Windows 95 has it");

void answer_begin(HostAnswer *answer, int address_length)
{
    memset(answer, 0, sizeof(*answer));
    answer->host.h_name = answer->room;
    answer->host.h_aliases = answer->aliases;
    answer->host.h_addrtype = AF_INET;
    answer->host.h_length = (short) address_length;
    answer->host.h_addr_list = answer->addresses;
}

void answer_add_address(HostAnswer *answer, DWORD address)
{
    if (answer->addresses_count == HOST_ADDRESSES_MAX) {
        return;
    }
    answer->addresses[answer->addresses_count++] = answer->room + answer->used;
    *(DWORD *) (answer->room + answer->used) = address;
    answer->used += sizeof(address);
    answer->host.h_name = answer->room + answer->used;
}

/* One there is no more room for is left out. All of the room is 0 at first, and so each ends. */
void answer_add_name(HostAnswer *answer, const char *name, UINT length)
{
    char *at = answer->room + answer->used;

    if (length >= sizeof(answer->room) - answer->used) {
        return;
    }
    if (at != answer->host.h_name) {
        if (answer->aliases_count == HOST_ALIASES_MAX) {
            return;
        }
        answer->aliases[answer->aliases_count++] = at;
    }
    for (UINT i = 0; i < length; i++) {
        at[i] = name[i];
    }
    answer->used += length + 1U;
}

UINT text_length(const char *text)
{
    UINT length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static char small_letter(char character)
{
    return character >= 'A' && character <= 'Z' ? (char) (character + ('a' - 'A')) : character;
}

BOOL same_letters(const char *one, const char *other, UINT length)
{
    for (UINT i = 0; i < length; i++) {
        if (small_letter(one[i]) != small_letter(other[i])) {
            return FALSE;
        }
    }

    return TRUE;
}
