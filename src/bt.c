/* bt.c - Android Auto over Wi-Fi that the phone starts by itself, as in new cars.
 *
 * A phone that is paired with the car looks for a service of a known number in the car's Bluetooth. This file adds that service. When the
 * phone opens it, the phone is told the car's hotspot and where this app listens (core/wpp.c), joins, and connects (net.c, net_accept).
 *
 * The unit's Bluetooth is a driver (xBtProt.dll) with a library for programs before it (btapi4.dll, the same in 3.0 and 3.2). Every program that uses it is a client of
 * its own: its services are in a list of its own, its events come to it alone, and when it closes the driver, or dies, all of it is taken away again.
 * So the car's own services, which another program (NEventWatcher.exe) has in the same way, are not touched. Read out of these files.
 *   BT_Startup, BT_Cleanup                         0 is good, as with all of them; 2: it is under way
 *   BTRF_RegisterUser(callback, &user)             callback(event), on a thread of the library: here it only copies what it is given
 *   BTRF_RegisterServerChannelEx(user, largest frame, 0, our number, &service, &channel, security, credits)      service 0: a new one
 *   BTRF_AddServiceRecord(0x12: a number of our own, 0, service, number, name, description, provider, 0, &record)
 *   an event: +0 kind (1 somebody wants to connect, 2 open, 4 closed, 5 data), +4 state, +8 our number, +0x10 length (16 bits), +0x14 data
 * The functions that switch the stack off or reset it (XCBSC_...) are never called.
 *
 * All on one thread of our own; the car's app and the cable are not waited for by it, nor it by them. No name, password or address in the log. */
#include "unit.h"
#include "wpp.h"

#define OURS 0x41412B31u                               /* our number, which comes back with every event */
#define FRAME 0x7DB                                    /* the most the library takes, and what the car asks for itself */
#define CREDITS 7                                      /* so many frames may come before the first is answered */
#define SECURITY 0x12                                  /* what the car asks for with its own services of this kind */
enum { ASKS = 1, OPEN = 2, CLOSED = 4, DATA = 5 };
static const u8 number[16] = { 0x4d, 0xe1, 0x7a, 0x00, 0x52, 0xcb, 0x11, 0xe6, 0xbd, 0xf4, 0x08, 0x00, 0x20, 0x0c, 0x9a, 0x66 };

static struct {
  int tried, ok;
  int (*startup)(void), (*cleanup)(void);
  int (*add_user)(int (*)(const u8 *), u32 *), (*end_user)(u32);
  int (*add_channel)(u32, u32, u32, u32, u32 *, u32 *, u32, u32), (*end_service)(u32, u32);
  int (*add_record)(u32, u32, u32, const u8 *, const wchar_t *, const wchar_t *, const wchar_t *, u32, u32 *);
  int (*accept)(u32), (*reject)(u32), (*close)(u32), (*send)(u32, const u8 *, u32, u32), (*credit)(u32, u32), (*by_credit)(u32);
} b;

/* ---- what the library's thread brings ---- */
#define ROOM 16
typedef struct { int kind, state, n; u8 d[FRAME + 1]; } event;
static event ring[ROOM];
static volatile u32 ring_in, ring_out, ring_lost;
static HANDLE news;
static int on_event(const u8 *e)
{
  u32 at = ring_in;
  if (*(const u32 *)(const void *)(e + 8) != OURS) return 0;
  if (at - ring_out >= ROOM) { ring_lost++; return 0; }
  event *v = &ring[at % ROOM];
  v->kind = e[0]; v->state = *(const int *)(const void *)(e + 4); v->n = 0;
  if (v->kind == DATA) {
    const u8 *p = *(const u8 *const *)(const void *)(e + 0x14);
    int n = *(const u16 *)(const void *)(e + 0x10);
    if (p && n > 0 && n <= FRAME) { memcpy(v->d, p, (size_t)n); v->n = n; }
  }
  __sync_synchronize();
  ring_in = at + 1;
  SetEvent(news);
  return 0;
}

