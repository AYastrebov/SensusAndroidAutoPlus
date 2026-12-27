/* car.c - what the car says: whether it drives, day or night, what else runs, and the things worth knowing in a log */
#include "unit.h"
volatile int car_stock_app;

void *qvi(const char *name)
{
  static HANDLE dll;
  static int tried;
  if (!tried) { tried = 1; dll = dll_load("QtVictoriaIF.dll"); }
  return dll_function(dll, name);
}

/* ---- driving: AbstractQVICIFHUInfoCallBack. Its third entry tells the speed level and whether the driver's use of the screen is
 * restricted. Nothing gives the present value, so it counts as restricted until told otherwise. ---- */
static void hu_other(void *self, int a, int b) { (void)self; static int told; if (told++ < 30) LOGD("[car] another message: %x %x", a, b); }
static void hu_gone(void *self) { (void)self; }
static void hu_speed(void *self, int level, int r)
{
  static int before = -1;
  (void)self;
  r = (r & 0xFF) != 0;
  if (before != level * 2 + r) LOG("[car] speed level %d, the driver is %s", level, r ? "restricted" : "free to use everything");
  before = level * 2 + r;
  session_driving(r);
}
static void *const hu_calls[20] = { (void *)hu_gone, (void *)hu_other, (void *)hu_speed, (void *)hu_other, (void *)hu_other, (void *)hu_other, (void *)hu_other, (void *)hu_other, (void *)hu_other, (void *)hu_other,
                                    (void *)hu_other, (void *)hu_other, (void *)hu_other, (void *)hu_other, (void *)hu_other, (void *)hu_other, (void *)hu_other, (void *)hu_other, (void *)hu_other, (void *)hu_other };
static const void *const hu_listener[1] = { hu_calls };

/* ---- what runs ---- */
typedef struct { DWORD size, usage, id, heap, module, threads, parent; LONG priority; DWORD flags; wchar_t exe[260]; DWORD base, key; } process_entry;
typedef struct { DWORD size, module, process, global_usage, process_usage; BYTE *base; DWORD bytes; HANDLE handle; wchar_t name[260], path[260]; DWORD flags; } module_entry;
static HANDLE (*snapshot)(DWORD, DWORD);
static BOOL (*snapshot_close)(HANDLE), (*first)(HANDLE, void *), (*next)(HANDLE, void *), (*mod_first)(HANDLE, void *), (*mod_next)(HANDLE, void *);

static int alike(const wchar_t *a, const char *b)
{
  for (; *a && *b; a++, b++) if ((*a | 32) != (*b | 32)) return 0;
  return !*a && !*b;
}

void car_processes(int all)
{
  static process_entry p;
  int found = 0;
  if (!snapshot || !first || !next) return;
  HANDLE h = snapshot(2 | 0x40000000, 0);
  if (h == INVALID_HANDLE_VALUE || !h) { LOGD("[car] no list of programs, error %u", GetLastError()); return; }
  p.size = sizeof p;
  if (first(h, &p)) do {
    if (alike(p.exe, "AndroidAuto.exe")) found = 1;
    if (all) LOGD("[car] runs: %S, id %x, %u threads", p.exe, p.id, p.threads);
    p.size = sizeof p;
  } while (next(h, &p));
  if (snapshot_close) snapshot_close(h); else CloseHandle(h);
  if (found != car_stock_app) LOG("[car] the car's own Android Auto %s", found ? "is running" : "has ended");
  car_stock_app = found;
}

static void modules(void)                              /* where our own DLLs lie: a crash gives only an address */
{
  static module_entry m;
  if (!snapshot || !mod_first || !mod_next) return;
  HANDLE h = snapshot(8, 0);
  if (h == INVALID_HANDLE_VALUE || !h) return;
  m.size = sizeof m;
  if (mod_first(h, &m)) do { LOGD("[car] module %S at %x, %x bytes", m.name, (u32)m.base, m.bytes); m.size = sizeof m; } while (mod_next(h, &m));
  if (snapshot_close) snapshot_close(h);
}

/* how busy each processor was since the last time */
static void processors(void)
{
  static BOOL (*idle)(DWORD, DWORD *);
  static u32 was[4], at;
  static int looked;
  if (!looked) { looked = 1; idle = dll_function(dll_load("coredll.dll"), "CeGetIdleTimeEx"); if (!idle) LOG("[car] the unit does not tell how busy it is"); }
  if (!idle) return;
  u32 now = GetTickCount(), ms = now - at;
  char t[120];
  int o = 0;
  for (u32 i = 0; i < 4; i++) {
    DWORD v = 0;
    if (!idle(i + 1, &v)) break;
    u32 free_ms = v - was[i];
    was[i] = v;
    if (at && ms) o += fmt(t + o, (int)sizeof t - o, "%s%u%%", o ? ", " : "", free_ms >= ms ? 0 : 100 - free_ms * 100 / ms);
  }
  at = now;
  if (o) LOGD("[car] processors busy: %s", t);
}

/* ---- the driver display: only read, the car's menu sets it ---- */
static volatile int small_display, display_view = -1;
int car_small_display(void) { return small_display; }
int car_display_view(void) { return display_view; }

