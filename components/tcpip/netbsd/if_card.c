/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The machine's network card as NetBSD's kernel sees one (ADR-699): an
 * Ethernet interface whose frames go to, and come from, whoever opened it
 * through the door (stack.h). The one NetBSD has for its kernel inside a
 * program, if_virt.c, stops the kernel over a frame in many pieces, loses
 * those there is no place for, and knows nothing of a link.
 */

#include "stack.h"

#include <sys/param.h>

#include <sys/errno.h>
#include <sys/kmem.h>
#include <sys/mbuf.h>
#include <sys/proc.h>
#include <sys/socket.h>
#include <sys/socketvar.h>
#include <sys/sockio.h>
#include <sys/systm.h>

#include <net/if.h>
#include <net/if_ether.h>
#include <net/if_types.h>
#include <net/route.h>
#include <netinet/in.h>

#include "stack_native.h"

#define NAME "card"

/* An Ethernet header is 14 bytes: with two before it, the addresses behind it are on words. */
#define BEFORE_HEADER 2U

struct StackCard
{
    /* First: the kernel goes from the interface in it to the rest. */
    struct ethercom ethernet;
    const StackCardDriver *driver;
    void *owner;
    /* What it was given, whose address has no family while there is none. */
    StackAddress address;
};

static struct ifnet *interface_of(StackCard *card)
{
    return &card->ethernet.ec_if;
}

/* As many of the frames that wait as there are places for; the rest stay until there are more. */
static void start(struct ifnet *interface)
{
    StackCard *card = interface->if_softc;
    struct mbuf *frame;

    for (;;) {
        IFQ_POLL(&interface->if_snd, frame);
        if (frame == NULL) {
            return;
        }

        uint8_t *place = card->driver->place(card->owner);

        if (place == NULL) {
            return;
        }
        IFQ_DEQUEUE(&interface->if_snd, frame);

        uint32_t length = (uint32_t) frame->m_pkthdr.len;

        m_copydata(frame, 0, (int) length, place);
        m_freem(frame);
        if_statinc(interface, if_opackets);
        card->driver->send(card->owner, place, length);
    }
}

static int up(struct ifnet *interface)
{
    interface->if_flags |= IFF_RUNNING;

    return 0;
}

static void down(struct ifnet *interface, int disable)
{
    (void) disable;

    interface->if_flags &= ~IFF_RUNNING;
}

static int control(struct ifnet *interface, u_long request, void *data)
{
    StackCard *card = interface->if_softc;
    int error = ether_ioctl(interface, request, data);

    if (error != ENETRESET) {
        return error;
    }
    /* The groups listened to have changed. With an address one of them is that of all machines. */
    card->driver->groups(card->owner, card->ethernet.ec_multicnt > 1);

    return 0;
}

uint32_t stack_card_open(const uint8_t address[STACK_CARD_ADDRESS_SIZE],
                         const StackCardDriver *driver, void *owner, StackCard **out)
{
    static uint32_t cards;
    StackCard *card = kmem_zalloc(sizeof(*card), KM_NOSLEEP);

    if (card == NULL) {
        return NET_ERROR_NO_BUFFERS;
    }
    card->driver = driver;
    card->owner = owner;

    struct ifnet *interface = interface_of(card);

    snprintf(interface->if_xname, sizeof(interface->if_xname), NAME "%u", cards++);
    interface->if_softc = card;
    interface->if_flags = IFF_BROADCAST | IFF_SIMPLEX | IFF_MULTICAST;
    interface->if_start = start;
    interface->if_init = up;
    interface->if_stop = down;
    interface->if_ioctl = control;
    IFQ_SET_READY(&interface->if_snd);

    if_initialize(interface);
    ether_ifattach(interface, address);
    if_register(interface);
    *out = card;

    return 0;
}

void stack_card_ready(StackCard *card)
{
    KERNEL_LOCK(1, NULL);
    start(interface_of(card));
    KERNEL_UNLOCK_ONE(NULL);
}

bool stack_card_receive(StackCard *card, const uint8_t *bytes, uint32_t length)
{
    struct ifnet *interface = interface_of(card);
    struct mbuf *frame;

    /* No address yet: nobody would look at it. */
    if ((interface->if_flags & IFF_RUNNING) == 0) {
        return true;
    }

    MGETHDR(frame, M_DONTWAIT, MT_DATA);
    if (frame == NULL) {
        return false;
    }
    if (length + BEFORE_HEADER > MHLEN) {
        MCLGET(frame, M_DONTWAIT);
        if ((frame->m_flags & M_EXT) == 0) {
            m_freem(frame);
            return false;
        }
    }
    frame->m_data += BEFORE_HEADER;
    frame->m_len = (int) length;
    frame->m_pkthdr.len = (int) length;
    memcpy(mtod(frame, void *), bytes, length);
    m_set_rcvif(frame, interface);

    KERNEL_LOCK(1, NULL);
    if_input(interface, frame);
    KERNEL_UNLOCK_ONE(NULL);

    return true;
}

