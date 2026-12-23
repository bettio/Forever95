/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright (c) 1982, 1986, 1989, 1990, 1993 The Regents of the University of
 * California
 * Copyright (c) 2008, 2009, 2023 The NetBSD Foundation, Inc.
 *
 * SPDX-License-Identifier: (Apache-2.0 OR LGPL-2.1-or-later) AND BSD-2-Clause AND BSD-3-Clause
 *
 * stack_accept, stack_connect and stack_name follow accept, connect and
 * getsockname in NetBSD's sys/kern/uipc_syscalls.c, whose notices are in
 * third_party/netbsd-parts/LICENSE. Everything else here may also be used under
 * the first two licences alone.
 */

/*
 * The door to the stack (stack.h) in front of NetBSD's (ADR-697). It is code
 * of the kernel's, and calls the functions behind the system calls for
 * sockets, as NetBSD's own servers inside the kernel do: there are no file
 * descriptors, so no limit to them, and nothing is copied twice. What changed
 * about a socket its upcall tells.
 */

#include "stack.h"

#include <sys/param.h>

#include <sys/errno.h>
#include <sys/kauth.h>
#include <sys/kmem.h>
#include <sys/kthread.h>
#include <sys/mbuf.h>
#include <sys/pool.h>
#include <sys/proc.h>
#include <sys/protosw.h>
#include <sys/socket.h>
#include <sys/socketvar.h>
#include <sys/systm.h>
#include <sys/uio.h>

#include <net/if.h>
#include <net/route.h>
#include <netinet/in.h>
#include <netinet/in_var.h>
#include <netinet/tcp.h>

#include <rump-sys/kern.h>
#include <rump/rump.h>

#include "fibers.h"
#include "host.h"
#include "net_heap.h"
#include "netbsd_layer.h"
#include "pool_round.h"
#include "stack_native.h"

/*
 * A thread of the kernel's that finds no memory waits for some, and main is
 * the one whose work gives most of it back. So it looks before it calls: what
 * a call may need beside the bytes it sends, some pages for the kernel's
 * pools, has to be in hand, as the machine may have no more; and one part in so
 * many of all there is has to be left, for the frames that come in meanwhile.
 */
#define CALL_NEEDS 0x4000U
#define KEPT_PART 16U

/*
 * The kernel keeps whatever pages its pools ever had, some sixty of them. The
 * machine has others who want them: so this often a few pools, each in its
 * turn, give back those they have had no use for in so many seconds.
 */
#define LOOK_AT_MEMORY_NS 100000000ULL
#define IDLE_PAGE_SECONDS 1
#define POOLS_A_LOOK 8U

/* subr_pool.c's, in no header: for how many seconds a page has to be idle. */
extern int pool_inactive_time;

struct StackSocket
{
    struct socket *socket;
    void *owner;
    /* Refused a send for want of memory, and in the list of those until there is some. */
    bool starved;
    StackSocket *next_starved;
};

static const StackClient *client;

/* The client's main while it waits, and whether it is not to. */
static FiberQueue main_waiting;
static bool woken;

static StackSocket *starved;
static uint64_t look_at_memory;
static void (*give_up_what_waits)(void *unused, int flags);

static void *take_stack(void)
{
    return net_heap_take(FIBER_STACK_SIZE, NET_HEAP_PAGE_SIZE);
}

static void stack_overrun(const char *name)
{
    host_say(name);
    host_end("a thread of the network stack's ran past the end of its stack");
}

static void heap_broken(const void *memory)
{
    (void) memory;

    host_end("the network stack gave back memory it never had");
}

static void main_thread(void *unused)
{
    (void) unused;

    client->main();
    host_end("the network process's work ended");
}

/* A round over the pools (pool_round.c), as NetBSD's kernel hands them out. */

static void *drain_next(void)
{
    struct pool *pool;

    pool_drain(&pool);

    return pool;
}

static bool has_pages(void *pool)
{
    return ((const struct pool *) pool)->pr_npages != 0;
}

static bool take_hook_off(void *of, uint32_t unused)
{
    struct pool *pool = of;

    (void) unused;

    if (pool->pr_drain_hook != NULL) {
        give_up_what_waits = pool->pr_drain_hook;
        pool->pr_drain_hook = NULL;
    }

    return false;
}

