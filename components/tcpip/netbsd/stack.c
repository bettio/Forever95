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
 * third_party/netbsd-parts/LICENSE; and keep_urgent marks a byte as taken as
 * tcp_recvoob does in sys/netinet/tcp_usrreq.c, which is in third_party/netbsd.
 * Everything else here may also be used under the first two licences alone.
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
#include <sys/sysctl.h>
#include <sys/systm.h>
#include <sys/uio.h>

#include <net/if.h>
#include <net/route.h>
#include <netinet/in.h>
#include <netinet/in_pcb.h>
#include <netinet/in_systm.h>
#include <netinet/in_var.h>
#include <netinet/ip.h>
#include <netinet/ip_var.h>
#include <netinet/tcp.h>
#include <netinet/tcp_fsm.h>
#include <netinet/tcp_timer.h>
#include <netinet/tcp_var.h>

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

/*
 * How often the others go before the client's main goes on. A byte sent to this
 * machine takes a few: the packet, the program's side of it, the acknowledgement.
 */
#define SETTLE_ROUNDS 16U

/*
 * How many packets wait while another machine's hardware address is asked for.
 * NetBSD keeps the last alone, and three names looked up at once are two
 * questions to a server that never came.
 */
#define HELD_FOR_ADDRESS 16

/* An IP packet less the heads of IP and UDP. */
#define DATAGRAM_LARGEST 65507U

/* For how long a machine that does not answer is called, as by Windows 95 (Q114CON). */
#define CALL_SECONDS 49

