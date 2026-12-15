/*
 * IMS registration for ofono. The sequence is the one Android's ShannonIms
 * uses for its first registration:
 *
 *   IMS context up -> 138 stop -> 45 voice on -> 137 start -> 104 (x2) ->
 *   105 PDN info -> wait for 3012 "registered" -> 48 tell the RIL
 *
 * The stop comes first because a stack left registered (ofono restarted)
 * accepts the start but never reports its state again.
 */
#include "shannon_ims.h"
#include "shannon_msg.h"
#include "shannon_pdn.h"

#include <binder_ext_ims_impl.h>

#include <ofono/log.h>

#include <unistd.h>

#define RESPONSE_TIMEOUT_MS     10000
#define REGISTER_TIMEOUT_MS     30000
#define CLOSE_DELAY_MS          3000
#define SHUTDOWN_DELAY_US       300000
#define OFFERING (SHANNON_OFFER_VOICE | SHANNON_OFFER_SMS | \
    SHANNON_OFFER_CELLULAR)

typedef enum stage {
    STAGE_IDLE,         /* stack stopped */
    STAGE_PDN,          /* waiting for the IMS context */
    STAGE_STEPS,        /* sending the start-up messages */
    STAGE_WAIT,         /* waiting for the registration */
    STAGE_RUNNING       /* started; may lose and regain the registration */
} STAGE;

typedef struct step {
    int msg;
    GBytes* payload;    /* NULL once sent */
    gboolean may_fail;
} Step;

typedef struct shannon_ims {
    GObject parent;
    char* modem_path;
    char* flag_file;
    guint slot;
    guint step_ms;

    ShannonIndicationFunc listener;
    void* listener_data;

    BINDER_EXT_IMS_STATE state;
    STAGE stage;
    ShannonPdn* pdn;
    ShannonClient* client;
    ShannonPdnInfo pdn_info;
    GArray* steps;
    guint step;
    guint request_id;
    guint timer;
    guint close_timer;

    /* The set_registration call in progress */
    guint last_op_id;
    guint op_id;
    guint op_done_source;
    BINDER_EXT_IMS_RESULT op_result;
    BinderExtImsResultFunc op_complete;
    GDestroyNotify op_destroy;
    void* op_data;
} ShannonIms;

typedef GObjectClass ShannonImsClass;

GType shannon_ims_get_type(void);
static void shannon_ims_iface_init(BinderExtImsInterface* iface);

G_DEFINE_TYPE_WITH_CODE(ShannonIms, shannon_ims, G_TYPE_OBJECT,
G_IMPLEMENT_INTERFACE(BINDER_EXT_TYPE_IMS, shannon_ims_iface_init))

#define THIS(obj) G_TYPE_CHECK_INSTANCE_CAST(obj, shannon_ims_get_type(), \
    ShannonIms)

enum { SIGNAL_STATE, SIGNAL_COUNT };
static guint shannon_ims_signals[SIGNAL_COUNT];

static void shannon_ims_next_step(ShannonIms* self);

/*==========================================================================*
 * The operation
 *==========================================================================*/

static void shannon_ims_op_clear(ShannonIms* self)
{
    const GDestroyNotify destroy = self->op_destroy;
    void* data = self->op_data;

    if (self->op_done_source) {
        g_source_remove(self->op_done_source);
        self->op_done_source = 0;
    }
    self->op_id = 0;
    self->op_complete = NULL;
    self->op_destroy = NULL;
    self->op_data = NULL;
    if (destroy) destroy(data);
}

static gboolean shannon_ims_op_done_cb(gpointer user_data)
{
    ShannonIms* self = THIS(user_data);

    g_object_ref(self);
    self->op_done_source = 0;
    if (self->op_complete) {
        const BinderExtImsResultFunc complete = self->op_complete;

        self->op_complete = NULL;
        complete(BINDER_EXT_IMS(self), self->op_result, self->op_data);
    }
    shannon_ims_op_clear(self);
    g_object_unref(self);
    return G_SOURCE_REMOVE;
}

