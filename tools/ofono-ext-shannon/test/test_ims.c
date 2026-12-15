/* State machine of shannon_ims.c with a fake modem and a fake IMS context */
#include "shannon_call.h"
#include "shannon_ims.h"
#include "shannon_sms.h"
#include "fake.h"
#include <glib/gstdio.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
void ofono_info(const char*f,...){} void ofono_warn(const char*f,...){} void ofono_error(const char*f,...){}
void ofono_dbg(const void*d,const char*f,...){}
#define ON BINDER_EXT_IMS_REGISTRATION_ON
#define OFF BINDER_EXT_IMS_REGISTRATION_OFF
static int completes, destroys, result, changes;
static void complete(BinderExtIms*i,BINDER_EXT_IMS_RESULT r,void*d){ completes++; result=r; }
static void destroy(void*d){ destroys++; }
static void changed(BinderExtIms*i,void*d){ changes++; }
static gboolean stop(gpointer l){ g_main_loop_quit(l); return G_SOURCE_REMOVE; }
static void run(guint ms){ GMainLoop*l=g_main_loop_new(NULL,0); g_timeout_add(ms,stop,l); g_main_loop_run(l); g_main_loop_unref(l); }
static void sent(int n,...){ va_list v; int i; va_start(v,n); g_assert_cmpint(fake.sent->len,==,n); for(i=0;i<n;i++) g_assert_cmpint(g_array_index(fake.sent,int,i),==,va_arg(v,int)); va_end(v); g_array_set_size(fake.sent,0); }
static void reset(void){ completes=destroys=changes=0; result=-1; fake.fail_msg=0; fake_pdn_ok=TRUE; fake_reg_status=0; fake_no_reg=FALSE; if(fake.payloads) g_ptr_array_unref(fake.payloads); if(fake.sent) g_array_unref(fake.sent); fake.payloads=g_ptr_array_new_with_free_func((GDestroyNotify)g_bytes_unref); fake.sent=g_array_new(0,0,sizeof(int)); }
static BinderExtIms* mk(const char*flag){ ShannonImsConfig c={"/ril_0",0,flag,1}; BinderExtIms*i=shannon_ims_new(&c); reset(); binder_ext_ims_add_state_handler(i,changed,NULL); return i; }
static guint reg(BinderExtIms*i,int on){ return binder_ext_ims_set_registration(i,on,complete,destroy,NULL); }
#define STATE(i,s) g_assert_cmpint(binder_ext_ims_get_state(i),==,BINDER_EXT_IMS_STATE_##s)
static void t_ok(void){ BinderExtIms*i=mk(NULL); guint8 b[14]={1,3};
  g_assert(reg(i,ON)); STATE(i,REGISTERING); g_assert(!reg(i,ON)); run(150);
  STATE(i,REGISTERED); g_assert(completes==1&&destroys==1&&result==0); sent(7,138,45,137,104,104,105,48); g_assert_cmpint(changes,==,2);
  fake_indicate(3012,b,14); STATE(i,NOT_REGISTERED); b[0]=2; fake_indicate(3012,b,14); STATE(i,REGISTERED); sent(2,48,48);
  g_assert(reg(i,ON)); run(20); g_assert(completes==2&&result==0); sent(0);
  fake_indicate(3010,b,14); fake_indicate(3016,b,14); fake_indicate(3012,b,3);
  g_assert(reg(i,OFF)); STATE(i,NOT_REGISTERED); run(50); g_assert(completes==3&&destroys==3&&result==0); sent(3,48,138,45); g_assert_cmpint(fake.clients,==,1);
  run(3100); g_assert_cmpint(fake.clients,==,0);
  g_assert(reg(i,ON)); run(150); STATE(i,REGISTERED); sent(7,138,45,137,104,104,105,48);
  fake_die(); STATE(i,NOT_REGISTERED); g_assert_cmpint(fake.clients,==,0); g_assert(reg(i,ON)); run(150); STATE(i,REGISTERED);
  g_array_set_size(fake.sent,0); shannon_ims_shutdown(i); sent(3,48,138,45); g_assert_cmpint(fake.clients,==,0); binder_ext_ims_unref(i); }
