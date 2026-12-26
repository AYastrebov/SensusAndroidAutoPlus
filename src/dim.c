/* dim.c - the driver display: what plays, with its cover, and while the phone guides the next turn in its place.
 * QVICIFBuiltInDIM of QtVictoriaIF.dll takes four lines and the path of a picture; the car shows them while this app has the sound.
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

/* ---- what is to be seen ---- */
typedef struct { char line[4][170], picture[300]; } view;

static int wanted(view *v, const ui_state *u)          /* 1: the turn, 2: the song, 0: nothing */
{
  wchar_t w[320];
  memset(v, 0, sizeof *v);
  if (!g_set.display || u->stage != AA_RUNNING) return 0;
  if (g_set.display == 2 && u->guiding) {
    fmt(v->line[0], sizeof v->line[0], "%s", u->distance);
    fmt(v->line[1], sizeof v->line[1], "%s", u->turn);
    fmt(v->line[2], sizeof v->line[2], "%s", u->artist);
    fmt(v->line[3], sizeof v->line[3], "%s", u->title);
    wsprintfW(w, L"%sturn%d.png", g_app, u->sign > 0 && u->sign < AA_SIGNS ? u->sign : AA_SIGN_STRAIGHT);
    narrow(v->picture, sizeof v->picture, w);
    return 1;
  }
  if (!u->title[0] && !u->artist[0]) return 0;
  fmt(v->line[0], sizeof v->line[0], "Android Auto+");    /* in the order of the car's own Android Auto */
  fmt(v->line[1], sizeof v->line[1], "%s", u->artist);
  fmt(v->line[2], sizeof v->line[2], "%s", u->album);
  fmt(v->line[3], sizeof v->line[3], "%s", u->title);
  memcpy(v->picture, cover, sizeof cover);
  return 2;
}

static int same(const view *a, const view *b)
{
  for (int i = 0; i < 4; i++) if (!str_eq(a->line[i], b->line[i])) return 0;
  return str_eq(a->picture, b->picture);
}

static text text_of(const char *s) { text t = { s, 0 }; while (s[t.n]) t.n++; return t; }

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
  void *dim = 0;
  int kind = 0, before = -1, good = -1;
  u32 at = 0, wait = 0;
  (void)unused;
  for (;; Sleep(200)) {
    if (news) take_cover();
    session_ui(&u);
    kind = wanted(&now, &u);
    if (again) { again = 0; if (kind) memset(&shown, 1, 1); }      /* the car may have shown another's meanwhile */
    if (same(&now, &shown) || GetTickCount() - at < wait) continue;
    if (!dim && !(dim = reach())) return 0;
    text t[5];
    for (int i = 0; i < 4; i++) t[i] = text_of(now.line[i]);
    t[4] = text_of(now.picture);
    int ok = tell(dim, &t[0], &t[1], &t[2], &t[3], &t[4]) & 0xFF;
    at = GetTickCount(); wait = ok ? 700 : 5000;
    if (ok) memcpy(&shown, &now, sizeof now);
    if (kind != before || ok != good) LOG("[dim] %s, %s picture: %s", kind == 1 ? "the next turn" : kind ? "the song" : "nothing", now.picture[0] ? "with a" : "no", ok ? "taken" : "refused");
    before = kind; good = ok;
  }
  return 0;
}
void dim_start(void) { lock_init(&lk); thread_start("driver display", dim_thread, 0, 0, 252); }
