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
 * A socket's options (ADR-704), those Windows 95 has, as Q114OPT found them:
 * which there are for streams and for datagrams, and what each reads as, but
 * that no listener was asked whether it is one (PROVISIONAL); and those of
 * datagrams to groups of machines (ADR-715, Q114UNR, Q114GRP).
 */

#include "network.h"

#define SOL_SOCKET 0xFFFF
#define SO_OPENTYPE 0x7008

/* What Windows 95 gives a socket's buffers at first, and the most to receive. */
#define BUFFER_AT_FIRST 0x2000UL
#define RECEIVE_BUFFER_MAX 0xFF00UL
/* What the network process has ready for datagrams at first, which is not made less. */
#define DATAGRAM_ROOM 41600UL

/* The first byte of every address of this PC alone, 127.0.0.1 among them. */
#define LOCAL_NETWORK 127UL

/* Whose it is, and which way it goes. */
#define OF_STREAMS 0x01
#define OF_DATAGRAMS 0x02
#define OF_ALL (OF_STREAMS | OF_DATAGRAMS)
#define READ_ALONE 0x04

/* How an option is kept: a yes or no of the network process's, or a rule of its own. */
typedef enum Rule
{
    RuleSwitch,
    RuleFlag,
    RuleLinger,
    RuleDontLinger,
    RuleBuffer,
    RuleTime,
    RuleListening,
    RuleKind,
    RuleError,
    RuleAlways,
    /* Of a socket that is bound: a value as it is, and a group, which cannot be read. */
    RuleGroupValue,
    RuleGroupMember
} Rule;

typedef struct Option
{
    WORD level;
    WORD name;
    BYTE flags;
    BYTE rule;
    /* The network process's option, one of this DLL's flags, or a socket's word. */
    WORD which;
    /* What a yes reads as on Windows 95. */
    DWORD yes;
} Option;

/* clang-format off: one option to a line. */
static const Option options[] = {
    {SOL_SOCKET, 0x0001, OF_ALL, RuleFlag, NOTED_DEBUG, 0x02},
    {SOL_SOCKET, 0x0002, OF_STREAMS | READ_ALONE, RuleListening, 0, 0x01},
    {SOL_SOCKET, 0x0004, OF_ALL, RuleSwitch, NetOptionReuseAddress, 0x20},
    {SOL_SOCKET, 0x0008, OF_STREAMS, RuleSwitch, NetOptionKeepAlive, 0x08},
    {SOL_SOCKET, 0x0010, OF_ALL, RuleSwitch, NetOptionNoRoute, 0x04},
    {SOL_SOCKET, 0x0020, OF_DATAGRAMS, RuleSwitch, NetOptionBroadcast, 0x01},
    {SOL_SOCKET, 0x0080, OF_STREAMS, RuleLinger, NetOptionLinger, 0},
    {SOL_SOCKET, 0xFF7F, OF_STREAMS, RuleDontLinger, NetOptionLinger, 0x01},
    {SOL_SOCKET, 0x0100, OF_STREAMS, RuleSwitch, NetOptionUrgentInline, 0x10},
    {SOL_SOCKET, 0x1001, OF_ALL, RuleBuffer, NOTE_SEND_BUFFER, 0},
    {SOL_SOCKET, 0x1002, OF_ALL, RuleBuffer, NOTE_RECEIVE_BUFFER, 0},
    {SOL_SOCKET, 0x1005, OF_ALL, RuleTime, NET_NOTE_SEND_TIME, 0},
    {SOL_SOCKET, 0x1006, OF_ALL, RuleTime, NET_NOTE_RECEIVE_TIME, 0},
    {SOL_SOCKET, 0x1007, OF_ALL | READ_ALONE, RuleError, 0, 0},
    {SOL_SOCKET, 0x1008, OF_ALL | READ_ALONE, RuleKind, 0, 0},
    {IPPROTO_IP, 0x0002, OF_DATAGRAMS, RuleGroupValue, NetOptionGroupInterface, 0},
    {IPPROTO_IP, 0x0003, OF_DATAGRAMS, RuleGroupValue, NetOptionGroupHops, 0},
    {IPPROTO_IP, 0x0004, OF_DATAGRAMS | READ_ALONE, RuleAlways, 0, 0x01},
    {IPPROTO_IP, 0x0005, OF_DATAGRAMS, RuleGroupMember, NetOptionGroupJoin, 0},
    {IPPROTO_IP, 0x0006, OF_DATAGRAMS, RuleGroupMember, NetOptionGroupLeave, 0},
    {IPPROTO_TCP, 0x0001, OF_STREAMS, RuleSwitch, NetOptionNoDelay, 0x01},
    {IPPROTO_TCP, 0x7000, OF_STREAMS, RuleAlways, 0, 0x01},
};
/* clang-format on */