/* The callback is always invoked from the main loop */
static void shannon_ims_op_done(ShannonIms* self, BINDER_EXT_IMS_RESULT result)
{
    if (self->op_id && !self->op_done_source) {
        self->op_result = result;
        self->op_done_source = g_idle_add(shannon_ims_op_done_cb, self);
    }
}

/*==========================================================================*
 * State
 *==========================================================================*/

static void shannon_ims_set_state(ShannonIms* self, BINDER_EXT_IMS_STATE state)
{
    if (self->state != state) {
        self->state = state;
        g_signal_emit(self, shannon_ims_signals[SIGNAL_STATE], 0);
    }
}

static void shannon_ims_notify(ShannonIms* self, int msg, const guint8* data,
    gsize len)
{
    if (self->listener) self->listener(msg, data, len, self->listener_data);
}

static void shannon_ims_cancel_work(ShannonIms* self)
{
    guint i;

    if (self->timer) {
        g_source_remove(self->timer);
        self->timer = 0;
    }
    shannon_pdn_cancel(self->pdn);
    self->pdn = NULL;
    shannon_client_cancel(self->client, self->request_id);
    self->request_id = 0;
    for (i = 0; i < self->steps->len; i++) {
        GBytes* payload = g_array_index(self->steps, Step, i).payload;

        if (payload) g_bytes_unref(payload);
    }
    g_array_set_size(self->steps, 0);
    self->step = 0;
}

static void shannon_ims_close(ShannonIms* self)
{
    if (self->close_timer) {
        g_source_remove(self->close_timer);
        self->close_timer = 0;
    }
    shannon_client_free(self->client);
    self->client = NULL;
}

static gboolean shannon_ims_close_cb(gpointer user_data)
{
    ShannonIms* self = THIS(user_data);

    self->close_timer = 0;
    shannon_ims_close(self);
    return G_SOURCE_REMOVE;
}

/*
 * Sent without waiting; the modem handles them in order. The connection is
 * closed a bit later: an idle client would still be woken up by the RIL.
 */
static void shannon_ims_stop_stack(ShannonIms* self)
{
    shannon_ims_cancel_work(self);
    if (self->client && !self->close_timer) {
        self->close_timer = g_timeout_add(CLOSE_DELAY_MS,
            shannon_ims_close_cb, self);
    }
    if (self->client && self->stage > STAGE_PDN) {
        shannon_client_send(self->client, SHANNON_REQ_SET_IMS_REG_STATE,
            shannon_msg_reg_state(FALSE), NULL, NULL);
        shannon_client_send(self->client, SHANNON_REQ_STACK_STOP,
            shannon_msg_stack(self->slot), NULL, NULL);
        shannon_client_send(self->client, SHANNON_REQ_SET_VOICE_OPERATION,
            shannon_msg_voice_operation(FALSE), NULL, NULL);
        self->stage = STAGE_IDLE;
        shannon_ims_notify(self, SHANNON_RESET, NULL, 0);
    }
    self->stage = STAGE_IDLE;
}

static void shannon_ims_fail(ShannonIms* self, const char* why)
{
    ofono_error("shannon: IMS registration failed: %s", why);
    shannon_ims_stop_stack(self);
    shannon_ims_op_done(self, BINDER_EXT_IMS_RESULT_ERROR);
    shannon_ims_set_state(self, BINDER_EXT_IMS_STATE_NOT_REGISTERED);
}

static gboolean shannon_ims_timeout(gpointer user_data)
{
    ShannonIms* self = THIS(user_data);

    self->timer = 0;
    shannon_ims_fail(self, "timeout");
    return G_SOURCE_REMOVE;
}

static void shannon_ims_set_timeout(ShannonIms* self, guint ms, GSourceFunc fn)
{
    if (self->timer) g_source_remove(self->timer);
    self->timer = g_timeout_add(ms, fn, self);
}

/*==========================================================================*
 * Modem events
 *==========================================================================*/