/*
 * NetBSD drains its pools only when memory is short, and those of mbufs then
 * have every protocol give up what it can do without: what waits for another
 * machine's hardware address, the parts of datagrams, the segments that came
 * out of turn. Here the pools are drained as a matter of course, so that idle
 * pages go back, and that is asked for apart, when there is no room.
 */
static void keep_what_waits(void)
{
    static const PoolRound round = {drain_next, has_pages, take_hook_off};

    /* It meets both pools of mbufs: NetBSD keeps some of each from its start on. */
    pool_round(&round, 0);
}

/* The kernel starts on a thread of nobody's; from then on threads are its own. */
static void begin(void *unused)
{
    (void) unused;

    if (rump_init() != 0) {
        host_end("the network stack did not start");
    }
    pool_inactive_time = IDLE_PAGE_SECONDS;
    /* Whether an address is another machine's already, whoever gives it to a card finds out first.
     */
    ip_dad_count = 0;

    rump_schedule();
    keep_what_waits();
    if (kthread_create(PRI_NONE, KTHREAD_MPSAFE, NULL, main_thread, NULL, NULL, "main") != 0) {
        host_end("no memory for the network process's work");
    }
    rump_unschedule();
}

void stack_start(const StackClient *with, uint32_t memory_limit)
{
    static const NetHeapHost heap_host = {host_take_memory, host_give_memory, heap_broken};
    static const FiberHost fiber_host = {host_time, take_stack, net_heap_give, stack_overrun};

    client = with;
    net_heap_init(&heap_host, memory_limit);
    fibers_init(&fiber_host);
    if (fiber_new("begin", begin, NULL) == NULL) {
        host_end("no memory for the network stack");
    }
}

uint64_t stack_run(void)
{
    uint64_t until = fibers_run();

    return until != FIBER_FOREVER ? until - fibers_time() : UINT64_MAX;
}

static bool is_left(uint32_t bytes)
{
    uint32_t needed = CALL_NEEDS + bytes + bytes / 8U;

    return net_heap_left() >= net_heap_limit() / KEPT_PART + needed && net_heap_has(needed);
}

static bool is_enough(void *pool, uint32_t bytes)
{
    (void) pool;

    return is_left(bytes);
}

/*
 * Before a no the machine is asked whether it has some again, and the pools are
 * emptied: what went out and was read a moment ago is still there.
 */
static bool room_for(uint32_t bytes)
{
    static const PoolRound round = {drain_next, has_pages, is_enough};

    if (is_left(bytes)) {
        return true;
    }

    net_heap_ask_again();
    pool_inactive_time = 0;
    pool_round(&round, bytes);
    pool_inactive_time = IDLE_PAGE_SECONDS;
    if (is_left(bytes)) {
        return true;
    }

    /* That takes them a moment, so it is for the next to ask. */
    if (give_up_what_waits != NULL) {
        give_up_what_waits(NULL, PR_NOWAIT);
    }

    return false;
}

static void starve(StackSocket *socket)
{
    if (!socket->starved) {
        socket->starved = true;
        socket->next_starved = starved;
        starved = socket;
    }
}

static void feed(StackSocket *socket)
{
    StackSocket **place = &starved;

    while (*place != socket) {
        place = &(*place)->next_starved;
    }
    *place = socket->next_starved;
    socket->starved = false;
}

static void see_to_memory(void)
{
    if (fibers_time() < look_at_memory) {
        return;
    }
    look_at_memory = fibers_time() + LOOK_AT_MEMORY_NS;

    for (uint32_t pools = 0; pools < POOLS_A_LOOK; pools++) {
        pool_drain(NULL);
    }
    while (starved != NULL && room_for(0)) {
        void *owner = starved->owner;

        feed(starved);
        client->changed(owner);
    }
}

void stack_wait(uint64_t until)
{
    see_to_memory();

    int locks = netbsd_let_go(NULL);

    /* One that is not to wait lets the others go on all the same. */
    if (woken) {
        fiber_yield();
    } else {
        fiber_wait(&main_waiting, until < look_at_memory ? until : look_at_memory);
    }
    woken = false;
    netbsd_take_back(locks, NULL);
}

