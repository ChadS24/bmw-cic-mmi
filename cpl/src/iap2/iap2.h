/*
 * iAP2 for a wireless CarPlay accessory: link layer, identification, MFi
 * authentication and the wireless CarPlay control exchange that tells the
 * iPhone which Wi-Fi network to join and where the AirPlay receiver listens.
 * A port of the iAP2 half of DiPlay 0.2.14 (transport/Iap2WirelessControlClient
 * and everything under it).
 *
 * The session runs twice, each time from scratch:
 *
 *   1. Bootstrap over Bluetooth RFCOMM (iap2_wireless_start). Link sync,
 *      identification, authentication, then 0x5703 (Wi-Fi credentials) when
 *      the phone asks with 0x5702 and 0x4301 (start CarPlay) when it reports
 *      0x4300. The phone then joins the Wi-Fi network and opens AirPlay.
 *   2. Runtime inside the AirPlay iAP tunnel (iap2_attach_tunnel). A second,
 *      independent link: marker, SYN, identification and authentication are
 *      all repeated. Once it reaches IAP2_STAGE_SUBSCRIBED the Bluetooth link
 *      is no longer needed (iap2_close_bluetooth).
 *
 * Wired CarPlay (iap2_wired_start) has a single link instead: iAP2 runs over
 * the iPhone's com.apple.carkit.service lockdown service on USB for the whole
 * session, and the AirPlay receiver is reached over the phone's USB network
 * function (NCM) by IPv6 link-local address. There is no Wi-Fi exchange.
 *
 * Threads: each link runs a pump thread (stream I/O, link timers) and a
 * control thread (the message exchange). Callbacks arrive on those threads.
 */
#ifndef IAP2_H
#define IAP2_H

#include <stddef.h>
#include <stdint.h>

#include "cp_mfi.h"
#include "cp_stream.h"

/* Which of the two links a callback is about. */
enum iap2_link {
  IAP2_LINK_BLUETOOTH, /* DiPlay: BLUETOOTH_BOOTSTRAP */
  IAP2_LINK_TUNNEL,    /* DiPlay: RUNTIME_TUNNEL */
  IAP2_LINK_USB,       /* wired: the carkit service, the only link */
};

/* Progress of one link. Stages only move forward; a stage may be skipped (the
 * phone is not obliged to send 0x5702 before 0x4300, for instance). From
 * IDENTIFIED on these are DiPlay's Iap2WirelessControlStage values. */
enum iap2_stage {
  IAP2_STAGE_NONE,
  IAP2_STAGE_LINK_READY,       /* SYN / SYN+ACK done, control session usable */
  IAP2_STAGE_IDENTIFIED,       /* 0x1D02 IdentificationAccepted received */
  IAP2_STAGE_AUTHENTICATED,    /* 0xAA05 AuthenticationSucceeded received */
  IAP2_STAGE_SUBSCRIBED,       /* the five Start*Updates messages are sent */
  IAP2_STAGE_WIFI_CONFIG_SENT, /* 0x5703 sent in answer to 0x5702 */
  IAP2_STAGE_CARPLAY_START_SENT, /* 0x4301 sent in answer to 0x4300 */
  IAP2_STAGE_TRANSPORT_NOTIFIED, /* 0x4E0E received */
  IAP2_STAGE_POST_TRANSPORT_WIFI_CONFIG_SENT, /* 0x5703 sent again after 0x4E0E
                                               */
};

/* Why a link ended. */
enum iap2_close_reason {
  IAP2_CLOSE_STOPPED,   /* closed locally (stop, close_bluetooth, re-attach) */
  IAP2_CLOSE_LINK_LOST, /* stream EOF/error, peer reset, or a link-layer limit
                         */
  IAP2_CLOSE_TIMED_OUT, /* a bring-up step or control_timeout_ms ran out */
  IAP2_CLOSE_IDENTIFICATION_REJECTED, /* phone sent 0x1D03 */
  IAP2_CLOSE_AUTHENTICATION_FAILED,   /* phone sent 0xAA04, or the MFi signer
                                         failed */
  IAP2_CLOSE_PROTOCOL_ERROR, /* unexpected or malformed message during bring-up
                              */
};

/* Wire values of the SecurityType parameter in 0x5703 and 0x4301. */
enum iap2_wifi_security {
  IAP2_WIFI_NONE = 0,
  IAP2_WIFI_WEP = 1,
  IAP2_WIFI_WPA_WPA2 = 2,
  IAP2_WIFI_WPA3_TRANSITION = 3,
  IAP2_WIFI_WPA3_ONLY = 4,
};

#define IAP2_MAX_IP_ADDRESSES 4

/* Everything is copied by iap2_wireless_start. Strings are UTF-8. The values
 * in brackets are what DiPlay sends. */