static void shannon_ims_registration(ShannonIms* self,
    const ShannonRegistration* reg)
{
    const gboolean on = (reg->state == SHANNON_REG_REGISTERED);

    ofono_info("shannon: IMS registration state %u, feature %u, status %u",
        reg->state, reg->feature, reg->status);

    /* Reports caused by the initial stop are not interesting */
    if (self->stage < STAGE_WAIT) return;

    if (on) {
        if (self->stage == STAGE_WAIT) {
            g_source_remove(self->timer);
            self->timer = 0;
            self->stage = STAGE_RUNNING;
            shannon_ims_op_done(self, BINDER_EXT_IMS_RESULT_OK);
        }
        if (self->state != BINDER_EXT_IMS_STATE_REGISTERED) {
            shannon_client_send(self->client, SHANNON_REQ_SET_IMS_REG_STATE,
                shannon_msg_reg_state(TRUE), NULL, NULL);
        }
        shannon_ims_set_state(self, BINDER_EXT_IMS_STATE_REGISTERED);
    } else if (self->stage == STAGE_WAIT) {
        if (reg->status) shannon_ims_fail(self, "refused");
    } else if (self->state == BINDER_EXT_IMS_STATE_REGISTERED) {
        shannon_client_send(self->client, SHANNON_REQ_SET_IMS_REG_STATE,
            shannon_msg_reg_state(FALSE), NULL, NULL);
        shannon_ims_set_state(self, BINDER_EXT_IMS_STATE_NOT_REGISTERED);
    }
}

static void shannon_ims_indication(int msg, const guint8* data, gsize len,
    void* user_data)
{
    ShannonIms* self = THIS(user_data);
    ShannonRegistration reg;

    switch (msg) {
    case SHANNON_IND_REGISTRATION:
        if (shannon_msg_parse_registration(data, len, &reg)) {
            g_object_ref(self);
            shannon_ims_registration(self, &reg);
            g_object_unref(self);
        }
        break;
    case SHANNON_IND_RINGBACK:
    case SHANNON_IND_CALL_RING:
    case SHANNON_IND_CALL_STATUS:
    case SHANNON_IND_NEW_SMS:
    case SHANNON_IND_SMS_REPORT:
    case SHANNON_IND_VOICE_QUALITY:
    case SHANNON_IND_CODEC:
        if (self->stage == STAGE_RUNNING) {
            g_object_ref(self);
            shannon_ims_notify(self, msg, data, len);
            g_object_unref(self);
        }
        break;
    }
}

static void shannon_ims_client_lost(void* user_data)
{
    ShannonIms* self = THIS(user_data);

    g_object_ref(self);
    shannon_ims_cancel_work(self);
    self->stage = STAGE_IDLE;
    shannon_ims_notify(self, SHANNON_RESET, NULL, 0);
    shannon_ims_close(self);
    shannon_ims_op_done(self, BINDER_EXT_IMS_RESULT_ERROR);
    shannon_ims_set_state(self, BINDER_EXT_IMS_STATE_NOT_REGISTERED);
    g_object_unref(self);
}

/*==========================================================================*
 * Start-up sequence
 *==========================================================================*/

static void shannon_ims_add_step(ShannonIms* self, int msg, GBytes* payload,
    gboolean may_fail)
{
    const Step step = { msg, payload, may_fail };

    g_array_append_val(self->steps, step);
}

static gboolean shannon_ims_step_timer(gpointer user_data)
{
    ShannonIms* self = THIS(user_data);

    self->timer = 0;
    shannon_ims_next_step(self);
    return G_SOURCE_REMOVE;
}

static void shannon_ims_step_done(int error, void* user_data)
{
    ShannonIms* self = THIS(user_data);
    const Step* step = &g_array_index(self->steps, Step, self->step);

    self->request_id = 0;
    if (error && !step->may_fail) {
        char* why = g_strdup_printf("msg %d, error %d", step->msg, error);

        shannon_ims_fail(self, why);
        g_free(why);
        return;
    }

    if (++self->step < self->steps->len) {
        shannon_ims_set_timeout(self, self->step_ms, shannon_ims_step_timer);
    }
    /* After the last one, shannon_ims_registration() takes over */
}

