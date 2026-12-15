/* Brings up ofono's own "ims" context through D-Bus and reads its settings */
#ifndef SHANNON_PDN_H
#define SHANNON_PDN_H

#include "shannon_msg.h"

typedef struct shannon_pdn ShannonPdn;

/* info is NULL on failure. The ShannonPdn is already freed at this point. */
typedef void (*ShannonPdnFunc)(const ShannonPdnInfo* info, void* user_data);

ShannonPdn* shannon_pdn_activate(const char* modem_path, ShannonPdnFunc func,
    void* user_data);
void shannon_pdn_cancel(ShannonPdn* pdn);

/* Exposed for the test */
void shannon_pdn_info_add(ShannonPdnInfo* info, const char* key,
    const char* value);

#endif
