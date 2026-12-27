/* hotspot.c - the name and the password of the car's own Wi-Fi hotspot, from the car itself, so that nobody has to type them (bt.c tells them the phone).
 *
 * The car's connectivity module makes the hotspot and has both. On the unit Telematics.exe speaks with it, and the car's own Wi-Fi page gets them by asking Telematics for
 * command 0x40b without any data. That only reads. Any program can ask, and the answer comes to the one that did; read out of IPILib.dll, WLAN.exe and Telematics.exe:
 *   to ask:      RequestTelematicsCommand(Telematics' name, 0x40b, 0, 0, 0, 0, 0) of IPILib.dll, which wants its one IPI_ExternalInterface to be there
 *   the answer:  a message to the queue "ipi_server_<process number>" (NProcMsgReceiver of NStandardLib.dll), which nobody else in this process has:
 *                +0 0x100a, +4 number and +8 instance (16 bits) of the sender, then packed: +10 result, +14 command, +18, +22, +26 kind (0xe0: an error), +30 length, +34 data
 *   its data:    0x70 bytes: +0 devices, +4 the name (33), +0x25 the password (65), +0x68 the band, +0x6c the state
 *
 * Command 0x400 in the same way tells what the car's Wi-Fi does: 0 nothing, 1 it is in somebody's network, 2 it is a hotspot; one of them at a time. With (2: set, 4 bytes, the
 * number) it is changed, which is what the switch on the car's page does. That is done when the user taps "Turn on", and when a phone has opened the Bluetooth service and
 * wants the hotspot (bt.c). Somebody who turns it off meanwhile wants the car in another network: then it stays off for ten minutes, unless it is tapped.
 *
 * And should that not be answered: when somebody opens the car's hotspot page, HMIManager asks WLAN.exe for the same through a memory that keeps the answer until the next
 * call, as with the voice button (wheel.c). It is only read: a number, name and password (each its length, then 16-bit letters filled up to 4 bytes), two numbers, and a 1.
 *
 * Neither name nor password is ever in the log. */
#include "unit.h"
#include "air.h"

#define COMMAND 0x40bu
#define MODE 0x400u
#define ANSWER 0x100au
#define QUEUE 0x2000
static struct {
  int tried, ok;
  void *(*instance)(void);
  void (*make)(void *);
  int (*request)(const void *to, int command, u32, u32, u32, u32 length, const u8 *data);
  const void *telematics;
  void *(*queue)(void *);
  int (*open)(void *, const wchar_t *name, u32 size, u32 count), (*close)(void *), (*receive)(void *, u8 *to, u32 cap, u32 *got, u32 ms);
} t;
static u32 iface[512], box[64];                        /* objects of the unit's, with more room than they take (0x600 and 0x34 bytes) */
static HANDLE wake;
static volatile int state, asking, ending, again, left_alone;
static u32 asked_at;
enum { NAME, HOW, SWITCH };                            /* the questions */
static int question;
static volatile int mode = -1, wanted, refused;        /* what the car's Wi-Fi does, -1 not known; the user wants the hotspot on; that has not worked */
static volatile u32 wanted_at;
static volatile u32 seen_at, on_since, off_at, need_at;  /* the last answer to that; since when it is on; when somebody has turned it off; a phone wants it */
static volatile int look_now;
static volatile u32 forgiven_at;

volatile unsigned hotspot_changes;
int hotspot_state(void) { return bt_away() ? (int)g_air->hotspot_state : state; }
int hotspot_on(void) { return bt_away() ? (int)g_air->hotspot : mode == 2 ? 2 : wanted_at ? 3 : mode < 0 || mode > 2 ? 0 : refused ? 4 : 1; }
void hotspot_turn_on(void) { if (bt_away()) { g_air->turn_on++; return; } if (mode == 2 || wanted_at) return; refused = 0; off_at = 0; wanted_at = GetTickCount() | 1; wanted = 1; if (wake) SetEvent(wake); }