static void shannon_ims_next_step(ShannonIms* self)
{
    Step* step = &g_array_index(self->steps, Step, self->step);
    GBytes* payload = step->payload;

    step->payload = NULL;
    if (self->step + 1 == self->steps->len) {
        /* The registration can be reported right with the last response */
        self->stage = STAGE_WAIT;
        shannon_ims_set_timeout(self, REGISTER_TIMEOUT_MS,
            shannon_ims_timeout);
    } else {
        shannon_ims_set_timeout(self, RESPONSE_TIMEOUT_MS,
            shannon_ims_timeout);
    }
    self->request_id = shannon_client_send(self->client, step->msg, payload,
        shannon_ims_step_done, self);
    if (!self->request_id) shannon_ims_fail(self, "can't reach the RIL");
}

static void shannon_ims_pdn_ready(const ShannonPdnInfo* info, void* user_data)
{
    ShannonIms* self = THIS(user_data);

    self->pdn = NULL;
    if (!info) {
        shannon_ims_fail(self, "no IMS context");
        return;
    }
    if (self->close_timer) {
        g_source_remove(self->close_timer);
        self->close_timer = 0;
    }
    if (!self->client) {
        self->client = shannon_client_new(self->slot, shannon_ims_indication,
            shannon_ims_client_lost, self);
        if (!self->client) {
            shannon_ims_fail(self, "can't connect to the RIL");
            return;
        }
    }

    self->pdn_info = *info;
    self->stage = STAGE_STEPS;
    shannon_ims_add_step(self, SHANNON_REQ_STACK_STOP,
        shannon_msg_stack(self->slot), TRUE);
    shannon_ims_add_step(self, SHANNON_REQ_SET_VOICE_OPERATION,
        shannon_msg_voice_operation(TRUE), FALSE);
    shannon_ims_add_step(self, SHANNON_REQ_STACK_START,
        shannon_msg_stack(self->slot), FALSE);
    shannon_ims_add_step(self, SHANNON_REQ_HIDDEN_MENU,
        shannon_msg_hidden_menu_ua(), FALSE);
    shannon_ims_add_step(self, SHANNON_REQ_HIDDEN_MENU,
        shannon_msg_hidden_menu_media(), FALSE);
    shannon_ims_add_step(self, SHANNON_REQ_ADD_PDN_INFO,
        shannon_msg_add_pdn(&self->pdn_info, OFFERING), FALSE);
    shannon_ims_next_step(self);
}

/*==========================================================================*
 * BinderExtIms
 *==========================================================================*/

static BINDER_EXT_IMS_STATE shannon_ims_get_state(BinderExtIms* ext)
{
    return THIS(ext)->state;
}

static guint shannon_ims_set_registration(BinderExtIms* ext,
    BINDER_EXT_IMS_REGISTRATION registration, BinderExtImsResultFunc complete,
    GDestroyNotify destroy, void* user_data)
{
    ShannonIms* self = THIS(ext);
    const gboolean on = (registration == BINDER_EXT_IMS_REGISTRATION_ON);
    guint id;

    /* ofono registers by itself by default, hence this safety catch */
    if (on && self->flag_file && access(self->flag_file, F_OK)) {
        DBG("no %s, not registering", self->flag_file);
        return 0;
    }
    if (self->op_id) return 0;

    if (!++self->last_op_id) ++self->last_op_id;
    id = self->op_id = self->last_op_id;
    self->op_complete = complete;
    self->op_destroy = destroy;
    self->op_data = user_data;

    if (!on) {
        ofono_info("shannon: IMS off");
        shannon_ims_stop_stack(self);
        shannon_ims_op_done(self, BINDER_EXT_IMS_RESULT_OK);
        shannon_ims_set_state(self, BINDER_EXT_IMS_STATE_NOT_REGISTERED);
    } else if (self->state == BINDER_EXT_IMS_STATE_REGISTERED) {
        shannon_ims_op_done(self, BINDER_EXT_IMS_RESULT_OK);
    } else {
        ofono_info("shannon: IMS on");
        shannon_ims_stop_stack(self);
        self->stage = STAGE_PDN;
        self->pdn = shannon_pdn_activate(self->modem_path,
            shannon_ims_pdn_ready, self);
        shannon_ims_set_state(self, BINDER_EXT_IMS_STATE_REGISTERING);
    }
    return id;
}

