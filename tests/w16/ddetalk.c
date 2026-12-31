/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DDEML as a 16-bit program uses it, one program both ends: a server's
 * instance and a client's, each with a callback of its own. What each call
 * answers, what each callback is told and what the data holds.
 */
#include "kit.h"

/* The header has this one answer a near pointer. */
#define DdeAccessData DdeAccessDataNear
#include <ddeml.h>
#undef DdeAccessData
BYTE FAR *WINAPI DdeAccessData(HDDEDATA data, LPDWORD size);

const char w16_name[] = "W16DDE";

static DWORD server;
static DWORD client;
static HSZ service;
static HSZ topic;
static HSZ item;
static BOOL listening;
static BOOL finished;

/* A string handle's text, "-" for none. */
static void name_of(const char *key, DWORD instance, HSZ name)
{
    char text[32];

    if (name == 0) {
        w16_text(key, "-");
        return;
    }
    text[0] = '?';
    text[1] = '\0';
    (void) DdeQueryString(instance, name, text, sizeof(text), CP_WINANSI);
    w16_text(key, text);
}

/* What a data handle holds, to its first NUL; the size only as whether it is enough. */
static void data_of(HDDEDATA data)
{
    char text[32];
    DWORD size;

    if (data == 0) {
        w16_text("data", "-");
        return;
    }
    size = DdeGetData(data, NULL, 0, 0);
    text[0] = '\0';
    (void) DdeGetData(data, text, sizeof(text) - 1, 0);
    text[sizeof(text) - 1] = '\0';
    w16_text("data", text);
    w16_dec("enough", size > (DWORD) lstrlen(text));
}

static void told(const char *who, DWORD instance, UINT type, UINT format, HCONV conversation,
                 HSZ first, HSZ second, HDDEDATA data, DWORD one, DWORD two)
{
    if (!listening) {
        return;
    }
    w16_line(who);
    w16_hex("type", type, 4);
    w16_dec("format", format);
    w16_dec("conv", conversation != 0);
    name_of("one", instance, first);
    name_of("two", instance, second);
    data_of(data);
    if (type == XTYP_CONNECT) {
        CONVCONTEXT FAR *context = (CONVCONTEXT FAR *) one;

        w16_dec("context", context != NULL);
        if (context != NULL) {
            w16_dec("cb", context->cb);
            w16_dec("flags", context->wFlags);
            w16_dec("page", context->iCodePage);
        }
        w16_dec("same", two);
    } else if (type == XTYP_XACT_COMPLETE) {
        w16_dec("id", one != 0);
        w16_hex("status", two, 8);
    } else if (type != XTYP_ADVSTOP) {
        w16_hex("d1", one, 8);
        w16_hex("d2", two, 8);
    }
    w16_flush();
}

static HDDEDATA text_data(const char *text)
{
    return DdeCreateDataHandle(server, (LPVOID) text, lstrlen(text) + 1, 0, item, CF_TEXT, 0);
}

HDDEDATA FAR PASCAL __export W16DdeServer(UINT type, UINT format, HCONV conversation, HSZ first,
                                          HSZ second, HDDEDATA data, DWORD one, DWORD two)
{
    told("server", server, type, format, conversation, first, second, data, one, two);
    finished = finished || type == XTYP_DISCONNECT;
    switch (type) {
    case XTYP_CONNECT:
    case XTYP_ADVSTART:
        return (HDDEDATA) (DWORD) (DdeCmpStringHandles(first, topic) == 0);
    case XTYP_REQUEST:
        return text_data("asked for");
    case XTYP_ADVREQ:
        return text_data("advised");
    case XTYP_POKE:
    case XTYP_EXECUTE:
        return (HDDEDATA) DDE_FACK;
    default:
        return 0;
    }
}

HDDEDATA FAR PASCAL __export W16DdeClient(UINT type, UINT format, HCONV conversation, HSZ first,
                                          HSZ second, HDDEDATA data, DWORD one, DWORD two)
{
    told("client", client, type, format, conversation, first, second, data, one, two);
    if (type == XTYP_XACT_COMPLETE || type == XTYP_ADVDATA) {
        finished = TRUE;
    }

    return type == XTYP_ADVDATA ? (HDDEDATA) DDE_FACK : 0;
}