/*
 * An option there is, for one of the two kinds of sockets at least, or NULL.
 * SO_DONTLINGER is all the other bits of SO_LINGER, of which 16 count: Windows
 * 95 knows it with those above them and without (Q114PTS, Q114OPT).
 */
static const Option *find_option(int level, int name)
{
    for (UINT i = 0; i < sizeof(options) / sizeof(options[0]); i++) {
        if (options[i].level == level && options[i].name == (WORD) name) {
            return &options[i];
        }
    }

    return 0;
}

/* 0 for one that a socket has. */
static DWORD refused_option(int level, const Option *option, DWORD flags)
{
    BYTE kind = (flags & NOTED_DATAGRAMS) != 0 ? OF_DATAGRAMS : OF_STREAMS;

    if (level != SOL_SOCKET && level != IPPROTO_TCP && level != IPPROTO_IP) {
        return WSAEINVAL;
    }

    return option != 0 && (option->flags & kind) != 0 ? 0 : WSAENOPROTOOPT;
}

static DWORD ask_option(SOCKET s, DWORD op, DWORD option, DWORD values[2])
{
    NetAsk ask = {.op = op, .socket = s, .arguments = {option, values[0], values[1]}};
    DWORD error = network_ask(&ask);

    if (op == NET_OP_GET_OPTION) {
        values[0] = ask.results[0];
        values[1] = ask.results[1];
    }

    return error;
}

/* The words a socket has of its own, as they are now. */
static DWORD word_of(SOCKET s, DWORD which, DWORD *word)
{
    NetAsk ask = {.op = NET_OP_STATE, .socket = s};
    DWORD error = network_ask(&ask);

    *word = ask.notes[which];

    return error;
}

static DWORD read_option(SOCKET s, const Option *option, const NetWaited *look, DWORD *value)
{
    DWORD values[2] = {0, 0};
    DWORD error = 0;

    switch ((Rule) option->rule) {
    case RuleSwitch:
        error = ask_option(s, NET_OP_GET_OPTION, option->which, values);
        *value = values[0] != 0 ? option->yes : 0;
        break;
    case RuleFlag:
        *value = (look->flags & option->which) != 0 ? option->yes : 0;
        break;
    case RuleLinger:
        error = ask_option(s, NET_OP_GET_OPTION, option->which, values);
        *value = (values[0] & 0xFFFFUL) | values[1] << 16;
        break;
    case RuleDontLinger:
        error = ask_option(s, NET_OP_GET_OPTION, option->which, values);
        *value = values[0] == 0 ? option->yes : 0;
        break;
    case RuleBuffer:
        error = word_of(s, option->which, value);
        *value = *value != 0 ? *value - 1UL : BUFFER_AT_FIRST;
        break;
    case RuleTime:
        error = word_of(s, option->which, value);
        *value -= 1UL;
        break;
    case RuleListening:
        *value = (look->found & NET_STATE_LISTENING) != 0 ? option->yes : 0;
        break;
    case RuleKind:
        *value = (look->flags & NOTED_DATAGRAMS) != 0 ? SOCK_DGRAM : SOCK_STREAM;
        break;
    case RuleError:
        /* Whatever became of the socket, as on Windows 95: the call that finds an error tells it.
         */
        *value = 0;
        break;
    case RuleAlways:
        *value = option->yes;
        break;
    case RuleGroupValue:
        error = ask_option(s, NET_OP_GET_OPTION, option->which, values);
        *value = values[0];
        break;
    case RuleGroupMember:
        /* It can be set alone (Q114GRP). */
        error = WSAENOPROTOOPT;
        break;
    }

    return error;
}