struct iap2_wireless_config {
  /* --- IdentificationInformation (0x1D01), all required unless noted --- */
  const char *name;         /* parameter 0 ["DiPlay"] */
  const char *model;        /* parameter 1, model identifier */
  const char *manufacturer; /* parameter 2 */
  const char *serial; /* parameter 3 ["DIPLAY-" + device id without colons] */
  const char *firmware_version; /* parameter 4 ["0.1.0"] */
  const char *hardware_version; /* parameter 5 ["1.0"] */
  const char *language;         /* parameters 12 and 13; NULL = "en" */
  /* External accessory protocol name, parameter 10. NULL = DiPlay's
   * "com.shilapi.xcertplay". */
  const char *ea_protocol;
  /* The accessory's own Bluetooth address, "AA:BB:CC:DD:EE:FF". Sent as six
   * bytes in the Bluetooth transport component (parameter 17). */
  const char *bluetooth_mac;

  /* --- Wi-Fi network the phone should join --- */
  /* Also the name of the wireless CarPlay transport component (parameter 24
   * of 0x1D01). */
  const char *ssid;
  const char *passphrase; /* required unless security is IAP2_WIFI_NONE; "" or
                             NULL then */
  int channel;            /* 0..255, the 802.11 channel number */
  enum iap2_wifi_security security;
  /* Access point BSSID, six bytes, sent as parameter 0 of 0x5703. Optional:
   * NULL omits the parameter. */
  const uint8_t *bssid;

  /* --- AirPlay receiver, for CarPlayStartSession (0x4301) --- */
  /* One or more numeric addresses of the accessory on that network, IPv4 or
   * IPv6 without a %scope suffix. DiPlay sends exactly one. */
  const char *ip_addresses[IAP2_MAX_IP_ADDRESSES];
  size_t ip_address_count;
  int airplay_port; /* TCP port of the AirPlay (RTSP) listener, 1..65535 */
  /* AirPlay device id, "AA:BB:CC:DD:EE:FF". Must equal the `deviceid` the
   * AirPlay side advertises; DiPlay uses the access point BSSID. */
  const char *device_id;
  /* The AirPlay identity's Ed25519 public key as lowercase hex (64 chars),
   * the same value as the Bonjour `pk` TXT key. */
  const char *public_key_hex;
  const char *source_version; /* AirPlay source version ["950.7.1"] */

  /* Non-zero declares a location component (GPGGA and GPRMC) on the tunnel
   * link, so the phone can ask for the vehicle's position. DiPlay never
   * declares it on the Bluetooth link. */
  int location;

  /* Budget for the whole Bluetooth exchange, measured from
   * iap2_wireless_start. When it runs out, keep_alive decides whether the
   * link carries on. 0 = DiPlay's 300000 ms, negative = no limit. The tunnel
   * link has no limit. */
  int control_timeout_ms;
};

/* Wired CarPlay. Everything is copied by iap2_wired_start; the identification
 * strings mean what they do in struct iap2_wireless_config. */
struct iap2_wired_config {
  const char *name;
  const char *model;
  const char *manufacturer;
  const char *serial;
  const char *firmware_version;
  const char *hardware_version;
  const char *language;    /* NULL = "en" */
  const char *ea_protocol; /* NULL = "com.shilapi.xcertplay" */
  /* Parameter 3 of the USB host transport component (parameter 16 of
   * 0x1D01): the iPhone's CarPlay USB interface number [3]. */
  int usb_interface;
  /* PowerSourceUpdate (0xAE03), sent after authentication: the current the
   * accessory offers the phone, 0..65535 mA [0]. */
  int available_current_ma;

  /* --- AirPlay receiver, for CarPlayStartSession (0x4301) --- */
  /* The accessory's IPv6 addresses on the NCM link, without a %scope
   * suffix (link-local is what DiPlay sends). */
  const char *ip_addresses[IAP2_MAX_IP_ADDRESSES];
  size_t ip_address_count;
  int airplay_port;
  const char *device_id; /* optional; DiPlay sends the NCM host MAC */
  const char *public_key_hex;
  const char *source_version;

  /* Non-zero declares the location component, as on the tunnel link. */
  int location;
};

/* What of the vehicle's status the accessory can tell the phone: 0x1D01 gets a VehicleStatusComponent (21) with
 * these, and with an engine a VehicleInformationComponent (20), and the three messages 0xA100..0xA102. The numbers
 * and kinds are Apple's (MFi R29, 97.18, as luka-dev/mib2q-carplay-rgi's docs/connect-and-usb/VEHICLE_DATA_TO_PHONE.md
 * and its vendored iap2-csm have them; that project saw an iPhone accept the component and start the updates). */