/* ---- how it stands ---- */
enum { NOTHING, WAITS, TOLD, JOINING, JOINED, RUNS };  /* no phone, a phone has opened the service, it knows where we are, it knows the network, it is on it, it has connected */
static volatile int stage, up, held, ending, dared, over;    /* over: a session has ended */
static volatile u32 told_at, stage_at;
static int trouble;                                    /* why the last try came to nothing: WHY_... or the phone's own number, below 0 */
enum { WHY_ROUTE = 1, WHY_SILENT, WHY_SERVICE, WHY_HELD, WHY_LISTEN };
static int service_error;
static u32 user, service, channel, record;
static wpp in;
static int tries;                                      /* since the phone has opened the service */
enum { MOST_TRIES = 6 };
static int place, guesses;                             /* which of our addresses is next; 1: the address of the hotspot's radio is a guess, g_set.hotspot_tried says which */
static int first, wants;                               /* the phone has just opened the service; it waits for the network */
static int nowhere;                                    /* 1: and there is nothing to guess from */
static u32 gave_at, judge_at;                                   /* it did not get onto the hotspot: whether that was on all the time is being looked at */
static char mac[18];
static u32 checked_at;                                 /* when the car was last asked for the hotspot anew */

static const char *const names[] = { "no phone", "a phone has opened the service", "it knows where we are", "it has been given the hotspot", "it is on the hotspot", "it has connected" };
static u32 asked, turned_away, opened, frames;         /* since the start of the app, for the log */
static void now_is(int s)
{
  u32 now = GetTickCount();
  if (s != stage) LOG("[bt] stage: %s -> %s, after %u ms", names[stage], names[s], stage_at ? now - stage_at : 0);
  stage = s; stage_at = now;
}
/* how it stands, now and then and before each try: a log in which no phone ever asks has to show that all was ready for one */
static void report(const char *when)
{
  net_place p[8];
  u8 m[6];
  char t[200];
  int n = net_ours(p, 8), o = 0;
  t[0] = 0;
  for (int i = 0; i < n; i++) o += fmt(t + o, (int)sizeof t - o, "%s%u.%u.* (kind %d)", i ? ", " : "", p[i].ip & 255, p[i].ip >> 8 & 255, p[i].kind);      /* the net, not the address */
  LOG("[bt] %s: on %d, name %d letters, password %d, radio's address %s, module among the neighbours %d, hotspot %d (0 not known, 1 off, 2 on), service up %d, port open %d, stage: %s, last trouble %d; phones asked %u, turned away %u, opened %u, frames %u; a cable or session or rest in the way %d",
      when, g_set.start_by_phone, (int)strlen(g_set.hotspot_name), (int)strlen(g_set.hotspot_key), g_set.hotspot_mac[0] ? "known" : "to be guessed", net_module(m), hotspot_on(), up, net_waits(), names[stage], trouble, asked, turned_away, opened, frames, !usb_free());
  LOG("[bt] this unit's %d networks: %s; the way that has worked: kind %d", n, t[0] ? t : "none", g_set.hotspot_kind - 1);
}
int bt_on(void) { return g_set.start_by_phone && g_set.hotspot_name[0] && strlen(g_set.hotspot_key) >= 8; }
int bt_expects(void) { return bt_on() && told_at && (int)(GetTickCount() - told_at) < 120000; }
void bt_connected(int kind)
{
  now_is(RUNS); trouble = 0; told_at = 0;
  if (kind >= 0 && g_set.hotspot_kind != kind + 1) { g_set.hotspot_kind = kind + 1; settings_save(); }
}
void bt_over(void) { over = 1; if (news) SetEvent(news); }

static void send(const char *what, const u8 *p, int n)
{
  int e = n > 0 ? b.send(channel, p, (u32)n, 0) : -1;
  LOG("[bt] to the phone: %s, %d bytes: %d (0 is good, 2: under way)", what, n, e);
}

