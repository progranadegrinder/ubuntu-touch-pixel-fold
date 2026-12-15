/*
 * IMS calls for ofono: dial, answer, hangup and DTMF.
 *
 * shannon_call_dial() returns 0 for the numbers it leaves alone; the binder
 * plugin then places the call through the standard radio interface, like it
 * does without this extension. That is always the case for short numbers,
 * which includes all emergency numbers.
 */
#include "shannon_call.h"
#include "shannon_ims.h"
#include "shannon_msg.h"

#include <binder_ext_call_impl.h>

#include <ofono/log.h>

#include <string.h>

/* Shorter numbers (emergency and service numbers) are not called over IMS */
#define MIN_IMS_DIGITS 7

#define DIAL_TIMEOUT_MS 10000

/* After a failed IMS call the next ones take the other path for a while */
#define IMS_PAUSE_SEC 60

/*
 * The modem counts IMS calls from 0. ofono wants ids from 1, and the circuit
 * switched calls use 1, 2, ... at the same time. Bluetooth handsfree
 * commands need ids of one digit.
 */
#define ID_OFFSET 5

typedef struct call_info {
    BinderExtCallInfo pub;  /* has to be first */
    char* number;
    gboolean hung_up;       /* by us */
    gboolean connecting;    /* outgoing, the other side doesn't ring yet */
} CallInfo;

typedef struct shannon_call ShannonCall;

typedef struct call_op {
    ShannonCall* self;
    guint id;
    guint request_id;
    BinderExtCallResultFunc complete;
    GDestroyNotify destroy;
    void* user_data;
} CallOp;

struct shannon_call {
    GObject parent;
    BinderExtIms* ims;
    GPtrArray* calls;       /* of CallInfo, plus the terminating NULL */
    GSList* ops;
    guint last_op_id;
    char* dial_number;      /* requested, but not reported by the modem yet */
    guint dial_op_id;
    guint dial_timer;
    gint64 pause_until;
};

typedef GObjectClass ShannonCallClass;

GType shannon_call_get_type(void);
static void shannon_call_iface_init(BinderExtCallInterface* iface);

G_DEFINE_TYPE_WITH_CODE(ShannonCall, shannon_call, G_TYPE_OBJECT,
G_IMPLEMENT_INTERFACE(BINDER_EXT_TYPE_CALL, shannon_call_iface_init))

#define THIS(obj) G_TYPE_CHECK_INSTANCE_CAST(obj, shannon_call_get_type(), \
    ShannonCall)

enum { SIGNAL_CHANGED, SIGNAL_DISCONNECTED, SIGNAL_RINGBACK, SIGNAL_COUNT };
static guint shannon_call_signals[SIGNAL_COUNT];

/*==========================================================================*
 * Requests
 *==========================================================================*/

static void shannon_call_op_free(CallOp* op)
{
    if (op->destroy) op->destroy(op->user_data);
    g_free(op);
}

static void shannon_call_op_finish(CallOp* op, BINDER_EXT_CALL_RESULT result)
{
    ShannonCall* self = op->self;

    self->ops = g_slist_remove(self->ops, op);
    if (op->complete) op->complete(BINDER_EXT_CALL(self), result, op->user_data);
    shannon_call_op_free(op);
}

static void shannon_call_op_response(int error, void* user_data)
{
    CallOp* op = user_data;
    ShannonCall* self = op->self;

    if (error) ofono_warn("shannon: call request failed, error %d", error);
    g_object_ref(self);
    shannon_call_op_finish(op, error ? BINDER_EXT_CALL_RESULT_ERROR :
        BINDER_EXT_CALL_RESULT_OK);
    g_object_unref(self);
}

static guint shannon_call_submit_full(ShannonCall* self, int msg,
    GBytes* payload, ShannonResponseFunc response,
    BinderExtCallResultFunc complete, GDestroyNotify destroy, void* user_data)
{
    CallOp* op = g_new0(CallOp, 1);

    op->self = self;
    op->request_id = shannon_ims_send(self->ims, msg, payload, response, op);
    if (!op->request_id) {
        /* The caller still owns user_data in this case */
        g_free(op);
        return 0;
    }
    if (!++self->last_op_id) ++self->last_op_id;
    op->id = self->last_op_id;
    op->complete = complete;
    op->destroy = destroy;
    op->user_data = user_data;
    self->ops = g_slist_append(self->ops, op);
    return op->id;
}

