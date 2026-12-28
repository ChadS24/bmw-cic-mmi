/*
 * The CIC's own shell over the CarPlay Wi-Fi: telnet 192.168.50.1 from the phone, while wireless CarPlay runs and
 * only with CPLSET/telnet.on. The plugin's Wi-Fi is its own network stack (lwIP), which nothing of the CIC's can
 * reach; this relays one connection on port 23 there to the CIC's telnet server at 127.0.0.1:23, which does the login
 * and the terminal as it does on the CIC's Ethernet.
 *
 * Only the phone that joined our WPA2 network can open it. What goes through is never logged.
 */
#ifndef CP_TELNET_H
#define CP_TELNET_H

struct cp_telnet;

/* NULL if telnet.on is not there, or the port, the socket library or a thread could not be had: CarPlay works
 * without it. */
struct cp_telnet *cp_telnet_start(void);
/* Ends a connection still open; returns within about 2 s (a send to a phone that went away). */
void cp_telnet_stop(struct cp_telnet *t);

#endif
