/*
 * SMS received over IMS. Without an acknowledgement the network delivers the
 * same message again through the other path. There is no send callback:
 * outgoing SMS take the standard radio interface, which works while the
 * phone is registered to IMS.
 */
#include "shannon_sms.h"
#include "shannon_ims.h"
#include "shannon_msg.h"

#include <binder_ext_sms_impl.h>

#include <ofono/log.h>

typedef struct shannon_sms_obj {
    GObject parent;
    BinderExtIms* ims;
    gboolean ack_pending;
    guint tpid;
} ShannonSms;

typedef GObjectClass ShannonSmsClass;

GType shannon_sms_get_type(void);
static void shannon_sms_iface_init(BinderExtSmsInterface* iface);

G_DEFINE_TYPE_WITH_CODE(ShannonSms, shannon_sms, G_TYPE_OBJECT,
G_IMPLEMENT_INTERFACE(BINDER_EXT_TYPE_SMS, shannon_sms_iface_init))

#define THIS(obj) G_TYPE_CHECK_INSTANCE_CAST(obj, shannon_sms_get_type(), \
    ShannonSms)

enum { SIGNAL_INCOMING, SIGNAL_REPORT, SIGNAL_COUNT };
static guint shannon_sms_signals[SIGNAL_COUNT];

static void shannon_sms_ack(ShannonSms* self, gboolean ok)
{
    if (self->ack_pending) {
        self->ack_pending = FALSE;
        shannon_ims_send(self->ims, SHANNON_REQ_SMS_ACK,
            shannon_msg_sms_ack(self->tpid, ok), NULL, NULL);
    }
}

/* TP-MR of an SMS-STATUS-REPORT: SMSC, first octet, message reference */
static guint shannon_sms_report_ref(const ShannonSmsPdu* sms)
{
    const guint pos = sms->pdu[0] + 2;

    return pos < sms->len ? sms->pdu[pos] : 0;
}

void shannon_sms_indication(BinderExtSms* ext, int msg, const guint8* data,
    gsize len)
{
    ShannonSms* self = THIS(ext);
    ShannonSmsPdu sms;

    if (msg == SHANNON_RESET) {
        self->ack_pending = FALSE;
        return;
    }
    if (msg != SHANNON_IND_NEW_SMS && msg != SHANNON_IND_SMS_REPORT) return;
    if (!shannon_msg_parse_sms(data, len, &sms)) {
        ofono_error("shannon: can't parse the SMS");
        return;
    }

    g_object_ref(self);
    /* The handler acknowledges it. No handler: not lost, sent again */
    self->tpid = sms.tpid;
    self->ack_pending = TRUE;
    if (msg == SHANNON_IND_NEW_SMS) {
        g_signal_emit(self, shannon_sms_signals[SIGNAL_INCOMING], 0,
            sms.pdu, sms.len);
    } else {
        g_signal_emit(self, shannon_sms_signals[SIGNAL_REPORT], 0,
            sms.pdu, sms.len, shannon_sms_report_ref(&sms));
    }
    g_object_unref(self);
}

static void shannon_sms_ack_incoming(BinderExtSms* ext, gboolean ok)
{
    shannon_sms_ack(THIS(ext), ok);
}

static void shannon_sms_ack_report(BinderExtSms* ext, guint ref, gboolean ok)
{
    shannon_sms_ack(THIS(ext), ok);
}

static gulong shannon_sms_add_incoming_handler(BinderExtSms* ext,
    BinderExtSmsIncomingFunc handler, void* user_data)
{
    return g_signal_connect(ext, "shannon-sms-incoming", G_CALLBACK(handler),
        user_data);
}

static gulong shannon_sms_add_report_handler(BinderExtSms* ext,
    BinderExtSmsReportFunc handler, void* user_data)
{
    return g_signal_connect(ext, "shannon-sms-report", G_CALLBACK(handler),
        user_data);
}

static void shannon_sms_iface_init(BinderExtSmsInterface* iface)
{
    iface->flags = BINDER_EXT_SMS_INTERFACE_FLAG_IMS_SUPPORT |
        BINDER_EXT_SMS_INTERFACE_FLAG_IMS_REQUIRED;
    iface->version = BINDER_EXT_SMS_INTERFACE_VERSION;
    iface->ack_incoming = shannon_sms_ack_incoming;
    iface->ack_report = shannon_sms_ack_report;
    iface->add_incoming_handler = shannon_sms_add_incoming_handler;
    iface->add_report_handler = shannon_sms_add_report_handler;
}

BinderExtSms* shannon_sms_new(BinderExtIms* ims)
{
    ShannonSms* self = g_object_new(shannon_sms_get_type(), NULL);

    self->ims = binder_ext_ims_ref(ims);
    return BINDER_EXT_SMS(self);
}

static void shannon_sms_init(ShannonSms* self)
{
}

static void shannon_sms_finalize(GObject* object)
{
    binder_ext_ims_unref(THIS(object)->ims);
    G_OBJECT_CLASS(shannon_sms_parent_class)->finalize(object);
}

static void shannon_sms_class_init(ShannonSmsClass* klass)
{
    const GType type = G_OBJECT_CLASS_TYPE(klass);

    G_OBJECT_CLASS(klass)->finalize = shannon_sms_finalize;
    shannon_sms_signals[SIGNAL_INCOMING] = g_signal_new(
        "shannon-sms-incoming", type, G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL,
        G_TYPE_NONE, 2, G_TYPE_POINTER, G_TYPE_UINT);
    shannon_sms_signals[SIGNAL_REPORT] = g_signal_new(
        "shannon-sms-report", type, G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL,
        G_TYPE_NONE, 3, G_TYPE_POINTER, G_TYPE_UINT, G_TYPE_UINT);
}
