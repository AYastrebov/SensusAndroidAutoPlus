/* wpp.c - see wpp.h */
#include "wpp.h"

void wpp_feed(wpp *w, const u8 *p, int n, void (*got)(int, const u8 *, int))
{
  while (n > 0) {
    if (w->skip) { u32 k = w->skip < (u32)n ? w->skip : (u32)n; w->skip -= k; p += k; n -= (int)k; continue; }
    int len = w->have >= 4 ? w->b[0] << 8 | w->b[1] : 0, want = w->have < 4 ? 4 : 4 + len, k = want - w->have;
    if (k > n) k = n;
    memcpy(w->b + w->have, p, (size_t)k);
    w->have += k; p += k; n -= k;
    if (w->have < 4) continue;
    len = w->b[0] << 8 | w->b[1];
    if (len > WPP_MOST) { w->skip = (u32)len; w->have = 0; continue; }
    if (w->have < 4 + len) continue;
    w->have = 0;
    got(w->b[2] << 8 | w->b[3], w->b + 4, len);
  }
}

int wpp_say(u8 *to, int cap, int type, const u8 *body, int len)
{
  if (len < 0 || len > WPP_MOST || 4 + len > cap) return -1;
  to[0] = (u8)(len >> 8); to[1] = (u8)len; to[2] = (u8)(type >> 8); to[3] = (u8)type;
  if (len) memmove(to + 4, body, (size_t)len);
  return 4 + len;
}

static int place(u8 *to, int cap, int type, const char *ip, int port)
{
  u8 b[80];
  pbw w;
  pb_init(&w, b, sizeof b);
  pb_str(&w, 1, ip); pb_int(&w, 2, port);
  if (type == WPP_START_ANSWER) pb_int(&w, 3, 0);
  return wpp_say(to, cap, type, b, w.n);
}
int wpp_start(u8 *to, int cap, const char *ip, int port) { return place(to, cap, WPP_START, ip, port); }
int wpp_start_answer(u8 *to, int cap, const char *ip, int port) { return place(to, cap, WPP_START_ANSWER, ip, port); }

int wpp_network(u8 *to, int cap, const char *name, const char *key, const char *mac)
{
  u8 b[200];
  pbw w;
  pb_init(&w, b, sizeof b);
  pb_str(&w, 1, name); pb_str(&w, 2, key); pb_str(&w, 3, mac);
  pb_int(&w, 4, 8);                                    /* WPA2 with a password: of the older kinds a phone takes only this */
  pb_int(&w, 5, 1);                                    /* a network that comes and goes */
  return wpp_say(to, cap, WPP_NETWORK, b, w.n);
}

int wpp_status(int type, const u8 *body, int len) { return (int)(u32)pb_get(body, (u32)len, type == WPP_JOINED ? 1 : 3, 0); }

int wpp_mac(char *to, const char *t)
{
  u8 m[6] = { 0 };
  int n = 0;
  for (; *t; t++) {
    int c = *t | 32, v = *t >= '0' && *t <= '9' ? *t - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
    if (v < 0) { if (*t == ':' || *t == '-' || *t == '.' || *t == ' ') continue; return 0; }
    if (n == 12) return 0;
    m[n / 2] = (u8)(m[n / 2] << 4 | v); n++;
  }
  if (n != 12 || m[0] & 1 || !(m[0] | m[1] | m[2] | m[3] | m[4] | m[5])) return 0;
  for (int i = 0, o = 0; i < 6; i++) {
    static const char hex[] = "0123456789ABCDEF";
    if (i) to[o++] = ':';
    to[o++] = hex[m[i] >> 4]; to[o++] = hex[m[i] & 15]; to[o] = 0;
  }
  return 1;
}