static guint shannon_call_submit(ShannonCall* self, int msg, GBytes* payload,
    BinderExtCallResultFunc complete, GDestroyNotify destroy, void* user_data)
{
    return shannon_call_submit_full(self, msg, payload,
        shannon_call_op_response, complete, destroy, user_data);
}

/*==========================================================================*
 * Dialing. The request is complete when the modem reports the new call.
 *==========================================================================*/

static void shannon_call_dial_clear(ShannonCall* self)
{
    if (self->dial_timer) {
        g_source_remove(self->dial_timer);
        self->dial_timer = 0;
    }
    g_free(self->dial_number);
    self->dial_number = NULL;
    self->dial_op_id = 0;
}

static void shannon_call_dial_done(ShannonCall* self,
    BINDER_EXT_CALL_RESULT result)
{
    const guint id = self->dial_op_id;
    GSList* l;

    shannon_call_dial_clear(self);
    if (result != BINDER_EXT_CALL_RESULT_OK) {
        self->pause_until = g_get_monotonic_time() +
            IMS_PAUSE_SEC * G_TIME_SPAN_SECOND;
        shannon_ims_suspect(self->ims);
    }
    for (l = self->ops; l; l = l->next) {
        CallOp* op = l->data;

        if (op->id == id) {
            shannon_ims_cancel_request(self->ims, op->request_id);
            shannon_call_op_finish(op, result);
            return;
        }
    }
}

static gboolean shannon_call_dial_timeout(gpointer user_data)
{
    ShannonCall* self = THIS(user_data);

    ofono_error("shannon: no reaction to the IMS call request");
    self->dial_timer = 0;
    g_object_ref(self);
    shannon_call_dial_done(self, BINDER_EXT_CALL_RESULT_ERROR);
    g_object_unref(self);
    return G_SOURCE_REMOVE;
}

static void shannon_call_dial_response(int error, void* user_data)
{
    CallOp* op = user_data;
    ShannonCall* self = op->self;

    op->request_id = 0;
    if (error) {
        ofono_error("shannon: IMS call request failed, error %d", error);
        g_object_ref(self);
        shannon_call_dial_done(self, BINDER_EXT_CALL_RESULT_ERROR);
        g_object_unref(self);
    }
}

/*==========================================================================*
 * Calls
 *==========================================================================*/

static void shannon_call_info_free(CallInfo* call)
{
    g_free(call->number);
    g_free(call);
}

static guint shannon_call_count(ShannonCall* self)
{
    return self->calls->len - 1;
}

static CallInfo* shannon_call_find(ShannonCall* self, guint id)
{
    guint i;

    for (i = 0; i < shannon_call_count(self); i++) {
        CallInfo* call = self->calls->pdata[i];

        if (call->pub.call_id == id) return call;
    }
    return NULL;
}

static CallInfo* shannon_call_add(ShannonCall* self, guint id, char* number,
    BINDER_EXT_CALL_STATE state, gboolean incoming)
{
    CallInfo* call = g_new0(CallInfo, 1);

    call->number = number;
    call->pub.call_id = id;
    call->pub.type = BINDER_EXT_CALL_TYPE_VOICE;
    call->pub.state = state;
    call->pub.flags = BINDER_EXT_CALL_FLAG_IMS |
        (incoming ? BINDER_EXT_CALL_FLAG_INCOMING : 0);
    call->pub.toa = (number && number[0] == '+') ?
        BINDER_EXT_TOA_INTERNATIONAL : BINDER_EXT_TOA_LOCAL;
    call->pub.number = number;
    /* Before the terminating NULL */
    g_ptr_array_insert(self->calls, shannon_call_count(self), call);
    return call;
}