static BOOL is_bound(SOCKET s)
{
    NetAsk ask = {.op = NET_OP_NAME, .socket = s};

    return network_ask(&ask) == 0 && ask.address.port != 0;
}

/*
 * A group goes with the interface it is on: with the group alone it is refused
 * (Q114UNR). Of an interface or a group that will not do Windows 95 says the
 * same whatever is wrong with it (Q114GRP), and no group is on the PC's own.
 */
static DWORD write_group_option(SOCKET s, const Option *option, const DWORD *value, int length)
{
    DWORD values[2] = {value[0], 0};

    if (!is_bound(s)) {
        return WSAEINVAL;
    }
    if (option->rule == RuleGroupMember) {
        if (length < (int) sizeof(values) || IsBadReadPtr(value, sizeof(values))) {
            return WSAEINVAL;
        }
        values[1] = value[1];
        if ((values[1] & 0xFFUL) == LOCAL_NETWORK) {
            return WSAENOBUFS;
        }
    }

    DWORD error = ask_option(s, NET_OP_SET_OPTION, option->which, values);

    return error != 0 && option->which != NetOptionGroupHops ? WSAENOBUFS : error;
}

/*
 * The size is kept for the program to read. The network process has more than
 * Windows 95 for a stream, and gives it more as it needs it; only datagrams may
 * need what a program asks for.
 */
static DWORD set_buffer(SOCKET s, const Option *option, const NetWaited *look, DWORD size)
{
    BOOL receives = option->which == NOTE_RECEIVE_BUFFER;
    DWORD values[2] = {size, 0};
    DWORD error = 0;

    if (receives && size > RECEIVE_BUFFER_MAX) {
        size = RECEIVE_BUFFER_MAX;
    }
    if ((look->flags & NOTED_DATAGRAMS) != 0 && receives && size > DATAGRAM_ROOM) {
        error = ask_option(s, NET_OP_SET_OPTION, NetOptionReceiveBuffer, values);
    }

    return error != 0 ? error : network_note(s, option->which, 0, size + 1UL);
}

static DWORD write_option(SOCKET s, const Option *option, const NetWaited *look, DWORD value)
{
    DWORD values[2] = {value != 0, 0};
    DWORD flag = 0;
    DWORD error;

    if ((option->flags & READ_ALONE) != 0) {
        return WSAENOPROTOOPT;
    }
    switch ((Rule) option->rule) {
    case RuleSwitch:
        error = ask_option(s, NET_OP_SET_OPTION, option->which, values);
        if (error != 0 || option->which != NetOptionUrgentInline) {
            return error;
        }
        flag = NOTED_URGENT_INLINE;
        break;
    case RuleFlag:
        flag = option->which;
        break;
    case RuleLinger:
        values[0] = (value & 0xFFFFUL) != 0;
        values[1] = value >> 16;
        return ask_option(s, NET_OP_SET_OPTION, option->which, values);
    case RuleDontLinger:
        /* The seconds stay, and 0 is the same as to linger (Q114OPT, Q114PTS). */
        error = ask_option(s, NET_OP_GET_OPTION, option->which, values);
        values[0] = value == 0;
        return error != 0 ? error : ask_option(s, NET_OP_SET_OPTION, option->which, values);
    case RuleBuffer:
        return set_buffer(s, option, look, value);
    case RuleTime:
        return network_note(s, option->which, 0, value + 1UL);
    default:
        return 0;
    }

    return network_note(s, NET_NOTE_FLAGS, ~flag, value != 0 ? flag : 0);
}

/*
 * A structure of two WORDs for SO_LINGER, a DWORD for all others: the room is
 * as much for each. For what Windows 95's sockets do not know, all of the
 * program's room is cleared first (Q114OPT).
 */
