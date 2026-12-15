#include "shannon_pdn.h"

#include <ofono/dbus.h>
#include <ofono/log.h>

#include <arpa/inet.h>
#include <string.h>

#define ACTIVATE_TIMEOUT_MS 60000
#define CALL_TIMEOUT_MS     10000
#define POLL_MS 500
#define MAX_POLLS 20

struct shannon_pdn {
    char* modem;
    char* context;
    ShannonPdnFunc func;
    void* user_data;
    DBusPendingCall* call;
    guint timer;
    guint polls;
    gboolean active;
    gboolean query; /* don't activate, don't wait */
};

typedef void (*DictFunc)(const char* key, DBusMessageIter* value, void* data);

static void shannon_pdn_get_properties(ShannonPdn* self);

void shannon_pdn_cancel(ShannonPdn* self)
{
    if (!self) return;
    if (self->call) {
        dbus_pending_call_cancel(self->call);
        dbus_pending_call_unref(self->call);
    }
    if (self->timer) g_source_remove(self->timer);
    g_free(self->modem);
    g_free(self->context);
    g_free(self);
}

static void shannon_pdn_done(ShannonPdn* self, const ShannonPdnInfo* info)
{
    const ShannonPdnFunc func = self->func;
    void* user_data = self->user_data;

    shannon_pdn_cancel(self);
    func(info, user_data);
}

static void shannon_pdn_fail(ShannonPdn* self, const char* what)
{
    ofono_error("shannon: IMS context: %s", what);
    shannon_pdn_done(self, NULL);
}

static void shannon_pdn_call(ShannonPdn* self, DBusMessage* msg, int timeout,
    DBusPendingCallNotifyFunction notify)
{
    DBusPendingCall* call = NULL;

    if (dbus_connection_send_with_reply(ofono_dbus_get_connection(), msg,
        &call, timeout) && call) {
        self->call = call;
        dbus_pending_call_set_notify(call, notify, self, NULL);
        dbus_message_unref(msg);
    } else {
        dbus_message_unref(msg);
        shannon_pdn_fail(self, "D-Bus call failed");
    }
}

/* Returns NULL (and finishes with an error) if the call failed */
static DBusMessage* shannon_pdn_reply(ShannonPdn* self)
{
    DBusMessage* reply = dbus_pending_call_steal_reply(self->call);

    dbus_pending_call_unref(self->call);
    self->call = NULL;
    if (reply && dbus_message_get_type(reply) == DBUS_MESSAGE_TYPE_ERROR) {
        ofono_error("shannon: %s", dbus_message_get_error_name(reply));
        dbus_message_unref(reply);
        reply = NULL;
    }
    if (!reply) shannon_pdn_fail(self, "no reply from ofono");
    return reply;
}

/* it points to a{sv} */
static void foreach_dict(DBusMessageIter* it, DictFunc func, void* data)
{
    DBusMessageIter dict;

    if (dbus_message_iter_get_arg_type(it) != DBUS_TYPE_ARRAY) return;
    dbus_message_iter_recurse(it, &dict);
    while (dbus_message_iter_get_arg_type(&dict) == DBUS_TYPE_DICT_ENTRY) {
        DBusMessageIter entry, value;
        const char* key;

        dbus_message_iter_recurse(&dict, &entry);
        dbus_message_iter_get_basic(&entry, &key);
        dbus_message_iter_next(&entry);
        dbus_message_iter_recurse(&entry, &value);
        func(key, &value, data);
        dbus_message_iter_next(&dict);
    }
}

