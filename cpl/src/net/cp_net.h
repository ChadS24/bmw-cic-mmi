/*
 * A user-space network to the iPhone over its CDC NCM function: NTB16 framing
 * on the NCM bulk pipes (struct cp_usb_ncm) and an lwIP IPv6 interface with a
 * link-local address, so AirPlay can run where the OS has no NCM driver or no
 * IPv6 (the CIC: QNX 6.3 for SH ships neither). The AirPlay code reaches it
 * through src/airplay/ap_net_lwip.c.
 *
 * What DiPlay does on Android (NcmUsbBridge): it moves the NTB16 frames itself.
 */
#ifndef CP_NET_H
#define CP_NET_H

#include <stddef.h>

#include "wired/cp_usb.h"

struct cp_net;

/* Starts lwIP and its tcpip thread, once per process; later calls return at
 * once. ap_net_lwip.c calls it before its first socket, because AirPlay
 * listens on [::] before the phone is open; cp_net_start calls it too.
 * Returns 0, or -1 (logged). */
int cp_net_init(void);

/* Starts lwIP (once per process), the NCM link on ncm and an IPv6 interface
 * whose link-local address is fe80::/64 + the EUI-64 of a MAC made for this
 * accessory (not the phone's). Writes that address, without %scope, to
 * address. Does not own ncm. Returns NULL (logged) on failure. */
struct cp_net *cp_net_start(struct cp_usb_ncm *ncm, char *address, size_t size);
/* Our MAC on the link, "aa:bb:cc:dd:ee:ff". */
const char *cp_net_mac(const struct cp_net *n);
/* Takes the interface down and stops the NCM reader. Sockets on it fail.
 * Call before ncm->free. */
void cp_net_stop(struct cp_net *n);

/* How TCP data is acknowledged; set before the phone connects.
 * CP_NET_ACK_TRANSFER (default): once lwIP has handled all frames of one bulk IN transfer (in the NCM
 *   reader, under the core lock), one ACK for everything not yet acknowledged, instead of lwIP's fast timer; and
 *   within the transfer an ACK for every cp_net_ack_every-th data segment. No segment waits for the timer.
 * CP_NET_ACK_EACH: every segment with data at once (the LWIP_HOOK_TCP_INPACKET_PCB in lwipopts.h), which
 *   generates a bulk OUT per segment during active video.
 * CP_NET_ACK_LWIP: lwIP's own rule, the rest from its fast timer, up to TCP_TMR_INTERVAL (250 ms) later. */
enum { CP_NET_ACK_LWIP = 0, CP_NET_ACK_EACH = 1, CP_NET_ACK_TRANSFER = 2 };
extern int cp_net_quick_ack;
/* With CP_NET_ACK_TRANSFER: 0 (default): no ACK within a transfer, only the one at its end.
 * N >= 1: also an ACK at every Nth data segment of a transfer (2 = every second segment, 1 = every segment).
 * Duplicate ACKs (a segment out of order), a FIN's ACK and window updates are not held. Set before the phone
 * connects (the stick's ackevery.txt). */
extern int cp_net_ack_every;
/* lwipopts.h's LWIP_HOOK_TCP_INPACKET_PCB, for a segment with data on an ESTABLISHED pcb, before lwIP handles it:
 * sets or clears TF_ACK_DELAY so that lwIP's tcp_ack() sends or only marks the ACK (cp_net_quick_ack). With
 * CP_NET_ACK_TRANSFER only for frames the NCM reader hands in (its flush follows); segments from any other netif
 * keep lwIP's own rule. */
struct tcp_pcb;
void cp_net_ack_hook(struct tcp_pcb *pcb);

/* 1 (default): a frame lwIP sends is copied into a queue and a thread of its own does the bulk OUT, without the
 * core lock. 0: the bulk OUT runs synchronously in lwIP's linkoutput with the core lock held (blocking received
 * frames and socket calls for the duration of each USB transfer). Read by cp_net_start. */
extern int cp_net_tx_thread;
/* Only with the thread: up to this many waiting frames go out in one NTB. 1 (default): one frame each, as ever. */
extern int cp_net_tx_batch;

#endif
