/*
 * felix-ims-probe - first contact with the Shannon IMS interface of the
 * Pixel Fold (felix) modem, from Ubuntu Touch, through the vendor HIDL
 * service that Android's ShannonIms app uses:
 *
 *   vendor.samsung_slsi.telephony.hardware.radioExternal@1.0::IOemSlsiRadioExternal/rilExternal
 *
 * It registers response/indication callbacks (setResponseFunctions), sends
 * one request and prints the response and any indications for a few seconds,
 * then unregisters (clearResponseFunctions).
 *
 * Default request: 37 RILC_REQ_GET_IMS_SUPPORT_SERVICE (empty payload). It
 * only reads state; the response tells whether the network offers voice over
 * PS (VoPS), the RAT, the registration state, the cell and the PLMN.
 *
 * Usage: felix-ims-probe [-s slot] [-t seconds] [-i] [msgId[:hexpayload] ...]
 *   felix-ims-probe                       msg 37, slot 0, listen 5 s
 *   felix-ims-probe 31                    msg 31 (IMS_GET_CONFIGURATION)
 *   felix-ims-probe -t 0 137:0101 105:..  several messages in order (1 s
 *                                         apart), then listen until Ctrl+C
 * -i   = while listening, also read messages (same format, one per line)
 *        from stdin, e.g. to answer or hang up a call.
 * -t 0 = listen until Ctrl+C. Always unregisters on exit.
 *
 * Protocol notes: docs/15-volte-shannon-ims.md.
 */
#include <gbinder.h>
#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <string.h>
#include <glib-unix.h>

#define SVC   "vendor.samsung_slsi.telephony.hardware.radioExternal@1.0::IOemSlsiRadioExternal"
#define RES   "vendor.samsung_slsi.telephony.hardware.radioExternal@1.0::IOemSlsiRadioExternalRes"
#define IND   "vendor.samsung_slsi.telephony.hardware.radioExternal@1.0::IOemSlsiRadioExternalInd"

#define TX_SEND_REQUEST_RAW        1
#define TX_SET_RESPONSE_FUNCTIONS  3
#define TX_CLEAR_RESPONSE_FUNCTIONS 4
#define CB_RESPONSE                1   /* Res.sendRequestRawResponse */
#define CB_RESPONSE_SEG            2
#define CB_INDICATION              1   /* Ind.rilExternalRawIndication */
#define CB_INDICATION_SEG          2

typedef struct {
    gint32 slotId;
    gint32 serial;
    gint32 rilcMsgId;
    gint32 length;
    gint32 error;
} RadioExternalResponseInfo;   /* 20 bytes, HIDL struct */

static GMainLoop *loop;
static int got_response;

static void
dump(const char *what, const guint8 *data, gsize len)
{
    gsize i;

    printf("%s (%u bytes):", what, (unsigned) len);
    for (i = 0; i < len; i++)
        printf("%s%02x", (i % 16) ? " " : "\n    ", data[i]);
    printf("\n");
}

/* Response layout of msg 37 (RilReqGetImsSupportService.update) */
static void
decode_37(const guint8 *d, gsize len)
{
    if (len < 5)
        return;
    printf("  VoPS=%d EMC=%d rilSocketId=%d RAT=%d regState=%d\n",
           d[0], d[1], d[2], d[3], d[4]);
    if (len >= 5 + 8 + 4) {
        guint64 cid = 0;
        guint32 lac = 0;
        int i;

        for (i = 7; i >= 0; i--)
            cid = (cid << 8) | d[5 + i];
        for (i = 3; i >= 0; i--)
            lac = (lac << 8) | d[13 + i];
        printf("  cellId=%llu lacTac=%u\n", (unsigned long long) cid, lac);
    }
    if (len >= 5 + 12 + 7) {
        char plmn[8] = { 0 };

        memcpy(plmn, d + 17, 7);
        printf("  PLMN=%s\n", plmn);
    }
}

static GBinderLocalReply *
on_res(GBinderLocalObject *obj, GBinderRemoteRequest *req, guint code,
       guint flags, int *status, void *user)
{
    GBinderReader reader;
    const RadioExternalResponseInfo *info;
    const guint8 *data;
    gsize count = 0;

    (void) obj; (void) flags; (void) user;
    *status = GBINDER_STATUS_OK;
    if (g_strcmp0(gbinder_remote_request_interface(req), RES))
        return NULL;
    gbinder_remote_request_init_reader(req, &reader);
    info = gbinder_reader_read_hidl_struct(&reader, RadioExternalResponseInfo);
    data = gbinder_reader_read_hidl_byte_vec(&reader, &count);
    if (!info) {
        printf("RESPONSE code %u: could not parse\n", code);
        return NULL;
    }
    printf("RESPONSE%s slot=%d serial=%d msgId=%d length=%d error=%d\n",
           code == CB_RESPONSE_SEG ? " (segment)" : "", info->slotId,
           info->serial, info->rilcMsgId, info->length, info->error);
    if (data)
        dump("  data", data, count);
    if (info->rilcMsgId == 37 && info->error == 0 && data)
        decode_37(data, count);
    got_response = 1;
    return NULL;
}

