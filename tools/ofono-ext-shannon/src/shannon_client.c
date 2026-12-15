#include "shannon_client.h"

#include <gbinder.h>

#include <ofono/log.h>

#define IFACE "vendor.samsung_slsi.telephony.hardware.radioExternal@1.0::" \
    "IOemSlsiRadioExternal"
#define SERVICE IFACE "/rilExternal"

enum {
    TX_SEND_REQUEST_RAW = 1,
    TX_SET_RESPONSE_FUNCTIONS = 3,
    TX_CLEAR_RESPONSE_FUNCTIONS = 4
};

#define CB_WHOLE 1      /* 2 is the same callback for segmented data */

typedef struct response_info {
    gint32 slot;
    gint32 serial;
    gint32 msg;
    gint32 length;
    gint32 error;
} ResponseInfo;

typedef struct pending {
    ShannonResponseFunc func;
    void* user_data;
} Pending;

struct shannon_client {
    guint slot;
    ShannonIndicationFunc ind;
    ShannonLostFunc lost;
    void* user_data;
    GBinderServiceManager* sm;
    GBinderRemoteObject* remote;
    GBinderClient* client;
    GBinderLocalObject* res_obj;
    GBinderLocalObject* ind_obj;
    gulong death_id;
    gint32 client_id;
    guint last_serial;
    GHashTable* pending;
};

static GBinderLocalReply* shannon_client_response(GBinderLocalObject* obj,
    GBinderRemoteRequest* req, guint code, guint flags, int* status,
    void* user_data)
{
    ShannonClient* self = user_data;
    GBinderReader reader;
    const ResponseInfo* info;

    *status = GBINDER_STATUS_OK;
    if (code != CB_WHOLE ||
        g_strcmp0(gbinder_remote_request_interface(req), IFACE "Res")) {
        return NULL;
    }

    gbinder_remote_request_init_reader(req, &reader);
    info = gbinder_reader_read_hidl_struct(&reader, ResponseInfo);
    if (info) {
        gpointer key = GINT_TO_POINTER(info->serial);
        Pending* p = g_hash_table_lookup(self->pending, key);

        DBG("response %d to msg %d: error %d", info->serial, info->msg,
            info->error);
        if (p) {
            const Pending copy = *p;

            g_hash_table_remove(self->pending, key);
            copy.func(info->error, copy.user_data); /* may free self */
        }
    }
    return NULL;
}

static GBinderLocalReply* shannon_client_indication(GBinderLocalObject* obj,
    GBinderRemoteRequest* req, guint code, guint flags, int* status,
    void* user_data)
{
    ShannonClient* self = user_data;
    GBinderReader reader;
    gint32 msg, slot;

    *status = GBINDER_STATUS_OK;
    if (code != CB_WHOLE ||
        g_strcmp0(gbinder_remote_request_interface(req), IFACE "Ind")) {
        return NULL;
    }

    gbinder_remote_request_init_reader(req, &reader);
    if (gbinder_reader_read_int32(&reader, &msg) &&
        gbinder_reader_read_int32(&reader, &slot) && slot == self->slot) {
        gsize len = 0;
        const guint8* data = gbinder_reader_read_hidl_byte_vec(&reader, &len);

        self->ind(msg, data, data ? len : 0, self->user_data);
    }
    return NULL;
}

static void shannon_client_died(GBinderRemoteObject* obj, void* user_data)
{
    ShannonClient* self = user_data;

    ofono_error("shannon: the RIL service died");
    self->lost(self->user_data);    /* frees self */
}

