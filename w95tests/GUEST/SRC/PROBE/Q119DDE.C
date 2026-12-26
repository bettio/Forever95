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
 * The DDEML server:
 *
 *   - Q119DDS (/self): a server and a client, each an instance of its own, in
 *     one thread: what DdeNameService, DdeCreateDataHandle, DdePostAdvise,
 *     DdeQueryConvInfo, DdeSetUserHandle, DdeAbandonTransaction and
 *     DdeCmpStringHandles answer, and every transaction the server's callback
 *     is given, with each of the answers it can make.
 *   - Q119DDR (/raw): the same server seen by a client that speaks DDE with
 *     messages of its own: the windows, atoms, blocks and flags it is sent.
 *
 * The seven calls are taken with GetProcAddress, so that the program starts
 * where they are not there and says so.
 */

#include "PROBE.H"

/* These two headers do not say that their calls are imports, as the others do. */
#undef WINAPI
#define WINAPI __declspec(dllimport) __stdcall
#include <dde.h>
#include <ddeml.h>
#undef WINAPI
#define WINAPI __stdcall

#define Q119_MARK 0x5A5A5A5AUL
#define Q119_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

#define Q119_SERVICE "Q119SRV"
#define Q119_TOPIC "Q119TOP"
#define Q119_ITEM "Q119ITEM"

typedef HDDEDATA(WINAPI *Q119NameService)(DWORD, HSZ, HSZ, UINT);
typedef HDDEDATA(WINAPI *Q119CreateData)(DWORD, LPBYTE, DWORD, DWORD, HSZ, UINT, UINT);
typedef BOOL(WINAPI *Q119PostAdvise)(DWORD, HSZ, HSZ);
typedef UINT(WINAPI *Q119QueryInfo)(HCONV, DWORD, CONVINFO *);
typedef BOOL(WINAPI *Q119SetUser)(HCONV, DWORD, DWORD);
typedef BOOL(WINAPI *Q119Abandon)(DWORD, HCONV, DWORD);
typedef int(WINAPI *Q119Compare)(HSZ, HSZ);

static Q119NameService q119_name_service;
static Q119CreateData q119_create_data;
static Q119PostAdvise q119_post_advise;
static Q119QueryInfo q119_query_info;
static Q119SetUser q119_set_user;
static Q119Abandon q119_abandon;
static Q119Compare q119_compare;

static DWORD q119_server;
static DWORD q119_client;
static HSZ q119_service;
static HSZ q119_topic;
static HSZ q119_item;
static HSZ q119_nothing;
/* The client's own, the same texts. */
static HSZ q119_client_service;
static HSZ q119_client_topic;
static HSZ q119_client_item;
static HSZ q119_client_nothing;

/* What the server's callback answers. */
static DWORD q119_allow = TRUE;
static DWORD q119_status = DDE_FACK;
static UINT q119_data_flags;
static HCONV q119_server_conversation;
static HDDEDATA q119_kept;
static const char *q119_text = "first";

static DWORD q119_length(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}

static FARPROC q119_find(const char *name)
{
    FARPROC call = GetProcAddress(GetModuleHandle("USER32.DLL"), name);

    if (call == NULL) {
        probe_start("absent");
        probe_str("f", name);
        probe_end();
    }
    return call;
}

static int q119_bind(void)
{
    q119_name_service = (Q119NameService) q119_find("DdeNameService");
    q119_create_data = (Q119CreateData) q119_find("DdeCreateDataHandle");
    q119_post_advise = (Q119PostAdvise) q119_find("DdePostAdvise");
    q119_query_info = (Q119QueryInfo) q119_find("DdeQueryConvInfo");
    q119_set_user = (Q119SetUser) q119_find("DdeSetUserHandle");
    q119_abandon = (Q119Abandon) q119_find("DdeAbandonTransaction");
    q119_compare = (Q119Compare) q119_find("DdeCmpStringHandles");
    return q119_name_service != NULL && q119_create_data != NULL && q119_post_advise != NULL &&
           q119_query_info != NULL && q119_set_user != NULL && q119_abandon != NULL &&
           q119_compare != NULL;
}