int WINAPI getsockopt(SOCKET s, int level, int optname, void *optval, int *optlen)
{
    const Option *option = find_option(level, optname);
    NetWaited look;
    WinsockThread *thread = socket_enter(s, &look);
    DWORD value = 0;
    DWORD error;

    if (thread == 0) {
        return SOCKET_ERROR;
    }
    if (optval == 0 || optlen == 0 || *optlen < (int) sizeof(value) ||
        IsBadWritePtr(optval, (UINT) *optlen)) {
        return socket_answer(WSAEFAULT);
    }
    if (level == SOL_SOCKET && optname == SO_OPENTYPE) {
        value = thread->open_type;
        error = 0;
    } else {
        if (option == 0 || level != SOL_SOCKET) {
            memset(optval, 0, (UINT) *optlen);
        }
        error = refused_option(level, option, look.flags);
        /* Of a stream's protocol it says that differently (Q114OPT). */
        if (error == WSAENOPROTOOPT && level == IPPROTO_TCP &&
            (look.flags & NOTED_DATAGRAMS) == 0) {
            error = WSAEINVAL;
        }
        if (error == 0) {
            error = read_option(s, option, &look, &value);
        }
    }
    if (error == 0) {
        *(DWORD *) optval = value;
        *optlen = sizeof(value);
    }

    return socket_answer(error);
}

int WINAPI setsockopt(SOCKET s, int level, int optname, const void *optval, int optlen)
{
    WinsockThread *thread = winsock_enter();
    const Option *option = find_option(level, optname);
    NetWaited look;
    DWORD value;

    if (thread == 0) {
        return SOCKET_ERROR;
    }
    /* The thread's, whatever socket is named, and before that one is looked at (PROVISIONAL). */
    if (level == SOL_SOCKET && optname == SO_OPENTYPE) {
        if (optval == 0 || optlen < (int) sizeof(value) || IsBadReadPtr(optval, sizeof(value))) {
            return socket_answer(WSAEFAULT);
        }
        thread->open_type = *(const DWORD *) optval;
        return socket_answer(0);
    }
    if (socket_enter(s, &look) == 0) {
        return SOCKET_ERROR;
    }
    if (optval == 0 || optlen < (int) sizeof(value) || IsBadReadPtr(optval, sizeof(value))) {
        return socket_answer(WSAEFAULT);
    }
    value = *(const DWORD *) optval;

    DWORD error = refused_option(level, option, look.flags);

    if (error == 0) {
        error = option->rule == RuleGroupValue || option->rule == RuleGroupMember
                    ? write_group_option(s, option, optval, optlen)
                    : write_option(s, option, &look, value);
    }

    return socket_answer(error);
}

#define FIONBIO 0x8004667EUL
#define FIONREAD 0x4004667FUL
#define SIOCATMARK 0x40047307UL

/* NULL is taken without a word (Q114IOC). One that a window is told of does not wait (Q114ASR). */
static DWORD set_waiting(SOCKET s, const NetWaited *look, const DWORD *not_to_wait)
{
    if (not_to_wait == 0) {
        return 0;
    }
    if (IsBadReadPtr(not_to_wait, sizeof(*not_to_wait))) {
        return WSAEFAULT;
    }
    if (*not_to_wait == 0 && (look->flags & NET_NOTED_WATCHED) != 0) {
        return WSAEINVAL;
    }

    return network_note(s, NET_NOTE_FLAGS, ~NET_NOTED_NO_WAITING,
                        *not_to_wait != 0 ? NET_NOTED_NO_WAITING : 0);
}

int WINAPI ioctlsocket(SOCKET s, LONG cmd, DWORD *argp)
{
    NetAsk ask = {.op = NET_OP_STATE, .socket = s};
    NetWaited look;
    DWORD error = 0;

    if (socket_enter(s, &look) == 0) {
        return SOCKET_ERROR;
    }
    switch ((DWORD) cmd) {
    case FIONBIO:
        error = set_waiting(s, &look, argp);
        break;
    case FIONREAD:
        error = IsBadWritePtr(argp, sizeof(*argp)) ? WSAEFAULT : network_ask(&ask);
        if (error == 0) {
            *argp = ask.report.waiting;
        }
        break;
    case SIOCATMARK:
        /* Windows 95 knows no other place than at the mark, and that only in line (Q114OOB). */
        if ((look.flags & NOTED_URGENT_INLINE) == 0) {
            error = WSAEINVAL;
        } else if (IsBadWritePtr(argp, sizeof(*argp))) {
            error = WSAEFAULT;
        } else {
            *argp = TRUE;
        }
        break;
    default:
        error = WSAEINVAL;
        break;
    }

    return socket_answer(error);
}
