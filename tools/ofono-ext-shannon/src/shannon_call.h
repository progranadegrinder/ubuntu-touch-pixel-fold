#ifndef SHANNON_CALL_H
#define SHANNON_CALL_H

#include <binder_ext_call.h>
#include <binder_ext_ims.h>

BinderExtCall* shannon_call_new(BinderExtIms* ims);
void shannon_call_indication(BinderExtCall* call, int msg, const guint8* data,
    gsize len);

#endif
