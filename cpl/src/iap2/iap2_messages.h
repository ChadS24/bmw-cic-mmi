/*
 * The control session messages the wireless and wired CarPlay paths send and
 * parse. Ports the used parts of DiPlay's iap2/message package,
 * Iap2IdentificationClient.identificationInformation and the handful of
 * endpoints from iap2/catalog/Iap2Endpoints that go on the wire.
 */
#ifndef IAP2_MESSAGES_H
#define IAP2_MESSAGES_H

#include <stddef.h>
#include <stdint.h>

#include "iap2.h"
#include "iap2_wire.h"

enum {
    IAP2_MSG_START_IDENTIFICATION = 0x1D00,
    IAP2_MSG_IDENTIFICATION_INFORMATION = 0x1D01,
    IAP2_MSG_IDENTIFICATION_ACCEPTED = 0x1D02,
    IAP2_MSG_IDENTIFICATION_REJECTED = 0x1D03,

    IAP2_MSG_START_CALL_STATE_UPDATES = 0x4154,
    IAP2_MSG_CALL_STATE_UPDATE = 0x4155,
    IAP2_MSG_STOP_CALL_STATE_UPDATES = 0x4156,
    IAP2_MSG_START_COMMUNICATIONS_UPDATES = 0x4157,
    IAP2_MSG_COMMUNICATIONS_UPDATE = 0x4158,
    IAP2_MSG_STOP_COMMUNICATIONS_UPDATES = 0x4159,
    IAP2_MSG_INITIATE_CALL = 0x415A,
    IAP2_MSG_ACCEPT_CALL = 0x415B,
    IAP2_MSG_END_CALL = 0x415C,
    IAP2_MSG_HOLD_STATUS_UPDATE = 0x415F,
    IAP2_MSG_MUTE_STATUS_UPDATE = 0x4160,
    IAP2_MSG_SEND_DTMF = 0x4161,
    IAP2_MSG_START_LIST_UPDATES = 0x4170,
    IAP2_MSG_LIST_UPDATE = 0x4171,

    IAP2_MSG_CARPLAY_AVAILABILITY = 0x4300,
    IAP2_MSG_CARPLAY_START_SESSION = 0x4301,

    IAP2_MSG_WIRELESS_CARPLAY_UPDATE = 0x4E0D,
    IAP2_MSG_DEVICE_TRANSPORT_IDENTIFIER = 0x4E0E,

    IAP2_MSG_START_NOW_PLAYING_UPDATES = 0x5000,
    IAP2_MSG_NOW_PLAYING_UPDATE = 0x5001,
    IAP2_MSG_STOP_NOW_PLAYING_UPDATES = 0x5002,
    IAP2_MSG_SET_NOW_PLAYING_INFORMATION = 0x5003,
    IAP2_MSG_START_ROUTE_GUIDANCE_UPDATES = 0x5200,
    IAP2_MSG_ROUTE_GUIDANCE_UPDATE = 0x5201,
    IAP2_MSG_ROUTE_GUIDANCE_MANEUVER_UPDATE = 0x5202,
    IAP2_MSG_STOP_ROUTE_GUIDANCE_UPDATES = 0x5203,
    IAP2_MSG_ROUTE_GUIDANCE_LANE_INFORMATION = 0x5204,

    IAP2_MSG_REQUEST_ACCESSORY_WIFI_CONFIGURATION = 0x5702,
    IAP2_MSG_ACCESSORY_WIFI_CONFIGURATION = 0x5703,

    IAP2_MSG_START_VEHICLE_STATUS_UPDATES = 0xA100,
    IAP2_MSG_VEHICLE_STATUS_UPDATE = 0xA101,
    IAP2_MSG_STOP_VEHICLE_STATUS_UPDATES = 0xA102,

    IAP2_MSG_REQUEST_AUTHENTICATION_CERTIFICATE = 0xAA00,
    IAP2_MSG_AUTHENTICATION_CERTIFICATE = 0xAA01,
    IAP2_MSG_REQUEST_AUTHENTICATION_CHALLENGE_RESPONSE = 0xAA02,
    IAP2_MSG_AUTHENTICATION_RESPONSE = 0xAA03,
    IAP2_MSG_AUTHENTICATION_FAILED = 0xAA04,
    IAP2_MSG_AUTHENTICATION_SUCCEEDED = 0xAA05,

    IAP2_MSG_START_POWER_UPDATES = 0xAE00,
    IAP2_MSG_POWER_UPDATE = 0xAE01,
    IAP2_MSG_STOP_POWER_UPDATES = 0xAE02,
    IAP2_MSG_POWER_SOURCE_UPDATE = 0xAE03,

