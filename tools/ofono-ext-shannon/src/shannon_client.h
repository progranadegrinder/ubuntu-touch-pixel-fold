/* HIDL client of IOemSlsiRadioExternal (Samsung S.LSI RIL) */
#ifndef SHANNON_CLIENT_H
#define SHANNON_CLIENT_H

#include <glib.h>

typedef struct shannon_client ShannonClient;

/* error: 0 ok, other values from the RIL, -1 connection lost */
typedef void (*ShannonResponseFunc)(int error, void* user_data);
typedef void (*ShannonIndicationFunc)(int msg, const guint8* data, gsize len,
    void* user_data);
typedef void (*ShannonLostFunc)(void* user_data);

ShannonClient* shannon_client_new(guint slot, ShannonIndicationFunc ind,
    ShannonLostFunc lost, void* user_data);
void shannon_client_free(ShannonClient* client);

/* Returns the id of the request, 0 on failure. Takes the payload. At most
 * one response callback per request; none after shannon_client_cancel. */
guint shannon_client_send(ShannonClient* client, int msg, GBytes* payload,
    ShannonResponseFunc response, void* user_data);
void shannon_client_cancel(ShannonClient* client, guint id);

#endif
