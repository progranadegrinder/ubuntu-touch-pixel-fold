#include "shannon_pdn.h"
#include <dbus/dbus.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
static DBusConnection* conn;
DBusConnection* ofono_dbus_get_connection(void){ return conn; }
static void v(const char*f,va_list a){ vprintf(f,a); putchar('\n'); }
#define L(n) void n(const char*f,...){ va_list a; va_start(a,f); v(f,a); va_end(a);}
L(ofono_info) L(ofono_warn) L(ofono_error)
void ofono_dbg(const void*d,const char*f,...){}
static int finished;
static void done(const ShannonPdnInfo*i,void*u){ finished=1; if(!i) puts("RESULT none"); else printf("RESULT ip4 %d.%d ip6 %02x%02x cscf4 %u cscf6 %u dns4 %u second %d\n",i->ip4[0],i->ip4[3],i->ip6[0],i->ip6[15],i->npcscf4,i->npcscf6,i->ndns4,i->pcscf4[1][3]); }
int main(int c,char**a){ DBusError e; ShannonPdn*p; int n=0; dbus_error_init(&e); conn=dbus_bus_get(DBUS_BUS_SESSION,&e); g_assert(conn);
  p=shannon_pdn_activate("/ril_0",done,NULL); if(c>1){ while(n++<atoi(a[1])){ dbus_connection_read_write_dispatch(conn,5); g_main_context_iteration(NULL,0);} shannon_pdn_cancel(p); n=0; while(n++<60){dbus_connection_read_write_dispatch(conn,5); g_main_context_iteration(NULL,0);} puts(finished?"CANCEL BAD":"CANCEL ok"); return 0; }
  while(!finished){ dbus_connection_read_write_dispatch(conn,20); g_main_context_iteration(NULL,0);} dbus_connection_unref(conn); return 0; }