static void shannon_call_changed(ShannonCall* self)
{
    g_signal_emit(self, shannon_call_signals[SIGNAL_CHANGED], 0);
}

static void shannon_call_remove(ShannonCall* self, CallInfo* call,
    BINDER_EXT_CALL_DISCONNECT_REASON reason)
{
    const guint id = call->pub.call_id;

    g_ptr_array_remove(self->calls, call);
    shannon_call_info_free(call);
    /* First the reason, then the list without this call */
    g_signal_emit(self, shannon_call_signals[SIGNAL_DISCONNECTED], 0, id,
        (guint) reason);
    shannon_call_changed(self);
}

static void shannon_call_ring(ShannonCall* self, const guint8* data, gsize len)
{
    guint id;
    char* number;

    if (!shannon_msg_parse_ring(data, len, &id, &number)) {
        ofono_error("shannon: can't parse the incoming call");
        return;
    }
    id += ID_OFFSET;
    ofono_info("shannon: incoming IMS call, id %u", id);
    if (shannon_call_find(self, id)) {
        g_free(number);
        return;
    }
    shannon_call_add(self, id, number, shannon_call_count(self) ?
        BINDER_EXT_CALL_STATE_WAITING : BINDER_EXT_CALL_STATE_INCOMING, TRUE);
    shannon_call_changed(self);
}

static BINDER_EXT_CALL_STATE shannon_call_state(SHANNON_CALL_STATE state)
{
    switch (state) {
    case SHANNON_CALL_ACTIVE:
    case SHANNON_CALL_HELD_BY_PEER:
        return BINDER_EXT_CALL_STATE_ACTIVE;
    case SHANNON_CALL_HOLDING:
    case SHANNON_CALL_HELD_BY_US:
        return BINDER_EXT_CALL_STATE_HOLDING;
    case SHANNON_CALL_DIALING:
        return BINDER_EXT_CALL_STATE_DIALING;
    case SHANNON_CALL_ALERTING:
        return BINDER_EXT_CALL_STATE_ALERTING;
    case SHANNON_CALL_INCOMING:
        return BINDER_EXT_CALL_STATE_INCOMING;
    case SHANNON_CALL_WAITING:
        return BINDER_EXT_CALL_STATE_WAITING;
    case SHANNON_CALL_RELEASED:
        break;
    }
    return BINDER_EXT_CALL_STATE_INVALID;
}

static void shannon_call_status(ShannonCall* self, const guint8* data,
    gsize len)
{
    ShannonCallStatus status;
    BINDER_EXT_CALL_STATE state;
    CallInfo* call;

    if (!shannon_msg_parse_call_status(data, len, &status)) {
        ofono_error("shannon: can't parse the call status");
        return;
    }
    status.id += ID_OFFSET;
    call = shannon_call_find(self, status.id);
    ofono_info("shannon: IMS call %u: state %d, end cause %u", status.id,
        status.state, status.end_cause);

    if (status.state == SHANNON_CALL_RELEASED) {
        if (call) {
            /* 1 wrong number, 16 normal, 17 busy, 21 rejected, 28 invalid */
            if (call->connecting && !call->hung_up &&
                status.end_cause != 1 && status.end_cause != 16 &&
                status.end_cause != 17 && status.end_cause != 21 &&
                status.end_cause != 28) {
                ofono_warn("shannon: IMS call failed, no IMS calls for %d s",
                    IMS_PAUSE_SEC);
                self->pause_until = g_get_monotonic_time() +
                    IMS_PAUSE_SEC * G_TIME_SPAN_SECOND;
                shannon_ims_suspect(self->ims);
            }
            shannon_call_remove(self, call, call->hung_up ?
                BINDER_EXT_CALL_DISCONNECT_LOCAL :
                BINDER_EXT_CALL_DISCONNECT_REMOTE);
        } else if (self->dial_number) {
            /* It failed before it was reported */
            shannon_call_dial_done(self, BINDER_EXT_CALL_RESULT_ERROR);
        }
        return;
    }

    state = shannon_call_state(status.state);
    if (state == BINDER_EXT_CALL_STATE_INVALID) return;
    if (!call) {
        /* Not ours? Show it anyway, so that it can be hung up */
        const gboolean ours = self->dial_number != NULL;

        call = shannon_call_add(self, status.id, g_strdup(self->dial_number),
            state, FALSE);
        call->connecting = (state == BINDER_EXT_CALL_STATE_DIALING);
        /* ofono has to see the call before the request completes */
        shannon_call_changed(self);
        if (ours) shannon_call_dial_done(self, BINDER_EXT_CALL_RESULT_OK);
        return;
    } else if (call->pub.state == state) {
        return;
    } else {
        call->pub.state = state;
        if (state != BINDER_EXT_CALL_STATE_DIALING) call->connecting = FALSE;
    }
    shannon_call_changed(self);
}