static void t_fail(void){ BinderExtIms*i=mk(NULL); fake_reg_status=5; reg(i,ON); run(150); STATE(i,NOT_REGISTERED); g_assert(completes==1&&destroys==1&&result==1); sent(9,138,45,137,104,104,105,48,138,45);
  reset(); fake.fail_msg=137; reg(i,ON); run(150); STATE(i,NOT_REGISTERED); g_assert(completes==1&&result==1); sent(6,138,45,137,48,138,45);
  reset(); fake.fail_msg=138; reg(i,ON); run(150); STATE(i,REGISTERED); g_assert(result==0);
  reg(i,OFF); run(20); reset(); fake_pdn_ok=FALSE; reg(i,ON); run(50); STATE(i,NOT_REGISTERED); g_assert(result==1&&destroys==1); sent(0); binder_ext_ims_unref(i); g_assert_cmpint(fake.clients,==,0);}
static void t_cancel(void){ BinderExtIms*i=mk(NULL); guint id; int k; for(k=1;k<40;k+=3){ reset(); id=reg(i,ON); g_assert(id); run(k); binder_ext_ims_cancel(i,id); g_assert_cmpint(destroys,==,1); run(30); g_assert_cmpint(destroys,==,1); }
  reset(); fake_no_reg=TRUE; id=reg(i,ON); run(80); STATE(i,REGISTERING); binder_ext_ims_cancel(i,id); STATE(i,NOT_REGISTERED); g_assert(!completes&&destroys==1); id=reg(i,ON); binder_ext_ims_unref(i); g_assert(destroys==2&&!completes); run(50); g_assert_cmpint(fake.clients,==,0); }
static void t_flag(void){ BinderExtIms*i=mk("/tmp/ext-flag"); g_unlink("/tmp/ext-flag"); g_assert(!reg(i,ON)); STATE(i,NOT_REGISTERED); g_assert(!destroys); g_file_set_contents("/tmp/ext-flag","",0,NULL); g_assert(reg(i,ON)); run(150); STATE(i,REGISTERED); g_unlink("/tmp/ext-flag"); g_assert(reg(i,OFF)); run(20); STATE(i,NOT_REGISTERED); binder_ext_ims_unref(i);}
static void t_dump(void){ BinderExtIms*i=mk(NULL); guint k; FILE*f=fopen("/tmp/ext-msgs","w"); reg(i,ON); run(150); for(k=0;k<6;k++){ gsize n,j; const guint8*d=g_bytes_get_data(fake.payloads->pdata[k],&n); fprintf(f,"%d:",g_array_index(fake.sent,int,k)); for(j=0;j<n;j++) fprintf(f,"%02x",d[j]); fputc('\n',f);} fclose(f); binder_ext_ims_unref(i);}
/* Calls and SMS */
static void t_switch(void){ /* can't be created, like on the phone */ const char*f="/nonexistent/flag"; BinderExtIms*i; i=mk(f); fake_radio(TRUE,7); g_assert(!reg(i,ON));
  fake_switch(TRUE); run(700); STATE(i,REGISTERED); sent(7,138,45,137,104,104,105,48);
  fake_switch(TRUE); run(700); sent(0);
  fake_switch(FALSE); STATE(i,NOT_REGISTERED); g_assert(!reg(i,ON)); sent(3,48,138,45); reg(i,OFF); run(20); sent(0);
  /* off while it tries to come back */ fake_switch(TRUE); run(700); fake_radio(FALSE,-1); STATE(i,NOT_REGISTERED); fake_switch(FALSE); g_array_set_size(fake.sent,0); fake_radio(TRUE,7); run(5200); sent(0); STATE(i,NOT_REGISTERED);
  /* off and on at once: ofono's calls come first, the signals later */ fake_switch(TRUE); run(700); reg(i,OFF); run(20); g_assert(reg(i,ON)); run(10); fake_switch(FALSE); fake_switch(TRUE); run(800); STATE(i,REGISTERED); g_assert_cmpint(completes,==,destroys);
  /* on without success: keeps trying */ fake_switch(FALSE); fake_pdn_ok=FALSE; fake_switch(TRUE); run(700); STATE(i,NOT_REGISTERED); fake_pdn_ok=TRUE; run(10200); STATE(i,REGISTERED);
  binder_ext_ims_unref(i); }
