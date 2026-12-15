#include <binder_ext_plugin.h>
#include <binder_ext_slot.h>
#include <binder_ext_ims.h>
#include <binder_ext_call.h>
#include <radio_instance.h>
#include <ofono/plugin.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdarg.h>
void ofono_info(const char*f,...){ va_list a; va_start(a,f); vprintf(f,a); puts(""); va_end(a);} void ofono_warn(const char*f,...){} void ofono_error(const char*f,...){} void ofono_dbg(const struct ofono_debug_desc*d,const char*f,...){} void* ofono_dbus_get_connection(void){return NULL;} static long w[16]; void* ofono_watch_new(const char*p){return w;} void ofono_watch_unref(void*p){} unsigned long ofono_watch_add_online_changed_handler(void*a,void*b,void*c){return 1;} unsigned long ofono_watch_add_reg_tech_changed_handler(void*a,void*b,void*c){return 2;} void ofono_watch_remove_handlers(void*a,void*b,int n){}
int main(int c,char**v){ void*h=dlopen(v[1],RTLD_NOW); if(!h){puts(dlerror());return 1;} struct ofono_plugin_desc*d=dlsym(h,"ofono_plugin_desc"); g_assert(d&&!d->init()); BinderExtPlugin*p=binder_ext_plugin_get("shannon"); g_assert(p); RadioInstance r={0}; r.modem="/ril_0"; GHashTable*t=g_hash_table_new(g_str_hash,g_str_equal); g_hash_table_insert(t,"flag","/nonexistent"); BinderExtSlot*s=binder_ext_slot_new(p,&r,t); BinderExtIms*i=binder_ext_slot_get_interface(s,BINDER_EXT_TYPE_IMS); g_assert(i&&binder_ext_slot_get_interface(s,BINDER_EXT_TYPE_CALL)); g_assert(!binder_ext_ims_set_registration(i,BINDER_EXT_IMS_REGISTRATION_ON,NULL,NULL,NULL)); binder_ext_slot_drop(s); d->exit(); g_assert(!binder_ext_plugin_get("shannon")); printf("LOAD ok, plugin %s priority %d\n",d->name,d->priority); return 0; }