static void q119_string(const char *key, DWORD instance, HSZ string)
{
    char text[32];

    if (string == 0) {
        probe_str(key, "null");
        return;
    }
    text[0] = '\0';
    DdeQueryString(instance, string, text, sizeof(text), CP_WINANSI);
    probe_str(key, text[0] != '\0' ? text : "unread");
}

static void q119_data(HDDEDATA data)
{
    char text[24];
    DWORD size;
    DWORD index;

    if (data == 0) {
        probe_str("d", "null");
        return;
    }
    probe_zero(text, sizeof(text));
    size = DdeGetData(data, NULL, 0, 0);
    DdeGetData(data, (LPBYTE) text, sizeof(text) - 1, 0);
    for (index = 0; index < sizeof(text) - 1; index++) {
        if (text[index] != '\0' && (text[index] < ' ' || text[index] > '~')) {
            text[index] = '.';
        }
    }
    probe_u32("n", size);
    probe_str("t", text);
}

static const char *q119_type_name(UINT type)
{
    static const struct
    {
        UINT type;
        const char *name;
    } names[] = {
        {XTYP_ERROR, "ERROR"},
        {XTYP_ADVDATA, "ADVDATA"},
        {XTYP_ADVREQ, "ADVREQ"},
        {XTYP_ADVSTART, "ADVSTART"},
        {XTYP_ADVSTOP, "ADVSTOP"},
        {XTYP_EXECUTE, "EXECUTE"},
        {XTYP_CONNECT, "CONNECT"},
        {XTYP_CONNECT_CONFIRM, "CONFIRM"},
        {XTYP_XACT_COMPLETE, "COMPLETE"},
        {XTYP_POKE, "POKE"},
        {XTYP_REGISTER, "REGISTER"},
        {XTYP_REQUEST, "REQUEST"},
        {XTYP_DISCONNECT, "DISCONNECT"},
        {XTYP_UNREGISTER, "UNREGISTER"},
        {XTYP_WILDCONNECT, "WILD"},
        {XTYP_MONITOR, "MONITOR"},
    };
    DWORD index;

    for (index = 0; index < Q119_COUNT_OF(names); index++) {
        if (names[index].type == type) {
            return names[index].name;
        }
    }
    return "other";
}

static void q119_event(const char *side, DWORD instance, UINT type, UINT format, HCONV conversation,
                       HSZ first, HSZ second, HDDEDATA data, DWORD data1, DWORD data2)
{
    probe_start(side);
    probe_str("x", q119_type_name(type));
    probe_hex("t", type);
    probe_u32("f", format);
    probe_set("c", (const void *) conversation);
    q119_string("s1", instance, first);
    q119_string("s2", instance, second);
    q119_data(data);
    probe_end();
    probe_start("with");
    /* A context's pointer and a transaction's number are told only as set. */
    if (type == XTYP_CONNECT || type == XTYP_WILDCONNECT || type == XTYP_XACT_COMPLETE) {
        probe_set("d1", (const void *) data1);
    } else {
        probe_hex("d1", data1);
    }
    probe_hex("d2", data2);
    probe_end();
}

static HDDEDATA q119_make_data(HSZ item, UINT format)
{
    return q119_create_data(q119_server, (LPBYTE) q119_text, q119_length(q119_text) + 1, 0, item,
                            format, q119_data_flags);
}

static HDDEDATA CALLBACK q119_serve(UINT type, UINT format, HCONV conversation, HSZ first,
                                    HSZ second, HDDEDATA data, DWORD data1, DWORD data2)
{
    q119_event("srv", q119_server, type, format, conversation, first, second, data, data1, data2);
    switch (type) {
    case XTYP_CONNECT:
        return (HDDEDATA) q119_allow;
    case XTYP_WILDCONNECT: {
        HSZPAIR pairs[2];

        if (!q119_allow) {
            return 0;
        }
        pairs[0].hszSvc = q119_service;
        pairs[0].hszTopic = q119_topic;
        pairs[1].hszSvc = 0;
        pairs[1].hszTopic = 0;
        return q119_create_data(q119_server, (LPBYTE) pairs, sizeof(pairs), 0, 0, 0, 0);
    }
    case XTYP_CONNECT_CONFIRM:
        q119_server_conversation = conversation;
        return 0;
    case XTYP_ADVSTART:
        return (HDDEDATA) q119_allow;
    case XTYP_REQUEST:
    case XTYP_ADVREQ:
        if (!q119_allow || second == q119_nothing) {
            return 0;
        }
        if (q119_kept != 0) {
            return q119_kept;
        }
        return q119_make_data(second, format);
    case XTYP_POKE:
    case XTYP_EXECUTE:
        return (HDDEDATA) q119_status;
    default:
        return 0;
    }
}