typedef struct { BinderExtIms*i; BinderExtCall*c; BinderExtSms*s; } All;
static int ncomplete, ndestroy, nresult, nchanged, ndisc, discreason; static guint discid;
static void ccomplete(BinderExtCall*c,BINDER_EXT_CALL_RESULT r,void*d){ ncomplete++; nresult=r; }
static void cdestroy(void*d){ ndestroy++; }
static void cchanged(BinderExtCall*c,void*d){ nchanged++; }
static void cdisc(BinderExtCall*c,guint id,BINDER_EXT_CALL_DISCONNECT_REASON r,void*d){ ndisc++; discid=id; discreason=r; }
static void ind(int m,const guint8*d,gsize n,void*u){ All*a=u; shannon_call_indication(a->c,m,d,n); shannon_sms_indication(a->s,m,d,n); }
static All start(void){ static All a; a.i=mk(NULL); a.c=shannon_call_new(a.i); a.s=shannon_sms_new(a.i); shannon_ims_set_listener(a.i,ind,&a);
  binder_ext_call_add_calls_changed_handler(a.c,cchanged,NULL); binder_ext_call_add_disconnect_handler(a.c,cdisc,NULL);
  reg(a.i,ON); run(150); STATE(a.i,REGISTERED); g_array_set_size(fake.sent,0); ncomplete=ndestroy=nchanged=ndisc=0; return a; }
static void finish(All*a){ binder_ext_ims_unref(g_object_ref(a->i)); shannon_ims_shutdown(a->i); shannon_ims_set_listener(a->i,NULL,NULL); binder_ext_call_unref(a->c); binder_ext_sms_unref(a->s); binder_ext_ims_unref(a->i); g_assert_cmpint(fake.clients,==,0); }
static void ring(int id,const char*num){ guint8 b[80]={1,0}; b[2]=id; b[3]=strlen(num); memcpy(b+5,num,b[3]); fake_indicate(3010,b,5+b[3]+20); }
static void st(int id,int state,int cause){ guint8 b[40]={1,0}; b[2]=id; b[3]=state; b[7]=cause; fake_indicate(3011,b,40); }
static const BinderExtCallInfo* call(All*a,int n){ return binder_ext_call_get_calls(a->c)[n]; }
static void payload(int from_end,const char*hex){ GString*g=g_string_new(NULL); gsize n,j; const guint8*d=g_bytes_get_data(fake.payloads->pdata[fake.payloads->len-from_end],&n); for(j=0;j<n;j++) g_string_append_printf(g,"%02x",d[j]); g_assert_cmpstr(g->str,==,hex); g_string_free(g,TRUE); }
static void t_call(void){ All a=start(); const BinderExtCallInfo*i; guint id;
  g_assert(!call(&a,0)); g_assert(!binder_ext_call_answer(a.c,0,ccomplete,cdestroy,NULL)); g_assert(!ndestroy);
  g_assert(!binder_ext_call_dial(a.c,"112",129,0,0,ccomplete,cdestroy,NULL)); g_assert(!ndestroy);
  ring(0,"910000038"); i=call(&a,0); g_assert(i&&!call(&a,1)); g_assert_cmpint(i->call_id,==,5); g_assert_cmpstr(i->number,==,"910000038"); g_assert_cmpint(i->toa,==,129); g_assert_cmpint(i->state,==,BINDER_EXT_CALL_STATE_INCOMING); g_assert(i->flags&BINDER_EXT_CALL_FLAG_INCOMING); g_assert_cmpint(nchanged,==,1);
  ring(0,"910000038"); g_assert_cmpint(nchanged,==,1);
  g_assert(binder_ext_call_answer(a.c,0,ccomplete,cdestroy,NULL)); sent(1,101); payload(1,"010001000000"); run(20); g_assert(ncomplete==1&&ndestroy==1&&nresult==0);
  st(0,0,31); g_assert_cmpint(call(&a,0)->state,==,BINDER_EXT_CALL_STATE_ACTIVE); st(0,0,31); g_assert_cmpint(nchanged,==,2);
  ring(1,"tel:+351910000000"); i=call(&a,1); g_assert_cmpint(i->state,==,BINDER_EXT_CALL_STATE_WAITING); g_assert_cmpstr(i->number,==,"+351910000000"); g_assert_cmpint(i->toa,==,145);
  g_assert(!binder_ext_call_answer(a.c,0,ccomplete,cdestroy,NULL));
  g_assert(binder_ext_call_hangup(a.c,6,BINDER_EXT_CALL_HANGUP_REJECT,0,ccomplete,cdestroy,NULL)); payload(1,"010102"); run(20); st(1,6,21); g_assert(ndisc==1&&discid==6&&discreason==BINDER_EXT_CALL_DISCONNECT_LOCAL); g_assert(call(&a,0)&&!call(&a,1));
  st(0,6,16); g_assert(ndisc==2&&discid==5&&discreason==BINDER_EXT_CALL_DISCONNECT_REMOTE&&!call(&a,0)); st(0,6,16); g_assert_cmpint(ndisc,==,2);
  g_assert(!binder_ext_call_hangup(a.c,5,0,0,ccomplete,cdestroy,NULL));
  ring(0,"anonymous"); g_assert(call(&a,0)&&!call(&a,0)->number); st(0,6,16); ring(0,"sip:+351910000000@ims.example"); g_assert_cmpstr(call(&a,0)->number,==,"+351910000000"); st(0,6,0); ring(0,""); g_assert(!call(&a,0)->number); st(0,6,0);
  { guint8 b[64]={0,0xac,0x3a,0,0,1,0,0,0,0x95}; fake_indicate(3051,b,64); fake_indicate(3051,b,20); fake_indicate(3066,b,30); fake_indicate(3066,b,3); fake_indicate(3066,NULL,0); }
  /* broken data */ { guint8 b[6]={1,0,0,50,0,0}; fake_indicate(3010,b,6); fake_indicate(3010,b,2); fake_indicate(3011,b,3); fake_indicate(3016,b,1); g_assert(!call(&a,0)); }
  /* stack gone with a call and a request */ ncomplete=ndestroy=ndisc=0; ring(0,"1"); g_assert(binder_ext_call_answer(a.c,0,ccomplete,cdestroy,NULL)); fake_die(); g_assert(!call(&a,0)&&ncomplete==1&&ndestroy==1&&nresult==1&&ndisc==1&&discreason==BINDER_EXT_CALL_DISCONNECT_ERROR);
  reg(a.i,ON); run(150); ncomplete=ndestroy=ndisc=0; ring(0,"1"); id=binder_ext_call_answer(a.c,0,ccomplete,cdestroy,NULL); binder_ext_call_cancel(a.c,id); g_assert(ndestroy==1&&!ncomplete); run(20); g_assert(!ncomplete); reg(a.i,OFF); g_assert(!call(&a,0)&&ndisc==1); run(20);
  reg(a.i,ON); run(150); ring(0,"1"); binder_ext_call_answer(a.c,0,ccomplete,cdestroy,NULL); finish(&a); }