    IAP2_MSG_EA_OPEN_SESSION = 0xEA00,
    IAP2_MSG_EA_CLOSE_SESSION = 0xEA01,

    IAP2_MSG_START_LOCATION_INFORMATION = 0xFFFA,
    IAP2_MSG_LOCATION_INFORMATION = 0xFFFB,
    IAP2_MSG_STOP_LOCATION_INFORMATION = 0xFFFC,
};

/* Identifier of the route guidance display component declared in 0x1D01 and
 * named again in StartRouteGuidanceUpdates. */
#define IAP2_ROUTE_GUIDANCE_COMPONENT_ID 42

/* The message id lists DiPlay declares for a wireless accessory, in wire
 * order. */
extern const uint16_t IAP2_WIRELESS_MESSAGES_SENT[];
extern const size_t IAP2_WIRELESS_MESSAGES_SENT_COUNT;
extern const uint16_t IAP2_WIRELESS_MESSAGES_RECEIVED[];
extern const size_t IAP2_WIRELESS_MESSAGES_RECEIVED_COUNT;

/* The same for a wired accessory. */
extern const uint16_t IAP2_WIRED_MESSAGES_SENT[];
extern const size_t IAP2_WIRED_MESSAGES_SENT_COUNT;
extern const uint16_t IAP2_WIRED_MESSAGES_RECEIVED[];
extern const size_t IAP2_WIRED_MESSAGES_RECEIVED_COUNT;

/* Parses "AA:BB:CC:DD:EE:FF". Returns 0, or -1 if it is not exactly that. */
int iap2_parse_mac(const char *text, uint8_t out[6]);

/* Each builder appends the message body (parameter list) to `b`. Check
 * b->failed afterwards. The config must already be validated. */

/* The components of the vehicle's own data in 0x1D01 (mib2q-carplay-rgi's numbers). */
#define IAP2_VEHICLE_INFORMATION_COMPONENT_ID 0x0F20
#define IAP2_VEHICLE_STATUS_COMPONENT_ID 0x0F21

/* 0x1D01 IdentificationInformation, wireless variant. vehicle: what of the vehicle's status is declared, NULL
 * none. */
void iap2_build_identification(struct iap2_buf *b, const struct iap2_wireless_config *config,
                               int with_location, const struct iap2_vehicle_caps *vehicle, int calls);
/* 0x1D01 IdentificationInformation, wired variant. calls (both variants): bit 0 declares the call commands among
 * the messages sent, with bit 1 the DTMF too; bit 2 the lane guidance: 0x5204 among the messages received and, in
 * the route guidance component, 7 MaxLaneGuidanceDescriptionLength and 8 MaxLaneGuidanceStorageCapacity, without
 * which the phone sends none; bit 3 the phone's call list: 0x4170 StartListUpdates and 0x415A InitiateCall among
 * the messages sent, 0x4171 ListUpdate among those received (the list's two go together, and InitiateCall is of the
 * call commands' group, which needs the call state updates both lists always have: IAP2_COMMUNICATIONS.md). */
#define IAP2_ID_CALLS 1
#define IAP2_ID_DTMF 2
#define IAP2_ID_LANES 4
#define IAP2_ID_LISTS 8
/* bit 4 the play queue's list: 0x5003 SetNowPlayingInformation among the messages sent (the phone drops one it was
 * not told of). */
#define IAP2_ID_QUEUE 16
void iap2_build_identification_wired(struct iap2_buf *b, const struct iap2_wired_config *config,
                                     int with_location, const struct iap2_vehicle_caps *vehicle, int calls);
/* A call command's body: parameter 0, one byte. 0x415B AcceptCall and 0x415C EndCall: the action, 0 (accept, or hold
 * and accept; end the call in front). 0x415F HoldStatusUpdate and 0x4160 MuteStatusUpdate: the state, 1 / 0. As
 * mib2q-carplay-rgi's IAP2_COMMUNICATIONS.md has them from iOS, where no CallUUID means the ringing call and the one
 * in front. 0x4161 SendDTMF: the tone, 0..9 the digits, 10 the star, 11 the hash: Apple's specification as
 * remembered, in no source at hand. */