static void shannon_ims_cancel(BinderExtIms* ext, guint id)
{
    ShannonIms* self = THIS(ext);

    if (id && id == self->op_id) {
        const gboolean starting = self->stage > STAGE_IDLE &&
            self->stage < STAGE_RUNNING;

        shannon_ims_op_clear(self);
        if (starting) {
            shannon_ims_stop_stack(self);
            shannon_ims_set_state(self, BINDER_EXT_IMS_STATE_NOT_REGISTERED);
        }
    }
}

static gulong shannon_ims_add_state_handler(BinderExtIms* ext,
    BinderExtImsFunc handler, void* user_data)
{
    return g_signal_connect(ext, "shannon-ims-state", G_CALLBACK(handler),
        user_data);
}

static void shannon_ims_iface_init(BinderExtImsInterface* iface)
{
    iface->flags = BINDER_EXT_IMS_INTERFACE_FLAG_VOICE_SUPPORT |
        BINDER_EXT_IMS_INTERFACE_FLAG_SMS_SUPPORT;
    iface->version = BINDER_EXT_IMS_INTERFACE_VERSION;
    iface->get_state = shannon_ims_get_state;
    iface->set_registration = shannon_ims_set_registration;
    iface->cancel = shannon_ims_cancel;
    iface->add_state_handler = shannon_ims_add_state_handler;
    /* The default remove_handler disconnects the signal */
}

/*==========================================================================*
 * API
 *==========================================================================*/

BinderExtIms* shannon_ims_new(const ShannonImsConfig* config)
{
    ShannonIms* self = g_object_new(shannon_ims_get_type(), NULL);

    self->modem_path = g_strdup(config->modem_path);
    self->flag_file = g_strdup(config->flag_file);
    self->slot = config->slot;
    self->step_ms = config->step_ms;
    return BINDER_EXT_IMS(self);
}

void shannon_ims_set_listener(BinderExtIms* ims, ShannonIndicationFunc func,
    void* user_data)
{
    ShannonIms* self = THIS(ims);

    self->listener = func;
    self->listener_data = user_data;
}

guint shannon_ims_send(BinderExtIms* ims, int msg, GBytes* payload,
    ShannonResponseFunc response, void* user_data)
{
    ShannonIms* self = THIS(ims);

    if (self->client && self->stage == STAGE_RUNNING) {
        return shannon_client_send(self->client, msg, payload, response,
            user_data);
    }
    g_bytes_unref(payload);
    return 0;
}

void shannon_ims_cancel_request(BinderExtIms* ims, guint id)
{
    shannon_client_cancel(THIS(ims)->client, id);
}

void shannon_ims_shutdown(BinderExtIms* ims)
{
    ShannonIms* self = THIS(ims);
    const gboolean started = self->client && self->stage > STAGE_PDN;

    shannon_ims_stop_stack(self);
    /*
     * A stack left registered without ofono swallows incoming calls until
     * the phone is rebooted. Let the RIL take the stop request before the
     * client goes away.
     */
    if (started) g_usleep(SHUTDOWN_DELAY_US);
    shannon_ims_close(self);
    self->state = BINDER_EXT_IMS_STATE_NOT_REGISTERED;
    shannon_ims_op_clear(self);
}

static void shannon_ims_init(ShannonIms* self)
{
    self->state = BINDER_EXT_IMS_STATE_NOT_REGISTERED;
    self->steps = g_array_new(FALSE, FALSE, sizeof(Step));
}

static void shannon_ims_finalize(GObject* object)
{
    ShannonIms* self = THIS(object);

    shannon_ims_shutdown(BINDER_EXT_IMS(self));
    g_array_free(self->steps, TRUE);
    g_free(self->modem_path);
    g_free(self->flag_file);
    G_OBJECT_CLASS(shannon_ims_parent_class)->finalize(object);
}

static void shannon_ims_class_init(ShannonImsClass* klass)
{
    G_OBJECT_CLASS(klass)->finalize = shannon_ims_finalize;
    shannon_ims_signals[SIGNAL_STATE] = g_signal_new("shannon-ims-state",
        G_OBJECT_CLASS_TYPE(klass), G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL,
        G_TYPE_NONE, 0);
}