/* where we are: the way that has worked before, else one after the other */
static int where(net_place *to)
{
  net_place all[8];
  int n = net_ours(all, 8), at = 0;
  if (!n) return 0;
  for (int i = 0; i < n; i++) if (all[i].kind + 1 == g_set.hotspot_kind) { at = i; break; }
  *to = all[(at + place) % n];
  return n;
}
static void tell(int answer)
{
  u8 m[200];
  net_place p;
  int n = where(&p);
  if (!n) { LOGE("[bt] this unit has no address yet: nothing to tell the phone"); trouble = WHY_ROUTE; return; }
  if (!net_listen()) { trouble = WHY_LISTEN; return; }
  LOG("[bt] our address %d of %d, of kind %d (0 in a network with a gateway, 1 on the car's own bus, 2 another, 3 without a gateway)", place % n + 1, n, p.kind);
  told_at = GetTickCount() | 1;
  if (answer) send("where we are, as it asked", m, wpp_start_answer(m, sizeof m, p.text, net_port()));
  else send("where we are", m, wpp_start(m, sizeof m, p.text, net_port()));
  now_is(TOLD);
}

/* The phone wants the address of the hotspot's radio, and the car tells it nowhere. Typed in, that is it. Else the module's address on the car's bus is
 * tried with the bit for an address of one's own, what is beside it, and so on: makers often number a hotspot's so. A guess. The address itself and the one behind it come
 * late: in the first car a phone tried in, both were wrong [CAR 3.2]. Which are left is kept, as each takes a phone more than half a minute. */
static const struct { signed char beside; u8 bits; } GUESS[] = { { 0, 2 }, { -1, 0 }, { 2, 0 }, { 1, 2 }, { -1, 2 }, { -2, 0 }, { 3, 0 }, { 2, 2 }, { 0, 0 }, { 1, 0 }, { -2, 2 }, { 3, 2 }, { 4, 0 }, { -3, 0 } };
enum { GUESSES = sizeof GUESS / sizeof *GUESS };
static int address(void)
{
  static u8 module[6];
  static int there;
  u8 m[6];
  if (g_set.hotspot_mac[0]) { memcpy(mac, g_set.hotspot_mac, sizeof mac); guesses = 0; return 1; }
  guesses = 1;
  if (net_module(m)) {
    if (!there || memcmp(m, module, sizeof m)) LOG("[bt] the module's network address: maker %02x%02x%02x, one of its own %d", m[0], m[1], m[2], m[0] >> 1 & 1);      /* its first half only */
    memcpy(module, m, sizeof m); there = 1;
  }
  nowhere = !there;
  if (!there) return 0;
  int k = g_set.hotspot_tried % GUESSES, low = (module[3] << 16 | module[4] << 8 | module[5]) + GUESS[k].beside;
  memcpy(m, module, sizeof m);
  m[0] ^= GUESS[k].bits; m[3] = (u8)(low >> 16); m[4] = (u8)(low >> 8); m[5] = (u8)low;
  fmt(mac, sizeof mac, "%02x:%02x:%02x:%02x:%02x:%02x", m[0], m[1], m[2], m[3], m[4], m[5]);
  return wpp_mac(mac, mac);
}

static const char *reason(int s)
{
  return s == -3 ? "it did not get onto the network with this name, password or address" : s == -11 ? "it does not see this network" : s == -2 ? "it cannot use the network's channel" : s == -5 || s == -10 ? "its Wi-Fi is off"
       : s == -7 ? "it does not like our address" : s == -4 ? "Android Auto runs already" : s == -9 ? "somebody has to look at the phone" : s == -6 ? "not started yet" : s == 1 ? "it had not expected this" : "unknown";
}