void shannon_pdn_info_add(ShannonPdnInfo* info, const char* key,
    const char* value)
{
    guint8 a4[4], a6[16];
    char* addr = g_strdup(value);
    char* slash = strchr(addr, '/');
    gboolean v4, v6;

    if (slash) *slash = 0;
    v4 = inet_pton(AF_INET, addr, a4) == 1;
    v6 = !v4 && inet_pton(AF_INET6, addr, a6) == 1;
    g_free(addr);

    if (!strcmp(key, "Address")) {
        if (v4) {
            info->has4 = TRUE;
            memcpy(info->ip4, a4, 4);
        } else if (v6) {
            info->has6 = TRUE;
            memcpy(info->ip6, a6, 16);
        }
    } else if (!strcmp(key, "ProxyCSCF") || !strcmp(key, "DomainNameServers")) {
        const gboolean cscf = key[0] == 'P';
        guint8* list = v4 ? (cscf ? info->pcscf4[0] : info->dns4[0]) :
            (cscf ? info->pcscf6[0] : info->dns6[0]);
        guint* n = v4 ? (cscf ? &info->npcscf4 : &info->ndns4) :
            (cscf ? &info->npcscf6 : &info->ndns6);
        const guint max = cscf ? SHANNON_MAX_PCSCF : SHANNON_MAX_DNS;
        const guint8* a = v4 ? a4 : a6;
        const guint size = v4 ? 4 : 16;
        guint i;

        if (!v4 && !v6) return;
        for (i = 0; i < *n; i++) {
            if (!memcmp(list + i * size, a, size)) return;  /* duplicate */
        }
        if (*n < max) memcpy(list + size * (*n)++, a, size);
    }
}

static void settings_entry(const char* key, DBusMessageIter* value, void* data)
{
    const int type = dbus_message_iter_get_arg_type(value);
    const char* str;

    if (type == DBUS_TYPE_STRING) {
        dbus_message_iter_get_basic(value, &str);
        shannon_pdn_info_add(data, key, str);
    } else if (type == DBUS_TYPE_ARRAY) {
        DBusMessageIter array;

        dbus_message_iter_recurse(value, &array);
        while (dbus_message_iter_get_arg_type(&array) == DBUS_TYPE_STRING) {
            dbus_message_iter_get_basic(&array, &str);
            shannon_pdn_info_add(data, key, str);
            dbus_message_iter_next(&array);
        }
    }
}

static void properties_entry(const char* key, DBusMessageIter* value, void* data)
{
    if (!strcmp(key, "Settings") || !strcmp(key, "IPv6.Settings")) {
        foreach_dict(value, settings_entry, data);
    }
}

static gboolean shannon_pdn_poll(gpointer data)
{
    ShannonPdn* self = data;

    self->timer = 0;
    shannon_pdn_get_properties(self);
    return G_SOURCE_REMOVE;
}

static void got_properties(DBusPendingCall* call, void* data)
{
    ShannonPdn* self = data;
    DBusMessage* reply = shannon_pdn_reply(self);
    ShannonPdnInfo info;
    DBusMessageIter it;

    if (!reply) return;
    memset(&info, 0, sizeof(info));
    if (dbus_message_iter_init(reply, &it)) {
        foreach_dict(&it, properties_entry, &info);
    }
    dbus_message_unref(reply);

    if ((info.has4 || info.has6) && (info.npcscf4 || info.npcscf6)) {
        shannon_pdn_done(self, &info);
    } else if (self->query) {
        shannon_pdn_done(self, NULL);
    } else if (++self->polls < MAX_POLLS) {
        self->timer = g_timeout_add(POLL_MS, shannon_pdn_poll, self);
    } else {
        shannon_pdn_fail(self, "no address or P-CSCF");
    }
}

static void shannon_pdn_get_properties(ShannonPdn* self)
{
    shannon_pdn_call(self, dbus_message_new_method_call(OFONO_SERVICE,
        self->context, OFONO_CONNECTION_CONTEXT_INTERFACE, "GetProperties"),
        CALL_TIMEOUT_MS, got_properties);
}

static void activated(DBusPendingCall* call, void* data)
{
    ShannonPdn* self = data;
    DBusMessage* reply = shannon_pdn_reply(self);

    if (reply) {
        dbus_message_unref(reply);
        shannon_pdn_get_properties(self);
    }
}

