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
 * PING.EXE: whether another computer can be reached, and how long that takes.
 *
 *   PING [-t] [-a] [-n COUNT] [-l SIZE] [-f] [-i TTL] [-v TOS] [-w TIME] NAME
 *
 * Its options are Windows 95's, but for the four that have a route written into
 * the packets. So is what it says, word for word, as scripts look for it; only
 * its help, and why nobody may have answered, are its own. It ends with 0 when
 * the computer answered.
 */

#include "../nettext/nettext.h"
#include "icmp_api.h"
#include "winsock_api.h"

#define ARGUMENTS_SIZE 1024U
#define NAME_SIZE 256
/* The largest number an option takes. */
#define MANY 99999999UL
#define SIZE_LARGEST 65500UL
/* From one request to the next, in milliseconds. */
#define EVERY 1000UL
/* How many routers may pass a request on, unless an option says it. */
#define STEPS_USUAL 32U
/* The bytes sent are these many letters from 'a' on, again and again. */
#define LETTERS 23U

/* An address's first byte, or two, as it lies in memory: this PC itself, and one it took itself. */
#define IS_LOOPBACK(address) (((address) & 0xFFUL) == 127UL)
#define IS_OWN_CHOICE(address) (((address) & 0xFFFFUL) == 0xFEA9UL)

/* What came of asking. */
typedef enum
{
    Unanswered,
    Answered,
    NoNetwork
} outcome_t;

/* What the command line asks for. */
typedef struct Wanted
{
    const char *host;
    BOOL for_ever;
    BOOL by_name;
    DWORD count;
    DWORD size;
    DWORD patience;
    IP_OPTION_INFORMATION options;
} Wanted;

static void say_usage(void)
{
    say("PING asks another computer for an answer, to see whether it can be reached.\n"
        "\n"
        "    ping [-t] [-a] [-n COUNT] [-l SIZE] [-f] [-i TTL] [-v TOS] [-w TIME] NAME\n"
        "\n"
        "    NAME       the other computer's name, or its address: ping 10.0.2.2\n"
        "    -t         go on asking until Ctrl+C\n"
        "    -a         find out the name that an address has\n"
        "    -n COUNT   ask COUNT times, not 4\n"
        "    -l SIZE    send SIZE bytes, not 32: 65500 at most\n"
        "    -f         let no router cut them into pieces\n"
        "    -i TTL     let TTL routers at most pass them on: 1 to 255\n"
        "    -v TOS     the type of service: 0 to 255\n"
        "    -w TIME    wait TIME milliseconds for an answer, not 1000\n");
}

static void say_letter(char letter)
{
    const char text[2] = {letter, '\0'};

    say(text);
}

/* The next word of a line, which is cut there, or NULL. */
static char *next_word(char **line)
{
    char *word = *line;

    while (*word == ' ' || *word == '\t') {
        word++;
    }

    char *end = word;

    while (*end != '\0' && *end != ' ' && *end != '\t') {
        end++;
    }
    *line = *end != '\0' ? end + 1 : end;
    *end = '\0';

    return *word != '\0' ? word : 0;
}

static BOOL read_value(char letter, char **line, DWORD least, DWORD most, DWORD *value)
{
    const char *word = next_word(line);

    if (word == 0) {
        say("Value must be supplied for option -");
    } else if (read_number(&word, most, value) && *word == '\0' && *value >= least) {
        return TRUE;
    } else {
        say("Bad value for option -");
    }
    say_letter(letter);
    say(".\n");

    return FALSE;
}

static BOOL read_option(char letter, char **line, Wanted *wanted)
{
    DWORD value = 0;
    BOOL right = TRUE;

    switch (letter) {
    case 't':
        wanted->for_ever = TRUE;
        break;
    case 'a':
        wanted->by_name = TRUE;
        break;
    case 'n':
        right = read_value(letter, line, 1, MANY, &wanted->count);
        break;
    case 'l':
        right = read_value(letter, line, 0, SIZE_LARGEST, &wanted->size);
        break;
    case 'f':
        wanted->options.Flags = IP_FLAG_DF;
        break;
    case 'i':
        right = read_value(letter, line, 1, 255, &value);
        wanted->options.Ttl = (BYTE) value;
        break;
    case 'v':
        right = read_value(letter, line, 0, 255, &value);
        wanted->options.Tos = (BYTE) value;
        break;
    case 'w':
        right = read_value(letter, line, 0, MANY, &wanted->patience);
        break;
    default:
        say("Bad option -");
        say_letter(letter);
        say(".\n\n");
        say_usage();
        right = FALSE;
        break;
    }

    return right;
}

