#include "shannon_pdn.h"
#include "fake.h"
#include <string.h>
gboolean fake_pdn_ok=TRUE; int fake_ip=1; static ShannonPdnWatchFunc wf; static void* wu; static ShannonSwitchFunc wsw;
void fake_switch(gboolean on){ g_assert(wsw); wsw(on,wu); }
struct ofono_watch fake_watch={.online=TRUE,.reg_tech=7}; static ofono_watch_cb_t wcb; static void* wcu; static int wn;
void fake_context(void){ g_assert(wf); wf(wu); } void fake_radio(gboolean on,int tech){ fake_watch.online=on; fake_watch.reg_tech=tech; g_assert(wcb); wcb(&fake_watch,wcu); }
struct ofono_watch* ofono_watch_new(const char*p){ return &fake_watch; } void ofono_watch_unref(struct ofono_watch*w){}
unsigned long ofono_watch_add_online_changed_handler(struct ofono_watch*w,ofono_watch_cb_t c,void*u){ wcb=c;wcu=u;wn++; return 1; } unsigned long ofono_watch_add_reg_tech_changed_handler(struct ofono_watch*w,ofono_watch_cb_t c,void*u){ wn++; return 2; }
void ofono_watch_remove_handlers(struct ofono_watch*w,unsigned long*i,unsigned int n){ g_assert(n==2&&i[0]==1&&i[1]==2); wn-=n; g_assert(!wn); wcb=NULL; }
ShannonPdnWatch* shannon_pdn_watch_new(const char*m,ShannonPdnWatchFunc f,ShannonSwitchFunc s,void*u){ g_assert(!wf); wf=f;wsw=s;wu=u; return (void*)&wf; } void shannon_pdn_watch_free(ShannonPdnWatch*w){ g_assert(w==(void*)&wf); wf=NULL; }
gboolean shannon_pdn_same_address(const ShannonPdnInfo*a,const ShannonPdnInfo*b){ return !memcmp(a->ip4,b->ip4,4); }
ShannonPdn* shannon_pdn_query(const char*m,ShannonPdnFunc f,void*u){ return shannon_pdn_activate(m,f,u); }
struct shannon_pdn { ShannonPdnFunc f; void*u; guint t; };
static gboolean done(gpointer d){ ShannonPdn*p=d; ShannonPdn c=*p; ShannonPdnInfo i={0}; g_free(p); i.has4=TRUE; i.ip4[0]=192;i.ip4[2]=2;i.ip4[3]=fake_ip; i.npcscf4=1; i.pcscf4[0][0]=192;i.pcscf4[0][2]=2;i.pcscf4[0][3]=2; c.f(fake_pdn_ok?&i:NULL,c.u); return G_SOURCE_REMOVE; }
ShannonPdn* shannon_pdn_activate(const char*m,ShannonPdnFunc f,void*u){ ShannonPdn*p=g_new0(ShannonPdn,1); g_assert_cmpstr(m,==,"/ril_0"); p->f=f;p->u=u;p->t=g_timeout_add(5,done,p); return p; }
void shannon_pdn_cancel(ShannonPdn*p){ if(p){ g_source_remove(p->t); g_free(p);} }
