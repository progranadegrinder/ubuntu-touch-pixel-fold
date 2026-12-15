/* Brings up ofono's own "ims" context through D-Bus and reads its settings */
#ifndef SHANNON_PDN_H
#define SHANNON_PDN_H

#include "shannon_msg.h"

typedef struct shannon_pdn ShannonPdn;

/* info is NULL on failure. The ShannonPdn is already freed at this point. */
typedef void (*ShannonPdnFunc)(const ShannonPdnInfo* info, void* user_data);

ShannonPdn* shannon_pdn_activate(const char* modem_path, ShannonPdnFunc func,
    void* user_data);

/* Only reads the settings; info is NULL if the context isn't active */
ShannonPdn* shannon_pdn_query(const char* modem_path, ShannonPdnFunc func,
    void* user_data);
void shannon_pdn_cancel(ShannonPdn* pdn);

gboolean shannon_pdn_same_address(const ShannonPdnInfo* a,
    const ShannonPdnInfo* b);

/* Calls func when the state or the settings of any context change */
typedef struct shannon_pdn_watch ShannonPdnWatch;
typedef void (*ShannonPdnWatchFunc)(void* user_data);
/* The VoLTE switch in the settings: ofono's Registration property changed */
typedef void (*ShannonSwitchFunc)(gboolean on, void* user_data);

ShannonPdnWatch* shannon_pdn_watch_new(const char* modem_path,
    ShannonPdnWatchFunc func, ShannonSwitchFunc sw, void* user_data);
void shannon_pdn_watch_free(ShannonPdnWatch* watch);

/* Exposed for the test */
void shannon_pdn_info_add(ShannonPdnInfo* info, const char* key,
    const char* value);

#endif
