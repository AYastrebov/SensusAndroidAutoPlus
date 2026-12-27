/* settings.c - data\settings.txt: lines "name = value". The same file on a USB stick, in the folder AAProdigy, is taken over. */
#include "unit.h"
#include "wpp.h"

settings g_set = { 720, 30, 100, 1, 0, 0, 4, 0, 1, 1, 0, 748, 856, 1, 2, 0, 240, 1, "", "", 1, 0, "", "", "", 0, 1, 1, 0, 0, 0, 0, 0, 140, 0 };      /* the last three: hotspot_tried, live_dpi, map_theme */
static const struct { const char *name; int *at, from, to; } all[] = {
  { "resolution", &g_set.resolution, 480, 1080 }, { "fps", &g_set.fps, 30, 60 }, { "size", &g_set.size, 60, 180 }, { "microphone", &g_set.mic, 0, 1 },
  { "night", &g_set.night, 0, 2 }, { "hide_clock", &g_set.hide_clock, 0, 1 }, { "pictures_ahead", &g_set.unacked, 1, 10 }, { "right_hand_drive", &g_set.right_hand_drive, 0, 1 },
  { "take_over", &g_set.take_over, 0, 2 }, { "guidance_over_radio", &g_set.radio_guidance, 0, 1 }, { "keep_pictures", &g_set.sample, 0, 1 }, { "protocol", &g_set.protocol, 1, 7 },
  { "wireless", &g_set.wireless, 0, 1 }, { "driver_display", &g_set.display, 0, 2 }, { "driver_display_map", &g_set.map, 0, 3 }, { "map_dpi", &g_set.map_dpi, 120, 480 }, { "full_width", &g_set.full_w, 300, 768 }, { "full_height", &g_set.full_h, 300, 1024 },
  { "portrait", &g_set.portrait, 0, 1 }, { "full_screen", &g_set.full, 0, 1 }, { "small_layout", &g_set.small_layout, 0, 1 }, { "dpi", &g_set.dpi, 0, 400 },
  { "start_by_phone", &g_set.start_by_phone, 0, 1 }, { "hotspot_route", &g_set.hotspot_kind, 0, 4 },
  { "from_car_start", &g_set.from_car_start, 0, 2 }, { "decoder_30", &g_set.decoder_30, 0, 1 }, { "map_card", &g_set.map_card, 0, 1 }, { "hotspot_tried", &g_set.hotspot_tried, 0, 9999 },
  { "live_map_dpi", &g_set.live_dpi, 80, 240 }, { "map_theme", &g_set.map_theme, 0, 2 } };
#define COUNT (int)(sizeof all / sizeof *all)

/* a name, a password or an address of the car's hotspot: all of the line, with what is inside it, and never in the log */
static int hotspot(const char *name, const char *v, u32 n)
{
  struct { const char *name; char *to; u32 most; } f[3] = { { "hotspot_name", g_set.hotspot_name, 32 }, { "hotspot_password", g_set.hotspot_key, 63 }, { "hotspot_address", 0, 40 } };
  char t[64];
  for (int k = 0; k < 3; k++) {
    if (!str_eq(name, f[k].name)) continue;
    while (n && (*v == ' ' || *v == '\t')) { v++; n--; }
    while (n && (v[n - 1] == ' ' || v[n - 1] == '\t' || v[n - 1] == '\r')) n--;
    if (n > f[k].most) { LOGE("[settings] %s is too long", name); return 1; }
    memcpy(t, v, n); t[n] = 0;
    if (f[k].to) memcpy(f[k].to, t, n + 1);
    else if (!n) g_set.hotspot_mac[0] = 0;
    else if (!wpp_mac(g_set.hotspot_mac, t)) LOGE("[settings] %s is not an address like 12:34:56:78:9A:BC", name);
    return 1;
  }
  return 0;
}
void settings_hotspot(int field, const char *text)
{
  static const char *const name[3] = { "hotspot_name", "hotspot_password", "hotspot_address" };
  if (field >= 0 && field < 3) hotspot(name[field], text, (u32)strlen(text));
}

int settings_text(const char *t, u32 n)
{
  int known = 0;
  u32 i = 0;
  while (i < n) {
    char name[40], value[40];
    int a = 0, b = 0, k;
    while (i < n && t[i] != '=' && t[i] != '\n') { char c = t[i++]; if (c > ' ' && a < 39) name[a++] = c; }
    name[a] = 0;
    if (i < n && t[i] == '=') {
      u32 end = i + 1;
      while (end < n && t[end] != '\n') end++;
      if (hotspot(name, t + i + 1, end - i - 1)) { known++; i = end + 1; continue; }
    }
    if (i < n && t[i] == '=') { i++; while (i < n && t[i] != '\n' && t[i] != ';') { char c = t[i++]; if (c > ' ' && b < 39) value[b++] = c; } }
    while (i < n && t[i] != '\n') i++;
    i++;
    name[a] = value[b] = 0;
    if (!b) continue;
    if (str_eq(name, "bluetooth_address") && b < 20) { memcpy(g_set.bluetooth, value, (size_t)b + 1); known++; continue; }
    if (str_eq(name, "phone_address") && b < 20) { memcpy(g_set.phone_address, value, (size_t)b + 1); known++; continue; }
    for (k = 0; k < COUNT; k++) if (str_eq(name, all[k].name)) {
      int v = str_int(value, -1);
      if (v >= all[k].from && v <= all[k].to) { *all[k].at = v; known++; } else LOGE("[settings] %s = %s is not possible (%d to %d)", name, value, all[k].from, all[k].to);
      break;
    }
    if (k == COUNT) LOGE("[settings] %s is not known", name);
  }
  if (g_set.resolution != 480 && g_set.resolution != 1080) g_set.resolution = 720;
  if (g_set.fps != 60) g_set.fps = 30;
  if (g_set.dpi && g_set.dpi < 60) { LOGE("[settings] dpi = %d is not possible (60 to 400, or 0)", g_set.dpi); g_set.dpi = 0; }
  return known;
}