/* A phone is here and wants the hotspot. 1: it is on, or nobody can say whether; 0: that is being found out, or it is being turned on; -1: it is off and stays so */
int hotspot_ready(void)
{
  u32 now = GetTickCount();
  if (!need_at) { need_at = now | 1; hotspot_look(); }
  if (state > 1) return 1;                             /* the car tells us nothing */
  if (!seen_at || (int)(seen_at - need_at) < 0) {      /* what was seen before the phone came may no longer be so */
    if ((int)(now - need_at) < (mode < 0 ? 3000 : 6000)) return 0;      /* signed: "| 1" may lie a moment ahead */
    if (mode < 0) return 1;
  }
  if (mode == 2) return (int)(now - on_since) >= 4000;        /* a radio that has just been turned on is not on the air yet */
  if (wanted_at) return 0;
  if (hotspot_left_off()) return -1;
  LOG("[hotspot] a phone wants the hotspot, which is off: it is turned on");
  hotspot_turn_on();
  return 0;
}
/* For a phone that has just come. That the hotspot is off then can come from the car's own start as well, not only from somebody who wants it so */
void hotspot_forgive(void) { off_at = 0; refused = 0; forgiven_at = GetTickCount() | 1; }
void hotspot_unneeded(void) { need_at = 0; }
int hotspot_left_off(void) { return refused || (off_at && (int)(GetTickCount() - off_at) < 600000); }
void hotspot_look(void) { look_now = 1; if (wake) SetEvent(wake); }
/* 1: seen after that moment */
int hotspot_seen(u32 since) { return seen_at && (int)(seen_at - since) >= 0; }
/* 1: on from then until it was last seen, or not known */
int hotspot_on_since(u32 since) { return mode < 0 || (mode == 2 && (int)(since - on_since) >= 0); }

