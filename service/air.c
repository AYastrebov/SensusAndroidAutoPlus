/* air.c - the service's half of wireless: the phone starts Android Auto although nobody has opened the app.
 *
 * bt.c and hotspot.c do here what they do in the app. This file is what they have around them there: whether a phone may come, opening the app when one
 * has come (IPI_QtArbiter::RequestActivateQtApplication, as Homebrew does it for "Start with car"), and what is passed between the two programs (src/air.h).
 *
 * The unit starts this program by itself, so an end of it must never become a circle: nobody knows a sure way back for a unit that restarts for ever.
 * "air.try" is written before anything else is done, and again when a phone comes, and is taken away after a minute and a half of running. Found at the
 * next start, that one does nothing at all for wireless, not even a log of its own; the one after it tries again. So at least every second start is quiet,
 * and in that one the app can be removed. */
#include "../src/air.h"
#include "../ihu/thread.h"

enum { SETTLED = 90000, MOST_OPENS = 3 };
static int running, closed, had_view, opens;                    /* the user has closed the app during a session; it was there a moment ago; how often it was asked for in this visit */
static u32 opened_at, began;
static volatile int opening;

/* ---- what the app's files need, and the app has in others ---- */
int session_ready(void) { return 1; }                  /* the certificate is the app's business */
int permit_ask(const char *host) { (void)host; return 0; }
const volatile u32 *fdb_memory(const wchar_t *name, HANDLE *h) { (void)name; (void)h; return 0; }
int fdb_number(const volatile u32 *info, const char *name) { (void)info; (void)name; return -1; }
int old_unit(void)
{
  static int known = -1;
  if (known < 0) { HANDLE h = LoadLibraryW(L"libomxr_core.dll"); known = !h; if (h) FreeLibrary(h); }
  return known;
}

void touch_stack(int pages)
{
  char page[3800];
  page[0] = page[3799] = (char)pages;
  __asm__ volatile("" : : "r"(page) : "memory");       /* or the compiler keeps only the two bytes */
  if (pages > 1) touch_stack(pages - 1);
  __asm__ volatile("" : : "r"(page) : "memory");       /* not a tail call */
}

static void marker(wchar_t *w) { wsprintfW(w, L"%sair.try", g_data); }

/* ---- the app ---- */
static int view_runs(void)
{
  SetLastError(0);
  HANDLE h = CreateEventW(0, 1, 0, L"AAProdigy_view");
  int there = h && GetLastError() == 183;
  if (h) CloseHandle(h);
  return there;
}
static int view_tells(void) { return g_air && g_air->view_at && (int)(GetTickCount() - g_air->view_at) < 4000; }
int air_view_busy(void) { return g_air && g_air->busy && view_runs(); }

