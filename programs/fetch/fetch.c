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
 * FETCH.EXE: a page of a web server, by the name of its computer.
 *
 *   FETCH [/W] [http://]HOST[:PORT][/PATH]
 *
 * It says which address the name has, asks for the page as HTTP 1.0 has it, and
 * shows how the answer begins. With /W it waits for Enter then, for a window of
 * its own closes with it. It ends with 0 when the page came.
 */

#include "../nettext/nettext.h"
#include "winsock_api.h"

#define HTTP_PORT 80UL
#define ARGUMENTS_SIZE 1024U
#define PIECE_SIZE 8192

/* What is shown of a page. */
#define SHOWN_LINES 24UL

/* What is asked for, each part cut out of the command line. */
typedef struct Page
{
    const char *host;
    /* As it was given, or NULL for the web's own. */
    const char *port_text;
    DWORD port;
    /* Behind the first '/'. */
    const char *path;
} Page;

static BOOL begins(const char *text, const char *with)
{
    while (*with != '\0' && *text == *with) {
        text++;
        with++;
    }

    return *with == '\0';
}

static char *find_character(char *text, char character)
{
    while (*text != '\0' && *text != character) {
        text++;
    }

    return *text != '\0' ? text : 0;
}

/* FALSE when it is none, which has been said. */
static BOOL read_page(char *text, Page *page)
{
    static const char scheme[] = "http://";

    if (begins(text, scheme)) {
        text += sizeof(scheme) - 1U;
    }

    char *slash = find_character(text, '/');

    page->path = "";
    if (slash != 0) {
        *slash = '\0';
        page->path = slash + 1;
    }

    char *colon = find_character(text, ':');

    page->host = text;
    page->port_text = 0;
    page->port = HTTP_PORT;
    if (*text == '\0' || text == colon) {
        say("usage: FETCH [/W] [http://]HOST[:PORT][/PATH]\n");
        return FALSE;
    }
    if (colon != 0) {
        const char *number = colon + 1;

        *colon = '\0';
        page->port_text = colon + 1;
        if (!read_number(&number, 0xFFFFUL, &page->port) || *number != '\0') {
            say("a port that is no number\n");
            return FALSE;
        }
    }

    return TRUE;
}

/* An address in digits is no name, and is not looked up. */
static BOOL find(const char *host, DWORD *address)
{
    const HOSTENT *found;

    *address = inet_addr(host);
    if (*address != INADDR_NONE) {
        return TRUE;
    }
    found = gethostbyname(host);
    if (found == 0) {
        say(host);
        say(": ");
        say_error(WSAGetLastError());
        return FALSE;
    }
    *address = *(const DWORD *) found->h_addr_list[0];
    say(host);
    say(" is ");
    say_address(*address);
    say("\n");

    return TRUE;
}

static BOOL send_text(SOCKET to, const char *text)
{
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length == 0 || send(to, text, length, 0) == length;
}

static BOOL ask_for(SOCKET server, const Page *page)
{
    return send_text(server, "GET /") && send_text(server, page->path) &&
           send_text(server, " HTTP/1.0\r\nHost: ") && send_text(server, page->host) &&
           send_text(server, page->port_text != 0 ? ":" : "") &&
           send_text(server, page->port_text != 0 ? page->port_text : "") &&
           send_text(server, "\r\n\r\n");
}

/* All of the answer, of which the beginning is shown. */
static BOOL take_answer(SOCKET server)
{
    static char piece[PIECE_SIZE];
    DWORD began = GetTickCount();
    DWORD total = 0;
    int length;
    Shown shown;

    shown.lines = 0;
    shown.width = 0;
    while ((length = recv(server, piece, sizeof(piece), 0)) > 0) {
        show(&shown, piece, (DWORD) length, SHOWN_LINES);
        total += (DWORD) length;
    }
    show_end(&shown);
    if (length != 0) {
        return FALSE;
    }
    say_number(total);
    say(" bytes in ");
    say_number(GetTickCount() - began);
    say(shown.lines == SHOWN_LINES ? " ms, of which these are the first\n" : " ms\n");

    return TRUE;
}

static BOOL fetch(const Page *page)
{
    SOCKADDR_IN at;
    BOOL right;

    at.sin_family = AF_INET;
    at.sin_port = htons((WORD) page->port);
    if (!find(page->host, &at.sin_addr)) {
        return FALSE;
    }

    SOCKET server = socket(AF_INET, SOCK_STREAM, 0);

    right = server != INVALID_SOCKET && connect(server, &at, sizeof(at)) == 0;
    if (right) {
        say("connected to port ");
        say_number(page->port);
        say(", which answers:\n");
        right = ask_for(server, page) && take_answer(server);
    }
    if (!right) {
        say_error(WSAGetLastError());
    }
    closesocket(server);

    return right;
}

/* "/W" and what blanks there are behind it, which *given moves past. */
static BOOL takes_waiting(const char **given)
{
    const char *at = *given;

    if (at[0] != '/' || (at[1] != 'W' && at[1] != 'w') || at[2] != ' ') {
        return FALSE;
    }
    at += 2;
    while (*at == ' ') {
        at++;
    }
    *given = at;

    return TRUE;
}

static void wait_for_enter(void)
{
    char key;
    DWORD got;

    say("press Enter to end\n");
    while (ReadFile(GetStdHandle(STD_INPUT_HANDLE), &key, 1, &got, 0) && got == 1 && key != '\n') {
    }
}

void mainCRTStartup(void)
{
    static char arguments[ARGUMENTS_SIZE];
    static WSADATA winsock;
    const char *given = arguments_of(GetCommandLineA());
    BOOL waits = takes_waiting(&given);
    DWORD length = 0;
    Page page;

    while (given[length] > ' ' && length < sizeof(arguments) - 1U) {
        arguments[length] = given[length];
        length++;
    }
    if (!read_page(arguments, &page)) {
        ExitProcess(2);
    }
    if (WSAStartup(0x0101, &winsock) != 0) {
        say("Winsock does not start\n");
        ExitProcess(2);
    }

    BOOL came = fetch(&page);

    WSACleanup();
    if (waits) {
        wait_for_enter();
    }
    ExitProcess(came ? 0 : 1);
}
