/*
 * A running iAP2 link over a cp_stream, with control session messages on top.
 * One pump thread owns the link engine and the stream's read side; callers
 * exchange whole messages. Combines DiPlay's Iap2LinkChannel, Iap2CsmChannel
 * and Iap2Session.
 */
#ifndef IAP2_CHANNEL_H
#define IAP2_CHANNEL_H

#include <stddef.h>
#include <stdint.h>

#include "cp_stream.h"
#include "iap2_link.h"

struct iap2_channel;

/* One control session message. `body` is the parameter list, malloc'd. */
struct iap2_message {
    uint16_t id;
    uint8_t *body;
    size_t len;
};

void iap2_message_free(struct iap2_message *m);

/* Called on the pump thread when a file transfer ends. data/len are only valid
 * during the call; len 0 means the artwork was cleared. type is the transfer's
 * file type (iap2_filetransfer.h): 2 the artwork, 6 the play queue's list, for
 * which len 0 means there is none. */
typedef void (*iap2_artwork_cb)(void *user, int transfer_id, int type, const uint8_t *data, size_t len);

/* Starts the pump thread. `name` tags the log lines ("bt", "tunnel"). The
 * channel calls stream->close() when it ends, for whatever reason, but never
 * frees the stream. Returns NULL on allocation or thread failure. */
struct iap2_channel *iap2_channel_open(struct cp_stream *stream,
                                       const struct iap2_link_config *config, int initiator,
                                       const char *name, iap2_artwork_cb on_artwork, void *user);
/* Whether the play queue's list (file type 6) is taken: off until asked for, so that without it a transfer of that
 * type is cancelled as it always was. */
void iap2_channel_accept_lists(struct iap2_channel *channel, int on);

/* Waits for link negotiation to finish. 1 ready, 0 timed out, -1 the link
 * ended. */
int iap2_channel_await_ready(struct iap2_channel *ch, int64_t timeout_ms);
/* Frames the message, splits it to the peer's maximum packet size and queues
 * it. Returns 0, or -1 if the link ended or the queue stayed full for
 * timeout_ms (which, as in DiPlay, also ends the link). */
int iap2_channel_send(struct iap2_channel *ch, uint16_t message_id, const uint8_t *body, size_t len,
                      int64_t timeout_ms);
/* Next received message. 1 and fills `out` (caller frees), 0 timed out, -1
 * the link ended. */
int iap2_channel_recv(struct iap2_channel *ch, struct iap2_message *out, int64_t timeout_ms);

/* 1 once the link has ended. */
int iap2_channel_is_closed(struct iap2_channel *ch);
/* Why it ended: NULL while open or after a local close, else a static string. */
const char *iap2_channel_failure(struct iap2_channel *ch);
/* Ends the link and closes the stream without waiting for the pump thread, so
 * it is safe from any thread including the pump's own callbacks. */
void iap2_channel_shutdown(struct iap2_channel *ch);
/* Shutdown, then joins the pump thread. Idempotent; not from the pump thread. */
void iap2_channel_close(struct iap2_channel *ch);
/* Closes if needed and releases the channel. */
void iap2_channel_free(struct iap2_channel *ch);

/* Monotonic milliseconds. */
int64_t iap2_now_ms(void);

#endif
