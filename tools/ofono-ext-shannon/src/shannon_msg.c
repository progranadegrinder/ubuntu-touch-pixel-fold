#include "shannon_msg.h"
#include "shannon_media_info.h"

#include <string.h>

/* Values ShannonIms takes from the Android build of the phone */
#define UA_MANUFACTURER "Google"
#define UA_MODEL        "PixelFold"
#define UA_BUILD        "CP1A.260505.005"
#define UA_NAME         "SH000000"
#define UA_OS           "16"

static void put(GByteArray* a, const void* data, guint len)
{
    g_byte_array_append(a, data, len);
}

static void put8(GByteArray* a, guint8 v)
{
    put(a, &v, 1);
}

static void put16(GByteArray* a, guint16 v)
{
    v = GUINT16_TO_LE(v);
    put(a, &v, 2);
}

static void put32(GByteArray* a, guint32 v)
{
    v = GUINT32_TO_LE(v);
    put(a, &v, 4);
}

static void put_zero(GByteArray* a, guint n)
{
    while (n--) put8(a, 0);
}

static void item_int(GByteArray* a, guint tag, gint32 value)
{
    put16(a, tag);
    put32(a, value);
}

static void item_str(GByteArray* a, guint tag, const char* str)
{
    put16(a, tag);
    put(a, str, strlen(str));
    put(a, "##", 2);
}

static GBytes* hidden_menu(gboolean more, const void* data, guint len)
{
    GByteArray* a = g_byte_array_new();

    put8(a, more);
    put16(a, len);
    put(a, data, len);
    return g_byte_array_free_to_bytes(a);
}

GBytes* shannon_msg_voice_operation(gboolean on)
{
    GByteArray* a = g_byte_array_new();

    put32(a, on ? 1 : 0);
    return g_byte_array_free_to_bytes(a);
}

GBytes* shannon_msg_stack(guint slot)
{
    GByteArray* a = g_byte_array_new();

    put8(a, 1);         /* SIM ready */
    put8(a, slot + 1);  /* stack type */
    return g_byte_array_free_to_bytes(a);
}

GBytes* shannon_msg_reg_state(gboolean registered)
{
    GByteArray* a = g_byte_array_new();

    put32(a, registered ? 1 : 0);
    put32(a, registered ? 1 : 0);   /* 1 = cellular, 2 = Wi-Fi */
    return g_byte_array_free_to_bytes(a);
}

GBytes* shannon_msg_hidden_menu_ua(void)
{
    static const guint16 timers[] = { 523, 527, 529, 531, 533 };
    GByteArray* a = g_byte_array_new();
    GBytes* msg;
    guint i;

    for (i = 0; i < G_N_ELEMENTS(timers); i++) item_int(a, timers[i], 30);
    item_str(a, 772, UA_MANUFACTURER);
    item_str(a, 773, UA_MODEL);
    item_str(a, 774, UA_BUILD);
    item_str(a, 775, UA_NAME);
    item_str(a, 776, UA_OS);
    item_str(a, 519, UA_MANUFACTURER "_" UA_MODEL "_Android " UA_OS "_" UA_BUILD);
    item_int(a, 1044, 1);   /* location in emergency calls, Wi-Fi */
    item_int(a, 1045, 1);   /* same on LTE; the app uses 1 for MEO, default 0 */
    item_int(a, 1080, 0);
    item_int(a, 1081, 0);
    item_int(a, 1082, 0);
    item_int(a, 1084, 0);
    msg = hidden_menu(TRUE, a->data, a->len);
    g_byte_array_unref(a);
    return msg;
}

GBytes* shannon_msg_hidden_menu_media(void)
{
    return hidden_menu(FALSE, shannon_media_info, sizeof(shannon_media_info));
}

GBytes* shannon_msg_add_pdn(const ShannonPdnInfo* p, guint offering)
{
    GByteArray* a = g_byte_array_new();

    put8(a, 2);                                     /* APN category: IMS */
    put8(a, (p->has4 ? 1 : 0) | (p->has6 ? 2 : 0)); /* IP type */
    put(a, p->ip4, 4);
    put(a, p->ip6, 16);
    put8(a, 17);        /* HD, internet enabled */
    put8(a, 0);         /* operator id */
    put8(a, 0);         /* registration style */
    put8(a, 1);         /* new PDN */
    put_zero(a, 2);     /* VoLTE and RCS autoconfig */
    put16(a, offering);
    put_zero(a, 2);     /* registration type, init type */
    put8(a, 1);         /* network type: WWAN */
    put_zero(a, 6);     /* Wi-Fi MAC */
    put8(a, p->npcscf4);
    put(a, p->pcscf4, 4 * p->npcscf4);
    put8(a, p->npcscf6);
    put(a, p->pcscf6, 16 * p->npcscf6);
    put(a, p->dns4[0], 4);
    put(a, p->dns6[0], 16);
    put(a, p->dns4[1], 4);
    put(a, p->dns6[1], 16);
    put_zero(a, 23 + 4 + 10);   /* Wi-Fi, emergency timer, Wi-Fi */
    put_zero(a, 10 + 33);       /* capability masks, E911 address id */
    put16(a, 12);               /* TLV length, then a 500 byte buffer */
    put16(a, 1);
    put16(a, 8);
    put_zero(a, 8 + 488);
    return g_byte_array_free_to_bytes(a);
}