/* Not on an IHU 3.0: nothing of this was ever asked there, and what the numbers mean there is not known.
 * The kind is what the car's own DIMManager.exe takes for the size of the display (1: the 8-inch one, which gets no picture of any app; 2: the
 * 12.3-inch one). It is read anew each time, and 1 counts when it was said twice in a row: a unit may not know it at first. */
static void look_at_display(void *user, int (*view_of)(void *), int (*theme_of)(void *))
{
  static u32 setting[64];                              /* an APS_SystemSetting has 108 bytes */
  static void *(*make)(void *);
  static int (*kind_of)(void *);
  static void (*drop)(void *);
  static int asked, kind = -1, theme = -1;
  if (!asked) {
    HANDLE as = dll_load("AppSettingLib.dll");
    asked = 1;
    make = dll_function(as, "??0APS_SystemSetting@@QAA@XZ");
    kind_of = dll_function(as, "?GetCombinedInstrument@APS_SharedMemoryCarConfigGetter@@QAAEXZ");
    drop = dll_function(as, "??1APS_SystemSetting@@UAA@XZ");
  }
  if (make && kind_of && drop) {
    make(setting); int k = kind_of(setting) & 0xFF; drop(setting);
    int small = k == 1 && kind == 1;
    if (k != kind) { kind = k; LOG("[car] the driver display is of kind %d", k); }
    if (small != small_display) {
      small_display = small;
      LOG("[car] %s", small ? "that is the 8-inch one, which shows no map: the phone is not asked for one" : "that is not the 8-inch one after all: the map is asked for again");
      session_map(small ? 0 : g_set.map && g_set.display);
    }
  }
  int v = user && view_of ? view_of(user) & 0xFF : -1, t = user && theme_of ? theme_of(user) & 0xFF : -1;
  if (v == display_view && t == theme) return;
  display_view = v; theme = t;
  LOG("[car] the driver display is set to view %d, theme %d", v, t);
}

/* ---- */
static DWORD car_thread(void *unused)
{
  unsigned char (*map_mode)(void *) = 0;
  void *(*settings_make)(void *) = 0;
  void (*settings_drop)(void *) = 0;
  static u32 user_settings[64];
  int night = -1;
  (void)unused;
  Sleep(1000);
  HANDLE th = dll_load("toolhelp.dll");
  snapshot = dll_function(th, "CreateToolhelp32Snapshot"); snapshot_close = dll_function(th, "CloseToolhelp32Snapshot");
  first = dll_function(th, "Process32First"); next = dll_function(th, "Process32Next");
  mod_first = dll_function(th, "Module32First"); mod_next = dll_function(th, "Module32Next");
  car_processes(1);
  modules();
  void *(*info)(void) = qvi("?GetInstance@QVICIFHUInfo@@SAPAV1@XZ");
  unsigned char (*listen)(void *, const void *) = qvi("?AddEventCallback@QVICIFHUInfo@@QAA_NPBVAbstractQVICIFHUInfoCallBack@@@Z");
  void *hu = info ? info() : 0;
  LOG("[car] the car's speed messages are heard: %d. Until one comes, the phone is told that the car drives", hu && listen ? listen(hu, hu_listener) & 0xFF : 0);
  HANDLE as = dll_load("AppSettingLib.dll");
  settings_make = dll_function(as, "??0APS_UserDataSetting@@QAA@XZ");
  map_mode = dll_function(as, "?GetNightMode@APS_UserDataSetting@@QAAEXZ");
  settings_drop = dll_function(as, "??1APS_UserDataSetting@@UAA@XZ");
  int (*view_of)(void *) = dll_function(as, "?GetDriverDisplayBackGroundSettings@APS_UserDataSetting@@QAAEXZ");
  int (*theme_of)(void *) = dll_function(as, "?GetDriverDisplaySkinSettings@APS_UserDataSetting@@QAAEXZ");
  const int readable = settings_make && settings_drop, display = !old_unit();
  for (u32 i = 0; ; i++) {
    int n = g_set.night == 2;
    const int made = readable && (display || (!g_set.night && map_mode));      /* an IHU 3.0: only for the night, as ever */
    if (made) settings_make(user_settings);
    if (!g_set.night && made && map_mode) n = (map_mode(user_settings) & 0xFF) == 1;
    if (display) look_at_display(made ? user_settings : 0, view_of, theme_of);
    if (made) settings_drop(user_settings);
    if (n != night) { night = n; LOG("[car] %s%s", n ? "night" : "day", g_set.night ? " (as set by hand)" : ""); session_night(n); }
    if (i % 3 == 2) processors();
    if (i % 15 == 14) {
      DWORD m[8] = { 32 }, room[2] = { 0, 0 };
      GlobalMemoryStatus(m);
      GetDiskFreeSpaceExW(g_data, room, 0, 0);
      LOGD("[car] memory in use %u%%, free %u of %u kB, address space free %u kB; disk free %u MB", m[1], m[3] >> 10, m[2] >> 10, m[7] >> 10, room[0] >> 20 | room[1] << 12);
      car_processes(0);
    }
    Sleep(2000);
  }
  return 0;
}
void car_start(void) { thread_start("car", car_thread, 0, 0, 252); }