static HDDEDATA CALLBACK q119_hear(UINT type, UINT format, HCONV conversation, HSZ first,
                                   HSZ second, HDDEDATA data, DWORD data1, DWORD data2)
{
    q119_event("cli", q119_client, type, format, conversation, first, second, data, data1, data2);
    return (HDDEDATA) (type == XTYP_ADVDATA ? DDE_FACK : 0);
}

static void q119_pump(void)
{
    DWORD start = GetTickCount();
    MSG message;

    do {
        while (PeekMessage(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessage(&message);
        }
        Sleep(10);
    } while (GetTickCount() - start < 300);
}

static void q119_info(const char *name, HCONV conversation, DWORD id, DWORD instance)
{
    CONVINFO info;
    UINT answer;

    probe_zero(&info, sizeof(info));
    info.cb = sizeof(info);
    answer = q119_query_info(conversation, id, &info);
    probe_start("info");
    probe_str("f", name);
    probe_u32("r", answer);
    probe_u32("cb", info.cb);
    probe_hex("user", info.hUser);
    probe_set("part", (const void *) info.hConvPartner);
    probe_hex("err", DdeGetLastError(instance));
    probe_end();
    if (answer == 0) {
        return;
    }
    probe_start("names");
    q119_string("sp", instance, info.hszSvcPartner);
    q119_string("sr", instance, info.hszServiceReq);
    q119_string("top", instance, info.hszTopic);
    q119_string("item", instance, info.hszItem);
    probe_end();
    probe_start("state");
    probe_u32("fmt", info.wFmt);
    probe_hex("type", info.wType);
    probe_hex("st", info.wStatus);
    probe_hex("cs", info.wConvst);
    probe_hex("le", info.wLastError);
    probe_set("list", (const void *) info.hConvList);
    probe_u32("ccb", info.ConvCtxt.cb);
    probe_u32("cp", (DWORD) info.ConvCtxt.iCodePage);
    probe_end();
}

static HDDEDATA q119_transact(const char *name, HCONV conversation, const char *send, HSZ item,
                              UINT format, UINT type, DWORD timeout)
{
    DWORD result = 0x97979797UL;
    HDDEDATA answer;
    UINT error;

    probe_start("ask");
    probe_str("f", name);
    probe_end();
    answer = DdeClientTransaction((LPBYTE) send, send != NULL ? q119_length(send) + 1 : 0,
                                  conversation, item, format, type, timeout, &result);
    error = DdeGetLastError(q119_client);
    probe_start("got");
    probe_str("f", name);
    if (type == XTYP_REQUEST && timeout != TIMEOUT_ASYNC) {
        q119_data(answer);
    } else {
        probe_hex("r", (DWORD) answer);
    }
    if (timeout == TIMEOUT_ASYNC) {
        probe_str("res", result != 0x97979797UL && result != 0 ? "set" : "none");
    } else {
        probe_hex("res", result);
    }
    probe_hex("err", error);
    probe_end();
    if (type == XTYP_REQUEST && timeout != TIMEOUT_ASYNC && answer != 0) {
        DdeFreeDataHandle(answer);
    }
    q119_pump();
    return timeout == TIMEOUT_ASYNC ? (HDDEDATA) result : answer;
}

static HCONV q119_connect(const char *name, HSZ service, HSZ topic)
{
    HCONV conversation;
    UINT error;

    probe_start("call");
    probe_str("f", name);
    probe_end();
    conversation = DdeConnect(q119_client, service, topic, NULL);
    error = DdeGetLastError(q119_client);
    probe_start("conv");
    probe_str("f", name);
    probe_set("r", (const void *) conversation);
    probe_hex("err", error);
    probe_end();
    q119_pump();
    return conversation;
}

static void q119_register(const char *name, HSZ service, UINT command)
{
    HDDEDATA answer = q119_name_service(q119_server, service, 0, command);

    probe_start("name");
    probe_str("f", name);
    probe_hex("r", (DWORD) answer);
    probe_hex("err", DdeGetLastError(q119_server));
    probe_end();
    q119_pump();
}

static void q119_compared(const char *name, HSZ first, HSZ second)
{
    probe_start("cmp");
    probe_str("f", name);
    probe_s32("r", q119_compare(first, second));
    probe_end();
}

static void q119_strings(void)
{
    HSZ lower = DdeCreateStringHandle(q119_server, "q119srv", CP_WINANSI);
    HSZ first = DdeCreateStringHandle(q119_server, "Q119AAA", CP_WINANSI);
    HSZ last = DdeCreateStringHandle(q119_server, "Q119ZZZ", CP_WINANSI);

    probe_phase("strings");
    q119_compared("same", q119_service, q119_service);
    q119_compared("the client's", q119_service, q119_client_service);
    q119_compared("lower", q119_service, lower);
    q119_compared("before", first, last);
    q119_compared("after", last, first);
    q119_compared("null first", 0, first);
    q119_compared("null second", first, 0);
    q119_compared("nulls", 0, 0);
    DdeFreeStringHandle(q119_server, lower);
    DdeFreeStringHandle(q119_server, first);
    DdeFreeStringHandle(q119_server, last);
}

static void q119_made(const char *name, const char *text, DWORD size, DWORD offset, UINT flags)
{
    HDDEDATA data = q119_create_data(q119_server, (LPBYTE) text, size, offset, q119_item, CF_TEXT,
                                     flags);
    UINT error = DdeGetLastError(q119_server);

    probe_start("make");
    probe_str("f", name);
    probe_set("r", (const void *) data);
    q119_data(data);
    probe_hex("err", error);
    probe_s32("free", DdeFreeDataHandle(data));
    probe_hex("err2", DdeGetLastError(q119_server));
    probe_end();
}

static void q119_handles(void)
{
    probe_phase("data");
    q119_made("text", "text", 5, 0, 0);
    q119_made("at 3", "text", 5, 3, 0);
    q119_made("empty", "text", 0, 0, 0);
    q119_made("no source", NULL, 10, 0, 0);
    q119_made("owned", "text", 5, 0, HDATA_APPOWNED);
}

static void q119_transactions(HCONV conversation)
{
    DWORD id;
    BOOL answer;

    probe_phase("request");
    q119_transact("request", conversation, NULL, q119_client_item, CF_TEXT, XTYP_REQUEST, 5000);
    q119_info("server after", q119_server_conversation, QID_SYNC, q119_server);
    q119_transact("nothing", conversation, NULL, q119_client_nothing, CF_TEXT, XTYP_REQUEST, 5000);
    q119_text = "owned";
    q119_data_flags = HDATA_APPOWNED;
    q119_kept = q119_make_data(q119_item, CF_TEXT);
    q119_transact("owned", conversation, NULL, q119_client_item, CF_TEXT, XTYP_REQUEST, 5000);
    q119_transact("owned again", conversation, NULL, q119_client_item, CF_TEXT, XTYP_REQUEST, 5000);
    probe_start("free");
    probe_s32("r", DdeFreeDataHandle(q119_kept));
    probe_end();
    q119_kept = 0;
    q119_data_flags = 0;

    probe_phase("poke");
    q119_transact("poke", conversation, "poked", q119_client_item, CF_TEXT, XTYP_POKE, 5000);
    q119_status = DDE_FBUSY;
    q119_transact("poke busy", conversation, "poked", q119_client_item, CF_TEXT, XTYP_POKE, 5000);
    q119_status = 0;
    q119_transact("poke no", conversation, "poked", q119_client_item, CF_TEXT, XTYP_POKE, 5000);
    q119_status = DDE_FACK | 7;
    q119_transact("poke 7", conversation, "poked", q119_client_item, CF_TEXT, XTYP_POKE, 5000);

    probe_phase("execute");
    q119_status = DDE_FACK;
    q119_transact("execute", conversation, "[do]", 0, 0, XTYP_EXECUTE, 5000);
    q119_status = DDE_FBUSY;
    q119_transact("execute busy", conversation, "[do]", 0, 0, XTYP_EXECUTE, 5000);
    q119_status = 0;
    q119_transact("execute no", conversation, "[do]", 0, 0, XTYP_EXECUTE, 5000);
    q119_status = DDE_FACK;

    probe_phase("advise");
    q119_text = "hot";
    q119_transact("hot", conversation, NULL, q119_client_item, CF_TEXT, XTYP_ADVSTART, 5000);
    q119_text = "hotter";
    answer = q119_post_advise(q119_server, q119_topic, q119_item);
    probe_start("post");
    probe_s32("r", answer);
    probe_hex("err", DdeGetLastError(q119_server));
    probe_end();
    q119_pump();
    q119_text = "for all";
    answer = q119_post_advise(q119_server, 0, 0);
    probe_start("post all");
    probe_s32("r", answer);
    probe_end();
    q119_pump();
    answer = q119_post_advise(q119_server, q119_topic, q119_nothing);
    probe_start("post other");
    probe_s32("r", answer);
    probe_hex("err", DdeGetLastError(q119_server));
    probe_end();
    q119_pump();
    q119_transact("stop", conversation, NULL, q119_client_item, CF_TEXT, XTYP_ADVSTOP, 5000);
    answer = q119_post_advise(q119_server, q119_topic, q119_item);
    probe_start("post none");
    probe_s32("r", answer);
    probe_end();
    q119_pump();
    q119_transact("warm", conversation, NULL, q119_client_item, CF_TEXT,
                  XTYP_ADVSTART | XTYPF_NODATA, 5000);
    q119_post_advise(q119_server, q119_topic, q119_item);
    q119_pump();
    q119_transact("stop warm", conversation, NULL, q119_client_item, CF_TEXT, XTYP_ADVSTOP, 5000);
    q119_transact("asked", conversation, NULL, q119_client_item, CF_TEXT,
                  XTYP_ADVSTART | XTYPF_ACKREQ, 5000);
    q119_post_advise(q119_server, q119_topic, q119_item);
    q119_post_advise(q119_server, q119_topic, q119_item);
    q119_pump();
    q119_transact("stop asked", conversation, NULL, q119_client_item, CF_TEXT, XTYP_ADVSTOP, 5000);
    q119_allow = FALSE;
    q119_transact("refused", conversation, NULL, q119_client_item, CF_TEXT, XTYP_ADVSTART, 5000);
    q119_transact("never on", conversation, NULL, q119_client_item, CF_TEXT, XTYP_ADVSTOP, 5000);
    q119_allow = TRUE;

    probe_phase("async");
    q119_text = "later";
    q119_transact("request later", conversation, NULL, q119_client_item, CF_TEXT, XTYP_REQUEST,
                  TIMEOUT_ASYNC);
    probe_phase("abandon");
    id = 0;
    DdeClientTransaction(NULL, 0, conversation, q119_client_item, CF_TEXT, XTYP_REQUEST,
                         TIMEOUT_ASYNC, &id);
    if (id != 0) {
        q119_info("one", conversation, id, q119_client);
        answer = q119_set_user(conversation, id, 77);
        probe_start("user");
        probe_s32("r", answer);
        probe_end();
        q119_info("one after", conversation, id, q119_client);
    }
    answer = q119_abandon(q119_client, conversation, id);
    probe_start("drop");
    probe_s32("r", answer);
    probe_hex("err", DdeGetLastError(q119_client));
    probe_end();
    q119_pump();
    answer = q119_abandon(q119_client, conversation, id);
    probe_start("drop again");
    probe_s32("r", answer);
    probe_hex("err", DdeGetLastError(q119_client));
    probe_end();
    DdeClientTransaction(NULL, 0, conversation, q119_client_item, CF_TEXT, XTYP_REQUEST,
                         TIMEOUT_ASYNC, &id);
    answer = q119_abandon(q119_client, 0, 0);
    probe_start("drop all");
    probe_s32("r", answer);
    probe_hex("err", DdeGetLastError(q119_client));
    probe_end();
    q119_pump();
}

static void q119_begin(UINT client_flags)
{
    UINT answer = DdeInitialize(&q119_server, q119_serve, APPCLASS_STANDARD, 0);

    probe_start("init");
    probe_str("f", "server");
    probe_hex("r", answer);
    probe_end();
    answer = DdeInitialize(&q119_client, q119_hear, client_flags, 0);
    probe_start("init");
    probe_str("f", "client");
    probe_hex("r", answer);
    probe_end();
    q119_service = DdeCreateStringHandle(q119_server, Q119_SERVICE, CP_WINANSI);
    q119_topic = DdeCreateStringHandle(q119_server, Q119_TOPIC, CP_WINANSI);
    q119_item = DdeCreateStringHandle(q119_server, Q119_ITEM, CP_WINANSI);
    q119_nothing = DdeCreateStringHandle(q119_server, "Q119NONE", CP_WINANSI);
    q119_client_service = DdeCreateStringHandle(q119_client, Q119_SERVICE, CP_WINANSI);
    q119_client_topic = DdeCreateStringHandle(q119_client, Q119_TOPIC, CP_WINANSI);
    q119_client_item = DdeCreateStringHandle(q119_client, Q119_ITEM, CP_WINANSI);
    q119_client_nothing = DdeCreateStringHandle(q119_client, "Q119NONE", CP_WINANSI);
}

static void q119_self_entry(void)
{
    HCONV conversation;
    BOOL answer;

    q119_begin(APPCLASS_STANDARD);
    q119_strings();
    q119_handles();

    probe_phase("unregistered");
    q119_connect("unregistered", q119_client_service, q119_client_topic);

    probe_phase("register");
    q119_register("register", q119_service, DNS_REGISTER);
    q119_allow = FALSE;
    q119_connect("refused", q119_client_service, q119_client_topic);
    q119_allow = TRUE;
    q119_connect("another", q119_client_nothing, q119_client_topic);
    q119_register("filter off", 0, DNS_FILTEROFF);
    q119_allow = FALSE;
    q119_connect("another", q119_client_nothing, q119_client_topic);
    q119_allow = TRUE;
    q119_register("filter on", 0, DNS_FILTERON);

    probe_phase("connect");
    conversation = q119_connect("allowed", q119_client_service, q119_client_topic);
    q119_info("client", conversation, QID_SYNC, q119_client);
    q119_info("server", q119_server_conversation, QID_SYNC, q119_server);
    answer = q119_set_user(q119_server_conversation, QID_SYNC, 0x1234);
    probe_start("user");
    probe_s32("r", answer);
    probe_hex("err", DdeGetLastError(q119_server));
    probe_end();
    q119_info("server", q119_server_conversation, QID_SYNC, q119_server);
    q119_info("no such", (HCONV) 0x12345678UL, QID_SYNC, q119_server);

    q119_transactions(conversation);

    probe_phase("end");
    answer = DdeDisconnect(conversation);
    probe_start("disconnect");
    probe_str("f", "client");
    probe_s32("r", answer);
    probe_end();
    q119_pump();
    q119_info("server", q119_server_conversation, QID_SYNC, q119_server);
    conversation = q119_connect("once more", q119_client_service, q119_client_topic);
    answer = DdeDisconnect(q119_server_conversation);
    probe_start("disconnect");
    probe_str("f", "server");
    probe_s32("r", answer);
    probe_end();
    q119_pump();
    q119_transact("too late", conversation, NULL, q119_client_item, CF_TEXT, XTYP_REQUEST, 1000);

    probe_phase("wild");
    conversation = q119_connect("any topic", q119_client_service, 0);
    DdeDisconnect(conversation);
    q119_pump();
    conversation = q119_connect("anyone", 0, q119_client_topic);
    DdeDisconnect(conversation);
    q119_pump();

    probe_phase("over");
    q119_connect("left", q119_client_service, q119_client_topic);
    q119_register("unregister", q119_service, DNS_UNREGISTER);
    q119_connect("gone", q119_client_service, q119_client_topic);
    answer = DdeUninitialize(q119_server);
    probe_start("uninit");
    probe_s32("r", answer);
    probe_end();
    q119_pump();
    answer = DdeUninitialize(q119_client);
    probe_start("uninit");
    probe_s32("r", answer);
    probe_end();
}

/* A client that speaks with messages. */

static HWND q119_window;
static HWND q119_partner;

static void q119_atom(const char *key, UINT atom)
{
    char text[32];

    if (atom == 0) {
        probe_str(key, "0");
    } else if (GlobalGetAtomName((ATOM) atom, text, sizeof(text)) == 0) {
        probe_str(key, "none");
    } else {
        probe_str(key, text);
    }
}

static void q119_heard(UINT message, WPARAM wparam, LPARAM lparam)
{
    UINT low = 0;
    UINT high = 0;
    char name[32];

    if (message == WM_DDE_ACK && q119_partner == NULL) {
        /* The answer to WM_DDE_INITIATE: atoms, sent. */
        q119_partner = (HWND) wparam;
        name[0] = '\0';
        GetClassName(q119_partner, name, sizeof(name));
        probe_start("ack0");
        q119_atom("app", LOWORD(lparam));
        q119_atom("top", HIWORD(lparam));
        probe_str("class", name);
        probe_s32("child", GetParent(q119_partner) != NULL);
        probe_s32("mine", InSendMessage() == 0);
        probe_end();
        return;
    }
    probe_start("raw");
    switch (message) {
    case WM_DDE_ACK:
        UnpackDDElParam(message, lparam, &low, &high);
        probe_str("m", "ACK");
        probe_hex("lo", low);
        if (high >= 0xC000 && high <= 0xFFFF) {
            q119_atom("a", high);
        } else {
            probe_set("h", (const void *) high);
        }
        probe_end();
        FreeDDElParam(message, lparam);
        break;
    case WM_DDE_DATA: {
        const DDEDATA *data;

        UnpackDDElParam(message, lparam, &low, &high);
        probe_str("m", "DATA");
        q119_atom("a", high);
        if (low == 0) {
            probe_str("d", "null");
            probe_end();
            break;
        }
        data = (const DDEDATA *) GlobalLock((HGLOBAL) low);
        probe_u32("size", GlobalSize((HGLOBAL) low));
        probe_hex("head", *(const DWORD *) data);
        probe_str("t", (const char *) data->Value);
        probe_end();
        if (data->fAckReq) {
            GlobalUnlock((HGLOBAL) low);
            PostMessage(q119_partner, WM_DDE_ACK, (WPARAM) q119_window,
                        ReuseDDElParam(lparam, WM_DDE_DATA, WM_DDE_ACK, DDE_FACK, high));
        } else {
            GlobalUnlock((HGLOBAL) low);
        }
        break;
    }
    case WM_DDE_TERMINATE:
        probe_str("m", "TERMINATE");
        probe_s32("same", (HWND) wparam == q119_partner);
        probe_hex("lp", lparam);
        probe_end();
        break;
    default:
        probe_str("m", "other");
        probe_hex("n", message);
        probe_end();
        break;
    }
}

static LRESULT CALLBACK q119_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message >= WM_DDE_FIRST && message <= WM_DDE_LAST) {
        q119_heard(message, wparam, lparam);
        return 0;
    }
    return DefWindowProc(window, message, wparam, lparam);
}

