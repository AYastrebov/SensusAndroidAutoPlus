/* dim.c - the driver display: what plays, with its cover, and while the phone guides the next turn in its place. Only if the user has switched it on,
 * the phone's small map (src/map.c) is there instead of the cover, as a still now and then; if they want it always, instead of the turn's sign too: the turn stays in words.
 * QVICIFBuiltInDIM of QtVictoriaIF.dll takes four lines and the path of a picture; the car shows them while this app has the sound.
 * On an 8-inch driver display the car always leaves the picture out (SoundArea.csc, DimSize 1), so the turn is in the first line in words too.
 * Its DIMManager.exe reads the picture itself (PNG, JPEG or BMP, 8 to 153599 bytes) and scales it. An IHU 3.0 takes the lines only. */
#include "unit.h"

#define PICTURE_MOST 153599u
#define SIDE 200                                       /* of a cover made smaller here, as a BMP: 120 kB */
typedef struct { const char *p; u32 n; } text;

static lock lk;
static u8 *fresh;                                      /* a cover from the phone that has not been written yet */
static u32 fresh_n;
static volatile int news, again;
static char cover[300];                                /* the file of the present cover, "" without one; thread only */

/* ---- from the phone's thread: only a copy ---- */
void dim_cover(const u8 *p, u32 n)
{
  u8 *b = n ? ihu_alloc(n) : 0;
  if (b) memcpy(b, p, n);
  lock_in(&lk);
  u8 *old = fresh;
  fresh = b; fresh_n = b ? n : 0; news = 1;
  lock_out(&lk);
  if (old) ihu_free(old);
}
void dim_again(void) { again = 1; }                    /* the car has given the sound back */

/* ---- the cover ---- */
static void le(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); p[2] = (u8)(v >> 16); p[3] = (u8)(v >> 24); }

static u8 *smaller(const u8 *p, u32 n, u32 *out)       /* with the unit's Qt: a BMP of SIDE x SIDE, each point the mean of four */
{
  static HANDLE gui;
  if (!gui) gui = dll_load("Qt5Gui.dll");
  void *(*make)(void *) = dll_function(gui, "??0QImage@@QAA@XZ");
  void (*drop)(void *) = dll_function(gui, "??1QImage@@UAA@XZ");
  int (*load)(void *, const u8 *, int, const char *) = dll_function(gui, "?loadFromData@QImage@@QAA_NPBEHPBD@Z");
  int (*width)(const void *) = dll_function(gui, "?width@QImage@@QBAHXZ"), (*height)(const void *) = dll_function(gui, "?height@QImage@@QBAHXZ");
  u32 (*pixel)(const void *, int, int) = dll_function(gui, "?pixel@QImage@@QBAIHH@Z");
  u32 image[16];                                       /* a QImage has 12 bytes */
  u8 *b = 0;
  if (!make || !drop || !load || !width || !height || !pixel) return 0;
  make(image);
  int w = 0, h = 0;
  if (load(image, p, (int)n, 0) & 0xFF) { w = width(image); h = height(image); }
  if (w > 0 && h > 0 && w <= 4096 && h <= 4096 && (b = ihu_alloc(54 + SIDE * SIDE * 3)) != 0) {
    b[0] = 'B'; b[1] = 'M'; le(b + 2, 54 + SIDE * SIDE * 3); le(b + 6, 0); le(b + 10, 54);
    le(b + 14, 40); le(b + 18, SIDE); le(b + 22, SIDE); le(b + 26, 1 | 24 << 16); le(b + 30, 0); le(b + 34, SIDE * SIDE * 3); le(b + 38, 2835); le(b + 42, 2835); le(b + 46, 0); le(b + 50, 0);
    for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
      u32 r = 0, g = 0, l = 0;
      for (int k = 0; k < 4; k++) {
        u32 c = pixel(image, (x * 2 + k % 2) * w / (SIDE * 2), (y * 2 + k / 2) * h / (SIDE * 2));
        r += c >> 16 & 255; g += c >> 8 & 255; l += c & 255;
      }
      u8 *q = b + 54 + ((SIDE - 1 - y) * SIDE + x) * 3;
      q[0] = (u8)(l / 4); q[1] = (u8)(g / 4); q[2] = (u8)(r / 4);
    }
    *out = 54 + SIDE * SIDE * 3;
  }
  drop(image);
  LOG("[dim] a cover of %u kB, %dx%d, is %s", n >> 10, w, h, b ? "made smaller" : "left out: it cannot be read");
  return b;
}