static int nring, ringon;
static void ringback(BinderExtCall*c,gboolean on,void*d){ nring++; ringon=on; }
static void order(BinderExtCall*c,BINDER_EXT_CALL_RESULT r,void*d){ ncomplete++; nresult=r; if(!r) g_assert(binder_ext_call_get_calls(c)[0]); }
#define DIAL(n) binder_ext_call_dial(a.c,n,129,BINDER_EXT_CALL_CLIR_DEFAULT,0,order,cdestroy,NULL)
static void t_dial(void){ All a=start(); const BinderExtCallInfo*i; const char*no[]={"112","115","911","000","117","16200","+112","","112112","*#100#","91000a038","*31#910000038",NULL}; int k; guint id; guint8 rb[4]={1,0,0,0};
  binder_ext_call_add_ringback_tone_handler(a.c,ringback,NULL);
  for(k=0;no[k];k++) g_assert(!DIAL(no[k])); g_assert(!binder_ext_call_dial(a.c,NULL,129,0,0,order,cdestroy,NULL)); g_assert(!binder_ext_call_dial(a.c,"910000038",129,BINDER_EXT_CALL_CLIR_INVOCATION,0,order,cdestroy,NULL)); sent(0); g_assert(!ndestroy);
  g_assert(DIAL("910000038")); sent(1,100); { FILE*f=fopen("/tmp/ext-dial","w"); gsize n,j; const guint8*d=g_bytes_get_data(fake.payloads->pdata[fake.payloads->len-1],&n); for(j=0;j<n;j++) fprintf(f,"%02x",d[j]); fclose(f);}
  g_assert(!DIAL("910000039")); run(20); g_assert(!ncomplete&&!call(&a,0)); nchanged=0;
  st(0,2,31); i=call(&a,0); g_assert(i&&ncomplete==1&&nresult==0&&ndestroy==1&&nchanged==1); g_assert_cmpstr(i->number,==,"910000038"); g_assert(!(i->flags&BINDER_EXT_CALL_FLAG_INCOMING)&&i->state==BINDER_EXT_CALL_STATE_DIALING&&i->call_id==5);
  g_assert(!DIAL("910000039"));
  st(0,3,31); g_assert_cmpint(i->state,==,BINDER_EXT_CALL_STATE_ALERTING); fake_indicate(2003,rb,4); g_assert(nring==1&&ringon); rb[0]=0; fake_indicate(2003,rb,4); g_assert(nring==2&&!ringon);
  g_assert(!binder_ext_call_send_dtmf(a.c,"1",ccomplete,cdestroy,NULL)); st(0,0,31); g_assert(!binder_ext_call_send_dtmf(a.c,"12",ccomplete,cdestroy,NULL)); g_assert(binder_ext_call_send_dtmf(a.c,"#",ccomplete,cdestroy,NULL)); sent(1,107); payload(1,"000023"); run(20); g_assert_cmpint(ncomplete,==,2);
  st(0,6,16); g_assert(!call(&a,0));
  /* busy: IMS stays usable */ g_assert(DIAL("+351910000038")); st(0,2,31); g_assert_cmpint(call(&a,0)->toa,==,145); st(0,6,17); g_assert(DIAL("910000038")); st(0,2,31);
  /* network trouble before ringing: the next one goes the other way */ st(0,6,128); g_assert(!DIAL("910000038"));
  reg(a.i,OFF); run(20); reg(a.i,ON); run(150); g_array_set_size(fake.sent,0);
  /* refused request */ ncomplete=ndestroy=0; fake.fail_msg=100; g_assert(DIAL("910000038")); run(20); g_assert(ncomplete==1&&ndestroy==1&&nresult==1&&!DIAL("910000038")); fake.fail_msg=0;
  reg(a.i,OFF); run(20); reg(a.i,ON); run(150);
  /* cancelled, then reported */ ncomplete=ndestroy=0; id=DIAL("910000038"); binder_ext_call_cancel(a.c,id); g_assert(ndestroy==1); run(20); st(0,2,0); g_assert(!ncomplete); g_assert_cmpstr(call(&a,0)->number,==,"910000038"); st(0,6,16);
  /* RIL dies while dialing */ ncomplete=ndestroy=0; g_assert(DIAL("910000038")); fake_die(); g_assert(ncomplete==1&&nresult==1&&ndestroy==1); g_assert(!DIAL("910000038")); reg(a.i,ON); run(150);
  /* released at once */ ncomplete=0; g_assert(DIAL("910000038")); st(0,6,31); g_assert(ncomplete==1&&nresult==1);
  reg(a.i,OFF); run(20); reg(a.i,ON); run(150); /* timeout */ ncomplete=0; g_assert(DIAL("910000038")); run(10100); g_assert(ncomplete==1&&nresult==1);
  reg(a.i,OFF); run(20); reg(a.i,ON); run(150); DIAL("910000038"); finish(&a); }