static gboolean shannon_client_connect(ShannonClient* self)
{
    GBinderLocalRequest* req;
    GBinderRemoteReply* reply;
    GBinderWriter writer;
    GBinderReader reader;
    gint32 hidl_status = -1;
    int status = 0;

    self->sm = gbinder_servicemanager_new("/dev/hwbinder");
    if (!self->sm) return FALSE;

    /* autoreleased */
    self->remote = gbinder_servicemanager_get_service_sync(self->sm, SERVICE,
        &status);
    if (!self->remote) {
        ofono_error("shannon: no %s (%d)", SERVICE, status);
        return FALSE;
    }
    gbinder_remote_object_ref(self->remote);

    self->client = gbinder_client_new(self->remote, IFACE);
    self->res_obj = gbinder_servicemanager_new_local_object(self->sm,
        IFACE "Res", shannon_client_response, self);
    self->ind_obj = gbinder_servicemanager_new_local_object(self->sm,
        IFACE "Ind", shannon_client_indication, self);

    req = gbinder_client_new_request(self->client);
    gbinder_local_request_init_writer(req, &writer);
    gbinder_writer_append_local_object(&writer, self->res_obj);
    gbinder_writer_append_local_object(&writer, self->ind_obj);
    reply = gbinder_client_transact_sync_reply(self->client,
        TX_SET_RESPONSE_FUNCTIONS, req, &status);
    gbinder_local_request_unref(req);
    if (!reply) {
        ofono_error("shannon: setResponseFunctions failed (%d)", status);
        return FALSE;
    }
    gbinder_remote_reply_init_reader(reply, &reader);
    if (!gbinder_reader_read_int32(&reader, &hidl_status) || hidl_status ||
        !gbinder_reader_read_int32(&reader, &self->client_id)) {
        self->client_id = -1;
    }
    gbinder_remote_reply_unref(reply);
    if (self->client_id < 0) {
        ofono_error("shannon: unexpected setResponseFunctions reply");
        return FALSE;
    }

    self->death_id = gbinder_remote_object_add_death_handler(self->remote,
        shannon_client_died, self);
    ofono_info("shannon: connected to the RIL, client id %d", self->client_id);
    return TRUE;
}

ShannonClient* shannon_client_new(guint slot, ShannonIndicationFunc ind,
    ShannonLostFunc lost, void* user_data)
{
    ShannonClient* self = g_new0(ShannonClient, 1);

    self->slot = slot;
    self->ind = ind;
    self->lost = lost;
    self->user_data = user_data;
    self->client_id = -1;
    self->pending = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL,
        g_free);
    if (!shannon_client_connect(self)) {
        shannon_client_free(self);
        return NULL;
    }
    return self;
}

void shannon_client_free(ShannonClient* self)
{
    if (!self) return;
    if (self->death_id) {
        gbinder_remote_object_remove_handler(self->remote, self->death_id);
    }
    if (self->client_id >= 0 && !gbinder_remote_object_is_dead(self->remote)) {
        GBinderLocalRequest* req = gbinder_client_new_request(self->client);
        GBinderWriter writer;
        int status = 0;

        gbinder_local_request_init_writer(req, &writer);
        gbinder_writer_append_int32(&writer, self->client_id);
        gbinder_remote_reply_unref(gbinder_client_transact_sync_reply
            (self->client, TX_CLEAR_RESPONSE_FUNCTIONS, req, &status));
        gbinder_local_request_unref(req);
    }
    gbinder_local_object_drop(self->res_obj);
    gbinder_local_object_drop(self->ind_obj);
    gbinder_client_unref(self->client);
    gbinder_remote_object_unref(self->remote);
    gbinder_servicemanager_unref(self->sm);
    g_hash_table_destroy(self->pending);
    g_free(self);
}

guint shannon_client_send(ShannonClient* self, int msg, GBytes* payload,
    ShannonResponseFunc response, void* user_data)
{
    GBinderLocalRequest* req = gbinder_client_new_request(self->client);
    GBinderWriter writer;
    gsize len = 0;
    const void* data = g_bytes_get_data(payload, &len);
    int status;

    if (++self->last_serial > G_MAXINT32) self->last_serial = 1;

    gbinder_local_request_init_writer(req, &writer);
    gbinder_local_request_cleanup(req, (GDestroyNotify) g_bytes_unref, payload);
    gbinder_writer_append_int32(&writer, self->last_serial);
    gbinder_writer_append_int32(&writer, self->client_id);
    gbinder_writer_append_int32(&writer, msg);
    gbinder_writer_append_int32(&writer, self->slot);
    gbinder_writer_append_int32(&writer, len);
    gbinder_writer_append_hidl_vec(&writer, data, len, 1);

    DBG("request %u: msg %d, %u bytes", self->last_serial, msg, (guint) len);
    if (response) {
        Pending* p = g_new(Pending, 1);

        p->func = response;
        p->user_data = user_data;
        g_hash_table_replace(self->pending,
            GUINT_TO_POINTER(self->last_serial), p);
    }
    status = gbinder_client_transact_sync_oneway(self->client,
        TX_SEND_REQUEST_RAW, req);
    gbinder_local_request_unref(req);
    if (status < 0) {
        ofono_error("shannon: sending msg %d failed (%d)", msg, status);
        shannon_client_cancel(self, self->last_serial);
        return 0;
    }
    return self->last_serial;
}

void shannon_client_cancel(ShannonClient* self, guint id)
{
    if (self && id) g_hash_table_remove(self->pending, GUINT_TO_POINTER(id));
}