/* FALSE when the line is wrong, which has been said. */
static BOOL read_line(char *line, Wanted *wanted)
{
    char *word;

    while ((word = next_word(&line)) != 0) {
        if ((word[0] == '-' || word[0] == '/') && word[1] != '\0' && word[2] == '\0') {
            if (!read_option((char) (word[1] | 0x20), &line, wanted)) {
                return FALSE;
            }
        } else if (word[0] == '-' || word[0] == '/' || wanted->host != 0) {
            say("Bad parameter ");
            say(word);
            say(".\n");
            return FALSE;
        } else {
            wanted->host = word;
        }
    }
    if (wanted->host == 0) {
        say("IP address must be specified.\n");
    }

    return wanted->host != 0;
}

/* Where that is, and by what name the network knows it, which is empty for none. */
static BOOL find(const Wanted *wanted, DWORD *address, char name[NAME_SIZE])
{
    const HOSTENT *found = 0;
    int length = 0;

    *address = inet_addr(wanted->host);
    if (*address == INADDR_NONE) {
        found = gethostbyname(wanted->host);
        if (found == 0) {
            say("Bad IP address ");
            say(wanted->host);
            say(".\n");
            return FALSE;
        }
        *address = *(const DWORD *) found->h_addr_list[0];
    } else if (wanted->by_name) {
        found = gethostbyaddr((const char *) address, sizeof(*address), AF_INET);
    }
    while (found != 0 && found->h_name[length] != '\0' && length < NAME_SIZE - 1) {
        name[length] = found->h_name[length];
        length++;
    }
    name[length] = '\0';

    return TRUE;
}

/* When it may be this PC that is on no network, or on one that gives no address. */
static void say_why(DWORD asked, outcome_t outcome)
{
    static char name[NAME_SIZE];
    const HOSTENT *own = 0;

    if (IS_LOOPBACK(asked)) {
        say(outcome == NoNetwork ? "\nThis PC has no network.\n" : "");
        return;
    }
    if (gethostname(name, sizeof(name)) == 0) {
        own = gethostbyname(name);
    }

    DWORD address = own != 0 ? *(const DWORD *) own->h_addr_list[0] : 0;

    if (address == 0 || IS_LOOPBACK(address)) {
        say("\nThis PC is on no network, so it reaches no other computer.\n");
    } else if (IS_OWN_CHOICE(address)) {
        say("\nThis PC's network gave it no address. The one it took itself, ");
        say_address(address);
        say(",\nreaches only computers that did the same.\n");
    }
}

static void say_status(DWORD status)
{
    static const struct
    {
        DWORD status;
        const char *text;
    } texts[] = {
        {IP_DEST_NET_UNREACHABLE, "Destination net unreachable.\n"},
        {IP_DEST_HOST_UNREACHABLE, "Destination host unreachable.\n"},
        {IP_DEST_PROT_UNREACHABLE, "Destination protocol unreachable.\n"},
        {IP_DEST_PORT_UNREACHABLE, "Destination port unreachable.\n"},
        {IP_NO_RESOURCES, "No resources.\n"},
        {IP_PACKET_TOO_BIG, "Packet needs to be fragmented but DF set.\n"},
        {IP_REQ_TIMED_OUT, "Request timed out.\n"},
        {IP_BAD_ROUTE, "Invalid source route specified.\n"},
        {IP_TTL_EXPIRED_TRANSIT, "TTL expired in transit.\n"},
        {IP_TTL_EXPIRED_REASSEM, "TTL expired during reassembly.\n"},
        {IP_PARAM_PROBLEM, "IP parameter problem.\n"},
        {IP_BAD_DESTINATION, "Destination specified is invalid.\n"},
    };

    for (unsigned int i = 0; i < sizeof(texts) / sizeof(texts[0]); i++) {
        if (texts[i].status == status) {
            say(texts[i].text);
            return;
        }
    }
    say("General failure.\n");
}