/* Waits are real: 2 s check, 5 s retry, 1 s after a failed call, 30 s regain */
static void t_keep(void){ All a=start(); guint8 b[14]={1,3};
  /* flight mode */ fake_radio(FALSE,-1); STATE(a.i,NOT_REGISTERED); sent(3,48,138,45); run(5200); sent(0); STATE(a.i,NOT_REGISTERED);
  fake_radio(TRUE,-1); fake_radio(TRUE,0); run(5200); sent(0); fake_radio(TRUE,7); run(5200); STATE(a.i,REGISTERED); sent(7,138,45,137,104,104,105,48);
  /* unrelated change */ fake_context(); run(2100); STATE(a.i,REGISTERED); sent(0);
  /* new address */ fake_ip=7; fake_context(); fake_context(); run(2100); STATE(a.i,NOT_REGISTERED); sent(3,48,138,45); run(5200); STATE(a.i,REGISTERED); sent(7,138,45,137,104,104,105,48);
  /* context down, with a call in it; first retry fails */ ring(0,"1"); g_assert(call(&a,0)); fake_pdn_ok=FALSE; fake_context(); run(2100); STATE(a.i,NOT_REGISTERED); g_assert(!call(&a,0)); run(5200); STATE(a.i,NOT_REGISTERED); fake_pdn_ok=TRUE; g_array_set_size(fake.sent,0); fake_radio(TRUE,7); run(5200); STATE(a.i,REGISTERED); g_array_set_size(fake.sent,0);
  /* 2G: registered, but no calls over IMS */ fake_radio(TRUE,0); STATE(a.i,REGISTERED); g_assert(!DIAL("910000038")); fake_radio(TRUE,7); run(2100); STATE(a.i,REGISTERED); sent(0);
  /* failed call: register again, but the next call still goes the other way */ g_assert(DIAL("910000038")); st(0,2,31); st(0,6,128); g_assert(!call(&a,0)); run(1100); STATE(a.i,NOT_REGISTERED); run(5200); STATE(a.i,REGISTERED); g_assert(!DIAL("910000038"));
  /* the modem loses it */ fake_indicate(3012,b,14); STATE(a.i,NOT_REGISTERED); b[0]=2; fake_indicate(3012,b,14); b[0]=1; run(50); fake_indicate(3012,b,14); g_array_set_size(fake.sent,0); run(30100); sent(3,48,138,45); run(5200); STATE(a.i,REGISTERED);
  /* RIL restart */ fake_die(); run(30200); STATE(a.i,REGISTERED);
  /* off means off */ fake_radio(FALSE,-1); reg(a.i,OFF); run(20); g_array_set_size(fake.sent,0); fake_radio(TRUE,7); run(5200); sent(0); STATE(a.i,NOT_REGISTERED);
  reg(a.i,ON); run(150); fake_radio(FALSE,-1); finish(&a); run(5200); fake_ip=1; }