struct iap2_vehicle_caps {
  int range;         /* non-zero: the range, 0xA101 parameter 3 (u16, km) */
  int range_warning; /* non-zero: the range warning, parameter 6 (bool) */
  int engine;        /* 0 gasoline, 1 diesel, 2 electric, 3 CNG; negative: not told, no component 20 */
};

/* All optional. Called on iap2 threads, possibly before iap2_wireless_start
 * has returned: return promptly, and do not call iap2_client_stop from inside
 * one. iap2_attach_tunnel and iap2_close_bluetooth are safe to call from any
 * callback except on_artwork. */
struct iap2_callbacks {
  /* A link reached a new stage. For the tunnel link, IAP2_STAGE_SUBSCRIBED
   * is DiPlay's "tunnel ready": the point where it closes Bluetooth. */
  void (*on_stage)(void *user, enum iap2_link link, enum iap2_stage stage);
  /* 0x4301 CarPlayStartSession went out (once per 0x4300 from the phone, and
   * over Bluetooth once without it when it does not come; so possibly more
   * than once). DiPlay starts its "no AirPlay TCP connection
   * after StartSession" watchdog here. */
  void (*on_carplay_start_sent)(void *user, enum iap2_link link);
  /* A link ended. Called exactly once per link that was started. `detail`
   * is a short static description for logs, never NULL. */
  void (*on_closed)(void *user, enum iap2_link link,
                    enum iap2_close_reason reason, const char *detail);
  /* A message the client does not handle itself, received after
   * IAP2_STAGE_SUBSCRIBED (now playing, route guidance, call state, power,
   * device updates, ...). `body` is the raw parameter list, valid only
   * during the call; see iap2_wire.h for a reader. */
  void (*on_message)(void *user, enum iap2_link link, uint16_t message_id,
                     const uint8_t *body, size_t len);
  /* Now-playing artwork from the file transfer session. len 0 means the
   * artwork was cleared. Called on the pump thread; do not call any iap2_*
   * function from it. */
  void (*on_artwork)(void *user, enum iap2_link link, const uint8_t *data,
                     size_t len);
  /* The phone started (non-zero) or stopped wanting location: feed
   * iap2_send_location while it does. Tunnel and USB links only. */
  void (*on_location_wanted)(void *user, int wanted);
  /* Asked at every identification on the tunnel and USB links: 1 fills *caps and has the vehicle's status
   * declared, 0 declares nothing (as without this callback). If the phone rejects an identification that has it,
   * the identification is sent again without, and it is not declared again while this process lives. */
  int (*vehicle_caps)(void *user, struct iap2_vehicle_caps *caps);
  /* The phone started (non-zero) or stopped wanting the vehicle's status: feed iap2_send_vehicle_status while it
   * does. */
  void (*on_vehicle_status_wanted)(void *user, int wanted);
  /* Asked at every identification on the tunnel and USB links: non-zero declares the call commands (0x415B
   * AcceptCall, 0x415C EndCall, 0x415F HoldStatusUpdate, 0x4160 MuteStatusUpdate; with bit 1 also 0x4161 SendDTMF)
   * and asks for the mute status with the communications updates. A rejected identification is sent again without
   * them, as with the vehicle's status: first without the DTMF, then without all. */
  int (*call_control)(void *user);
  /* Asked the same way: non-zero declares the phone's call list (0x4170 StartListUpdates sent, 0x4171 ListUpdate
   * received) and the call to a number (0x415A InitiateCall), and asks for the list once the phone has accepted
   * that. Given up the same way if the phone rejects it, before anything else is. */
  int (*call_lists)(void *user);
  /* Asked the same way: above 0 asks the phone for its play queue's list with the now playing updates, with a window
   * of that many entries (iap2_messages.h), and declares 0x5003 SetNowPlayingInformation, with which an entry is
   * played. Given up the same way if the phone rejects it, before anything else is. */
  int (*queue_list)(void *user);
  /* The play queue's list, as its file came (a list of iAP2 parameters; len 0: the phone has none). Pump thread, as
   * on_artwork; data is valid during the call only. */
  void (*on_queue_list)(void *user, enum iap2_link link, const uint8_t *data, size_t len);
  /* Asked the same way: non-zero has the route guidance component declare what the phone wants before it sends its
   * lane guidance (0x5204, among the messages received), and is given up the same way if the phone rejects it. */
  int (*lane_guidance)(void *user);
  /* Asked when the Bluetooth link's control_timeout_ms has expired. Return
   * non-zero to keep the link (DiPlay: an AirPlay session is active and has
   * rendered a frame); it is then asked again every five minutes. Without
   * this callback the link ends with IAP2_CLOSE_TIMED_OUT. */
  int (*keep_alive)(void *user);
};