gboolean shannon_msg_parse_registration(const guint8* d, gsize len,
    ShannonRegistration* reg)
{
    /* byte state, byte feature, int32 mask, int16 status, ... */
    if (!d || len < 8) return FALSE;
    reg->state = d[0];
    reg->feature = d[1];
    reg->status = d[6] | (d[7] << 8);
    return TRUE;
}

GBytes* shannon_msg_dial(const char* number)
{
    GByteArray* a = g_byte_array_new();
    const guint len = MIN(strlen(number), 513);

    put16(a, 1);        /* voice call */
    put8(a, 0);         /* caller id restriction: network default */
    put16(a, len);
    put(a, number, len);
    put_zero(a, 513 - len);
    put_zero(a, 3);     /* closed user group */
    put8(a, 0);         /* TTY */
    put8(a, 0);         /* emergency category: none */
    put_zero(a, 2);     /* USSD language and length */
    put_zero(a, 4);     /* video port, dialog id */
    put_zero(a, 3);     /* pulled call, eCall variant, MSD length */
    put_zero(a, 140);   /* MSD */
    put_zero(a, 3);     /* location, reserved, eCall */
    put32(a, 0);        /* emergency URN length */
    return g_byte_array_free_to_bytes(a);
}

GBytes* shannon_msg_dtmf(guint call_id, char tone)
{
    GByteArray* a = g_byte_array_new();

    put8(a, call_id);
    put8(a, 0);         /* one tone of the default length */
    put8(a, tone);
    return g_byte_array_free_to_bytes(a);
}

GBytes* shannon_msg_answer(void)
{
    GByteArray* a = g_byte_array_new();

    put16(a, 1);        /* voice call */
    put16(a, 1);        /* send and receive audio */
    put16(a, 0);        /* video port */
    return g_byte_array_free_to_bytes(a);
}

GBytes* shannon_msg_hangup(guint call_id, SHANNON_HANGUP_REASON reason)
{
    GByteArray* a = g_byte_array_new();

    put8(a, call_id);
    put8(a, 1);         /* voice call */
    put8(a, reason);
    return g_byte_array_free_to_bytes(a);
}

GBytes* shannon_msg_sms_ack(guint tpid, gboolean ok)
{
    GByteArray* a = g_byte_array_new();

    put32(a, ok ? 1 : 0);
    put8(a, tpid);
    put32(a, ok ? 0 : 0xff);    /* TP-FCS: unspecified error */
    return g_byte_array_free_to_bytes(a);
}

/* tel:+351..., sip:+351...@host, plain digits; anything else is NULL */
static char* parse_number(const guint8* data, gsize len)
{
    char* str = g_strndup((const char*) data, len);
    const char* start = str;
    char* number = NULL;
    gsize n;

    if (!g_ascii_strncasecmp(start, "tel:", 4) ||
        !g_ascii_strncasecmp(start, "sip:", 4)) start += 4;
    n = strspn(start + (*start == '+'), "0123456789*#");
    if (n) {
        n += (*start == '+');
        if (!start[n] || strchr("@;", start[n])) number = g_strndup(start, n);
    }
    g_free(str);
    return number;
}

gboolean shannon_msg_parse_ring(const guint8* d, gsize len, guint* call_id,
    char** number)
{
    /* int16 type, byte id, int16 length, number, ... */
    guint n;

    if (!d || len < 5) return FALSE;
    n = d[3] | (d[4] << 8);
    if (len < 5 + n) return FALSE;
    *call_id = d[2];
    *number = parse_number(d + 5, n);
    return TRUE;
}

gboolean shannon_msg_parse_call_status(const guint8* d, gsize len,
    ShannonCallStatus* status)
{
    /*
     * int16 type, byte id, byte state, byte multiparty, byte count,
     * [participants], byte state reason, byte end cause, ...
     */
    if (!d || len < 4) return FALSE;
    status->id = d[2];
    status->state = d[3];
    status->end_cause = (len >= 8 && d[4] != 1) ? d[7] : 0;
    return TRUE;
}

static guint32 get32(const guint8* d)
{
    return d[0] | (d[1] << 8) | (d[2] << 16) | ((guint32) d[3] << 24);
}

gboolean shannon_msg_parse_quality(const guint8* d, gsize len,
    ShannonVoiceQuality* q)
{
    if (!d || len < 21) return FALSE;
    q->id = d[0];
    q->ms = get32(d + 1);
    q->sent = get32(d + 5);
    q->received = get32(d + 9);
    q->sent_lost = get32(d + 13);
    q->received_lost = get32(d + 17);
    return TRUE;
}

gboolean shannon_msg_parse_codec(const guint8* d, gsize len, guint* call_id,
    guint* codec, guint* bitrate)
{
    /* byte id, int32 codec, bitrate min, max, current, bandwidth x3 */
    if (!d || len < 17) return FALSE;
    *call_id = d[0];
    *codec = get32(d + 1);
    *bitrate = get32(d + 13);
    return TRUE;
}

gboolean shannon_msg_parse_sms(const guint8* d, gsize len, ShannonSmsPdu* sms)
{
    /* byte tpid, byte length, PDU (244 bytes buffer), byte verstat */
    if (!d || len < 2 || !d[1] || len < 2u + d[1]) return FALSE;
    sms->tpid = d[0];
    sms->len = d[1];
    sms->pdu = d + 2;
    return TRUE;
}
