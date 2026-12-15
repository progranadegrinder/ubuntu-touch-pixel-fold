/* shannon_pdn_watch: ofono must receive its own signals; and shannon_pdn_query against fake_ofono.py */
#include "shannon_pdn.h"
#include <dbus/dbus.h>
#include <stdio.h>
#include <string.h>
static DBusConnection* conn; static int hits, finished; static gboolean up;
DBusConnection* ofono_dbus_get_connection(void){ return conn; }
void ofono_info(const char*f,...){} void ofono_warn(const char*f,...){} void ofono_error(const char*f,...){} void ofono_dbg(const void*d,const char*f,...){}
static void hit(void*u){ hits++; }
static int swon=-1; static void sw(gboolean on,void*u){ swon=on; }
static void emits(const char*path,const char*val){ DBusMessage*m=dbus_message_new_signal(path,"org.ofono.IpMultimediaSystem","PropertyChanged"); DBusMessageIter i,v; const char*p="Registration"; dbus_message_iter_init_append(m,&i); dbus_message_iter_append_basic(&i,'s',&p); dbus_message_iter_open_container(&i,'v',"s",&v); dbus_message_iter_append_basic(&v,'s',&val); dbus_message_iter_close_container(&i,&v); dbus_connection_send(conn,m,NULL); dbus_message_unref(m); for(int n=0;n<20;n++) dbus_connection_read_write_dispatch(conn,10); }
static void done(const ShannonPdnInfo*i,void*u){ finished=1; up=i!=NULL; }
static void spin(int n){ while(n--){ dbus_connection_read_write_dispatch(conn,10); g_main_context_iteration(NULL,0);} }
static void emit(const char*path,const char*prop){ DBusMessage*m=dbus_message_new_signal(path,"org.ofono.ConnectionContext","PropertyChanged"); DBusMessageIter i,v; dbus_bool_t b=FALSE; dbus_message_iter_init_append(m,&i); dbus_message_iter_append_basic(&i,'s',&prop); dbus_message_iter_open_container(&i,'v',"b",&v); dbus_message_iter_append_basic(&v,'b',&b); dbus_message_iter_close_container(&i,&v); dbus_connection_send(conn,m,NULL); dbus_message_unref(m); spin(20); }
int main(int c,char**a){ ShannonPdnWatch*w; conn=dbus_bus_get(DBUS_BUS_SESSION,NULL); g_assert(conn);
  if(c>1){ shannon_pdn_query("/ril_0",done,NULL); spin(150); g_assert(finished); printf("QUERY %s\n",up?"up":"down"); return 0; }
  g_assert(dbus_bus_request_name(conn,"org.ofono",0,NULL)==1); w=shannon_pdn_watch_new("/ril_0",hit,sw,NULL); g_assert(w); spin(10);
  emit("/ril_0/context3","Active"); g_assert_cmpint(hits,==,1); emit("/ril_0/context3","IPv6.Settings"); g_assert_cmpint(hits,==,2); emit("/ril_1/context3","Active"); emit("/ril_0/context3","Name"); g_assert_cmpint(hits,==,2);
  emits("/ril_1","disabled"); g_assert(swon==-1); emits("/ril_0","enabled"); g_assert(swon==-1); emits("/ril_0","disabled"); g_assert(swon==0); emits("/ril_0","auto"); g_assert(swon==1); g_assert_cmpint(hits,==,2);
  shannon_pdn_watch_free(w); emit("/ril_0/context3","Active"); g_assert_cmpint(hits,==,2); puts("WATCH ok"); return 0; }