static HGLOBAL q119_block(WORD flags, UINT format, const char *text)
{
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, 64);
    WORD *words = (WORD *) GlobalLock(block);
    char *target = (char *) (words + 2);

    probe_zero(words, 64);
    words[0] = flags;
    words[1] = (WORD) format;
    while (*text != '\0') {
        *target++ = *text++;
    }
    GlobalUnlock(block);
    return block;
}

static void q119_step(const char *name)
{
    probe_start("step");
    probe_str("f", name);
    probe_end();
}

static void q119_raw_talk(void)
{
    ATOM item = GlobalAddAtom(Q119_ITEM);
    ATOM nothing = GlobalAddAtom("Q119NONE");
    HGLOBAL block;
    char *command;

    q119_text = "plain";
    q119_step("request");
    PostMessage(q119_partner, WM_DDE_REQUEST, (WPARAM) q119_window, MAKELPARAM(CF_TEXT, item));
    q119_pump();
    q119_step("request nothing");
    PostMessage(q119_partner, WM_DDE_REQUEST, (WPARAM) q119_window, MAKELPARAM(CF_TEXT, nothing));
    q119_pump();
    q119_step("poke");
    item = GlobalAddAtom(Q119_ITEM);
    block = q119_block(0x2000, CF_TEXT, "poked");
    PostMessage(q119_partner, WM_DDE_POKE, (WPARAM) q119_window,
                PackDDElParam(WM_DDE_POKE, (UINT) block, item));
    q119_pump();
    q119_step("execute");
    block = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, 16);
    command = (char *) GlobalLock(block);
    lstrcpy(command, "[do]");
    GlobalUnlock(block);
    PostMessage(q119_partner, WM_DDE_EXECUTE, (WPARAM) q119_window, (LPARAM) block);
    q119_pump();
    GlobalFree(block);
    q119_step("advise");
    item = GlobalAddAtom(Q119_ITEM);
    block = q119_block(0, CF_TEXT, "");
    PostMessage(q119_partner, WM_DDE_ADVISE, (WPARAM) q119_window,
                PackDDElParam(WM_DDE_ADVISE, (UINT) block, item));
    q119_pump();
    q119_text = "changed";
    q119_post_advise(q119_server, q119_topic, q119_item);
    q119_pump();
    q119_step("unadvise");
    item = GlobalAddAtom(Q119_ITEM);
    PostMessage(q119_partner, WM_DDE_UNADVISE, (WPARAM) q119_window, MAKELPARAM(CF_TEXT, item));
    q119_pump();
    q119_step("advise asked, deferred");
    item = GlobalAddAtom(Q119_ITEM);
    block = q119_block(0xC000, CF_TEXT, "");
    PostMessage(q119_partner, WM_DDE_ADVISE, (WPARAM) q119_window,
                PackDDElParam(WM_DDE_ADVISE, (UINT) block, item));
    q119_pump();
    q119_post_advise(q119_server, q119_topic, q119_item);
    q119_pump();
    q119_step("unadvise all");
    PostMessage(q119_partner, WM_DDE_UNADVISE, (WPARAM) q119_window, 0);
    q119_pump();
}