static int nsms, nrep, smslen, ackok; static guint repref;
static void insms(BinderExtSms*s,const void*p,guint n,void*d){ const guint8*b=p; nsms++; smslen=n; g_assert_cmpint(b[0],==,7); if(ackok>=0) binder_ext_sms_ack_incoming(s,ackok); }
static void rep(BinderExtSms*s,const void*p,guint n,guint ref,void*d){ nrep++; repref=ref; binder_ext_sms_ack_report(s,ref,TRUE); }
static void t_sms(void){ All a=start(); guint8 m[247]={1,0x22,7,0x91,0x53,0x91,0x13,0x12,0x13,0xf4,4,12,0x91,0x53,0x91,0,0,0,0x83,0,0,0x62,0x21,0x51,1,0x20,0x60,0,7,0xd4,0xf2,0x9c,0x5e,6,0xc5,0};
  fake_indicate(3016,m,247); sent(0);
  binder_ext_sms_add_incoming_handler(a.s,insms,NULL); binder_ext_sms_add_report_handler(a.s,rep,NULL);
  ackok=1; fake_indicate(3016,m,247); g_assert(nsms==1&&smslen==34); sent(1,123); payload(1,"010000000100000000");
  ackok=0; m[0]=9; fake_indicate(3016,m,247); sent(1,123); payload(1,"0000000009ff000000");
  ackok=-1; fake_indicate(3016,m,247); sent(0);
  m[10]=6; m[11]=0x42; fake_indicate(3017,m,247); g_assert(nrep==1&&repref==0x42); sent(1,123); binder_ext_sms_ack_incoming(a.s,TRUE); sent(0);
  g_assert(!binder_ext_sms_send(a.s,NULL,m,5,0,0,NULL,NULL,NULL)); finish(&a); }
int main(int c,char**v){ g_test_init(&c,&v,NULL); g_test_add_func("/ims/ok",t_ok); g_test_add_func("/ims/fail",t_fail); g_test_add_func("/ims/cancel",t_cancel); g_test_add_func("/ims/flag",t_flag); g_test_add_func("/ims/switch",t_switch); g_test_add_func("/ims/messages",t_dump); g_test_add_func("/call",t_call); g_test_add_func("/sms",t_sms); g_test_add_func("/dial",t_dial); g_test_add_func("/keep",t_keep); return g_test_run(); }