static struct sockaddr_in ipv4(const uint8_t *bytes)
{
    struct sockaddr_in address = {.sin_len = sizeof(address), .sin_family = AF_INET};

    if (bytes != NULL) {
        memcpy(&address.sin_addr, bytes, sizeof(address.sin_addr));
    }

    return address;
}

static struct sockaddr_in ipv4_mask(uint32_t prefix)
{
    struct sockaddr_in mask = ipv4(NULL);

    mask.sin_addr.s_addr = prefix == 0 ? 0 : htonl(0xFFFFFFFFU << (32U - prefix));

    return mask;
}

/* What ifconfig(8) asks: the address given to the interface, or taken from it. */
static int change_address(StackCard *card, u_long request, const StackAddress *to)
{
    struct sockaddr_in address = ipv4(to->address.bytes);
    struct sockaddr_in mask = ipv4_mask(to->prefix);
    struct sockaddr_in broadcast = address;
    struct ifaliasreq given;
    struct ifreq taken;
    struct socket *socket;
    int error = socreate(PF_INET, &socket, SOCK_DGRAM, 0, curlwp, NULL);

    if (error != 0) {
        return error;
    }

    broadcast.sin_addr.s_addr |= ~mask.sin_addr.s_addr;
    memset(&given, 0, sizeof(given));
    strlcpy(given.ifra_name, interface_of(card)->if_xname, sizeof(given.ifra_name));
    memcpy(&given.ifra_addr, &address, sizeof(address));
    memcpy(&given.ifra_broadaddr, &broadcast, sizeof(broadcast));
    memcpy(&given.ifra_mask, &mask, sizeof(mask));
    memset(&taken, 0, sizeof(taken));
    strlcpy(taken.ifr_name, interface_of(card)->if_xname, sizeof(taken.ifr_name));
    memcpy(&taken.ifr_addr, &address, sizeof(address));

    error = ifioctl(socket, request, request == SIOCAIFADDR ? (void *) &given : (void *) &taken,
                    curlwp);
    soclose(socket);

    return error;
}

/* The way to everywhere no other route leads, until its address is taken from the interface. */
static int add_gateway(const NetAddress *gateway)
{
    struct sockaddr_in everywhere = ipv4(NULL);
    struct sockaddr_in to = ipv4(gateway->bytes);

    return rtrequest(RTM_ADD, (struct sockaddr *) &everywhere, (struct sockaddr *) &to,
                     (struct sockaddr *) &everywhere, RTF_UP | RTF_GATEWAY | RTF_STATIC, NULL);
}

/* A group is on this network whatever the way out of it is, or if there is none. */
static int add_way_to_groups(const NetAddress *own)
{
    struct sockaddr_in groups = ipv4(NULL);
    struct sockaddr_in mask = ipv4(NULL);
    struct sockaddr_in from = ipv4(own->bytes);

    groups.sin_addr.s_addr = INADDR_UNSPEC_GROUP;
    mask.sin_addr.s_addr = IN_CLASSD_NET;

    return rtrequest(RTM_ADD, (struct sockaddr *) &groups, (struct sockaddr *) &from,
                     (struct sockaddr *) &mask, RTF_UP | RTF_STATIC, NULL);
}

static void take_address_away(StackCard *card)
{
    if (card->address.address.family != 0) {
        change_address(card, SIOCDIFADDR, &card->address);
        memset(&card->address, 0, sizeof(card->address));
    }
}

static bool is_ipv4(const NetAddress *address)
{
    return address->family == NET_FAMILY_IPV4 && address->length == sizeof(struct in_addr);
}

uint32_t stack_card_set_address(StackCard *card, const StackAddress *to)
{
    if (to != NULL && (!is_ipv4(&to->address) || to->prefix > 32U ||
                       (to->gateway.family != 0 && !is_ipv4(&to->gateway)))) {
        return NET_ERROR_INVALID;
    }

    take_address_away(card);
    if (to == NULL) {
        return 0;
    }

    int error = change_address(card, SIOCAIFADDR, to);

    if (error != 0) {
        return stack_error_of(error);
    }
    card->address = *to;
    error = add_way_to_groups(&to->address);
    if (error == 0 && to->gateway.family != 0) {
        error = add_gateway(&to->gateway);
    }
    if (error != 0) {
        /* An address with no way out is one all the same, but not what was asked for. */
        take_address_away(card);
    }

    return stack_error_of(error);
}
