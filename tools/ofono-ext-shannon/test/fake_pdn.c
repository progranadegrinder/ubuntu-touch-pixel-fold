#include "shannon_pdn.h"
#include "fake.h"
gboolean fake_pdn_ok=TRUE;
struct shannon_pdn { ShannonPdnFunc f; void*u; guint t; };
static gboolean done(gpointer d){ ShannonPdn*p=d; ShannonPdn c=*p; ShannonPdnInfo i={0}; g_free(p); i.has4=TRUE; i.ip4[0]=192;i.ip4[2]=2;i.ip4[3]=1; i.npcscf4=1; i.pcscf4[0][0]=192;i.pcscf4[0][2]=2;i.pcscf4[0][3]=2; c.f(fake_pdn_ok?&i:NULL,c.u); return G_SOURCE_REMOVE; }
ShannonPdn* shannon_pdn_activate(const char*m,ShannonPdnFunc f,void*u){ ShannonPdn*p=g_new0(ShannonPdn,1); g_assert_cmpstr(m,==,"/ril_0"); p->f=f;p->u=u;p->t=g_timeout_add(5,done,p); return p; }
void shannon_pdn_cancel(ShannonPdn*p){ if(p){ g_source_remove(p->t); g_free(p);} }