static void shannon_call_ringback(ShannonCall* self, const guint8* data,
    gsize len)
{
    /* 0: the tone, if any, comes from the network */
    if (data && len >= 1) {
        g_signal_emit(self, shannon_call_signals[SIGNAL_RINGBACK], 0,
            data[0] != 0);
    }
}

/* For the log only: tells apart network and audio routing problems */
static void shannon_call_quality(ShannonCall* self, const guint8* data,
    gsize len)
{
    ShannonVoiceQuality q;

    if (shannon_msg_parse_quality(data, len, &q)) {
        ofono_info("shannon: IMS call %u, %u s: RTP sent %u, received %u, "
            "lost %u/%u", q.id + ID_OFFSET, q.ms / 1000, q.sent, q.received,
            q.sent_lost, q.received_lost);
    }
}

static void shannon_call_codec(ShannonCall* self, const guint8* data,
    gsize len)
{
    guint id, codec, bitrate;

    if (shannon_msg_parse_codec(data, len, &id, &codec, &bitrate)) {
        ofono_info("shannon: IMS call %u: codec %u (%s), %u bit/s",
            id + ID_OFFSET, codec, codec == 1 ? "AMR" : codec == 2 ? "AMR-WB" :
            codec >= 10 ? "EVS" : "other", bitrate);
    }
}

/* The stack was stopped or the RIL died: nothing more will be reported */
static void shannon_call_reset(ShannonCall* self)
{
    shannon_call_dial_clear(self);
    while (self->ops) {
        CallOp* op = self->ops->data;

        shannon_ims_cancel_request(self->ims, op->request_id);
        shannon_call_op_finish(op, BINDER_EXT_CALL_RESULT_ERROR);
    }
    while (shannon_call_count(self)) {
        shannon_call_remove(self, self->calls->pdata[0],
            BINDER_EXT_CALL_DISCONNECT_ERROR);
    }
}

void shannon_call_indication(BinderExtCall* ext, int msg, const guint8* data,
    gsize len)
{
    ShannonCall* self = THIS(ext);

    g_object_ref(self);
    switch (msg) {
    case SHANNON_IND_CALL_RING:
        shannon_call_ring(self, data, len);
        break;
    case SHANNON_IND_CALL_STATUS:
        shannon_call_status(self, data, len);
        break;
    case SHANNON_IND_RINGBACK:
        shannon_call_ringback(self, data, len);
        break;
    case SHANNON_IND_VOICE_QUALITY:
        shannon_call_quality(self, data, len);
        break;
    case SHANNON_IND_CODEC:
        shannon_call_codec(self, data, len);
        break;
    case SHANNON_RESET:
        shannon_call_reset(self);
        break;
    case SHANNON_SWITCHED:
        self->pause_until = 0;
        break;
    }
    g_object_unref(self);
}

/*==========================================================================*
 * BinderExtCall
 *==========================================================================*/

static const BinderExtCallInfo* const* shannon_call_get_calls(
    BinderExtCall* ext)
{
    return (const BinderExtCallInfo* const*) THIS(ext)->calls->pdata;
}