static void marker(wchar_t *w) { wsprintfW(w, L"%shotspot.try", g_data); }
static void mark(int on)                               /* there while the car is being asked: found at the start, that has ended a run */
{
  wchar_t w[320];
  marker(w);
  if (!on) { DeleteFileW(w); return; }
  log_flush();
  HANDLE h = CreateFileW(w, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
}

/* 1: these can be a hotspot's */
static int taken(const char *from, const char *name, const char *key)
{
  int a = (int)strlen(name), b = (int)strlen(key);
  if (a < 1 || a > 32 || b < 8 || b > 63) { LOG("[hotspot] %s: a name of %d letters and a password of %d: not usable", from, a, b); return 0; }
  int other = !str_eq(name, g_set.hotspot_name) || !str_eq(key, g_set.hotspot_key);
  LOG("[hotspot] %s: name and password are there, %s", from, other ? "new ones" : "the same as before");
  if (other) { settings_hotspot(1, key); settings_hotspot(0, name); settings_save(); hotspot_changes++; }
  state = 1;
  if (other) bt_again();                               /* not bt_dare: a Bluetooth that is left alone after a bad end stays so */
  return 1;
}

/* ---- the car is asked ---- */
static int library(void)
{
  if (t.tried) return t.ok;
  t.tried = 1;
  HANDLE s = dll_load("NStandardLib.dll"), i = dll_load("IPILib.dll");
  t.queue = dll_function(s, "??0NProcMsgReceiver@@QAA@XZ"); t.open = dll_function(s, "?Create@NProcMsgReceiver@@QAAHPB_WKG@Z");
  t.close = dll_function(s, "?Destroy@NProcMsgReceiver@@QAAHXZ"); t.receive = dll_function(s, "?ReceiveMsg@NProcMsgReceiver@@QAA?AW4NPROC_MSG_RESULT@@PAEKPAKK@Z");
  t.instance = dll_function(i, "?GetInstance@IPI_ExternalInterface@@KAPAV1@XZ"); t.make = dll_function(i, "??_FIPI_ExternalInterface@@QAAXXZ");
  t.request = dll_function(i, "?RequestTelematicsCommand@IPI_Unknown@@SA?AW4IPI_RESULT@@ABVNString@@HKKKKPAE@Z"); t.telematics = dll_function(i, "?IPI_APLNAME_TELEMATICS@@3VNString@@B");
  return t.ok = t.queue && t.open && t.close && t.receive && t.instance && t.make && t.request && t.telematics;
}

static int open_box(void)
{
  wchar_t name[40];
  if (!library()) return 0;
  if (!t.instance()) t.make(iface);
  u32 *me = t.instance();                              /* +4 the number of this process, as the unit's own libraries write it; +0x84 its queue, if it has made one */
  if (!me) { LOGE("[hotspot] the unit's library gives no way to ask"); return 0; }
  if (me[0x84 / 4]) { LOGE("[hotspot] somebody else in this process takes the answers"); return 0; }
  wsprintfW(name, L"ipi_server_%X", me[1]);
  t.queue(box);
  int ok = t.open(box, name, QUEUE, 1);
  if (!ok) LOGE("[hotspot] no queue for the answer, error %u", GetLastError());
  return ok;
}

/* On a thread of its own: the call waits for the other side, however long that takes. */
static DWORD ask(void *unused)
{
  (void)unused;
  u32 at = GetTickCount();
  mark(1);
  static u32 hotspot = 2;
  int q = question, e = q == SWITCH ? t.request(t.telematics, (int)MODE, 0, 0, 2, 4, (const u8 *)&hotspot) : t.request(t.telematics, (int)(q == HOW ? MODE : COMMAND), 0, 0, 0, 0, 0);
  if (!ending) mark(0);
  static int told[3] = { -1, -1, -1 };
  if (e != told[q] || q == SWITCH) { told[q] = e; LOG("[hotspot] the car is %s: %d (0 is good), %u ms", q == NAME ? "asked" : q == HOW ? "asked what its Wi-Fi does" : "told to turn its hotspot on", e, GetTickCount() - at); }
  __sync_synchronize();
  asking = 0;
  return 0;
}

static u32 word(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static int answered(const u8 *m, u32 n)
{
  char name[34], key[66];
  if (n < 34 || word(m) != ANSWER) return 0;
  u32 len = word(m + 30);
  if (word(m + 14) == MODE) {
    int now = word(m + 26) == 0xE0 || len < 4 || len > n - 34 ? -1 : (int)word(m + 34);
    if (now != mode || now < 0) LOG("[hotspot] the car's Wi-Fi: %d (0 nothing, 1 in a network, 2 it is a hotspot); result %d, %x, %u bytes", now, (int)word(m + 10), word(m + 26), len);
    if (now >= 0) {
      u32 t0 = GetTickCount();
      if (now == 2 && mode != 2) on_since = mode < 0 ? t0 - 60000 : t0;      /* the first answer: it has been on before */
      if (now != 2 && mode == 2) {                     /* seen only now that a phone has come: it can have been off since the last drive */
        if (forgiven_at && (int)(t0 - forgiven_at) < 10000) LOG("[hotspot] it has gone off since the last visit of a phone");
        else { off_at = t0 | 1; LOG("[hotspot] somebody has turned it off: it is left so for a while"); }
      }
      mode = now; seen_at = t0 | 1;
    }
    if (mode == 2) refused = 0, wanted_at = 0;
    return 1;
  }
  if (word(m + 14) != COMMAND) return 0;
  LOG("[hotspot] the car answers: result %d, %u, %u, %x, %u bytes", (int)word(m + 10), word(m + 18), word(m + 22), word(m + 26), len);
  if (word(m + 26) == 0xE0 || len < 0x70 || len > n - 34) return 0;      /* 0xE0: it went wrong, as the car's own page takes it */
  const u8 *d = m + 34;
  memcpy(name, d + 4, 33); name[33] = 0;
  memcpy(key, d + 0x25, 65); key[65] = 0;
  LOG("[hotspot] band %u, state %u, devices %u", word(d + 0x68), word(d + 0x6c), word(d));
  return taken("the car's answer", name, key);
}

/* ---- the car's own page is read along ---- */
static int text16(char *to, int cap, const volatile u32 *p, u32 n)      /* 16-bit letters as UTF-8; 0: it cannot be a name */
{
  const volatile WORD *w = (const volatile WORD *)p;
  int o = 0;
  for (u32 i = 0; i < n; i++) {
    u32 c = w[i];
    if (c < 32 || c == 127) return 0;
    if (c >= 0xD800 && c < 0xDC00 && i + 1 < n && (w[i + 1] & 0xFC00) == 0xDC00) c = 0x10000 + ((c & 0x3FF) << 10) + (w[++i] & 0x3FFu);
    int k = c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
    if (o + k >= cap) return 0;
    if (k == 1) to[o] = (char)c;
    else {
      for (int j = k - 1; j; j--) { to[o + j] = (char)(0x80 | (c & 63)); c >>= 6; }
      to[o] = (char)((k == 2 ? 0xC0 : k == 3 ? 0xE0 : 0xF0) | c);
    }
    o += k;
  }
  to[o] = 0;
  return o;
}
static int page(const volatile u32 *q, char *name, char *key)
{
  const volatile u32 *p = q + 4;                       /* behind room, written, read, state */
  if (p[0] > 64) return 0;                             /* the number of a function: a call, not an answer */
  u32 n = p[1];
  if (n < 1 || n > 32 || !text16(name, 33, p + 2, n)) return 0;
  p += 2 + (n + 1) / 2;
  u32 k = p[0];
  if (k < 8 || k > 63 || text16(key, 64, p + 1, k) != (int)k) return 0;
  p += 1 + (k + 1) / 2;
  return p[0] < 256 && p[1] < 256 && p[2] == 1;
}
static void overhear(void)
{
  static const volatile u32 *info, *call;
  static HANDLE hi, hc;
  static int id = -1;
  static u32 looked;
  char a[2][33], b[2][64];
  u32 now = GetTickCount();
  if (!looked || now - looked > 3000) {
    looked = now | 1;
    if (!info) info = fdb_memory(L"UI_FUNCDB_SHAREDINFO_MEMORY", &hi);
    int i = info ? fdb_number(info, "WLAN") : -1;
    if (i != id || !call) {
      wchar_t name[48];
      if (call) { UnmapViewOfFile((void *)(call - 1)); CloseHandle(hc); call = 0; }
      id = i;
      wsprintfW(name, L"UI_FUNCDB_QUEUE_FUNCTION_%02d", id);
      if (id >= 0) call = fdb_memory(name, &hc);
      if (call && call[-1] < 0x200) { UnmapViewOfFile((void *)(call - 1)); CloseHandle(hc); call = 0; }
      if (call) LOG("[hotspot] the car's own Wi-Fi page can be read along, program %d", id);
    }
  }
  if (!call || !page(call, a[0], b[0])) return;
  Sleep(20);                                           /* it is written word by word */
  if (page(call, a[1], b[1]) && str_eq(a[0], a[1]) && str_eq(b[0], b[1])) taken("the car's own Wi-Fi page", a[0], b[0]);
}

static DWORD hotspot_thread(void *unused)
{
  static u8 m[QUEUE];
  int opened = 0, useless = 0, tries = 0, looks = 0;
  u32 next = 0, look = 0, since = GetTickCount();
  (void)unused;
  for (; !ending && GetTickCount() - since < 5000; ) WaitForSingleObject(wake, 500);      /* the unit is busy with its own start */
  for (;;) {
    if (ending) { if (opened && !asking) t.close(box); ending = 2; return 0; }
    if (again) { again = 0; next = look = 0; tries = looks = 0; if (state) { state = 0; since = GetTickCount(); } }
    if (wanted_at && (int)(GetTickCount() - wanted_at) > 20000) { wanted = 0; wanted_at = 0; refused = 1; LOG("[hotspot] the car has not turned it on"); }
    if (bt_away() || !g_set.start_by_phone || (state == 1 && (useless || left_alone || !usb_free()))) {      /* nothing to find out */
      if (opened && !asking) { t.close(box); opened = 0; next = look = 0; }
      WaitForSingleObject(wake, 1000);
      continue;
    }
    u32 now = GetTickCount();
    if (!left_alone && !useless && !opened && (!next || (int)(now - next) >= 0)) {
      mark(1); opened = open_box(); mark(0);
      if (!opened) { useless = !t.ok; next = (now + 10000) | 1; }
    }
    if (look_now && !asking) { look_now = 0; look = 0; }
    int q = wanted ? SWITCH : state != 1 && (!next || (int)(now - next) >= 0) ? NAME : state == 1 && (!look || (int)(now - look) >= 0) ? HOW : -1;
    if (opened && !asking && q >= 0) {
      asking = 1; asked_at = now | 1; question = q;
      if (q == NAME) next = (now + (++tries < 7 ? 10000 : 60000)) | 1;
      else if (q == HOW) look = (now + (wanted_at ? 2000 : need_at ? 5000 : mode != 2 && ++looks < 30 ? 10000 : 60000)) | 1;
      else { wanted = 0; looks = 0; look = (now + 2000) | 1; }
      if (!thread_start("hotspot ask", ask, 0, 0, 251)) asking = 0;
    }
    if (opened) {
      u32 got = 0;
      int r = t.receive(box, m, sizeof m, &got, state == 1 && !asking ? 500 : 100);      /* 0 a message, 3 none */
      if (!r) answered(m, got);
      else if (r != 3) Sleep(100);
    } else WaitForSingleObject(wake, 100);
    if (state != 1) overhear();
    if (asking && asked_at && GetTickCount() - asked_at > 5000) { asked_at = 0; mark(0); }      /* it hangs, but has not ended the run */
    if (!state && (left_alone || useless || GetTickCount() - since > 45000)) {
      state = left_alone ? 3 : 2;
      LOG("[hotspot] the car has not told it%s: its own hotspot page is waited for", left_alone ? " (not asked, as the last run ended while it was)" : asking ? " (the question has not returned)" : "");
    }
  }
}

void hotspot_ask(void) { if (bt_away()) { g_air->ask++; return; } again = 1; left_alone = 0; if (wake) SetEvent(wake); }
void hotspot_start(void)
{
  wchar_t w[320];
  marker(w);
  if (ihu_file_exists(w)) { left_alone = 1; LOGE("[hotspot] the last run ended while the car was being asked: it is left alone until it is switched off and on"); }
  wake = CreateEventW(0, 0, 0, 0);
  thread_start("hotspot", hotspot_thread, 0, 0, 252);
}
void hotspot_end(void)                                 /* the app leaves in good order */
{
  if (!wake) return;
  if (!ending) ending = 1;
  if (asking) mark(0);
  SetEvent(wake);
}