/* The service keeps what it finds out in a file of its own, wireless.txt: two programs that write the same one would take each other's lines away. */
#ifdef IN_SERVICE
#define OWN L"wireless.txt"
#else
#define OWN L"settings.txt"
#endif
static void path_of(wchar_t *w) { wsprintfW(w, L"%s" OWN, g_data); }

static char *text_of(const wchar_t *folder, const wchar_t *name, DWORD *n)
{
  wchar_t w[320];
  wsprintfW(w, L"%s%s", folder, name);
  *n = 0;
  return ihu_file_exists(w) ? ihu_read_file(w, n) : 0;
}
static void only_hotspot(void)                         /* of wireless.txt only the lines about the hotspot */
{
  DWORD n = 0;
  char *t = text_of(g_data, L"wireless.txt", &n);
  if (!t) return;
  for (u32 i = 0; i < n; ) {
    u32 e = i, k = 0;
    while (e < n && t[e] != '\n') e++;
    while (k < 8 && i + k < e && t[i + k] == "hotspot_"[k]) k++;
    if (k == 8) settings_text(t + i, e - i);
    i = e + 1;
  }
  ihu_free(t);
}
void settings_from_service(void) { only_hotspot(); }

int settings_car(char *mac)
{
  static char name[33], at[18];
  static int read;
  if (!read) {
    DWORD n = 0;
    char *t = text_of(g_app, L"car.txt", &n);          /* two lines: the hotspot's name, the address */
    read = 1;
    u32 a = 0, b;
    while (t && a < n && t[a] != '\r' && t[a] != '\n') a++;
    for (b = a; t && b < n && (t[b] == '\r' || t[b] == '\n'); ) b++;
    if (t && a && a < sizeof name && b + 17 <= n) {
      char m[18];
      memcpy(m, t + b, 17); m[17] = 0;
      if (wpp_mac(at, m)) { memcpy(name, t, a); name[a] = 0; }
    }
    LOG("[settings] this car's own hotspot %s in the package", name[0] ? "is" : "is not");
    if (t) ihu_free(t);
  }
  if (!name[0] || !str_eq(name, g_set.hotspot_name)) return 0;
  memcpy(mac, at, sizeof at);
  return 1;
}

/* 1: an IHU 3.0, by the display driver, as the Store tells them apart. old_unit() asks for the decoder instead: what a 3.1 has there is not known */
int ihu30(void)
{
  if (ihu_file_exists(L"\\Windows\\DDI_SGX.dll")) return 1;
  return ihu_file_exists(L"\\Windows\\DDI_RGX.dll") ? 0 : old_unit();
}

static lock file_lk;                                   /* several threads save */
#ifdef IN_SERVICE
/* What the user has set is in the app's file, and what the service found out in its own. An address in the first goes before the other. */
void settings_reload(void)
{
  DWORD n = 0;
  char *t = text_of(g_data, L"settings.txt", &n);
  g_set.hotspot_mac[0] = 0;
  if (t) { settings_text(t, n); ihu_free(t); }
}
void settings_load(void)
{
  char typed[18];
  lock_init(&file_lk);
  settings_reload();
  memcpy(typed, g_set.hotspot_mac, sizeof typed);
  only_hotspot();
  if (typed[0]) memcpy(g_set.hotspot_mac, typed, sizeof typed);
}
#else
void settings_load(void)
{
  lock_init(&file_lk);
  wchar_t w[320];
  DWORD n = 0;
  g_set.map = -1;                                      /* not chosen yet */
  path_of(w);
  char *t = ihu_file_exists(w) ? ihu_read_file(w, &n) : 0;
  if (t) { settings_text(t, n); ihu_free(t); }
  if (g_set.map < 0) g_set.map = g_set.display == 2 && !ihu30() ? MAP_LIVE : 0;
}
#endif

void settings_save(void)
{
  static char t[1800];
  wchar_t w[320];
  int o = 0;
  DWORD put;
  lock_in(&file_lk);
  for (int k = 0; k < COUNT; k++) o += fmt(t + o, (int)sizeof t - o, "%s = %d\r\n", all[k].name, *all[k].at);
  if (g_set.bluetooth[0]) o += fmt(t + o, (int)sizeof t - o, "bluetooth_address = %s\r\n", g_set.bluetooth);
  if (g_set.phone_address[0]) o += fmt(t + o, (int)sizeof t - o, "phone_address = %s\r\n", g_set.phone_address);
  if (g_set.hotspot_name[0]) o += fmt(t + o, (int)sizeof t - o, "hotspot_name = %s\r\n", g_set.hotspot_name);
  if (g_set.hotspot_key[0]) o += fmt(t + o, (int)sizeof t - o, "hotspot_password = %s\r\n", g_set.hotspot_key);
  if (g_set.hotspot_mac[0]) o += fmt(t + o, (int)sizeof t - o, "hotspot_address = %s\r\n", g_set.hotspot_mac);
  path_of(w);
  HANDLE h = CreateFileW(w, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (h == INVALID_HANDLE_VALUE) { LOGE("[settings] cannot be saved, error %u", GetLastError()); lock_out(&file_lk); return; }
  WriteFile(h, t, (DWORD)o, &put, 0);
  CloseHandle(h);
  lock_out(&file_lk);
  LOG("[settings] picture %d at %d, size %d%%, dpi %d, microphone %d, night %d, wireless %d", g_set.resolution, g_set.fps, g_set.size, g_set.dpi, g_set.mic, g_set.night, g_set.wireless);
}