static void shannon_pdn_set_active(ShannonPdn* self)
{
    DBusMessage* msg = dbus_message_new_method_call(OFONO_SERVICE,
        self->context, OFONO_CONNECTION_CONTEXT_INTERFACE, "SetProperty");
    DBusMessageIter it, var;
    const char* name = "Active";
    const dbus_bool_t on = TRUE;

    dbus_message_iter_init_append(msg, &it);
    dbus_message_iter_append_basic(&it, DBUS_TYPE_STRING, &name);
    dbus_message_iter_open_container(&it, DBUS_TYPE_VARIANT,
        DBUS_TYPE_BOOLEAN_AS_STRING, &var);
    dbus_message_iter_append_basic(&var, DBUS_TYPE_BOOLEAN, &on);
    dbus_message_iter_close_container(&it, &var);
    ofono_info("shannon: activating %s", self->context);
    shannon_pdn_call(self, msg, ACTIVATE_TIMEOUT_MS, activated);
}

typedef struct context_scan {
    gboolean ims, active;
} ContextScan;

static void context_entry(const char* key, DBusMessageIter* value, void* data)
{
    ContextScan* scan = data;
    const int type = dbus_message_iter_get_arg_type(value);

    if (!strcmp(key, "Type") && type == DBUS_TYPE_STRING) {
        const char* str;

        dbus_message_iter_get_basic(value, &str);
        scan->ims = !strcmp(str, "ims");
    } else if (!strcmp(key, "Active") && type == DBUS_TYPE_BOOLEAN) {
        dbus_bool_t on;

        dbus_message_iter_get_basic(value, &on);
        scan->active = on;
    }
}

static void got_contexts(DBusPendingCall* call, void* data)
{
    ShannonPdn* self = data;
    DBusMessage* reply = shannon_pdn_reply(self);
    DBusMessageIter it, array;

    if (!reply) return;
    /* a(oa{sv}) */
    if (dbus_message_iter_init(reply, &it) &&
        dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_ARRAY) {
        dbus_message_iter_recurse(&it, &array);
        while (!self->context &&
            dbus_message_iter_get_arg_type(&array) == DBUS_TYPE_STRUCT) {
            DBusMessageIter entry;
            const char* path;
            ContextScan scan = { FALSE, FALSE };

            dbus_message_iter_recurse(&array, &entry);
            dbus_message_iter_get_basic(&entry, &path);
            dbus_message_iter_next(&entry);
            foreach_dict(&entry, context_entry, &scan);
            if (scan.ims) {
                self->context = g_strdup(path);
                self->active = scan.active;
            }
            dbus_message_iter_next(&array);
        }
    }
    dbus_message_unref(reply);

    if (!self->context) {
        shannon_pdn_fail(self, "not configured in ofono");
    } else if (self->query && !self->active) {
        shannon_pdn_done(self, NULL);
    } else if (self->active) {
        shannon_pdn_get_properties(self);
    } else {
        shannon_pdn_set_active(self);
    }
}

/* Runs from the main loop, so the caller always gets the handle first */
static gboolean shannon_pdn_start(gpointer data)
{
    ShannonPdn* self = data;

    self->timer = 0;
    shannon_pdn_call(self, dbus_message_new_method_call(OFONO_SERVICE,
        self->modem, OFONO_CONNECTION_MANAGER_INTERFACE, "GetContexts"),
        CALL_TIMEOUT_MS, got_contexts);
    return G_SOURCE_REMOVE;
}

ShannonPdn* shannon_pdn_activate(const char* modem_path, ShannonPdnFunc func,
    void* user_data)
{
    ShannonPdn* self = g_new0(ShannonPdn, 1);

    self->modem = g_strdup(modem_path);
    self->func = func;
    self->user_data = user_data;
    self->timer = g_idle_add(shannon_pdn_start, self);
    return self;
}

ShannonPdn* shannon_pdn_query(const char* modem_path, ShannonPdnFunc func,
    void* user_data)
{
    ShannonPdn* self = shannon_pdn_activate(modem_path, func, user_data);

    self->query = TRUE;
    return self;
}

gboolean shannon_pdn_same_address(const ShannonPdnInfo* a,
    const ShannonPdnInfo* b)
{
    return a->has4 == b->has4 && a->has6 == b->has6 &&
        (!a->has4 || !memcmp(a->ip4, b->ip4, sizeof(a->ip4))) &&
        (!a->has6 || !memcmp(a->ip6, b->ip6, sizeof(a->ip6)));
}

/*==========================================================================*
 * Watch. ofono's own signals, received back through the bus.
 *==========================================================================*/

