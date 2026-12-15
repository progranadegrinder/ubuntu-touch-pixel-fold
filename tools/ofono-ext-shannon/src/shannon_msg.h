/*
 * Payloads of the Shannon IMS messages (little endian). Layouts worked out
 * from Android's ShannonIms, checked with test calls on a Pixel Fold.
 */
#ifndef SHANNON_MSG_H
#define SHANNON_MSG_H

#include <glib.h>

typedef enum shannon_msg {
    SHANNON_REQ_SET_VOICE_OPERATION = 45,
    SHANNON_REQ_SET_IMS_REG_STATE = 48,
    SHANNON_REQ_DIAL = 100,
    SHANNON_REQ_ANSWER = 101,
    SHANNON_REQ_HANGUP = 102,
    SHANNON_REQ_HIDDEN_MENU = 104,
    SHANNON_REQ_ADD_PDN_INFO = 105,
    SHANNON_REQ_DTMF = 107,
    SHANNON_REQ_SMS_ACK = 123,
    SHANNON_REQ_STACK_START = 137,
    SHANNON_REQ_STACK_STOP = 138,
    SHANNON_IND_RINGBACK = 2003,
    SHANNON_IND_CALL_RING = 3010,
    SHANNON_IND_CALL_STATUS = 3011,
    SHANNON_IND_REGISTRATION = 3012,
    SHANNON_IND_NEW_SMS = 3016,
    SHANNON_IND_SMS_REPORT = 3017,
    SHANNON_IND_VOICE_QUALITY = 3051,
    SHANNON_IND_CODEC = 3066
} SHANNON_MSG;

/* Offering type bits. One access bit is required with the services. */
#define SHANNON_OFFER_VOICE     0x01
#define SHANNON_OFFER_SMS       0x02
#define SHANNON_OFFER_CELLULAR  0x20

#define SHANNON_MAX_PCSCF 8
#define SHANNON_MAX_DNS 2

typedef struct shannon_pdn_info {
    gboolean has4, has6;
    guint8 ip4[4], ip6[16];
    guint npcscf4, npcscf6, ndns4, ndns6;
    guint8 pcscf4[SHANNON_MAX_PCSCF][4], pcscf6[SHANNON_MAX_PCSCF][16];
    guint8 dns4[SHANNON_MAX_DNS][4], dns6[SHANNON_MAX_DNS][16];
} ShannonPdnInfo;

typedef struct shannon_registration {
    guint state;    /* 1 not registered, 2 registered, 3 limited */
    guint feature;
    guint status;   /* 0 ok, 5 register fail, ... */
} ShannonRegistration;

#define SHANNON_REG_REGISTERED 2

typedef enum shannon_call_state {
    SHANNON_CALL_ACTIVE,
    SHANNON_CALL_HOLDING,
    SHANNON_CALL_DIALING,
    SHANNON_CALL_ALERTING,
    SHANNON_CALL_INCOMING,
    SHANNON_CALL_WAITING,
    SHANNON_CALL_RELEASED,
    SHANNON_CALL_HELD_BY_US,
    SHANNON_CALL_HELD_BY_PEER
} SHANNON_CALL_STATE;

typedef enum shannon_hangup_reason {
    SHANNON_HANGUP_NORMAL = 0,
    SHANNON_HANGUP_REJECT = 2
} SHANNON_HANGUP_REASON;

typedef struct shannon_call_status {
    guint id;
    SHANNON_CALL_STATE state;
    guint end_cause;    /* when released: 16 normal, 17 busy, ... */
} ShannonCallStatus;

typedef struct shannon_voice_quality {
    guint id;
    guint ms;
    guint sent, received;           /* RTP packets */
    guint sent_lost, received_lost;
} ShannonVoiceQuality;

typedef struct shannon_sms {
    guint tpid;         /* needed for the acknowledgement */
    const guint8* pdu;  /* starts with the SMSC; points to the message */
    guint len;
} ShannonSmsPdu;

GBytes* shannon_msg_voice_operation(gboolean on);
GBytes* shannon_msg_stack(guint slot);              /* start and stop */
GBytes* shannon_msg_reg_state(gboolean registered); /* on cellular */
GBytes* shannon_msg_hidden_menu_ua(void);           /* part 1, more follows */
GBytes* shannon_msg_hidden_menu_media(void);        /* part 2, the last one */
GBytes* shannon_msg_add_pdn(const ShannonPdnInfo* pdn, guint offering);
GBytes* shannon_msg_dial(const char* number);
GBytes* shannon_msg_dtmf(guint call_id, char tone);
GBytes* shannon_msg_answer(void);
GBytes* shannon_msg_hangup(guint call_id, SHANNON_HANGUP_REASON reason);
GBytes* shannon_msg_sms_ack(guint tpid, gboolean ok);

/* number is NULL if it isn't a phone number (withheld); caller frees it */
gboolean shannon_msg_parse_ring(const guint8* data, gsize len, guint* call_id,
    char** number);
gboolean shannon_msg_parse_call_status(const guint8* data, gsize len,
    ShannonCallStatus* status);
gboolean shannon_msg_parse_quality(const guint8* data, gsize len,
    ShannonVoiceQuality* quality);
gboolean shannon_msg_parse_codec(const guint8* data, gsize len, guint* call_id,
    guint* codec, guint* bitrate);
gboolean shannon_msg_parse_sms(const guint8* data, gsize len,
    ShannonSmsPdu* sms);
gboolean shannon_msg_parse_registration(const guint8* data, gsize len,
    ShannonRegistration* reg);

#endif