static GBinderLocalReply *
on_ind(GBinderLocalObject *obj, GBinderRemoteRequest *req, guint code,
       guint flags, int *status, void *user)
{
    GBinderReader reader;
    gint32 slot = -1, msg = -1, len = -1;   /* wire order: msgId, slot */
    const guint8 *data;
    gsize count = 0;

    (void) obj; (void) flags; (void) user;
    *status = GBINDER_STATUS_OK;
    if (g_strcmp0(gbinder_remote_request_interface(req), IND))
        return NULL;
    gbinder_remote_request_init_reader(req, &reader);
    /* Measured on felix: the first int32 is the message id (e.g. 1002
     * RILC_UNSOL_RADIO_STATE_CHANGED), the second the SIM slot. */
    gbinder_reader_read_int32(&reader, &msg);
    gbinder_reader_read_int32(&reader, &slot);
    data = gbinder_reader_read_hidl_byte_vec(&reader, &count);
    gbinder_reader_read_int32(&reader, &len);
    printf("INDICATION%s msgId=%d slot=%d length=%d\n",
           code == CB_INDICATION_SEG ? " (segment)" : "", msg, slot, len);
    if (data)
        dump("  data", data, count);
    if (msg == 1003 && data) {
        printf("  text: %.*s\n", (int) count, (const char *) data);
    } else if (msg == 1002 && data && count >= 4) {
        printf("  radio state %u (10 = on)\n", data[0] | data[1] << 8 | data[2] << 16 | (guint) data[3] << 24);
    }
    return NULL;
}

static gboolean
on_sigint(gpointer user)
{
    (void) user;
    printf("stopping\n");
    g_main_loop_quit(loop);
    return G_SOURCE_REMOVE;
}

static gboolean
quit_cb(gpointer user)
{
    (void) user;
    g_main_loop_quit(loop);
    return G_SOURCE_REMOVE;
}

static int
parse_hex(const char *hex, guint8 **out, gsize *outlen)
{
    gsize n = strlen(hex), i;

    if (n % 2)
        return -1;
    *out = g_malloc0(n / 2 + 1);
    for (i = 0; i < n / 2; i++) {
        unsigned v;

        if (sscanf(hex + 2 * i, "%2x", &v) != 1)
            return -1;
        (*out)[i] = (guint8) v;
    }
    *outlen = n / 2;
    return 0;
}

static void
send_raw(GBinderClient *client, gint32 serial, gint32 client_id, int msg,
         int slot, const guint8 *payload, gsize plen)
{
    static const guint8 empty[1];
    GBinderLocalRequest *req = gbinder_client_new_request(client);
    GBinderWriter writer;
    int status;

    gbinder_local_request_init_writer(req, &writer);
    gbinder_writer_append_int32(&writer, serial);
    gbinder_writer_append_int32(&writer, client_id);
    gbinder_writer_append_int32(&writer, msg);
    gbinder_writer_append_int32(&writer, slot);
    gbinder_writer_append_int32(&writer, (gint32) plen);
    gbinder_writer_append_hidl_vec(&writer, plen ? payload : empty, (guint) plen, 1);
    status = gbinder_client_transact_sync_oneway(client, TX_SEND_REQUEST_RAW, req);
    gbinder_local_request_unref(req);
    printf("sendRequestRaw serial %d msgId %d slot %d payload %u bytes: tx status %d\n",
           serial, msg, slot, (unsigned) plen, status);
}

typedef struct {
    GBinderClient *client;
    gint32 client_id;
    gint32 serial;
    int slot;
} StdinCtx;

/* -i: one "msgId[:hexpayload]" per line */
static gboolean
on_stdin(GIOChannel *ch, GIOCondition cond, gpointer user)
{
    StdinCtx *ctx = user;
    gchar *line = NULL;
    GIOStatus st;

    (void) cond;
    st = g_io_channel_read_line(ch, &line, NULL, NULL, NULL);
    if (st == G_IO_STATUS_NORMAL && line) {
        char *colon = strchr(g_strstrip(line), ':');
        guint8 *p = NULL;
        gsize n = 0;

        if (atoi(line) <= 0 || (colon && parse_hex(colon + 1, &p, &n) < 0))
            printf("bad message on stdin: '%s'\n", line);
        else
            send_raw(ctx->client, ctx->serial++, ctx->client_id, atoi(line),
                     ctx->slot, p, n);
        g_free(p);
    }
    g_free(line);
    return st == G_IO_STATUS_NORMAL || st == G_IO_STATUS_AGAIN;
}

