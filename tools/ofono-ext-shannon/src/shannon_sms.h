#ifndef SHANNON_SMS_H
#define SHANNON_SMS_H

#include <binder_ext_ims.h>
#include <binder_ext_sms.h>

BinderExtSms* shannon_sms_new(BinderExtIms* ims);
void shannon_sms_indication(BinderExtSms* sms, int msg, const guint8* data,
    gsize len);

#endif