void stack_wake(void)
{
    woken = true;
    fiber_wake_one(&main_waiting);
}

void *stack_take(uint32_t size)
{
    return net_heap_take(size, 0);
}

void stack_give(void *memory)
{
    net_heap_give(memory);
}

/* NetBSD's errors by the terms' numbers, which are BSD's own but for a few newer than Winsock. */
uint32_t stack_error_of(int error)
{
    switch (error) {
    case 0:
        return 0;
    case EPERM:
        return NET_ERROR_ACCESS;
    case ENOMEM:
        return NET_ERROR_NO_BUFFERS;
    case EPIPE:
        return NET_ERROR_SHUT_DOWN;
    default:
        return NET_ERROR_BASE + (uint32_t) error;
    }
}

static uint32_t to_native(const NetAddress *address, struct sockaddr_storage *out)
{
    memset(out, 0, sizeof(*out));
    if (address->family != NET_FAMILY_IPV4) {
        return NET_ERROR_FAMILY;
    }

    struct sockaddr_in *native = (struct sockaddr_in *) out;

    if (address->length != sizeof(native->sin_addr)) {
        return NET_ERROR_INVALID;
    }
    native->sin_len = sizeof(*native);
    native->sin_family = AF_INET;
    native->sin_port = htons(address->port);
    memcpy(&native->sin_addr, address->bytes, sizeof(native->sin_addr));

    return 0;
}

static void from_native(const struct sockaddr *native, NetAddress *out)
{
    memset(out, 0, sizeof(*out));
    if (native->sa_family != AF_INET) {
        return;
    }

    const struct sockaddr_in *in = (const struct sockaddr_in *) native;

    out->family = NET_FAMILY_IPV4;
    out->length = sizeof(in->sin_addr);
    out->port = ntohs(in->sin_port);
    memcpy(out->bytes, &in->sin_addr, sizeof(in->sin_addr));
}

static void upcall(struct socket *socket, void *context, int events, int wait)
{
    const StackSocket *changed = context;

    (void) socket;
    (void) events;
    (void) wait;

    client->changed(changed->owner);
}

/* Called with the socket locked: it is this one's from now on, and nothing on it waits. */
static void take_over(StackSocket *taken, struct socket *socket)
{
    taken->socket = socket;
    socket->so_state |= SS_NBIO;
    socket->so_upcallarg = taken;
    socket->so_upcall = upcall;
    socket->so_rcv.sb_flags |= SB_UPCALL;
    socket->so_snd.sb_flags |= SB_UPCALL;
}

static StackSocket *new_socket(void *owner)
{
    StackSocket *made = kmem_zalloc(sizeof(*made), KM_NOSLEEP);

    if (made != NULL) {
        made->owner = owner;
    }

    return made;
}

uint32_t stack_open(uint32_t family, uint32_t kind, uint32_t protocol, void *owner,
                    StackSocket **out)
{
    static const int types[] = {0, SOCK_STREAM, SOCK_DGRAM, SOCK_RAW};

    if (family != NET_FAMILY_IPV4) {
        return NET_ERROR_FAMILY;
    }
    if (kind == 0 || kind >= __arraycount(types)) {
        return NET_ERROR_BASE + ESOCKTNOSUPPORT;
    }

    StackSocket *made = room_for(0) ? new_socket(owner) : NULL;
    struct socket *socket;

    if (made == NULL) {
        return NET_ERROR_NO_BUFFERS;
    }

    int error = socreate(PF_INET, &socket, types[kind], (int) protocol, curlwp, NULL);

    if (error != 0) {
        kmem_free(made, sizeof(*made));
        return stack_error_of(error);
    }
    solock(socket);
    take_over(made, socket);
    sounlock(socket);
    *out = made;

    return 0;
}

void stack_close(StackSocket *socket)
{
    struct socket *native = socket->socket;

    /* A connection may outlast its socket, and then has nobody to tell. */
    solock(native);
    native->so_rcv.sb_flags &= ~SB_UPCALL;
    native->so_snd.sb_flags &= ~SB_UPCALL;
    native->so_upcall = NULL;
    native->so_upcallarg = NULL;
    sounlock(native);
    if (socket->starved) {
        feed(socket);
    }

    soclose(native);
    kmem_free(socket, sizeof(*socket));
}