static int on_cable(void)                              /* a phone as an accessory. The code is the driver's own for "is one connected", as in service.c: it only asks */
{
  static u32 at;
  static int was;
  if (at && (int)(GetTickCount() - at) < 1000) return was;
  at = GetTickCount() | 1;
  DWORD v = 0, got = 0;
  HANDLE a = CreateFileW(L"AOA1:", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
  was = a != INVALID_HANDLE_VALUE && DeviceIoControl(a, 0x80002024u, 0, 0, &v, 4, &got, 0) && v == 1;
  if (a != INVALID_HANDLE_VALUE) CloseHandle(a);
  return was;
}
int usb_free(void)
{
  if (view_tells() && view_runs()) return g_air->free != 0;
  return !closed && !on_cable();
}

/* The unit's app manager opens it. The number of the package goes by reference and the call destroys it; the 0 is "restart" in its log. It can wait for
 * the other side for long, so it has a thread of its own, and is not asked again before that has come back. */
static DWORD open_it(void *unused)
{
  static u32 iface[512], id[4];
  (void)unused;
  HANDLE s = dll_load("NStandardLib.dll"), i = dll_load("IPILib.dll");
  void *(*text)(void *, const wchar_t *) = dll_function(s, "??0NString@@QAA@PB_W@Z");
  int (*ask)(void *, int) = dll_function(i, "?RequestActivateQtApplication@IPI_QtArbiter@@SA?AW4IPI_RESULT@@VNString@@H@Z");
  void *(*instance)(void) = dll_function(i, "?GetInstance@IPI_ExternalInterface@@KAPAV1@XZ");
  void (*make)(void *) = dll_function(i, "??_FIPI_ExternalInterface@@QAAXXZ");
  if (text && ask && instance && make) {
    if (!instance()) make(iface);
    if (instance()) {
      u32 t = GetTickCount();
      text(id, L"0x000000DA");
      int e = ask(id, 0);
      LOG("[air] the unit is asked to open the app: %d (0 is good), %u ms", e, GetTickCount() - t);
    } else LOGE("[air] the unit's library gives no way to ask for the app");
  }
  __sync_synchronize();
  opening = 0;
  return 0;
}
int air_app(void)
{
  static int told;
  if (view_runs()) {
    int there = view_tells() && g_air->listens;
    if (there != told) { told = there; if (there) LOG("[air] the app is open and listens, %u ms after it was asked for", opened_at ? GetTickCount() - opened_at : 0); }
    return there;
  }
  told = 0;
  if (opening || closed || opens >= MOST_OPENS || (opened_at && (int)(GetTickCount() - opened_at) < 20000)) return 0;
  opens++; opened_at = GetTickCount() | 1; opening = 1;
  if (!thread_start("open the app", open_it, 0, 0, 251)) opening = 0;
  return 0;
}
static int mark(void)                                  /* 1: it is on the disk */
{
  wchar_t w[320];
  DWORD put = 0;
  marker(w);
  HANDLE h = CreateFileW(w, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL | 0x80000000u, 0);     /* FILE_FLAG_WRITE_THROUGH */
  if (h == INVALID_HANDLE_VALUE) return 0;
  int ok = WriteFile(h, "1", 1, &put, 0) && put == 1;
  FlushFileBuffers(h); CloseHandle(h);
  if (ok) began = GetTickCount() | 1;
  return ok;
}
static void settled(void) { wchar_t w[320]; if (began) { began = 0; marker(w); DeleteFileW(w); } }
void air_fresh(void)
{
  mark();                                              /* what a phone brings about is what has run the least */
  LOG("[air] a phone that was not here a moment ago");
  closed = opens = 0; opened_at = 0;
  hotspot_forgive();
  if (g_air) g_air->fresh++;
}

/* ---- between the two ---- */
void air_tick(void)
{
  static u32 came, over, dare, again, ask, turn_on, reload_at;
  static char t[300];
  air_share *a = g_air;
  u32 now = GetTickCount();
  if (began && (int)(now - began) > SETTLED) settled();
  if (!a) return;
  if (came != a->came) { came = a->came; bt_connected((int)a->kind); }
  if (over != a->over) { over = a->over; bt_over(); }
  if (dare != a->dare) { dare = a->dare; reload_at = (now + 700) | 1; }      /* the app saves them right after it has said so */
  if (reload_at && (int)(now - reload_at) >= 0) { reload_at = 0; settings_reload(); bt_dare(); hotspot_ask(); }
  if (again != a->again) { again = a->again; opens = 0; bt_again(); }
  if (ask != a->ask) { ask = a->ask; hotspot_ask(); }
  if (turn_on != a->turn_on) { turn_on = a->turn_on; hotspot_turn_on(); }
  int runs = view_runs();
  if (had_view && !runs && bt_session()) { closed = 1; bt_over(); LOG("[air] the app was closed during a session: it is not opened again for this visit of the phone"); }
  had_view = runs;
  int says = bt_tells(t, sizeof t);
  for (int i = 0; i < (int)sizeof t; i++) { a->text[i] = t[i]; if (!t[i]) break; }
  a->tells = (u32)says; a->expects = (u32)bt_expects(); a->lost = (u32)bt_lost();
  a->hotspot = (u32)hotspot_on(); a->hotspot_state = (u32)hotspot_state(); a->changes = hotspot_changes;
  a->service_at = now | 1;
}

/* `data` with the backslash. Its log is data\logs\air-NNNN.log, and air.log in the folder all apps share.
 * 1: begun, 0: the last start ended early, so nothing is done, -1: no mark can be written, so nothing is done either */
int air_start(const wchar_t *app, const wchar_t *data)
{
  wchar_t w[320];
  g_app = app; g_data = data;
  marker(w);
  if (ihu_file_exists(w)) { DeleteFileW(w); return 0; }
  if (!mark()) return -1;
  log_start(L"air");
  LOG("[air] Android Auto+ " APP_VERSION ": wireless from the start of the car on");
  log_run();
  settings_load();
  net_start();
  air_open();
  if (!g_air) { settled(); return 1; }                   /* the app would not know of it, and do the same beside it */
  running = 1;
  bt_start();
  hotspot_start();
  return 1;
}
void air_end(void) { if (!running) return; hotspot_end(); bt_end(1000); settled(); log_flush(); }
