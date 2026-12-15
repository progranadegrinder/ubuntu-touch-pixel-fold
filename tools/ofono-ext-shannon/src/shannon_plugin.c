/*
 * ofono-binder-plugin extension for Samsung Shannon modems (Tensor Pixels).
 *
 * Selected in the slot section of the binder plugin configuration:
 *
 *   extPlugin = shannon:flag=/run/ofono-ims;step=1000
 *
 *   flag  refuse to register to IMS unless this file exists (default: none)
 *   step  pause between the start-up messages, in ms (default: 1000)
 *   path  D-Bus path of the modem (default: the one ofono uses)
 */
#include "shannon_call.h"
#include "shannon_ims.h"
#include "shannon_sms.h"

#include <binder_ext_plugin_impl.h>
#include <binder_ext_slot_impl.h>
#include <radio_instance.h>

#include <ofono/log.h>
#include <ofono/plugin.h>

#include <stdlib.h>

#define PLUGIN_NAME "shannon"
#define DEFAULT_STEP_MS 1000

/* Slot */

typedef struct shannon_slot {
    BinderExtSlot parent;
    BinderExtIms* ims;
    BinderExtCall* call;
    BinderExtSms* sms;
} ShannonSlot;

typedef BinderExtSlotClass ShannonSlotClass;

GType shannon_slot_get_type(void);
G_DEFINE_TYPE(ShannonSlot, shannon_slot, BINDER_EXT_TYPE_SLOT)
#define SHANNON_SLOT(obj) G_TYPE_CHECK_INSTANCE_CAST(obj, \
    shannon_slot_get_type(), ShannonSlot)

static void shannon_slot_indication(int msg, const guint8* data, gsize len,
    void* user_data)
{
    ShannonSlot* self = SHANNON_SLOT(user_data);

    shannon_call_indication(self->call, msg, data, len);
    shannon_sms_indication(self->sms, msg, data, len);
}

static gpointer shannon_slot_get_interface(BinderExtSlot* slot, GType type)
{
    ShannonSlot* self = SHANNON_SLOT(slot);

    if (type == BINDER_EXT_TYPE_IMS) return self->ims;
    if (type == BINDER_EXT_TYPE_CALL) return self->call;
    if (type == BINDER_EXT_TYPE_SMS) return self->sms;
    return BINDER_EXT_SLOT_CLASS(shannon_slot_parent_class)->
        get_interface(slot, type);
}

static void shannon_slot_shutdown(BinderExtSlot* slot)
{
    /* Also ends the calls */
    shannon_ims_shutdown(SHANNON_SLOT(slot)->ims);
    BINDER_EXT_SLOT_CLASS(shannon_slot_parent_class)->shutdown(slot);
}

static void shannon_slot_finalize(GObject* object)
{
    ShannonSlot* self = SHANNON_SLOT(object);

    /* Someone else may still hold references to these */
    shannon_ims_shutdown(self->ims);
    shannon_ims_set_listener(self->ims, NULL, NULL);
    binder_ext_call_unref(self->call);
    binder_ext_sms_unref(self->sms);
    binder_ext_ims_unref(self->ims);
    G_OBJECT_CLASS(shannon_slot_parent_class)->finalize(object);
}

static void shannon_slot_init(ShannonSlot* self)
{
}

static void shannon_slot_class_init(ShannonSlotClass* klass)
{
    klass->get_interface = shannon_slot_get_interface;
    klass->shutdown = shannon_slot_shutdown;
    G_OBJECT_CLASS(klass)->finalize = shannon_slot_finalize;
}

/* Plugin */

typedef BinderExtPlugin ShannonPlugin;
typedef BinderExtPluginClass ShannonPluginClass;

GType shannon_plugin_get_type(void);
G_DEFINE_TYPE(ShannonPlugin, shannon_plugin, BINDER_EXT_TYPE_PLUGIN)

static BinderExtSlot* shannon_plugin_new_slot(BinderExtPlugin* plugin,
    RadioInstance* radio, GHashTable* params)
{
    const char* path = params ? g_hash_table_lookup(params, "path") : NULL;
    const char* step = params ? g_hash_table_lookup(params, "step") : NULL;
    ShannonSlot* slot = g_object_new(shannon_slot_get_type(), NULL);
    ShannonImsConfig config;

    config.modem_path = path ? path : radio->modem;
    config.slot = radio->slot_index;
    config.flag_file = params ? g_hash_table_lookup(params, "flag") : NULL;
    config.step_ms = step ? atoi(step) : DEFAULT_STEP_MS;
    slot->ims = shannon_ims_new(&config);
    slot->call = shannon_call_new(slot->ims);
    slot->sms = shannon_sms_new(slot->ims);
    shannon_ims_set_listener(slot->ims, shannon_slot_indication, slot);
    ofono_info("shannon: IMS extension for %s, slot %u%s%s",
        config.modem_path, config.slot, config.flag_file ? ", needs " : "",
        config.flag_file ? config.flag_file : "");
    return BINDER_EXT_SLOT(slot);
}

static void shannon_plugin_init(ShannonPlugin* self)
{
}

static void shannon_plugin_class_init(ShannonPluginClass* klass)
{
    klass->plugin_name = PLUGIN_NAME;
    klass->new_slot = shannon_plugin_new_slot;
}

static int shannon_init(void)
{
    BinderExtPlugin* plugin = g_object_new(shannon_plugin_get_type(), NULL);

    binder_ext_plugin_register(plugin);
    binder_ext_plugin_unref(plugin);
    return 0;
}

static void shannon_exit(void)
{
    binder_ext_plugin_unregister(PLUGIN_NAME);
}

/* High priority: registered before the binder plugin reads its config */
OFONO_PLUGIN_DEFINE(shannon, "Samsung Shannon IMS extension", "0.4",
    OFONO_PLUGIN_PRIORITY_HIGH, shannon_init, shannon_exit)
