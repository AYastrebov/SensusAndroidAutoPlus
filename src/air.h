/* air.h - what the service that is there from the start of the car on (service/air.c) and the app tell each other about wireless.
 * The service has the Bluetooth and the hotspot (bt.c, hotspot.c), as a phone comes long before anybody opens the app. The app has the port the
 * phone then connects to (net.c). A piece of memory both have open; each writes only its own half, and the counters only grow.
 * Without the service, or when it is gone, the app does all of it itself, as long as it is open. */
#pragma once
#include "unit.h"
#ifdef __cplusplus
extern "C" {
#endif
#define AIR_MADE 0x41495201u                           /* another number for another layout: then each keeps to itself */
typedef struct {
  volatile u32 made;
  /* the service's */
  volatile u32 service_at;                             /* its ticks, several times a second */
  volatile u32 expects, lost, hotspot, hotspot_state, changes, fresh, tells;
  volatile char text[300];
  /* the app's */
  volatile u32 view_at, busy, free, listens;           /* busy: it has a phone on its own Bluetooth service */
  volatile u32 came, kind, over, dare, again, ask, turn_on;
} air_share;
extern air_share *g_air;                               /* 0: there is none */
void air_open(void);
int air_service(void);                                 /* 1: the service is there and does it */
#ifdef IN_SERVICE
void air_tick(void);                                   /* bt.c's thread, each time round */
int air_app(void);                                     /* 1: the app is open and listens; if it is not open, the unit is asked to open it */
void air_fresh(void);                                  /* a phone that was not here a moment ago */
int air_view_busy(void);
int air_start(const wchar_t *app, const wchar_t *data);
void air_end(void);
#endif
#ifdef __cplusplus
}
#endif
