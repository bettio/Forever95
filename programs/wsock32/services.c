/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#include "services.h"

/* The word as a text of the answer's own; "" when there is no more room. */
static char *keep(ServiceAnswer *answer, const Span *word)
{
    UINT length = (UINT) (word->end - word->at);
    char *text = answer->names + answer->used;

    if (length + 1U >= SERVICE_NAMES_SIZE - answer->used) {
        return answer->names + SERVICE_NAMES_SIZE - 1U;
    }
    for (UINT i = 0; i < length; i++) {
        text[i] = word->at[i];
    }
    answer->used += length + 1U;

    return text;
}

static void keep_aliases(ServiceAnswer *answer, Span line)
{
    UINT count = 0;
    Span word;

    while (count < SERVICE_ALIASES_MAX && next_word(&line, &word)) {
        answer->aliases[count++] = keep(answer, &word);
    }
}

/* Its own name, or one of the others behind the second word. */
static BOOL is_called(const Span *own, Span others, const char *name)
{
    Span word;

    if (word_is(own, name)) {
        return TRUE;
    }
    while (next_word(&others, &word)) {
        if (word_is(&word, name)) {
            return TRUE;
        }
    }

    return FALSE;
}

/* The next line that has a name and a number, which is left behind both. */
static BOOL next_entry(Table *table, Span *line, Span *name, Span *number)
{
    while (table_line(table, line)) {
        if (next_word(line, name) && next_word(line, number) && *number->at >= '0' &&
            *number->at <= '9') {
            return TRUE;
        }
    }

    return FALSE;
}

/* "21/tcp": what is behind the number and one character is the protocol. */
DWORD service_find(const ServiceQuestion *question, ServiceAnswer *answer)
{
    DWORD error = WSANO_DATA;
    Table table;
    Span line;
    Span name;
    Span protocol;

    if (!table_open(&table, "\\SERVICES")) {
        return WSANO_RECOVERY;
    }
    while (error != 0 && next_entry(&table, &line, &name, &protocol)) {
        DWORD port = word_number(&protocol);

        protocol.at += protocol.at != protocol.end ? 1 : 0;
        if ((question->name != 0 ? !is_called(&name, line, question->name)
                                 : port != question->number) ||
            (question->protocol != 0 && !word_is(&protocol, question->protocol))) {
            continue;
        }
        memset(answer, 0, sizeof(*answer));
        answer->told.service.s_name = keep(answer, &name);
        answer->told.service.s_aliases = answer->aliases;
        answer->told.service.s_port = htons((WORD) port);
        answer->told.service.s_proto = keep(answer, &protocol);
        keep_aliases(answer, line);
        error = 0;
    }
    table_close(&table);

    return error;
}

DWORD protocol_find(const ServiceQuestion *question, ServiceAnswer *answer)
{
    DWORD error = WSANO_DATA;
    Table table;
    Span line;
    Span name;
    Span number;

    if (!table_open(&table, "\\PROTOCOL")) {
        return WSANO_RECOVERY;
    }
    while (error != 0 && next_entry(&table, &line, &name, &number)) {
        DWORD protocol = word_number(&number);

        if (question->name != 0 ? !is_called(&name, line, question->name)
                                : protocol != question->number) {
            continue;
        }
        memset(answer, 0, sizeof(*answer));
        answer->told.protocol.p_name = keep(answer, &name);
        answer->told.protocol.p_aliases = answer->aliases;
        answer->told.protocol.p_proto = (short) protocol;
        keep_aliases(answer, line);
        error = 0;
    }
    table_close(&table);

    return error;
}

/* The calling thread's answer to a question, or NULL with the last error. */
static ServiceAnswer *answer_to(const ServiceQuestion *question,
                                DWORD (*find)(const ServiceQuestion *, ServiceAnswer *))
{
    WinsockThread *thread = winsock_enter();
    DWORD error;

    if (thread == 0) {
        return 0;
    }
    if (thread->service == 0) {
        thread->service = HeapAlloc(GetProcessHeap(), 0, sizeof(*thread->service));
    }
    error = thread->service != 0 ? find(question, thread->service) : WSAENOBUFS;
    SetLastError(error);

    return error == 0 ? thread->service : 0;
}

SERVENT *WINAPI getservbyname(const char *name, const char *proto)
{
    ServiceQuestion question = {.name = name, .protocol = proto};
    ServiceAnswer *answer = answer_to(&question, service_find);

    return answer != 0 ? &answer->told.service : 0;
}

SERVENT *WINAPI getservbyport(int port, const char *proto)
{
    ServiceQuestion question = {.number = ntohs((WORD) port), .protocol = proto};
    ServiceAnswer *answer = answer_to(&question, service_find);

    return answer != 0 ? &answer->told.service : 0;
}

PROTOENT *WINAPI getprotobyname(const char *name)
{
    ServiceQuestion question = {.name = name};
    ServiceAnswer *answer = answer_to(&question, protocol_find);

    return answer != 0 ? &answer->told.protocol : 0;
}

PROTOENT *WINAPI getprotobynumber(int number)
{
    ServiceQuestion question = {.number = (DWORD) number};
    ServiceAnswer *answer = answer_to(&question, protocol_find);

    return answer != 0 ? &answer->told.protocol : 0;
}
