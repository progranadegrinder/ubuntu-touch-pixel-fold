#include "shannon_client.h"
#include "fake.h"
Fake fake; int fake_reg_status; gboolean fake_no_reg;
struct shannon_client { ShannonIndicationFunc ind; ShannonLostFunc lost; void* u; guint last; GHashTable* p; };
static ShannonClient* cur;
typedef struct { guint id; int msg; ShannonResponseFunc f; void* u; } R;
void fake_indicate(int msg,const void*d,gsize n){ g_assert(cur); cur->ind(msg,d,n,cur->u); }
void fake_die(void){ g_assert(cur); cur->lost(cur->u); }
static gboolean answer(gpointer d){ R* r=d; if(cur&&g_hash_table_remove(cur->p,GUINT_TO_POINTER(r->id))){
    int msg=r->msg; if(r->f) r->f(msg==fake.fail_msg?1:0,r->u);
    if(msg==105&&!fake_no_reg){ guint8 b[14]={0}; b[0]=fake_reg_status?1:2; b[1]=3; b[6]=fake_reg_status; fake_indicate(3012,b,14);}
    if(msg==138&&cur){ guint8 b[14]={1,3}; fake_indicate(3012,b,14);} }
  return G_SOURCE_REMOVE; }
ShannonClient* shannon_client_new(guint s,ShannonIndicationFunc i,ShannonLostFunc l,void*u){ ShannonClient*c=g_new0(ShannonClient,1); c->ind=i;c->lost=l;c->u=u;c->p=g_hash_table_new(NULL,NULL); g_assert(!cur); cur=c; fake.clients++; return c; }
void shannon_client_free(ShannonClient*c){ if(c){ g_assert(c==cur); cur=NULL; g_hash_table_destroy(c->p); g_free(c); fake.clients--; } }
guint shannon_client_send(ShannonClient*c,int msg,GBytes*p,ShannonResponseFunc f,void*u){ R*r=g_new0(R,1); r->id=++c->last;r->msg=msg;r->f=f;r->u=u; g_hash_table_add(c->p,GUINT_TO_POINTER(r->id)); g_array_append_val(fake.sent,msg); g_ptr_array_add(fake.payloads,p); g_timeout_add_full(0,5,answer,r,g_free); return r->id; }
void shannon_client_cancel(ShannonClient*c,guint id){ if(c&&id) g_hash_table_remove(c->p,GUINT_TO_POINTER(id)); }