/* the phone gets the hotspot */
static void give(void)
{
  u8 m[4 + WPP_MOST];
  wants = 0;
  if (!address()) { LOGE("[bt] the address of the hotspot's radio is not known, and the module is not among the unit's neighbours: it has to be typed in"); trouble = -3; now_is(WAITS); return; }
  if (guesses) LOG("[bt] the address of the hotspot's radio is a guess, %d of %d, round %d", g_set.hotspot_tried % GUESSES + 1, GUESSES, g_set.hotspot_tried / GUESSES + 1);
  told_at = gave_at = GetTickCount() | 1;
  send("the car's hotspot", m, wpp_network(m, sizeof m, g_set.hotspot_name, g_set.hotspot_key, mac));
  now_is(JOINING);
}

static void got(int type, const u8 *p, int n)
{
  u8 m[4 + WPP_MOST];
  int s;
  if (type != WPP_PING) {
    char t[200];
    pb_text(t, sizeof t, p, (u32)n);                   /* of a text only its length: it can be an address */
    LOG("[bt] from the phone: message %d, %d bytes: %s", type, n, t);
  }
  switch (type) {
  case WPP_ASKS:
    wants = 1;                                         /* below, as soon as the hotspot is on */
    break;
  case WPP_START: if (!n) { tell(1); break; } break;    /* it wants to begin by itself */
  case WPP_PING: b.send(channel, m, (u32)wpp_say(m, sizeof m, WPP_PONG, p, n), 0); break;
  case WPP_START_ANSWER: case WPP_JOINED:
    s = wpp_status(type, p, n);
    LOG("[bt] the phone says %d%s%s", s, s ? ": " : " (good)", s ? reason(s) : "");
    if (s >= 0) {
      if (type == WPP_JOINED && stage < RUNS) {
        now_is(JOINED); trouble = 0;
        if (guesses) { memcpy(g_set.hotspot_mac, mac, sizeof mac); LOG("[bt] the guess was right: it is kept"); settings_save(); }
      }
      break;
    }
    trouble = s; told_at = 0;
    if (type == WPP_JOINED && guesses && (s == -3 || s == -11 || s == -2)) { judge_at = GetTickCount() | 1; hotspot_look(); }
    if ((s == -3 || s == -11) && (!checked_at || (int)(GetTickCount() - checked_at) > 60000)) { checked_at = GetTickCount() | 1; hotspot_ask(); }      /* it may have been given another name */
    now_is(WAITS);
    break;
  }
}