/* The task's messages until a callback has what is waited for, or a second has passed. */
static void run_messages(void)
{
    DWORD began = GetTickCount();
    MSG message;

    finished = FALSE;
    while (!finished && GetTickCount() - began < 1000) {
        if (PeekMessage(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessage(&message);
        } else {
            Yield();
        }
    }
}

static HDDEDATA transact(const char *tag, HCONV conversation, LPCSTR bytes, HSZ name, UINT format,
                         UINT type, DWORD timeout)
{
    DWORD result = 0xAAAAAAAAUL;
    HDDEDATA answer;

    w16_line(tag);
    w16_flush();
    answer = DdeClientTransaction((LPVOID) bytes, bytes != NULL ? lstrlen(bytes) + 1 : 0,
                                  conversation, name, format, type, timeout, &result);
    w16_line("answered");
    w16_dec("given", answer != 0);
    if (timeout == TIMEOUT_ASYNC) {
        w16_dec("id", result != 0 && result != 0xAAAAAAAAUL);
    } else {
        w16_hex("result", result & 0xFFFF, 4);
    }
    w16_hex("error", DdeGetLastError(client), 4);
    w16_flush();

    return answer;
}

static void strings(void)
{
    HSZ again = DdeCreateStringHandle(client, "W16Talk", CP_WINANSI);
    HSZ folded = DdeCreateStringHandle(client, "w16TALK", CP_WINANSI);
    char text[8];

    w16_line("strings");
    w16_dec("made", service != 0 && topic != 0 && item != 0);
    w16_dec("same", again == service);
    w16_dec("folded", folded == service);
    w16_dec("compared", DdeCmpStringHandles(service, again));
    w16_dec("other", DdeCmpStringHandles(service, topic) != 0);
    w16_dec("length", DdeQueryString(client, service, NULL, 0, CP_WINANSI));
    w16_dec("cut", DdeQueryString(client, service, text, 4, CP_WINANSI));
    w16_text("text", text);
    w16_dec("kept", DdeKeepStringHandle(client, again) != 0);
    w16_dec("freed", DdeFreeStringHandle(client, again));
    w16_dec("once", DdeFreeStringHandle(client, again));
    w16_dec("twice", DdeFreeStringHandle(client, folded));
    w16_flush();
}

static void data(void)
{
    HDDEDATA made = DdeCreateDataHandle(server, "0123456789", 11, 0, item, CF_TEXT, HDATA_APPOWNED);
    HDDEDATA grown;
    DWORD size = 0;
    LPSTR bytes = (LPSTR) DdeAccessData(made, &size);

    w16_line("data");
    w16_dec("seen", bytes != NULL);
    w16_text("text", bytes != NULL ? bytes : "-");
    w16_dec("enough", size >= 11);
    if (bytes != NULL) {
        bytes[1] = '#';
    }
    w16_dec("left", DdeUnaccessData(made));
    data_of(made);
    grown = DdeAddData(made, "and more", 9, 20);
    w16_dec("grown", grown != 0);
    w16_dec("same", grown == made);
    w16_flush();
    w16_line("grown");
    data_of(grown);
    w16_dec("room", DdeGetData(grown, NULL, 0, 0) >= 29);
    {
        char tail[12];

        w16_dec("read", DdeGetData(grown, tail, 9, 20));
        tail[9] = '\0';
        w16_text("tail", tail);
    }
    w16_dec("freed", DdeFreeDataHandle(grown));
    w16_flush();
}

/* Data changed, and made longer, while the program looks at them. */
static void looked(void)
{
    HDDEDATA made = DdeCreateDataHandle(server, "0123456789", 11, 0, item, CF_TEXT, HDATA_APPOWNED);
    LPSTR bytes = (LPSTR) DdeAccessData(made, NULL);
    DWORD size = 0;
    char tail[12];

    bytes[0] = '#';
    w16_line("looked");
    data_of(made);
    w16_dec("over", DdeAddData(made, "AB", 2, 3) == made);
    data_of(made);
    w16_dec("longer", DdeAddData(made, "and more", 9, 20) == made);
    w16_text("beyond", bytes + 20);
    w16_dec("again", DdeAccessData(made, &size) != NULL);
    w16_dec("enough", size >= 29);
    w16_dec("once", DdeUnaccessData(made));
    w16_dec("left", DdeUnaccessData(made));
    w16_flush();
    w16_line("then");
    data_of(made);
    w16_dec("room", DdeGetData(made, NULL, 0, 0) >= 29);
    w16_dec("read", DdeGetData(made, tail, 9, 20));
    tail[9] = '\0';
    w16_text("tail", tail);
    w16_dec("freed", DdeFreeDataHandle(made));
    w16_flush();
}

static void asked(HCONV conversation, const char *tag)
{
    CONVINFO info;
    UINT got;

    info.cb = sizeof(info);
    info.hUser = 0x77777777UL;
    got = DdeQueryConvInfo(conversation, QID_SYNC, &info);
    w16_line(tag);
    w16_dec("got", got);
    w16_dec("cb", info.cb);
    w16_hex("user", info.hUser, 8);
    w16_dec("partner", info.hConvPartner != 0);
    name_of("service", client, info.hszSvcPartner);
    name_of("asked", client, info.hszServiceReq);
    name_of("topic", client, info.hszTopic);
    w16_flush();
    w16_line("state");
    name_of("item", client, info.hszItem);
    w16_dec("format", info.wFmt);
    w16_hex("type", info.wType, 4);
    w16_hex("status", info.wStatus, 4);
    w16_dec("state", info.wConvst);
    w16_hex("error", info.wLastError, 4);
    w16_dec("list", info.hConvList != 0);
    w16_dec("context", info.ConvCtxt.cb);
    w16_dec("page", info.ConvCtxt.iCodePage);
    w16_flush();
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    PFNCALLBACK served = (PFNCALLBACK) MakeProcInstance((FARPROC) W16DdeServer, instance);
    PFNCALLBACK heard = (PFNCALLBACK) MakeProcInstance((FARPROC) W16DdeClient, instance);
    HCONV conversation;
    HDDEDATA given;
    BOOL posted;

    w16_line("begin");
    w16_dec("server", DdeInitialize(&server, served, APPCLASS_STANDARD, 0));
    w16_dec("client", DdeInitialize(&client, heard, APPCMD_CLIENTONLY, 0));
    w16_dec("ids", server != 0 && client != 0 && server != client);
    w16_flush();
    service = DdeCreateStringHandle(server, "W16Talk", CP_WINANSI);
    topic = DdeCreateStringHandle(server, "Topic", CP_WINANSI);
    item = DdeCreateStringHandle(server, "Item", CP_WINANSI);
    strings();
    data();
    looked();

    w16_line("nobody");
    w16_dec("connected", DdeConnect(client, service, topic, NULL) != 0);
    w16_hex("error", DdeGetLastError(client), 4);
    w16_hex("again", DdeGetLastError(client), 4);
    w16_dec("named", DdeNameService(server, service, 0, DNS_REGISTER) != 0);
    w16_flush();
    listening = TRUE;
    conversation = DdeConnect(client, service, topic, NULL);
    w16_line("connect");
    w16_dec("connected", conversation != 0);
    w16_hex("error", DdeGetLastError(client), 4);
    w16_dec("user", DdeSetUserHandle(conversation, QID_SYNC, 0x12345678UL));
    w16_flush();
    asked(conversation, "conversation");

    given = transact("request", conversation, NULL, item, CF_TEXT, XTYP_REQUEST, 1000);
    w16_line("got");
    data_of(given);
    {
        DWORD size = 0;
        LPCSTR bytes = (LPCSTR) DdeAccessData(given, &size);

        w16_text("seen", bytes != NULL ? bytes : "-");
        w16_dec("enough", size >= 10);
        w16_dec("left", DdeUnaccessData(given));
    }
    w16_dec("freed", DdeFreeDataHandle(given));
    w16_flush();
    (void) transact("poke", conversation, "poked", item, CF_TEXT, XTYP_POKE, 1000);
    (void) transact("execute", conversation, "[Do(it)]", 0, 0, XTYP_EXECUTE, 1000);
    (void) transact("advise", conversation, NULL, item, CF_TEXT, XTYP_ADVSTART, 1000);
    posted = DdePostAdvise(server, topic, item);
    w16_line("posted");
    w16_dec("done", posted);
    w16_flush();
    run_messages();
    (void) transact("unadvise", conversation, NULL, item, CF_TEXT, XTYP_ADVSTOP, 1000);
    (void) transact("later", conversation, NULL, item, CF_TEXT, XTYP_REQUEST, TIMEOUT_ASYNC);
    run_messages();

    w16_line("end of it");
    w16_dec("over", DdeDisconnect(conversation));
    w16_flush();
    run_messages();
    listening = FALSE;
    w16_line("over");
    w16_dec("unnamed", DdeNameService(server, 0, 0, DNS_UNREGISTER) != 0);
    w16_dec("client", DdeUninitialize(client));
    w16_dec("server", DdeUninitialize(server));
    w16_dec("twice", DdeUninitialize(server));
    w16_hex("error", DdeGetLastError(server), 4);
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