static gboolean shannon_call_can_dial(ShannonCall* self, const char* number,
    BINDER_EXT_CALL_CLIR clir)
{
    const char* digits = number + (number[0] == '+');

    return strlen(digits) >= MIN_IMS_DIGITS &&
        strspn(digits, "0123456789") == strlen(digits) &&
        clir == BINDER_EXT_CALL_CLIR_DEFAULT &&
        g_get_monotonic_time() >= self->pause_until &&
        !self->dial_number && !shannon_call_count(self) &&
        shannon_ims_can_call(self->ims);
}

static guint shannon_call_dial(BinderExtCall* ext, const char* number,
    BINDER_EXT_TOA toa, BINDER_EXT_CALL_CLIR clir,
    BINDER_EXT_CALL_DIAL_FLAGS flags, BinderExtCallResultFunc complete,
    GDestroyNotify destroy, void* user_data)
{
    ShannonCall* self = THIS(ext);
    guint id;

    if (!number || !shannon_call_can_dial(self, number, clir)) {
        ofono_info("shannon: leaving this call to the standard path");
        return 0;
    }
    ofono_info("shannon: dialing over IMS");
    id = shannon_call_submit_full(self, SHANNON_REQ_DIAL,
        shannon_msg_dial(number), shannon_call_dial_response, complete,
        destroy, user_data);
    if (id) {
        self->dial_number = g_strdup(number);
        self->dial_op_id = id;
        self->dial_timer = g_timeout_add(DIAL_TIMEOUT_MS,
            shannon_call_dial_timeout, self);
    }
    return id;
}

static guint shannon_call_send_dtmf(BinderExtCall* ext, const char* tones,
    BinderExtCallResultFunc complete, GDestroyNotify destroy, void* user_data)
{
    ShannonCall* self = THIS(ext);
    guint i;

    /* The binder plugin sends them one by one */
    if (!tones || !tones[0] || tones[1]) return 0;
    for (i = 0; i < shannon_call_count(self); i++) {
        const CallInfo* call = self->calls->pdata[i];

        if (call->pub.state == BINDER_EXT_CALL_STATE_ACTIVE) {
            /* Not which one: it may be a PIN */
            ofono_info("shannon: IMS call %u: sending a key",
                call->pub.call_id);
            return shannon_call_submit(self, SHANNON_REQ_DTMF,
                shannon_msg_dtmf(call->pub.call_id - ID_OFFSET, tones[0]),
                complete, destroy, user_data);
        }
    }
    return 0;
}

static guint shannon_call_answer(BinderExtCall* ext,
    BINDER_EXT_CALL_ANSWER_FLAGS flags, BinderExtCallResultFunc complete,
    GDestroyNotify destroy, void* user_data)
{
    ShannonCall* self = THIS(ext);
    guint i;

    for (i = 0; i < shannon_call_count(self); i++) {
        const CallInfo* call = self->calls->pdata[i];

        if (call->pub.state == BINDER_EXT_CALL_STATE_INCOMING) {
            ofono_info("shannon: answering IMS call %u", call->pub.call_id);
            return shannon_call_submit(self, SHANNON_REQ_ANSWER,
                shannon_msg_answer(), complete, destroy, user_data);
        }
    }
    return 0;
}

static guint shannon_call_hangup(BinderExtCall* ext, guint call_id,
    BINDER_EXT_CALL_HANGUP_REASON reason, BINDER_EXT_CALL_HANGUP_FLAGS flags,
    BinderExtCallResultFunc complete, GDestroyNotify destroy, void* user_data)
{
    ShannonCall* self = THIS(ext);
    CallInfo* call = shannon_call_find(self, call_id);
    guint id;

    if (!call) return 0;
    ofono_info("shannon: hanging up IMS call %u", call_id);
    id = shannon_call_submit(self, SHANNON_REQ_HANGUP,
        shannon_msg_hangup(call_id - ID_OFFSET,
            reason == BINDER_EXT_CALL_HANGUP_TERMINATE ?
            SHANNON_HANGUP_NORMAL : SHANNON_HANGUP_REJECT),
        complete, destroy, user_data);
    if (id) call->hung_up = TRUE;
    return id;
}