#define WATCH_RULE(interface) "type='signal',sender='" OFONO_SERVICE \
    "',interface='" interface "',member='PropertyChanged'"
#define CONTEXT_RULE WATCH_RULE(OFONO_CONNECTION_CONTEXT_INTERFACE)
#define IMS_INTERFACE OFONO_SERVICE ".IpMultimediaSystem"
#define IMS_RULE WATCH_RULE(IMS_INTERFACE)

struct shannon_pdn_watch {
    char* modem;
    char* prefix;
    ShannonPdnWatchFunc func;
    ShannonSwitchFunc sw;
    void* user_data;
};

static DBusHandlerResult shannon_pdn_watch_filter(DBusConnection* conn,
    DBusMessage* msg, void* data)
{
    ShannonPdnWatch* self = data;
    const char* name = NULL;

    if (dbus_message_is_signal(msg, OFONO_CONNECTION_CONTEXT_INTERFACE,
        "PropertyChanged") && dbus_message_get_path(msg) &&
        g_str_has_prefix(dbus_message_get_path(msg), self->prefix)) {
        DBusMessageIter it;

        if (dbus_message_iter_init(msg, &it) &&
            dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_STRING) {
            dbus_message_iter_get_basic(&it, &name);
        }
        if (name && (!strcmp(name, "Active") || !strcmp(name, "Settings") ||
            !strcmp(name, "IPv6.Settings"))) {
            self->func(self->user_data);
        }
    } else if (dbus_message_is_signal(msg, IMS_INTERFACE,
        "PropertyChanged") && !g_strcmp0(dbus_message_get_path(msg),
        self->modem)) {
        DBusMessageIter it, var;

        if (dbus_message_iter_init(msg, &it) &&
            dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_STRING) {
            dbus_message_iter_get_basic(&it, &name);
            if (!strcmp(name, "Registration") &&
                dbus_message_iter_next(&it) &&
                dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_VARIANT) {
                dbus_message_iter_recurse(&it, &var);
                if (dbus_message_iter_get_arg_type(&var) == DBUS_TYPE_STRING) {
                    const char* value;

                    dbus_message_iter_get_basic(&var, &value);
                    /*
                     * The switch sets "auto" or "disabled". ofono also
                     * reports a stored "enabled" at every start; that one
                     * comes from felix-ims-ctl and starts nothing.
                     */
                    if (!strcmp(value, "auto")) {
                        self->sw(TRUE, self->user_data);
                    } else if (!strcmp(value, "disabled")) {
                        self->sw(FALSE, self->user_data);
                    }
                }
            }
        }
    }
    return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
}

ShannonPdnWatch* shannon_pdn_watch_new(const char* modem_path,
    ShannonPdnWatchFunc func, ShannonSwitchFunc sw, void* user_data)
{
    DBusConnection* conn = ofono_dbus_get_connection();
    ShannonPdnWatch* self;

    if (!conn) return NULL;
    self = g_new0(ShannonPdnWatch, 1);
    self->modem = g_strdup(modem_path);
    self->prefix = g_strconcat(modem_path, "/context", NULL);
    self->func = func;
    self->sw = sw;
    self->user_data = user_data;
    if (!dbus_connection_add_filter(conn, shannon_pdn_watch_filter, self,
        NULL)) {
        g_free(self->modem);
        g_free(self->prefix);
        g_free(self);
        return NULL;
    }
    /* No DBusError: doesn't block */
    dbus_bus_add_match(conn, CONTEXT_RULE, NULL);
    dbus_bus_add_match(conn, IMS_RULE, NULL);
    return self;
}

void shannon_pdn_watch_free(ShannonPdnWatch* self)
{
    DBusConnection* conn = ofono_dbus_get_connection();

    if (!self) return;
    if (conn) {
        dbus_bus_remove_match(conn, CONTEXT_RULE, NULL);
        dbus_bus_remove_match(conn, IMS_RULE, NULL);
        dbus_connection_remove_filter(conn, shannon_pdn_watch_filter, self);
    }
    g_free(self->modem);
    g_free(self->prefix);
    g_free(self);
}