void iap2_build_call_command(struct iap2_buf *b, int value);
/* 0x4170 StartListUpdates: 1 what to tell of each recent call (a group of the properties 0..9, no values),
 * 3 RecentsListMax (u16; iOS gives a CarPlay accessory 12 at most), 4 RecentsListCombine (1: one entry a number),
 * 6 what to tell of each favourite (0..5), 8 FavoritesListMax. These five parameters are the ones of the request
 * mib2q-carplay-rgi's IAP2_COMMUNICATIONS.md says a car's iPhone answered; the favourites that come are not used. */
void iap2_build_list_subscription(struct iap2_buf *b);
/* 0x415A InitiateCall to a number: 0 Type (0: a destination), 1 DestinationID, 2 Service (1: a telephone call). */
void iap2_build_initiate_call(struct iap2_buf *b, const char *number);
/* 0xA101 VehicleStatusUpdate: 3 the range in km (u16), 6 the range warning (u8, 0 / 1). A negative one, or a range
 * that is no u16, is left out. */
void iap2_build_vehicle_status(struct iap2_buf *b, int range_km, int range_warning);
/* 0xFFFB LocationInformation: parameter 0 is one NMEA sentence. */
void iap2_build_location(struct iap2_buf *b, const char *nmea);
/* 0xAA01 AuthenticationCertificate: parameter 0 is the certificate file. */
void iap2_build_certificate(struct iap2_buf *b, const uint8_t *certificate, size_t len);
/* 0xAA03 AuthenticationResponse: parameter 0 is the signature. */
void iap2_build_challenge_response(struct iap2_buf *b, const uint8_t *signature, size_t len);
/* 0x5703 AccessoryWiFiConfigurationInformation. */
void iap2_build_wifi_configuration(struct iap2_buf *b, const struct iap2_wireless_config *config);
/* 0x4301 CarPlayStartSession, wireless variant. */
void iap2_build_carplay_start_session(struct iap2_buf *b,
                                      const struct iap2_wireless_config *config);

/* 0x4301 CarPlayStartSession, wired variant. */
void iap2_build_carplay_start_session_wired(struct iap2_buf *b,
                                            const struct iap2_wired_config *config);
/* 0xAE03 PowerSourceUpdate: parameter 0 the available current in mA,
 * parameter 1 whether the phone may charge from it. */
void iap2_build_power_source_update(struct iap2_buf *b, int available_current_ma, int charging);

/* The five Start*Updates messages sent after authentication, in order. */
#define IAP2_SUBSCRIPTION_COUNT 5
/* queue_rows above 0 (with index 0, the now playing updates) also asks for the play queue's list, as Apple's
 * accessoryd reads the request (macOS 27.3, __startNowPlayingUpdatesHandler 0x100147d59): among the playback
 * attributes 2 QueueIndex and 3 QueueCount (the window is placed by them), 14 (is there a list) and 17, a u32 that
 * must be four bytes, the list with its entries' texts and how many entries its window has; and a third group,
 * parameter 2, with what to tell of each entry: 1 its title, 12 its artist. */
uint16_t iap2_build_subscription(struct iap2_buf *b, int index, int call_control, int queue_rows);
/* 0x5003 SetNowPlayingInformation, one u32 (the same binary, __setNowPlayingInfoHandler 0x10014931b): which 1 = the
 * playback queue index, the phone plays that entry; which 2 = the start of the queue list's window, 0xFFFFFFFF for
 * the phone to keep it round the playing entry. (0, the elapsed time, is not used.) */
void iap2_build_set_now_playing(struct iap2_buf *b, int which, uint32_t value);

/* 0x4300 CarPlayAvailability: each transport is a group with a u8 "available"
 * (parameter 0). Fields are 1 available, 0 unavailable, -1 not stated. */
struct iap2_carplay_availability {
    int wired;
    int wireless;
    int theme_assets;
};
/* Returns 0, or -1 if the body is malformed or a flag is not 0/1. */
int iap2_parse_carplay_availability(const uint8_t *body, size_t len,
                                    struct iap2_carplay_availability *out);
/* 0x4E0D WirelessCarPlayUpdate: parameter 0 is a u8, 1 = available. Returns
 * 0/1, or -1 if missing or not 0/1. */
int iap2_parse_wireless_carplay_update(const uint8_t *body, size_t len);
/* 0x4E0E DeviceTransportIdentifierNotification: optional strings 0 (the
 * phone's Bluetooth address) and 1 (USB transport identifier). An absent one
 * is returned as "". Returns 0, or -1 if malformed. */
int iap2_parse_device_transport_identifier(const uint8_t *body, size_t len, char *bluetooth,
                                           size_t bluetooth_size, char *usb, size_t usb_size);

#endif