static void q119_raw_open(void)
{
    ATOM service = GlobalAddAtom(Q119_SERVICE);
    ATOM topic = GlobalAddAtom(Q119_TOPIC);

    q119_partner = NULL;
    SendMessage(HWND_BROADCAST, WM_DDE_INITIATE, (WPARAM) q119_window, MAKELPARAM(service, topic));
    GlobalDeleteAtom(service);
    GlobalDeleteAtom(topic);
    probe_start("open");
    probe_s32("r", q119_partner != NULL);
    probe_end();
    q119_pump();
}

static void q119_raw_entry(void)
{
    WNDCLASS window_class;
    BOOL answer;

    probe_zero(&window_class, sizeof(window_class));
    window_class.lpfnWndProc = q119_window_proc;
    window_class.hInstance = GetModuleHandle(NULL);
    window_class.lpszClassName = "Q119RAW";
    RegisterClass(&window_class);
    q119_window = CreateWindow("Q119RAW", "Q119RAW", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, NULL,
                               NULL, window_class.hInstance, NULL);
    q119_begin(APPCMD_CLIENTONLY | CBF_SKIP_ALLNOTIFICATIONS);
    q119_register("register", q119_service, DNS_REGISTER);
    probe_phase("open");
    q119_raw_open();
    if (q119_partner == NULL) {
        return;
    }
    probe_phase("talk");
    q119_raw_talk();
    probe_phase("client ends");
    PostMessage(q119_partner, WM_DDE_TERMINATE, (WPARAM) q119_window, 0);
    q119_pump();
    probe_start("window");
    probe_s32("there", IsWindow(q119_partner));
    probe_end();
    probe_phase("server ends");
    q119_raw_open();
    if (q119_partner != NULL) {
        answer = DdeDisconnect(q119_server_conversation);
        probe_start("disconnect");
        probe_s32("r", answer);
        probe_end();
        q119_pump();
        PostMessage(q119_partner, WM_DDE_TERMINATE, (WPARAM) q119_window, 0);
        q119_pump();
        probe_start("window");
        probe_s32("there", IsWindow(q119_partner));
        probe_end();
    }
    DdeUninitialize(q119_client);
    DdeUninitialize(q119_server);
    DestroyWindow(q119_window);
}

void w95t_entry(void)
{
    int raw = probe_has_argument("/raw");

    probe_begin(raw ? "Q119DDR" : "Q119DDS");
    probe_no_fault_box();
    if (q119_bind()) {
        if (raw) {
            q119_raw_entry();
        } else {
            q119_self_entry();
        }
    }
    probe_finish();
}