static int narrow(char *to, int cap, const wchar_t *path)      /* the call takes bytes; our folders have plain names */
{
  int i = 0;
  for (; path[i] && i < cap - 1; i++) { if (path[i] > 126) { to[0] = 0; return 0; } to[i] = (char)path[i]; }
  to[i] = 0;
  return !path[i];
}

static void take_cover(void)
{
  static int turn;
  wchar_t w[320];
  DWORD put = 0;
  lock_in(&lk);
  u8 *b = fresh;
  u32 n = fresh_n;
  fresh = 0; news = 0;
  lock_out(&lk);
  cover[0] = 0;
  if (!b) return;
  int known = n >= 8 && ((b[0] == 0x89 && b[1] == 'P') || (b[0] == 0xFF && b[1] == 0xD8) || (b[0] == 'B' && b[1] == 'M'));
  if (!known || n > PICTURE_MOST) { u8 *s = smaller(b, n, &n); ihu_free(b); b = s; if (!b) return; }
  turn ^= 1;                                           /* another name each time: the display may keep a picture by its name */
  wsprintfW(w, L"%scover%d.img", g_data, turn);
  HANDLE h = CreateFileW(w, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (h != INVALID_HANDLE_VALUE) { WriteFile(h, b, n, &put, 0); CloseHandle(h); }
  if (put == n) narrow(cover, sizeof cover, w); else LOGE("[dim] the cover cannot be written, error %u", GetLastError());
  ihu_free(b);
}

/* ---- the map ---- */
#define MAP_EVERY 2500                                 /* ms: the car sends each picture on by itself, one after the other */
static char map_file[300];
static void take_map(void)
{
  static u8 b[MAP_BYTES];
  static int turn, disk;
  wchar_t w[320];
  DWORD put = 0;
  if (!map_take(b)) return;
  turn ^= 1;
  for (;;) {                                           /* \\Temp is memory: the disk is not to be written every few seconds */
    if (disk) wsprintfW(w, L"%smap%d.img", g_data, turn); else wsprintfW(w, L"\\Temp\\aaplus-map%d.img", turn);
    HANDLE h = CreateFileW(w, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (h != INVALID_HANDLE_VALUE) { WriteFile(h, b, sizeof b, &put, 0); CloseHandle(h); }
    if (put == sizeof b || disk) break;
    LOG("[dim] the map cannot be written to \\Temp, error %u: it goes to the app's own folder", GetLastError());
    disk = 1; put = 0;
  }
  if (put == sizeof b) narrow(map_file, sizeof map_file, w); else { map_file[0] = 0; LOGE("[dim] the map cannot be written, error %u", GetLastError()); }
}

/* ---- what is to be seen ---- */
typedef struct { char line[4][170], picture[300]; } view;

static const char *const words[AA_SIGNS] = { "", "Straight on", "Left", "Right", "Slight left", "Slight right", "Sharp left", "Sharp right", "U-turn left", "U-turn right",
  "Keep left", "Keep right", "Merge", "Roundabout, left", "Roundabout, right", "Ferry", "Arriving" };

static int wanted(view *v, const ui_state *u)          /* 1: the turn, 2: the song, 3: the map, 0: nothing */
{
  wchar_t w[320];
  memset(v, 0, sizeof *v);
  if (!g_set.display || u->stage != AA_RUNNING) return 0;
  int map = g_set.map && map_file[0];
  if (g_set.display == 2 && u->guiding) {
    const char *word = words[u->sign > 0 && u->sign < AA_SIGNS ? u->sign : 0];
    fmt(v->line[0], sizeof v->line[0], "%s%s%s", word, word[0] && u->distance[0] ? ", " : "", u->distance);
    fmt(v->line[1], sizeof v->line[1], "%s", u->turn);
    fmt(v->line[2], sizeof v->line[2], "%s", u->artist);
    fmt(v->line[3], sizeof v->line[3], "%s", u->title);
    wsprintfW(w, L"%sturn%d.png", g_app, u->sign > 0 && u->sign < AA_SIGNS ? u->sign : AA_SIGN_STRAIGHT);
    if (map && g_set.map == 2) memcpy(v->picture, map_file, sizeof map_file); else narrow(v->picture, sizeof v->picture, w);      /* the words tell the turn, the picture is the map's */
    return 1;
  }
  if (!map && !u->title[0] && !u->artist[0]) return 0;
  fmt(v->line[0], sizeof v->line[0], "Android Auto+");    /* in the order of the car's own Android Auto */
  fmt(v->line[1], sizeof v->line[1], "%s", u->artist);
  fmt(v->line[2], sizeof v->line[2], "%s", u->album);
  fmt(v->line[3], sizeof v->line[3], "%s", u->title);
  memcpy(v->picture, map ? map_file : cover, sizeof cover);
  return map ? 3 : 2;
}

static int same(const view *a, const view *b)
{
  for (int i = 0; i < 4; i++) if (!str_eq(a->line[i], b->line[i])) return 0;
  return str_eq(a->picture, b->picture);
}

/* The 0 at the end counts: the car copies just so many bytes and then reads on to a 0. Without it "400 ft" was seen as "400 ftp" in a car. */
static text text_of(const char *s) { text t = { s, 0 }; while (s[t.n]) t.n++; if (t.n) t.n++; return t; }

static int (*tell)(const void *, const text *, const text *, const text *, const text *, const text *);
static void *reach(void)                               /* only when there is something to show: with the switch off, nothing here is touched */
{
  void *(*instance)(void) = qvi("?GetInstance@QVICIFBuiltInDIM@@SAPAV1@XZ");
  void (*begin)(void *) = qvi("?Initialize@QVICIFBuiltInDIM@@QAAXXZ");
  tell = qvi("?RequestSetNowPlayingInfo@QVICIFBuiltInDIM@@QBA_NUQVICIF_Common_String@@0000@Z");
  void *dim = instance && begin && tell ? instance() : 0;
  LOG("[dim] %s", dim ? "the first time: the driver display is opened" : "the driver display cannot be reached on this unit");
  log_flush();                                         /* if it ends the app, the log says where */
  if (dim) begin(dim);
  return dim;
}

static DWORD dim_thread(void *unused)
{
  static view now, shown;
  static ui_state u;
  static char told[300];                               /* the picture the log was told about last */
  void *dim = 0;
  int kind = 0, before = -1, good = -1, ours = 0, once_more = 0, was_still = 0;
  u32 at = 0, wait = 0, sent = 0, map_at = 0, map_seen = 0;
  (void)unused;
  for (;; Sleep(200)) {
    if (news) take_cover();
    session_ui(&u);
    if (map_shown()) map_seen = GetTickCount();
    if (!g_set.map || u.stage != AA_RUNNING || (map_file[0] && GetTickCount() - map_seen > 3000)) { map_file[0] = 0; map_at = 0; }      /* a stream that begins anew has none for a moment */
    else if (map_shown() && (g_set.map == 2 || !(g_set.display == 2 && u.guiding)) && (!map_at || GetTickCount() - map_at >= (sound_ours ? MAP_EVERY : 4 * MAP_EVERY))) { map_at = GetTickCount() | 1; take_map(); }
    kind = wanted(&now, &u);
    int o = sound_ours;
    if (o != ours) { ours = o; if (o) again = 1; LOG("[dim] the sound is %s: the car shows %s", o ? "ours" : "another's", o ? "what we give" : "that one"); }
    if (again) { again = 0; if (kind) memset(&shown, 1, 1); }      /* the car may have shown another's meanwhile */
    u32 since = GetTickCount() - at;
    if (since < wait) continue;
    if (same(&now, &shown)) {                          /* The car drops an update while it is busy with the last one, and says nothing: so the last one goes twice. */
      if (!once_more || since < 3000) continue;
      once_more = 0;
    } else {
      once_more = 1;
      /* only the distance is new: not so often, as the car sends the picture to the display again each time */
      if (kind == 1 && before == 1 && good == 1 && since < 2000 && str_eq(now.picture, shown.picture) && str_eq(now.line[1], shown.line[1]) && str_eq(now.line[3], shown.line[3])) continue;
    }
    if (!dim && !(dim = reach())) return 0;
    text t[5];
    for (int i = 0; i < 4; i++) t[i] = text_of(now.line[i]);
    t[4] = text_of(now.picture);
    int ok = tell(dim, &t[0], &t[1], &t[2], &t[3], &t[4]) & 0xFF;
    at = GetTickCount(); wait = ok ? 700 : 5000;
    if (ok) memcpy(&shown, &now, sizeof now);
    sent++;
    int still = map_file[0] && str_eq(now.picture, map_file);        /* a new one every few seconds: not each is told */
    if (kind != before || ok != good || still != was_still || (!still && !str_eq(now.picture, told)) || (still && sent % 100 == 0)) LOG("[dim] %u: %s, sign %d, %s picture: %s", sent, kind == 1 ? "the next turn" : kind == 3 ? "the map" : kind ? "the song" : "nothing", kind == 1 ? u.sign : 0, still ? "the map as its" : now.picture[0] ? "with a" : "no", ok ? "taken" : "refused");
    before = kind; good = ok; was_still = still;
    memcpy(told, now.picture, sizeof told);
  }
  return 0;
}
void dim_start(void) { lock_init(&lk); thread_start("driver display", dim_thread, 0, 0, 252); }
