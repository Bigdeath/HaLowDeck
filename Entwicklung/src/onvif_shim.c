/* Deliberately minimal compatibility entry point, reconstructed from the OEM
 * application's calls. Optional test module: it activates the OEM common
 * media queue but implements NO ONVIF/RTSP service, network or credentials.
 * All settings/callbacks are ignored. It must not be used on another ABI. */
#include <stdint.h>
#include <stddef.h>
static int noop(void){return 0;}
static int set_ip(char *buf){/* OEM provides its own static address buffer. */if(buf){buf[0]=0;}return 0;}
/* The application only calls these functions through the exported table.
 * Offsets 0x04..0x34 are confirmed in the analyzed application. Slot 0 and
 * slot 10 are unobserved, deliberately no-op instead of an invalid pointer.
 * No callbacks are invoked and no credentials are retained. */
typedef int (*api_fn)(void);
static const api_fn api[14]={noop,noop,noop,noop,noop,noop,noop,noop,(api_fn)set_ip,noop,noop,noop,noop,noop};
__attribute__((visibility("default"))) const api_fn *gv_onvif_api(int index){return index==0?api:0;}