static void say_reply(const ICMP_ECHO_REPLY *reply, const unsigned char *sent, DWORD size)
{
    const unsigned char *came = reply->Data;
    DWORD same = 0;

    say("bytes=");
    say_number(reply->DataSize);
    while (same < size && same < reply->DataSize && came[same] == sent[same]) {
        same++;
    }
    if (reply->DataSize != size) {
        say(" (sent ");
        say_number(size);
        say(")");
    } else if (same != size) {
        say(" - MISCOMPARE at offset ");
        say_number(same);
        say(" -");
    }
    if (reply->RoundTripTime == 0) {
        say(" time<10ms");
    } else {
        say(" time=");
        say_number(reply->RoundTripTime);
        say("ms");
    }
    say(" TTL=");
    say_number(reply->Options.Ttl);
    say("\n");
}

/* Ask once, and say what came of it. */
static outcome_t ask_once(HANDLE icmp, DWORD address, const Wanted *wanted,
                          const unsigned char *sent)
{
    static unsigned char room[sizeof(ICMP_ECHO_REPLY) + SIZE_LARGEST];
    const ICMP_ECHO_REPLY *reply = (const ICMP_ECHO_REPLY *) room;
    DWORD count = IcmpSendEcho(icmp, address, sent, (WORD) wanted->size, &wanted->options, room,
                               sizeof(room), wanted->patience);
    DWORD status = count != 0 ? reply->Status : GetLastError();

    if (count != 0) {
        say("Reply from ");
        say_address(reply->Address);
        say(": ");
    }
    if (status != IP_SUCCESS) {
        say_status(status);
        return count == 0 && status == IP_GENERAL_FAILURE ? NoNetwork : Unanswered;
    }
    say_reply(reply, sent, wanted->size);

    return Answered;
}

static outcome_t ping(const Wanted *wanted, DWORD address)
{
    static unsigned char sent[SIZE_LARGEST];
    HANDLE icmp = IcmpCreateFile();
    outcome_t outcome = Unanswered;

    for (DWORD i = 0; i < wanted->size; i++) {
        sent[i] = (unsigned char) ('a' + i % LETTERS);
    }
    for (DWORD left = wanted->count; left != 0; left -= wanted->for_ever ? 0 : 1) {
        DWORD began = GetTickCount();
        outcome_t came = ask_once(icmp, address, wanted, sent);
        DWORD spent = GetTickCount() - began;

        if (came == NoNetwork) {
            outcome = came;
            break;
        }
        outcome = came == Answered ? came : outcome;

        if (spent < EVERY && (left > 1 || wanted->for_ever)) {
            Sleep(EVERY - spent);
        }
    }
    IcmpCloseHandle(icmp);

    return outcome;
}

void mainCRTStartup(void)
{
    static char line[ARGUMENTS_SIZE];
    static char name[NAME_SIZE];
    static WSADATA winsock;
    static Wanted wanted = {
        .count = 4, .size = 32, .patience = 1000, .options = {.Ttl = STEPS_USUAL}};
    const char *given = arguments_of(GetCommandLineA());
    DWORD address = 0;

    if (*given == '\0') {
        say_usage();
        ExitProcess(1);
    }
    for (DWORD i = 0; given[i] != '\0' && i < sizeof(line) - 1U; i++) {
        line[i] = given[i];
    }
    if (!read_line(line, &wanted) || WSAStartup(0x0101, &winsock) != 0) {
        ExitProcess(1);
    }

    outcome_t outcome = Unanswered;

    if (find(&wanted, &address, name)) {
        say("\nPinging ");
        if (name[0] != '\0') {
            say(name);
            say(" [");
        }
        say_address(address);
        say(name[0] != '\0' ? "] with " : " with ");
        say_number(wanted.size);
        say(" bytes of data:\n\n");
        outcome = ping(&wanted, address);
    }
    if (outcome != Answered) {
        say_why(address, outcome);
    }
    WSACleanup();
    ExitProcess(outcome == Answered ? 0 : 1);
}