uint32_t stack_bind(StackSocket *socket, const NetAddress *address)
{
    struct sockaddr_storage native;
    uint32_t error = to_native(address, &native);

    return error != 0 ? error
                      : stack_error_of(sobind(socket->socket, (struct sockaddr *) &native, curlwp));
}

uint32_t stack_listen(StackSocket *socket, uint32_t backlog)
{
    int most = backlog < INT_MAX ? (int) backlog : INT_MAX;

    return stack_error_of(solisten(socket->socket, most, curlwp));
}

uint32_t stack_accept(StackSocket *socket, void *owner, StackSocket **out, NetAddress *peer)
{
    struct socket *listening = socket->socket;
    struct sockaddr_storage native;
    StackSocket *made = new_socket(owner);
    int error = 0;

    if (made == NULL) {
        return NET_ERROR_NO_BUFFERS;
    }

    memset(&native, 0, sizeof(native));
    solock(listening);
    if ((listening->so_options & SO_ACCEPTCONN) == 0) {
        error = EINVAL;
    } else if (listening->so_error != 0) {
        error = listening->so_error;
        listening->so_error = 0;
    } else if (listening->so_qlen == 0) {
        error = EWOULDBLOCK;
    }
    if (error != 0) {
        sounlock(listening);
        kmem_free(made, sizeof(*made));
        return stack_error_of(error);
    }

    /* The connection has the listening socket's lock until it is accepted. */
    struct socket *accepted = TAILQ_FIRST(&listening->so_q);

    if (soqremque(accepted, 1) == 0) {
        panic("a connection was not in the queue it was taken from");
    }
    error = soaccept(accepted, (struct sockaddr *) &native);
    accepted->so_cred = kauth_cred_hold(listening->so_cred);
    if (error == 0) {
        take_over(made, accepted);
    }
    sounlock(listening);

    if (error != 0) {
        soclose(accepted);
        kmem_free(made, sizeof(*made));
        return stack_error_of(error);
    }
    from_native((struct sockaddr *) &native, peer);
    *out = made;

    return 0;
}

/*
 * What keeps a socket from another machine. Where no way leads to it, BSD says
 * that the host cannot be reached, or, with no address here, that there is
 * none to use. Winsock says of both that the network cannot be reached.
 */
static uint32_t error_on_the_way(int error, const struct sockaddr_storage *to)
{
    if (error == EADDRNOTAVAIL || error == EHOSTUNREACH) {
        struct rtentry *way = rtalloc1((const struct sockaddr *) to, 0);

        if (way == NULL) {
            return NET_ERROR_UNREACHABLE;
        }
        rt_unref(way);
    }

    return stack_error_of(error);
}

uint32_t stack_connect(StackSocket *socket, const NetAddress *address)
{
    struct socket *native = socket->socket;
    struct sockaddr_storage to;
    uint32_t invalid = to_native(address, &to);
    int error;

    if (invalid != 0) {
        return invalid;
    }
    if (!room_for(0)) {
        return NET_ERROR_NO_BUFFERS;
    }

    solock(native);
    if ((native->so_state & SS_ISCONNECTING) != 0) {
        error = EALREADY;
    } else {
        error = soconnect(native, (struct sockaddr *) &to, curlwp);
        if (error != 0) {
            native->so_state &= ~SS_ISCONNECTING;
        } else if ((native->so_state & SS_ISCONNECTING) != 0) {
            error = EINPROGRESS;
        }
    }
    sounlock(native);

    return error_on_the_way(error, &to);
}

static void describe(struct uio *uio, struct iovec *vector, void *bytes, uint32_t length,
                     enum uio_rw direction)
{
    vector->iov_base = bytes;
    vector->iov_len = length;
    memset(uio, 0, sizeof(*uio));
    uio->uio_iov = vector;
    uio->uio_iovcnt = 1;
    uio->uio_resid = length;
    uio->uio_rw = direction;
    UIO_SETUP_SYSSPACE(uio);
}