struct StackSocket
{
    struct socket *socket;
    void *owner;
    /* Refused a send for want of memory, and in the list of those until there is some. */
    bool starved;
    StackSocket *next_starved;
    /* It takes a port that another one has. */
    bool shares;
    /* A stream's: it has had its connection; and BSD's number for what ended that, or kept it from
     * being made, or 0. */
    bool connected;
    int ended_by;
    /* The program wants to receive nothing more. */
    bool deaf;
    /* The urgent bytes that came and are kept apart from the others, or NULL. */
    struct mbuf *urgent;
    /* What NetBSD forgets with a connection, for the next try: where it was bound, and this. */
    struct sockaddr_in bound;
    bool no_delay;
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

/* One of the kernel's numbers that have no name for others in its code, but one for sysctl. */
static void set_number(const char *const *path, int value)
{
    const struct sysctlnode *node = &sysctl_root;

    for (; *path != NULL; path++) {
        const struct sysctlnode *end = node->sysctl_child + node->sysctl_clen;

        node = node->sysctl_child;
        while (node != end && strcmp(node->sysctl_name, *path) != 0) {
            node++;
        }
        if (node == end) {
            host_end("the network stack has no such setting");
        }
    }
    *(int *) node->sysctl_data = value;
}

/* The kernel starts on a thread of nobody's; from then on threads are its own. */
static void begin(void *unused)
{
    static const char *const held[] = {"net", "inet", "arp", "maxqueuelen", NULL};

    (void) unused;

    if (rump_init() != 0) {
        host_end("the network stack did not start");
    }
    pool_inactive_time = IDLE_PAGE_SECONDS;
    /* Whether an address is another machine's already, whoever gives it to a card finds out first.
     */
    ip_dad_count = 0;
    tcp_keepinit = CALL_SECONDS * PR_SLOWHZ;
    /* Every connection begins as a copy of one that was made before. */
    tcp_tcpcb_template();
    /* Who sends little by little waits for each piece to be acknowledged before the next. */
    tcp_ack_on_push = 1;
    set_number(held, HELD_FOR_ADDRESS);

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

void stack_settle(void)
{
    /* This wakes the threads of the soft interrupts asked for: until then none is ready. */
    int locks = netbsd_let_go(NULL);

    for (uint32_t i = 0; i < SETTLE_ROUNDS && fiber_others_ready(); i++) {
        fiber_yield();
    }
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

static bool is_stream(const StackSocket *socket)
{
    return socket->socket->so_type == SOCK_STREAM;
}

/*
 * BSD keeps the newest urgent byte alone, and ends a receive where that one
 * was. On Windows 95 all of them wait, and a receive reads on (Q114OOB): so
 * each is taken as it comes, and the mark with it. They are as many as one
 * mbuf has room for, so that nobody fills the memory with them; what comes
 * after those is lost, as all but one are to BSD.
 */
static void keep_urgent(StackSocket *socket)
{
    struct socket *native = socket->socket;
    struct inpcb *block = sotoinpcb(native);
    struct tcpcb *connection = block != NULL ? intotcpcb(block) : NULL;

    native->so_oobmark = 0;
    native->so_state &= ~SS_RCVATMARK;
    if (connection == NULL || (connection->t_oobflags & TCPOOB_HAVEDATA) == 0) {
        return;
    }
    if (socket->urgent == NULL) {
        socket->urgent = m_get(M_DONTWAIT, MT_OOBDATA);
        if (socket->urgent == NULL) {
            return;
        }
        socket->urgent->m_len = 0;
    }
    if (M_TRAILINGSPACE(socket->urgent) != 0) {
        mtod(socket->urgent, char *)[socket->urgent->m_len++] = connection->t_iobc;
    }
    connection->t_oobflags ^= TCPOOB_HAVEDATA | TCPOOB_HADDATA;
}

/* As many of them as there is room for, which stay when they are only looked at. */
static uint32_t receive_urgent(StackSocket *socket, void *bytes, uint32_t size, bool peek)
{
    struct mbuf *urgent = socket->urgent;
    uint32_t count = (uint32_t) ulmin(size, (u_long) urgent->m_len);

    memcpy(bytes, mtod(urgent, const void *), count);
    if (!peek) {
        m_adj(urgent, (int) count);
        if (urgent->m_len == 0) {
            m_freem(urgent);
            socket->urgent = NULL;
        }
    }

    return count;
}

static void upcall(struct socket *socket, void *context, int events, int wait)
{
    StackSocket *changed = context;

    (void) events;
    (void) wait;

    if ((socket->so_state & SS_ISCONNECTED) != 0) {
        changed->connected = true;
    }
    if (is_stream(changed)) {
        if (socket->so_error != 0) {
            changed->ended_by = socket->so_error;
        }
        keep_urgent(changed);
    }
    client->changed(changed->owner);
}

/*
 * Called with the socket locked: it is this one's from now on, and nothing on
 * it waits. NetBSD is told to refuse it no port: stack_bind() knows better.
 */
static void take_over(StackSocket *taken, struct socket *socket)
{
    taken->socket = socket;
    socket->so_state |= SS_NBIO;
    socket->so_options |= SO_REUSEADDR | SO_REUSEPORT;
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
    if (kind == NET_KIND_DATAGRAM) {
        /* Nothing of one waits there, so there is room for the largest from the start. */
        error = soreserve(socket, DATAGRAM_LARGEST, socket->so_rcv.sb_hiwat);
    } else if (kind == NET_KIND_RAW) {
        sotoinpcb(socket)->inp_flags |= INP_HDRINCL;
        error = soreserve(socket, IP_MAXPACKET, IP_MAXPACKET + sizeof(struct sockaddr_in));
    }
    take_over(made, socket);
    sounlock(socket);
    if (error != 0) {
        stack_close(made, false);
        return stack_error_of(error);
    }
    *out = made;

    return 0;
}

/* A connection may outlast its socket, and then has nobody to tell. */
static void close_native(struct socket *native, bool cut)
{
    solock(native);
    native->so_rcv.sb_flags &= ~SB_UPCALL;
    native->so_snd.sb_flags &= ~SB_UPCALL;
    native->so_upcall = NULL;
    native->so_upcallarg = NULL;
    if (cut) {
        native->so_options |= SO_LINGER;
        native->so_linger = 0;
    }
    sounlock(native);
    soclose(native);
}

/* With something it never received a stream is cut: the other side is not to think it arrived. */
void stack_close(StackSocket *socket, bool cut)
{
    bool unread = is_stream(socket) && socket->connected && socket->socket->so_rcv.sb_cc != 0;

    if (socket->starved) {
        feed(socket);
    }
    close_native(socket->socket, cut || unread);
    m_freem(socket->urgent);
    kmem_free(socket, sizeof(*socket));
}

/* Whether another socket, which its program has not closed, is at the very same address and port.
 */
static bool is_taken(struct socket *native, const struct sockaddr_in *where)
{
    const struct inpcb *own = sotoinpcb(native);
    struct inpcb *other;

    TAILQ_FOREACH(other, &own->inp_table->inpt_queue, inp_queue)
    {
        if (other != own && other->inp_af == AF_INET && other->inp_lport == where->sin_port &&
            in_hosteq(in4p_laddr(other), where->sin_addr) &&
            (other->inp_socket->so_state & SS_NOFDREF) == 0) {
            return true;
        }
    }

    return false;
}

/*
 * Whose a port is, as on Windows 95 (Q114BND). BSD keeps it for a minute after
 * a connection from it, and has a socket at every address keep the port at
 * each of them. A Windows program counts on neither, and knows no option for it.
 */
uint32_t stack_bind(StackSocket *socket, const NetAddress *address)
{
    struct socket *native = socket->socket;
    struct sockaddr_storage to;
    uint32_t invalid = to_native(address, &to);

    if (invalid != 0) {
        return invalid;
    }

    const struct sockaddr_in *where = (const struct sockaddr_in *) &to;

    solock(native);

    bool taken = where->sin_port != 0 && !socket->shares && native->so_pcb != NULL &&
                 is_taken(native, where);

    sounlock(native);
    if (taken) {
        return NET_ERROR_IN_USE;
    }

    int error = sobind(native, (struct sockaddr *) &to, curlwp);

    if (error == 0) {
        socket->bound = *where;
        socket->bound.sin_port = sotoinpcb(native)->inp_lport;
    }

    return stack_error_of(error);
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
        made->connected = true;
        made->ended_by = accepted->so_error;
        keep_urgent(made);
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

/*
 * NetBSD's socket has one try: where no connection comes of it, nothing is
 * left behind the socket. A Windows program calls the next address on the same
 * one (Q114CON), so another takes its place, with what was set on it.
 */
static int renew(StackSocket *socket)
{
    static const int32_t yes[2] = {1, 0};
    struct socket *old = socket->socket;
    struct socket *fresh;
    int error = socreate(PF_INET, &fresh, old->so_type, old->so_proto->pr_protocol, curlwp, NULL);

    if (error != 0) {
        return error;
    }
    solock(fresh);
    fresh->so_options = old->so_options;
    fresh->so_linger = old->so_linger;
    error = soreserve(fresh, old->so_snd.sb_hiwat, old->so_rcv.sb_hiwat);
    fresh->so_snd.sb_flags = old->so_snd.sb_flags;
    fresh->so_rcv.sb_flags = old->so_rcv.sb_flags;
    take_over(socket, fresh);
    sounlock(fresh);
    close_native(old, true);
    socket->ended_by = 0;
    if (error == 0 && socket->no_delay) {
        (void) stack_set_option(socket, NetOptionNoDelay, yes);
    }
    if (error == 0 && socket->bound.sin_family != 0) {
        struct sockaddr_in where = socket->bound;

        error = sobind(fresh, (struct sockaddr *) &where, curlwp);
    }

    return error;
}

/* Datagrams go to and come from anybody again. */
static uint32_t let_go_of_peer(struct socket *native)
{
    solock(native);

    int error = (native->so_state & SS_ISCONNECTED) != 0 ? sodisconnect(native) : 0;

    sounlock(native);

    return stack_error_of(error);
}

uint32_t stack_connect(StackSocket *socket, const NetAddress *address)
{
    struct sockaddr_storage to;
    int error;

    if (address->family == 0 && !is_stream(socket)) {
        return let_go_of_peer(socket->socket);
    }

    uint32_t invalid = to_native(address, &to);

    if (invalid != 0) {
        return invalid;
    }
    if (!room_for(0)) {
        return NET_ERROR_NO_BUFFERS;
    }
    if (socket->ended_by != 0 && !socket->connected) {
        error = renew(socket);
        if (error != 0) {
            return stack_error_of(error);
        }
    }

    struct socket *native = socket->socket;

    solock(native);
    if (!is_stream(socket)) {
        /* What came before may be anybody's; from here on its peer alone is heard (Q114DGM). */
        sbflush(&native->so_rcv);
    }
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

/* NetBSD takes the length and the flags of a whole packet in this machine's order of bytes. */
static void describe_packet(struct uio *uio, struct iovec vectors[2], struct ip *header,
                            const uint8_t *packet, uint32_t length)
{
    memcpy(header, packet, sizeof(*header));
    NTOHS(header->ip_len);
    NTOHS(header->ip_off);
    describe(uio, &vectors[0], header, sizeof(*header), UIO_WRITE);
    vectors[1].iov_base = __UNCONST(packet + sizeof(*header));
    vectors[1].iov_len = length - sizeof(*header);
    uio->uio_iovcnt = 2;
    uio->uio_resid = length;
}

/*
 * What becomes of a datagram Windows 95 tells nobody, and a program's next call
 * is not to fail for it (Q114UNR). BSD tells it to a socket that is connected.
 */
static void forget_datagrams(struct socket *native)
{
    if (native->so_type == SOCK_DGRAM) {
        solock(native);
        native->so_error = 0;
        sounlock(native);
    }
}

/*
 * A stream that has any room takes all it is given, as Windows 95's does
 * (Q114END): programs that may not wait count on it. So its buffer is larger
 * by what is missing for as long as the call lasts.
 */
static u_long stretch(struct socket *native, uint32_t length)
{
    struct sockbuf *buffer = &native->so_snd;
    u_long missing = 0;

    if (native->so_type != SOCK_STREAM) {
        return 0;
    }
    solock(native);

    long room = sbspace(buffer);

    if (room >= (long) buffer->sb_lowat && room < (long) length) {
        missing = length - (u_long) room;
        buffer->sb_hiwat += missing;
        /* Half as much again for the memory around the bytes, and one piece begun. */
        buffer->sb_mbmax = buffer->sb_mbcnt + length + length / 2U + 2U * MCLBYTES;
    }
    sounlock(native);

    return missing;
}

static void shrink(struct socket *native, u_long missing)
{
    struct sockbuf *buffer = &native->so_snd;

    if (missing != 0) {
        solock(native);
        buffer->sb_hiwat -= missing;
        buffer->sb_mbmax = ulmin(buffer->sb_hiwat * 2U, sb_max);
        sounlock(native);
    }
}

uint32_t stack_send(StackSocket *socket, const void *bytes, uint32_t length, uint32_t flags,
                    const NetAddress *to, uint32_t *sent)
{
    struct socket *native = socket->socket;
    struct sockaddr_storage address;
    struct iovec vectors[2];
    struct ip header;
    struct uio uio;
    int how = MSG_DONTWAIT | ((flags & NET_FLAG_URGENT) != 0 ? MSG_OOB : 0);

    *sent = 0;
    if (to != NULL) {
        uint32_t invalid = to_native(to, &address);

        if (invalid != 0) {
            return invalid;
        }
    }

    if (socket->ended_by != 0) {
        return stack_error_of(socket->ended_by);
    }
    if (!room_for(length)) {
        starve(socket);
        return NET_ERROR_WOULD_BLOCK;
    }

    if (native->so_type == SOCK_RAW && length >= sizeof(header)) {
        describe_packet(&uio, vectors, &header, bytes, length);
    } else {
        describe(&uio, vectors, __UNCONST(bytes), length, UIO_WRITE);
    }
    forget_datagrams(native);

    u_long missing = stretch(native, length);
    int error = (*native->so_send)(native, to != NULL ? (struct sockaddr *) &address : NULL, &uio,
                                   NULL, NULL, how, curlwp);

    shrink(native, missing);

    /* The bytes of a datagram that is refused have been taken all the same. */
    if (error == 0 || error == EWOULDBLOCK) {
        *sent = length - (uint32_t) uio.uio_resid;
    }

    if (*sent != 0) {
        return 0;
    }

    uint32_t told = to != NULL ? error_on_the_way(error, &address) : stack_error_of(error);

    /* On its way, for all the program is to know, where one leads there. */
    if (!is_stream(socket) && (error == EHOSTDOWN || told == NET_ERROR_HOST_UNREACHABLE)) {
        *sent = length;
        return 0;
    }

    return told;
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
    if ((how & MSG_OOB) != 0 && socket->urgent != NULL) {
        solock(native);
        *received = receive_urgent(socket, bytes, size, (how & MSG_PEEK) != 0);
        sounlock(native);
        *flags = 0;
        return 0;
    }
    describe(&uio, &vector, bytes, size, UIO_READ);
    forget_datagrams(native);

    int error = (*native->so_receive)(native, &sender, &uio, NULL, NULL, &how);

    *received = size - (uint32_t) uio.uio_resid;
    /* A connection that was cut has not ended, as often as it is asked. */
    if (error == 0 && *received == 0 && size != 0) {
        error = socket->ended_by;
    }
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
    socket->deaf = socket->deaf || ways[how] != SHUT_WR;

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
    [NetOptionGroupInterface] = {IPPROTO_IP, IP_MULTICAST_IF},
    [NetOptionGroupHops] = {IPPROTO_IP, IP_MULTICAST_TTL},
    [NetOptionGroupJoin] = {IPPROTO_IP, IP_ADD_MEMBERSHIP},
    [NetOptionGroupLeave] = {IPPROTO_IP, IP_DROP_MEMBERSHIP},
};

/* Those whose value the kernel has as a structure of two numbers. */
static bool is_pair(net_option_t option)
{
    return option == NetOptionLinger || option == NetOptionGroupJoin ||
           option == NetOptionGroupLeave;
}
_Static_assert(sizeof(struct linger) == 2 * sizeof(int32_t) &&
                   sizeof(struct ip_mreq) == 2 * sizeof(int32_t),
               "each is two numbers, in the order of the option's values");

uint32_t stack_set_option(StackSocket *socket, net_option_t option, const int32_t values[2])
{
    if ((uint32_t) option >= __arraycount(native_options)) {
        return NET_ERROR_NO_OPTION;
    }
    if (option == NetOptionReuseAddress) {
        socket->shares = values[0] != 0;
        return 0;
    }

    /* The ones that are only read the kernel itself refuses to set. */
    const NativeOption *native = &native_options[option];
    struct sockopt request;
    int error;

    if (is_pair(option)) {
        sockopt_init(&request, native->level, native->name, 2 * sizeof(values[0]));
        error = sockopt_set(&request, values, 2 * sizeof(values[0]));
    } else {
        sockopt_init(&request, native->level, native->name, sizeof(int));
        error = sockopt_setint(&request, values[0]);
    }
    if (error == 0) {
        error = sosetopt(socket->socket, &request);
    }
    sockopt_destroy(&request);
    if (error == 0 && option == NetOptionNoDelay) {
        socket->no_delay = values[0] != 0;
    }

    return stack_error_of(error);
}

uint32_t stack_get_option(StackSocket *socket, net_option_t option, int32_t values[2])
{
    values[0] = 0;
    values[1] = 0;
    if ((uint32_t) option >= __arraycount(native_options)) {
        return NET_ERROR_NO_OPTION;
    }
    if (option == NetOptionReuseAddress) {
        values[0] = socket->shares;
        return 0;
    }
    if (option == NetOptionError && socket->ended_by != 0) {
        values[0] = (int32_t) stack_error_of(socket->ended_by);
        return 0;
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

/* How many bytes the next receive finds: all of a stream's, or the first datagram's. */
static uint32_t waiting_in(const struct socket *native)
{
    uint32_t bytes = 0;

    if (native->so_type == SOCK_STREAM) {
        return (uint32_t) native->so_rcv.sb_cc;
    }
    for (const struct mbuf *part = native->so_rcv.sb_mb; part != NULL; part = part->m_next) {
        if (part->m_type == MT_DATA || part->m_type == MT_HEADER) {
            bytes += (uint32_t) part->m_len;
        }
    }

    return bytes;
}

/* The program wants to receive nothing more, and nothing else has ended what comes. */
static bool is_deaf(const StackSocket *socket)
{
    if (!socket->deaf || !is_stream(socket)) {
        return socket->deaf;
    }

    const struct inpcb *block = sotoinpcb(socket->socket);
    const struct tcpcb *connection = block != NULL ? intotcpcb(block) : NULL;

    return connection != NULL && !TCPS_HAVERCVDFIN(connection->t_state);
}

void stack_state(StackSocket *socket, StackState *out)
{
    struct socket *native = socket->socket;
    uint32_t state = 0;

    forget_datagrams(native);
    solock(native);

    const struct inpcb *block = sotoinpcb(native);
    int error = socket->ended_by != 0 ? socket->ended_by : native->so_error;

    if (soreadable(native)) {
        state |= NET_STATE_READABLE;
    }
    if (sowritable(native) && !socket->starved) {
        state |= NET_STATE_WRITABLE;
    }
    if (socket->urgent != NULL) {
        state |= NET_STATE_URGENT;
    }
    if ((native->so_state & SS_ISCONNECTING) != 0) {
        state |= NET_STATE_CONNECTING;
    }
    if ((native->so_state & SS_ISCONNECTED) != 0) {
        state |= NET_STATE_CONNECTED;
    }
    /* One that was never connected has nothing that could end. */
    if ((native->so_state & SS_CANTRCVMORE) != 0 && (socket->connected || !is_stream(socket))) {
        state |= NET_STATE_ENDED;
    }
    if (is_deaf(socket)) {
        state |= NET_STATE_DEAF;
    }
    if (error != 0) {
        state |= NET_STATE_FAILED;
    }
    if (socket->bound.sin_family != 0 || (block != NULL && block->inp_lport != 0)) {
        state |= NET_STATE_BOUND;
    }
    if ((native->so_options & SO_ACCEPTCONN) != 0) {
        state |= NET_STATE_LISTENING;
    }
    out->state = state;
    out->error = stack_error_of(error);
    out->waiting = waiting_in(native);
    sounlock(native);
}
