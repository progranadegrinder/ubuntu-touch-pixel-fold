#include <glib.h>
#include <ofono/types.h>
#include <ofono/watch.h>
typedef struct { GArray* sent; GPtrArray* payloads; int fail_msg; int clients; } Fake;
extern Fake fake; extern gboolean fake_pdn_ok; extern int fake_reg_status; extern gboolean fake_no_reg;
void fake_indicate(int msg, const void* d, gsize n); void fake_die(void);
extern int fake_ip; void fake_context(void); void fake_radio(gboolean on, int tech);
void fake_switch(gboolean on);