uint32_t stack_send(StackSocket *socket, const void *bytes, uint32_t length, uint32_t flags,
                    const NetAddress *to, uint32_t *sent)
{
    struct socket *native = socket->socket;
    struct sockaddr_storage address;
    struct iovec vector;
    struct uio uio;
    int how = MSG_DONTWAIT | ((flags & NET_FLAG_URGENT) != 0 ? MSG_OOB : 0);

    *sent = 0;
    if (to != NULL) {
        uint32_t invalid = to_native(to, &address);

        if (invalid != 0) {
            return invalid;
        }
    }

    if (!room_for(length)) {
        starve(socket);
        return NET_ERROR_WOULD_BLOCK;
    }

    describe(&uio, &vector, __UNCONST(bytes), length, UIO_WRITE);

    int error = (*native->so_send)(native, to != NULL ? (struct sockaddr *) &address : NULL, &uio,
                                   NULL, NULL, how, curlwp);

    /* The bytes of a datagram that is refused have been taken all the same. */
    if (error == 0 || error == EWOULDBLOCK) {
        *sent = length - (uint32_t) uio.uio_resid;
    }

    if (*sent != 0) {
        return 0;
    }

    return to != NULL ? error_on_the_way(error, &address) : stack_error_of(error);
}

uint32_t stack_receive(StackSocket *socket, void *bytes, uint32_t size, uint32_t *flags,
                       NetAddress *from, uint32_t *received)
{
    struct socket *native = socket->socket;
    struct mbuf *sender = NULL;
    struct iovec vector;
    struct uio uio;
    int how = MSG_DONTWAIT | ((*flags & NET_FLAG_URGENT) != 0 ? MSG_OOB : 0) |
              ((*flags & NET_FLAG_PEEK) != 0 ? MSG_PEEK : 0);

    memset(from, 0, sizeof(*from));
    describe(&uio, &vector, bytes, size, UIO_READ);

    int error = (*native->so_receive)(native, &sender, &uio, NULL, NULL, &how);

    *received = size - (uint32_t) uio.uio_resid;
    if (sender != NULL) {
        from_native(mtod(sender, struct sockaddr *), from);
        m_free(sender);
    }
    *flags = (how & MSG_TRUNC) != 0 ? NET_FLAG_TRUNCATED : 0;

    return error == EWOULDBLOCK && *received != 0 ? 0 : stack_error_of(error);
}

uint32_t stack_shutdown(StackSocket *socket, uint32_t how)
{
    static const int ways[] = {SHUT_RD, SHUT_WR, SHUT_RDWR};

    if (how >= __arraycount(ways)) {
        return NET_ERROR_INVALID;
    }

    solock(socket->socket);

    int error = soshutdown(socket->socket, ways[how]);

    sounlock(socket->socket);

    return stack_error_of(error);
}

uint32_t stack_name(StackSocket *socket, bool peer, NetAddress *address)
{
    struct socket *native = socket->socket;
    const struct pr_usrreqs *requests = native->so_proto->pr_usrreqs;
    struct sockaddr_storage name;
    int error;

    memset(&name, 0, sizeof(name));
    memset(address, 0, sizeof(*address));
    solock(native);
    if (!peer) {
        error = (*requests->pr_sockaddr)(native, (struct sockaddr *) &name);
    } else if ((native->so_state & SS_ISCONNECTED) == 0) {
        error = ENOTCONN;
    } else {
        error = (*requests->pr_peeraddr)(native, (struct sockaddr *) &name);
    }
    sounlock(native);
    if (error == 0) {
        from_native((struct sockaddr *) &name, address);
    }

    return stack_error_of(error);
}

typedef struct
{
    int level;
    int name;
} NativeOption;