/* Drops the callback, not the request */
static void shannon_call_cancel(BinderExtCall* ext, guint id)
{
    ShannonCall* self = THIS(ext);
    GSList* l;

    for (l = self->ops; l; l = l->next) {
        CallOp* op = l->data;

        if (op->id == id) {
            self->ops = g_slist_delete_link(self->ops, l);
            shannon_ims_cancel_request(self->ims, op->request_id);
            shannon_call_op_free(op);
            return;
        }
    }
}

static gulong shannon_call_add_changed_handler(BinderExtCall* ext,
    BinderExtCallFunc handler, void* user_data)
{
    return g_signal_connect(ext, "shannon-calls-changed", G_CALLBACK(handler),
        user_data);
}

static gulong shannon_call_add_disconnect_handler(BinderExtCall* ext,
    BinderExtCallDisconnectFunc handler, void* user_data)
{
    return g_signal_connect(ext, "shannon-call-disconnected",
        G_CALLBACK(handler), user_data);
}

static gulong shannon_call_add_ringback_handler(BinderExtCall* ext,
    BinderExtCallRingbackToneFunc handler, void* user_data)
{
    return g_signal_connect(ext, "shannon-ringback", G_CALLBACK(handler),
        user_data);
}

static void shannon_call_iface_init(BinderExtCallInterface* iface)
{
    iface->flags = BINDER_EXT_CALL_INTERFACE_FLAG_IMS_SUPPORT |
        BINDER_EXT_CALL_INTERFACE_FLAG_IMS_REQUIRED;
    iface->version = BINDER_EXT_CALL_INTERFACE_VERSION;
    iface->get_calls = shannon_call_get_calls;
    iface->dial = shannon_call_dial;
    iface->answer = shannon_call_answer;
    iface->send_dtmf = shannon_call_send_dtmf;
    iface->hangup = shannon_call_hangup;
    iface->cancel = shannon_call_cancel;
    iface->add_calls_changed_handler = shannon_call_add_changed_handler;
    iface->add_disconnect_handler = shannon_call_add_disconnect_handler;
    iface->add_ringback_tone_handler = shannon_call_add_ringback_handler;
}

BinderExtCall* shannon_call_new(BinderExtIms* ims)
{
    ShannonCall* self = g_object_new(shannon_call_get_type(), NULL);

    self->ims = binder_ext_ims_ref(ims);
    return BINDER_EXT_CALL(self);
}

static void shannon_call_init(ShannonCall* self)
{
    self->calls = g_ptr_array_new();
    g_ptr_array_add(self->calls, NULL);
}

static void shannon_call_finalize(GObject* object)
{
    ShannonCall* self = THIS(object);

    shannon_call_dial_clear(self);
    while (self->ops) {
        CallOp* op = self->ops->data;

        self->ops = g_slist_delete_link(self->ops, self->ops);
        shannon_ims_cancel_request(self->ims, op->request_id);
        shannon_call_op_free(op);
    }
    while (shannon_call_count(self)) {
        shannon_call_info_free(g_ptr_array_remove_index(self->calls, 0));
    }
    g_ptr_array_free(self->calls, TRUE);
    binder_ext_ims_unref(self->ims);
    G_OBJECT_CLASS(shannon_call_parent_class)->finalize(object);
}

static void shannon_call_class_init(ShannonCallClass* klass)
{
    const GType type = G_OBJECT_CLASS_TYPE(klass);

    G_OBJECT_CLASS(klass)->finalize = shannon_call_finalize;
    shannon_call_signals[SIGNAL_CHANGED] = g_signal_new(
        "shannon-calls-changed", type, G_SIGNAL_RUN_FIRST, 0, NULL, NULL,
        NULL, G_TYPE_NONE, 0);
    shannon_call_signals[SIGNAL_DISCONNECTED] = g_signal_new(
        "shannon-call-disconnected", type, G_SIGNAL_RUN_FIRST, 0, NULL, NULL,
        NULL, G_TYPE_NONE, 2, G_TYPE_UINT, G_TYPE_UINT);
    shannon_call_signals[SIGNAL_RINGBACK] = g_signal_new("shannon-ringback",
        type, G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL, G_TYPE_NONE, 1,
        G_TYPE_BOOLEAN);
}