struct iap2_client;

/* Validates and copies the configuration, then starts the Bluetooth link on
 * `bt`, which must be a connected RFCOMM stream to the phone's iAP2 service
 * (UUID 00000000-deca-fade-deca-deafdecacafe). The accessory sends first.
 *
 * `mfi` and both streams must stay valid until iap2_client_stop returns. The
 * client calls stream->close() on a stream when its link ends but never frees
 * it. Returns NULL on invalid configuration or resource failure (logged). */
struct iap2_client *iap2_wireless_start(
    struct cp_stream *bt, const struct iap2_wireless_config *config,
    struct cp_mfi *mfi, const struct iap2_callbacks *callbacks, void *user);

/* Validates and copies the configuration, then starts the one wired link on
 * `carkit`, a stream to the phone's com.apple.carkit.service (opened through
 * usbmux and lockdown, TLS already handled). The accessory sends first and the
 * link has no time limit. Same ownership rules as iap2_wireless_start;
 * iap2_attach_tunnel and iap2_close_bluetooth do nothing useful on it. */
struct iap2_client *iap2_wired_start(struct cp_stream *carkit,
                                     const struct iap2_wired_config *config,
                                     struct cp_mfi *mfi,
                                     const struct iap2_callbacks *callbacks,
                                     void *user);

/* Starts the runtime link on the AirPlay iAP tunnel. `tunnel` carries raw iAP2
 * link-layer bytes in both directions: what the client writes must reach the
 * phone as the `data` of AirPlay "iAPSendMessage" commands, and reads must
 * return the concatenated payloads of the tunnel's 'comm' packages. Call it as
 * soon as the tunnel stream exists; the accessory speaks first. A tunnel
 * attached earlier is closed and replaced. Returns 0, or -1 on failure. */
int iap2_attach_tunnel(struct iap2_client *client, struct cp_stream *tunnel);

/* Sends NMEA text (one or more "$...*hh\r\n" sentences) as 0xFFFB
 * LocationInformation on the tunnel link, or the USB link when wired: each
 * sentence in a message of its own (an iPhone was reported to ignore sentences
 * joined in one message). Returns 0, or -1 if the phone has not asked for
 * location, a sentence is over IAP2_NMEA_MAX bytes or the link is down. Any
 * thread except an iap2 callback. */
#define IAP2_NMEA_MAX 160
int iap2_send_location(struct iap2_client *client, const char *nmea);
/* 0xA101 VehicleStatusUpdate on the tunnel or USB link, if the phone asked for it: the range in km and the range
 * warning (0 / 1); a negative one is left out, as what did not change may be. 0 sent, -1 not. */
int iap2_send_vehicle_status(struct iap2_client *client, int range_km, int range_warning);
/* A call command as an iAP2 message on the tunnel or USB link. value: for HOLD and MUTE the state to set (1 / 0),
 * for DTMF the tone (0..9, 10 the star, 11 the hash), else unused. Accept and end name no call: the phone takes the
 * ringing one and the one in front. 0 sent; -1 not: the link's identification did not declare it (callback
 * call_control, or the phone rejected it), or there is no such link. */
enum iap2_call_cmd { IAP2_CALL_ACCEPT, IAP2_CALL_END, IAP2_CALL_HOLD, IAP2_CALL_MUTE, IAP2_CALL_DTMF };
int iap2_send_call(struct iap2_client *client, enum iap2_call_cmd cmd, int value);
/* 0x415A InitiateCall to a number, on the link in use. 0: sent; -1: not (no link, or the phone has not accepted an
 * identification with call_lists). The number is not logged. */
int iap2_send_dial(struct iap2_client *client, const char *number);
/* 0x5003 SetNowPlayingInformation on the link in use: which 1 = play the entry at that place of the queue, 2 = put
 * the queue list's window there (0xFFFFFFFF: the phone keeps it round the playing entry). 0: sent; -1: not (no link,
 * or the phone has not accepted an identification with queue_list). */
int iap2_send_now_playing(struct iap2_client *client, int which, uint32_t value);

/* Drops the Bluetooth link once the tunnel has taken over. Does not wait;
 * on_closed(IAP2_LINK_BLUETOOTH, IAP2_CLOSE_STOPPED) follows. */
void iap2_close_bluetooth(struct iap2_client *client);

/* Furthest stage a link has reached. */
enum iap2_stage iap2_client_stage(struct iap2_client *client,
                                  enum iap2_link link);

/* Closes both links, waits for all threads and frees the client. */
void iap2_client_stop(struct iap2_client *client);

const char *iap2_stage_name(enum iap2_stage stage);
const char *iap2_close_reason_name(enum iap2_close_reason reason);

#endif