static const NativeOption native_options[] = {
    [NetOptionReuseAddress] = {SOL_SOCKET, SO_REUSEADDR},
    [NetOptionKeepAlive] = {SOL_SOCKET, SO_KEEPALIVE},
    [NetOptionBroadcast] = {SOL_SOCKET, SO_BROADCAST},
    [NetOptionUrgentInline] = {SOL_SOCKET, SO_OOBINLINE},
    [NetOptionNoRoute] = {SOL_SOCKET, SO_DONTROUTE},
    [NetOptionNoDelay] = {IPPROTO_TCP, TCP_NODELAY},
    [NetOptionSendBuffer] = {SOL_SOCKET, SO_SNDBUF},
    [NetOptionReceiveBuffer] = {SOL_SOCKET, SO_RCVBUF},
    [NetOptionTimeToLive] = {IPPROTO_IP, IP_TTL},
    [NetOptionError] = {SOL_SOCKET, SO_ERROR},
    [NetOptionKind] = {SOL_SOCKET, SO_TYPE},
    [NetOptionListening] = {SOL_SOCKET, SO_ACCEPTCONN},
    [NetOptionMaximumSegment] = {IPPROTO_TCP, TCP_MAXSEG},
    [NetOptionLinger] = {SOL_SOCKET, SO_LINGER},
};

uint32_t stack_set_option(StackSocket *socket, net_option_t option, const int32_t values[2])
{
    if ((uint32_t) option >= __arraycount(native_options)) {
        return NET_ERROR_NO_OPTION;
    }

    /* The ones that are only read the kernel itself refuses to set. */
    const NativeOption *native = &native_options[option];
    struct linger linger = {values[0], values[1]};
    struct sockopt request;
    int error;

    if (option == NetOptionLinger) {
        sockopt_init(&request, native->level, native->name, sizeof(linger));
        error = sockopt_set(&request, &linger, sizeof(linger));
    } else {
        sockopt_init(&request, native->level, native->name, sizeof(int));
        error = sockopt_setint(&request, values[0]);
    }
    if (error == 0) {
        error = sosetopt(socket->socket, &request);
    }
    sockopt_destroy(&request);

    return stack_error_of(error);
}

uint32_t stack_get_option(StackSocket *socket, net_option_t option, int32_t values[2])
{
    values[0] = 0;
    values[1] = 0;
    if ((uint32_t) option >= __arraycount(native_options)) {
        return NET_ERROR_NO_OPTION;
    }

    const NativeOption *native = &native_options[option];
    struct linger linger = {0, 0};
    struct sockopt request;
    int value = 0;
    int error;

    sockopt_init(&request, native->level, native->name,
                 option == NetOptionLinger ? sizeof(linger) : sizeof(int));
    error = sogetopt(socket->socket, &request);
    if (error == 0 && option == NetOptionLinger) {
        error = sockopt_get(&request, &linger, sizeof(linger));
        values[0] = linger.l_onoff != 0;
        values[1] = linger.l_linger;
    } else if (error == 0) {
        error = sockopt_getint(&request, &value);
        values[0] = value;
    }
    sockopt_destroy(&request);

    /* The errors a socket has are told by the terms' numbers, as those of calls are. */
    if (option == NetOptionError) {
        values[0] = (int32_t) stack_error_of(value);
    } else if (option < NetOptionSendBuffer) {
        /* Whether, which some tell by the bit they keep it in. */
        values[0] = value != 0;
    }

    return stack_error_of(error);
}

void stack_state(StackSocket *socket, StackState *out)
{
    struct socket *native = socket->socket;
    uint32_t state = 0;

    solock(native);
    if (soreadable(native)) {
        state |= NET_STATE_READABLE;
    }
    if (sowritable(native) && !socket->starved) {
        state |= NET_STATE_WRITABLE;
    }
    if (native->so_oobmark != 0 || (native->so_state & (SS_RCVATMARK | SS_POLLRDBAND)) != 0) {
        state |= NET_STATE_URGENT;
    }
    if ((native->so_state & SS_ISCONNECTING) != 0) {
        state |= NET_STATE_CONNECTING;
    }
    if ((native->so_state & SS_ISCONNECTED) != 0) {
        state |= NET_STATE_CONNECTED;
    }
    if ((native->so_state & SS_CANTRCVMORE) != 0) {
        state |= NET_STATE_ENDED;
    }
    if (native->so_error != 0) {
        state |= NET_STATE_FAILED;
    }
    out->state = state;
    out->error = stack_error_of(native->so_error);
    out->waiting = (uint32_t) native->so_rcv.sb_cc;
    sounlock(native);
}