int
main(int argc, char *argv[])
{
    int slot = 0, secs = 5, interactive = 0, opt, i, nmsg;
    StdinCtx stdin_ctx;
    GIOChannel *in = NULL;
    GBinderServiceManager *sm;
    GBinderRemoteObject *remote;
    GBinderClient *client;
    GBinderLocalObject *res, *ind;
    GBinderLocalRequest *req;
    GBinderRemoteReply *reply;
    GBinderWriter writer;
    GBinderReader reader;
    int status = 0;
    gint32 hidl_status = -1, client_id = -1;
    char *def[] = { "37", NULL };
    char **msgs;

    while ((opt = getopt(argc, argv, "s:t:i")) != -1) {
        if (opt == 's')
            slot = atoi(optarg);
        else if (opt == 't')
            secs = atoi(optarg);
        else if (opt == 'i')
            interactive = 1;
        else {
            fprintf(stderr, "usage: %s [-s slot] [-t seconds] [-i] [msgId[:hex] ...]\n", argv[0]);
            return 2;
        }
    }
    msgs = optind < argc ? argv + optind : def;
    nmsg = optind < argc ? argc - optind : 1;
    for (i = 0; i < nmsg; i++) {
        const char *colon = strchr(msgs[i], ':');
        guint8 *p = NULL;
        gsize n = 0;

        if (atoi(msgs[i]) <= 0 || (colon && parse_hex(colon + 1, &p, &n) < 0)) {
            fprintf(stderr, "bad message '%s' (msgId[:hexpayload])\n", msgs[i]);
            return 2;
        }
        g_free(p);
    }

    loop = g_main_loop_new(NULL, FALSE);
    g_unix_signal_add(SIGINT, on_sigint, NULL);
    g_unix_signal_add(SIGTERM, on_sigint, NULL);
    sm = gbinder_servicemanager_new("/dev/hwbinder");
    if (!sm) {
        fprintf(stderr, "no hwservicemanager\n");
        return 1;
    }
    remote = gbinder_servicemanager_get_service_sync(sm, SVC "/rilExternal", &status);
    if (!remote) {
        fprintf(stderr, "service %s/rilExternal not found (status %d)\n", SVC, status);
        return 1;
    }
    client = gbinder_client_new(remote, SVC);
    res = gbinder_servicemanager_new_local_object(sm, RES, on_res, NULL);
    ind = gbinder_servicemanager_new_local_object(sm, IND, on_ind, NULL);

    /* setResponseFunctions(Res, Ind) -> int32 clientId */
    req = gbinder_client_new_request(client);
    gbinder_local_request_init_writer(req, &writer);
    gbinder_writer_append_local_object(&writer, res);
    gbinder_writer_append_local_object(&writer, ind);
    reply = gbinder_client_transact_sync_reply(client, TX_SET_RESPONSE_FUNCTIONS, req, &status);
    gbinder_local_request_unref(req);
    if (!reply) {
        fprintf(stderr, "setResponseFunctions failed (status %d)\n", status);
        return 1;
    }
    gbinder_remote_reply_init_reader(reply, &reader);
    gbinder_reader_read_int32(&reader, &hidl_status);
    gbinder_reader_read_int32(&reader, &client_id);
    printf("setResponseFunctions: tx status %d, hidl status %d, clientId %d\n",
           status, hidl_status, client_id);
    gbinder_remote_reply_unref(reply);

    for (i = 0; i < nmsg; i++) {
        const char *colon = strchr(msgs[i], ':');
        guint8 *p = NULL;
        gsize n = 0;
        GMainContext *ctx = g_main_loop_get_context(loop);
        gint64 until;

        if (colon)
            parse_hex(colon + 1, &p, &n);
        send_raw(client, i + 1, client_id, atoi(msgs[i]), slot, p, n);
        g_free(p);
        /* let responses/indications arrive before the next request */
        until = g_get_monotonic_time() + G_USEC_PER_SEC;
        while (g_get_monotonic_time() < until)
            g_main_context_iteration(ctx, FALSE), g_usleep(10000);
    }

    if (interactive) {
        stdin_ctx.client = client;
        stdin_ctx.client_id = client_id;
        stdin_ctx.serial = nmsg + 1;
        stdin_ctx.slot = slot;
        in = g_io_channel_unix_new(STDIN_FILENO);
        g_io_channel_set_flags(in, G_IO_FLAG_NONBLOCK, NULL);
        g_io_channel_set_encoding(in, NULL, NULL);
        g_io_channel_set_buffered(in, TRUE);
        g_io_add_watch(in, G_IO_IN | G_IO_HUP, on_stdin, &stdin_ctx);
    }

    if (secs > 0)
        g_timeout_add_seconds(secs, quit_cb, NULL);
    else
        printf("listening until Ctrl+C\n");
    g_main_loop_run(loop);
    if (!got_response)
        printf("no response\n");

    /* clearResponseFunctions(clientId) */
    req = gbinder_client_new_request(client);
    gbinder_local_request_init_writer(req, &writer);
    gbinder_writer_append_int32(&writer, client_id);
    reply = gbinder_client_transact_sync_reply(client, TX_CLEAR_RESPONSE_FUNCTIONS, req, &status);
    gbinder_local_request_unref(req);
    if (reply)
        gbinder_remote_reply_unref(reply);
    printf("clearResponseFunctions: tx status %d\n", status);

    gbinder_local_object_drop(res);
    gbinder_local_object_drop(ind);
    gbinder_client_unref(client);
    gbinder_servicemanager_unref(sm);
    g_main_loop_unref(loop);
    return got_response ? 0 : 3;
}