/* ---- the service ---- */
static void marker(wchar_t *w) { wsprintfW(w, L"%sbluetooth.try", g_data); }
static void mark(int on)                               /* there while the service is being set up: found at the start, that has ended a run */
{
  wchar_t w[320];
  marker(w);
  if (!on) { DeleteFileW(w); return; }
  log_flush();
  HANDLE h = CreateFileW(w, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
}
void bt_dare(void) { held = 0; dared = 1; trouble = 0; if (news) SetEvent(news); }
int bt_lost(void) { return !g_set.hotspot_mac[0] && (g_set.hotspot_tried >= GUESSES || nowhere); }
void bt_again(void) { if (g_set.start_by_phone && hotspot_state() == 2) hotspot_ask(); if (!dared) dared = 2; if (news) SetEvent(news); }

static int library(void)
{
  if (b.tried) return b.ok;
  b.tried = 1;
  HANDLE d = dll_load("btapi4.dll");
  b.startup = dll_function(d, "BT_Startup"); b.cleanup = dll_function(d, "BT_Cleanup"); b.add_user = dll_function(d, "BTRF_RegisterUser"); b.end_user = dll_function(d, "BTRF_DeregisterUser");
  b.add_channel = dll_function(d, "BTRF_RegisterServerChannelEx"); b.end_service = dll_function(d, "BTRF_DeregisterService"); b.add_record = dll_function(d, "BTRF_AddServiceRecord");
  b.accept = dll_function(d, "BTRF_AcceptChannel"); b.reject = dll_function(d, "BTRF_RejectChannel"); b.close = dll_function(d, "BTRF_CloseChannel"); b.send = dll_function(d, "BTRF_SendData");
  b.credit = dll_function(d, "BTRF_AdvanceCredit"); b.by_credit = dll_function(d, "BTRF_CreditFlowEnabled");
  if (!d) LOGE("[bt] btapi4.dll cannot be loaded, error %u", GetLastError());
  LOG("[bt] the library: %x; %d %d, user %d %d, channel %d %d %d %d %d %d, record %d, credits %d %d (1: there)", (unsigned)d, !!b.startup, !!b.cleanup, !!b.add_user, !!b.end_user, !!b.add_channel, !!b.end_service, !!b.accept, !!b.reject,
      !!b.close, !!b.send, !!b.add_record, !!b.credit, !!b.by_credit);
  return b.ok = b.startup && b.cleanup && b.add_user && b.end_user && b.add_channel && b.end_service && b.add_record && b.accept && b.reject && b.close && b.send && b.credit && b.by_credit;
}

static void down(const char *why)
{
  if (!up) return;
  int c = stage != NOTHING ? b.close(channel) : 0, s = b.end_service(user, service), u = b.end_user(user), e = b.cleanup();
  up = 0; stage = NOTHING; told_at = 0;
  LOG("[bt] the service is taken away, %s: %d %d %d %d", why, c, s, u, e);
}

static int bring_up(void)
{
  static int told = -1;
  int step = 1, e;
  if (!library()) { service_error = -1; trouble = WHY_SERVICE; return 0; }
  mark(1);
  user = service = channel = record = 0;
  ring_out = ring_in;
  memset(&in, 0, sizeof in);
  e = b.startup();
  if (!e) {
    step = 2; e = b.add_user(on_event, &user);
    if (!e) {
      step = 3; e = b.add_channel(user, FRAME, 0, OURS, &service, &channel, SECURITY, CREDITS);
      if (!e) {
        step = 4; e = b.add_record(0x12, 0, service, number, L"Android Auto", L"", L"", 0, &record);
        if (e) b.end_service(user, service);
      }
      if (e) b.end_user(user);
    }
    if (e) b.cleanup();
  }
  mark(0);
  if (e || told) { told = e; LOG("[bt] the service for phones, step %d of 4: %d (0 is good); service %u, channel %u", step, e, service, channel); }
  service_error = e;
  if (e) { trouble = WHY_SERVICE; return 0; }
  if (trouble == WHY_SERVICE) trouble = 0;
  up = 1; now_is(NOTHING);
  net_listen();                                        /* now, so that the log shows early whether the unit lets us */
  report("ready for a phone");
  return 1;
}

static void handle(event *v)
{
  int e;
  if (v->kind != DATA) LOG("[bt] event %d, state %d%s", v->kind, v->state, v->kind == ASKS ? ": a phone asks" : v->kind == OPEN ? ": open" : v->kind == CLOSED ? ": closed" : "");
  switch (v->kind) {
  case ASKS:
    asked++;
    if (usb_free()) { e = b.accept(channel); LOG("[bt] taken: %d (0 is good, 2: under way)", e); }
    else { turned_away++; e = b.reject(channel); LOG("[bt] turned away, as there is a phone already or somebody has ended it: %d", e); }
    break;
  case OPEN:
    opened++;
    report("open");
    memset(&in, 0, sizeof in);
    tries = wants = 0; first = 1;                      /* it is told below, as soon as the hotspot is on */
    now_is(WAITS);
    LOG("[bt] credits are used: %d", b.by_credit(channel));
    break;
  case DATA:
    frames++;
    wpp_feed(&in, v->d, v->n, got);
    if (b.by_credit(channel)) b.credit(channel, 1);
    break;
  case CLOSED:
    if (stage != RUNS) now_is(NOTHING);
    else stage = RUNS;                                 /* the session goes on without it */
    break;
  }
}

static DWORD bluetooth(void *unused)
{
  static event v;
  u32 retry_at = 0, wait = 5000, closed_at = 0;
  u32 told = GetTickCount(), looked = told;
  int open = 0;                                        /* the phone holds the service open */
  (void)unused;
  for (u32 t = GetTickCount(); !ending && GetTickCount() - t < 3000; ) WaitForSingleObject(news, 500);      /* the unit is busy with its own start */
  for (;;) {
    WaitForSingleObject(news, up ? 250 : 500);
    if (ending) { down("the app closes"); net_shut(); ending = 2; return 0; }
    if (dared) {                                       /* 1: other settings, 2: only another try, for which a phone that holds the service open is asked */
      int all = dared == 1;
      dared = 0; retry_at = 0; wait = 5000; place = tries = 0;
      if (!held) trouble = 0;
      if (up && stage != RUNS && (all || !open)) { down("it is set up anew"); open = 0; }
    }
    if (!bt_on() || held) { down("it is switched off"); net_shut(); open = 0; if (held) trouble = WHY_HELD; continue; }
    if (!up) {
      if (retry_at && (int)(GetTickCount() - retry_at) < 0) continue;
      if (!session_ready() || bring_up()) { open = 0; closed_at = 0; wait = 5000; continue; }
      retry_at = (GetTickCount() + wait) | 1;
      if (wait < 60000) wait *= 2;
      continue;
    }
    if (ring_lost) { LOGE("[bt] %u events were lost", ring_lost); ring_lost = 0; }
    while (ring_out != ring_in) {
      memcpy(&v, &ring[ring_out % ROOM], sizeof v);
      __sync_synchronize();
      ring_out++;
      handle(&v);
      if (v.kind == OPEN) { open = 1; closed_at = 0; }
      if (v.kind == CLOSED) { open = 0; closed_at = GetTickCount() | 1; }
    }
    u32 now = GetTickCount();
    if (now - told > 60000 && stage != RUNS) { told = now; report("still waiting"); }
    if (over) {                                        /* a session has ended */
      over = tries = 0;
      now_is(open ? WAITS : NOTHING);
      if (!open) closed_at = now | 1;                  /* else it is asked again below, once usb_free() says so */
    }
    /* a phone that has gone quiet on the way */
    now = GetTickCount();
    if (!open) wants = 0;
    if (!open || stage == RUNS) hotspot_unneeded();
    if (judge_at && (hotspot_seen(judge_at) || (int)(now - judge_at) > 6000)) {
      judge_at = 0;
      if (!hotspot_on_since(gave_at)) LOG("[bt] the hotspot was not on all the time: that says nothing about the address");
      else { g_set.hotspot_tried++; settings_save(); LOG("[bt] so that was not its address: %d tried", g_set.hotspot_tried); }
    }
    if (wants && open && stage == TOLD) { if (!judge_at && hotspot_ready() == 1) give(); else stage_at = now; }
    if (stage == TOLD && now - stage_at > 15000) { trouble = WHY_SILENT; LOG("[bt] the phone has not asked for the network"); now_is(WAITS); }
    if (stage == JOINING && now - stage_at > 60000) { trouble = WHY_SILENT; LOG("[bt] the phone has not said whether it is on the network"); if (guesses) { judge_at = now | 1; hotspot_look(); } now_is(WAITS); }
    if (stage == JOINED && now - looked > 5000) { looked = now; net_knocks(); }      /* such a connection lives for some seconds only */
    if (stage == JOINED && now - stage_at > 25000) { trouble = WHY_ROUTE; place++; LOG("[bt] the phone is on the network but has not reached us: another of our addresses"); net_knocks(); now_is(WAITS); }
    if (stage == WAITS && open && !judge_at && (first || now - stage_at > 4000) && usb_free() && hotspot_ready() == 1) {
      if (first || ++tries < MOST_TRIES) { first = 0; tell(0); }
      else if (tries == MOST_TRIES) { LOG("[bt] %d tries: it is left at that until the phone comes again", tries); b.close(channel); }
    }
    /* whether the driver goes on listening after a phone has left is not known for sure: after a quiet half minute the service is made anew */
    if (closed_at && !open && stage == NOTHING && (int)(now - closed_at) > 30000) { closed_at = 0; down("to be made anew"); }
  }
}

int bt_tells(char *t, int cap)
{
  if (!bt_on()) return 0;
  int s = trouble;
  int off = hotspot_on() == 1 || hotspot_on() == 4, seeks = !g_set.hotspot_mac[0] && guesses, k = g_set.hotspot_tried % GUESSES + 1;
  if ((stage == TOLD || stage == JOINING) && seeks) fmt(t, cap, "Finding the car's Wi-Fi for the phone, %d of %d. Only the first time, up to ten minutes. Nothing to do ...", k, GUESSES);
  else if (stage == TOLD || stage == JOINING) fmt(t, cap, "The phone is joining the car's Wi-Fi ...");
  else if (stage == JOINED) fmt(t, cap, "The phone is on the car's Wi-Fi. Waiting for it to connect ...");
  else if (s == WHY_HELD) fmt(t, cap, "Wireless is left alone, as the last run ended while it was starting. Settings, Wireless: turn it off and on to try again.");
  else if (s == WHY_SERVICE) fmt(t, cap, "The car's Bluetooth is not ready for wireless (error %d). It is tried again.", service_error);
  else if (s == WHY_LISTEN) fmt(t, cap, "This unit does not let a phone connect. The log says more.");
  else if (s == WHY_ROUTE) fmt(t, cap, "The phone is on the car's Wi-Fi but cannot reach this app. Turn on Bluetooth internet sharing on the phone, and Bluetooth as the car's internet.");
  else if (s == WHY_SILENT) fmt(t, cap, "The phone does not go on. Unlock it and look for a question from Android Auto.");
  else if (s == -5 || s == -10) fmt(t, cap, "The phone's Wi-Fi is off. Turn it on.");
  else if (off && stage == NOTHING && hotspot_on() == 1 && !hotspot_left_off()) fmt(t, cap, "By cable, or wireless: the phone starts by itself when its Bluetooth connects, and turns the car's hotspot on. The first time, remove the car from the phone's Bluetooth and pair it again now.");
  else if (off) fmt(t, cap, "By cable, or wireless: that needs the car's Wi-Fi hotspot, which is off.");
  else if (hotspot_on() == 3) fmt(t, cap, "The car's Wi-Fi hotspot is being turned on ...");
  else if ((s == -3 || s == -11 || s == -2) && seeks) fmt(t, cap, "The phone did not get onto the car's Wi-Fi yet. The next of %d ways is tried by itself, up to ten minutes ...", GUESSES);
  else if (s == -3 || s == -11 || s == -2) fmt(t, cap, "The phone did not get onto the car's Wi-Fi. Is the car's hotspot on? See Settings, Wireless.");
  else if (s < 0) fmt(t, cap, "The phone did not start Android Auto (%d). The log says more.", s);
  else fmt(t, cap, "By cable, or wireless: the phone starts by itself when its Bluetooth connects. The first time, remove the car from the phone's Bluetooth and pair it again now.");
  return 1;
}

void bt_start(void)
{
  wchar_t w[320];
  marker(w);
  if (ihu_file_exists(w)) { held = 1; LOGE("[bt] the last run ended while the service was being set up: it is left alone until it is switched off and on"); }
  news = CreateEventW(0, 0, 0, 0);
  thread_start("bluetooth", bluetooth, 0, 0, 251);
}
void bt_end(int ms)
{
  if (!news) return;
  if (!ending) ending = 1;
  SetEvent(news);
  for (int i = 0; i < ms / 10 && ending != 2; i++) Sleep(10);
}
