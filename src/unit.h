/* unit.h - what the files that talk to the unit share. Everything here is C; the window is C++ (shell.cpp). */
#pragma once
#include <ihu/ihu.h>
#include "util.h"
#include "aa.h"
#ifdef __cplusplus
extern "C" {
#endif

#define APP_FOLDER L"AAProdigy"                        /* in the log folder all apps share, and on a USB stick with settings */

/* ---- log.c ---- */
void log_start(const wchar_t *program);                /* L"view": data\logs\view-NNNN.log, and view.log in the shared folder */
void log_flush(void);                                  /* what has been logged so far is on the disk when this comes back; waits half a second at most */
void log_run(void);                                    /* the thread that writes it, and looks for settings on a USB stick */
void log_line(int level, const char *f, ...);          /* AA_ERROR, AA_INFO, AA_DETAIL; from any thread, never waits for the disk */
#define LOGE(...) log_line(AA_ERROR, __VA_ARGS__)
#define LOG(...) log_line(AA_INFO, __VA_ARGS__)
#define LOGD(...) log_line(AA_DETAIL, __VA_ARGS__)
int log_tail(char *out, int cap, int lines);           /* the last lines that matter, for the screen */
extern volatile unsigned log_count;                    /* grows with each of them */
void log_sample(const u8 *p, u32 n);                   /* the first megabytes of the pictures' stream, as a file beside the log */
extern const wchar_t *g_data;                          /* "...\0x000000DA\data\" */
extern const wchar_t *g_app;                           /* "...\0x000000DA\app\": where the app and its built-in certificate sit */

typedef struct { int cs[8]; } lock;                    /* CRITICAL_SECTION */
#define lock_init(l) InitializeCriticalSection(l)
#define lock_in(l) EnterCriticalSection(l)
#define lock_out(l) LeaveCriticalSection(l)
HANDLE thread_start(const char *name, DWORD (*fn)(void *), void *arg, DWORD stack, int priority);     /* 251: normal; smaller is more urgent */
void *dll_function(HANDLE dll, const char *name);      /* with a line in the log if it is not there */
HANDLE dll_load(const char *name);
extern void *(*copy_fast)(void *, const void *, size_t);    /* the unit's own memcpy */

/* ---- settings.c ---- */
typedef struct {
  int resolution;                                      /* 480, 720 or 1080 */
  int fps, size;                                       /* size of what is shown, in percent */
  int mic, night;                                      /* night 0: as the car, 1: day, 2: night */
  int hide_clock, unacked, right_hand_drive;
  int take_over;                                       /* 1: put a phone into accessory mode ourselves, 0: leave that to the car's own app, 2: as 1, and forget that a take-over went wrong */
  int radio_guidance;                                  /* 1: try to speak over the radio */
  int sample;                                          /* 1: the start of the pictures is kept beside the log, for looking at it on a PC */
  int full_w, full_h;                                  /* the full-screen place, as last seen */
  int wireless;                                        /* 1: look for the phone on Wi-Fi as well */
  int display;                                         /* the driver display. 0: left alone, 1: the song, 2: the next turn in its place while the phone guides */
#define MAP_LIVE 3
  int map, map_dpi;                                    /* a small map there, drawn by the phone, 1: when no route runs, 2: always, MAP_LIVE: a live one instead, see plane.c; how large things are on it */
  int protocol;                                        /* version 1.x is asked for; with the live map on an IHU 3.0 it is 4.3, see session_open */
  char bluetooth[20], phone_address[20];
  int start_by_phone;                                  /* 1: the phone may start it over Bluetooth, once the car's hotspot below is known */
  int hotspot_kind;                                    /* by which kind of our addresses a phone has reached us, see net_place, plus 1; 0: not known */
  char hotspot_name[33], hotspot_key[64], hotspot_mac[18];     /* the car's own hotspot. Never in the log */
  int portrait;                                        /* 1: an upright picture is asked for, 720x1280, of which more fits this screen. Not tried in a car */
  int small_layout;                                    /* 1: the phone is asked to lay itself out for the small view */
  int full;                                            /* 1: full screen by itself when it is opened and when the car starts */
  int dpi;                                             /* what the phone is told, whatever the picture is; 0: as size says */
  int from_car_start;                                  /* the service that keeps the car's own Android Auto from the phone while the app is closed. 0: on an IHU 3.0 only, 1: on, 2: off */
  int decoder_30;                                      /* an IHU 3.0. 0: the unit's own filters and video plane (graph30.c), 1: vdp.c, a test */
  int map_card;                                        /* 1: the phone draws the next turn into its live map itself, as a large card */
  int hotspot_tried;                                   /* how many guesses at the address of the hotspot's radio were wrong, see bt.c */
} settings;
extern settings g_set;
void settings_load(void);
void settings_save(void);
void settings_hotspot(int field, const char *text);    /* 0 its name, 1 the password, 2 the address of its radio */
int settings_car(char *mac);                           /* 1: the address this car's hotspot was seen to have, from car.txt in the package */
void settings_from_service(void);                      /* what the service has found out about the hotspot */
void settings_reload(void);                            /* in the service: the app has saved others */
int settings_text(const char *text, u32 n);            /* takes over what is in it; how many lines were understood */

/* ---- usb.c ---- */
void usb_start(void);
void usb_end(void);                                    /* the app leaves */
void usb_retry(void);                                  /* the user wants another try */
void usb_wake(void);                                   /* there is something to send */
enum { PHONE_NONE, PHONE_OURS, PHONE_CARS, PHONE_COMING };
void usb_fresh(void);                                  /* a phone has come that was not here a moment ago */
extern volatile unsigned usb_came;                     /* grows with each phone that has connected by itself */
int usb_free(void);                                     /* 1: a phone may come over Wi-Fi: no cable, no session, and nobody has ended one on purpose */
int usb_phone(void);                                   /* the phone on the cable: none as an accessory, ours, the car's own Android Auto has it, or it is on its way from that one to us */

/* ---- net.c: the same without a cable; firewall.c, permit.cpp: the leave for it ---- */
void net_start(void);                                   /* once, before all the others */
int firewall_permit(int port, int in);
int permit_ask(const char *host);
int net_find(char *text, int cap);
int net_open(void);
int net_read(u8 *p, int cap, u32 ms);
int net_write(const u8 *p, int len);
void net_close(void);
typedef struct { int kind; u32 ip; char text[16]; } net_place;     /* kind 0: an address in a network with a gateway, 1: on the car's own bus, 2: another, 3: without a gateway */
int net_ours(net_place *to, int most);
int net_module(u8 *mac);
int net_port(void);
void net_knocks(void);                                 /* for the log: who is at the port */
int net_waits(void);                                   /* 1: the port is open */
int net_listen(void);
void net_shut(void);
int net_accept(int wanted, int *kind);

/* ---- bt.c: the phone starts it by itself ---- */
void bt_start(void);
void bt_end(int ms);                                   /* the app leaves: its service is taken away, and that is waited for so long */
void bt_dare(void);                                    /* the user has set it up, or switched it on */
void bt_again(void);                                   /* the user wants another try */
int bt_on(void);                                       /* 1: it is set up and switched on */
int bt_expects(void);                                  /* 1: a phone has been told to connect to us */
void bt_connected(int kind);                           /* it has */
void bt_over(void);                                    /* that session is over: the phone is asked once more as soon as usb_free() says so */
int bt_tells(char *text, int cap);                     /* 1: how it stands, for the screen */
int bt_session(void);                                  /* 1: a phone that came this way has its session */
int bt_away(void);                                     /* 1: the service from the start of the car does it, see air.h */
int bt_lost(void);                                     /* 1: the phone does not get onto the hotspot, and no guess at its radio's address is left */

/* ---- hotspot.c: the car is asked for its hotspot's name and password ---- */
void hotspot_start(void);
void hotspot_end(void);
void hotspot_ask(void);                                /* once more */
extern volatile unsigned hotspot_changes;              /* grows when the car has told another one */
int hotspot_on(void);                                  /* 0 not known, 1 off, 2 on, 3 being turned on, 4 off, and turning it on has not worked */
void hotspot_turn_on(void);
int hotspot_ready(void);                               /* a phone wants it: 1 it is on or nobody can say, 0 wait, -1 it is off and stays so */
void hotspot_forgive(void);
void hotspot_unneeded(void);                           /* it is gone, or has it */
void hotspot_look(void);
int hotspot_left_off(void);                            /* 1: a phone does not get it turned on */
int hotspot_seen(u32 since), hotspot_on_since(u32 since);
int hotspot_state(void);                               /* 0 being asked, 1 the car has told it, 2 it has not, 3 it is not asked, as that has ended the last run */

/* ---- session.c: the protocol core and everything it is connected to ---- */
void session_start(void);                              /* once */
void session_identity(void);                           /* reads the certificate and key: at the start, and when a stick has brought them */
int session_ready(void);                               /* 1: they are there and fit together */
int session_crossed(void);                             /* 1: before the session was up, bytes came that were not meant for it, or some were missing */
int session_silent(void);                              /* 1: over Wi-Fi it took the connection and never answered */
int session_built_in(void);                            /* 1: the built-in certificate is in use, 0: your own from a stick */
void session_smaller(void);                            /* the decoder cannot do it at this size: 480p from now on, and once more */
int session_dpi_normal(void);                         /* what size 100 % is in dpi, with the picture that is set */
void session_open(int wireless);                             /* a phone is at the other end */
void session_feed(const u8 *p, u32 n);
int session_out(u8 *p, int cap);
void session_tick(void);
void session_drop(const char *why);
int session_stage(void);
void session_bye(void);
void session_video_done(int frames);
void session_audio_focus(int state, int by_itself);
void session_mic(const short *pcm, int samples);
void session_driving(int restricted);
void session_night(int night);
void session_key(int code);                            /* down and up */
int session_voice(void);                               /* see aa_voice */
void session_touch(int kind, int id, int x, int y);    /* kind 0 down, 1 up, 2 moved, 3: that was all of a move; x, y within the picture on the screen, in 1/10000 */
void session_show(void);
void session_video_again(void);
int  car_small_display(void);                           /* 1: the car says it has the 8-inch one, which shows no picture of an app. Never on an IHU 3.0 */
int  car_display_view(void);                            /* what the car's menu has the driver display show, 0 to 2, -1 not known. 2 is taken for the map: by the order of the menu, not proven */
void session_map(int on);
void session_map_again(void);
void session_map_done(int frames);
void session_map_over(void);                           /* it cannot be shown: the phone need not send it any more in this session */
int ihu30(void);                                       /* 1: an IHU 3.0, whose driver display maps are off until they are asked for */
int old_unit(void);                                    /* 1: an IHU 3.0 */
int session_map_wide(void);                            /* 1: the phone was offered the live map's size */
void touch_stack(int pages);                           /* before a function with large frames runs on a thread */
void session_screen(int ours);                         /* the picture can be seen */
void session_part(int part);                           /* how much of its height, from the top, in 1/10000: the small view is wide, and the phone is asked to fit into it */

enum { ID_GOOD = 1, ID_UNUSABLE, ID_MISSING };         /* 0: not looked yet */
typedef struct { int stage, video_bad, connected, projecting, stock_app, identity, sign, guiding, playing;
                 char head[80], detail[260], turn[170], distance[60], title[170], artist[170], album[170], phone[120], lanes[64]; } ui_state;
void session_ui(ui_state *u);
int session_turn_ours(void);                            /* 1: the phone leaves the next turn out of its map on the driver display, and we show it */
void ui_video_bad(int bad);                            /* 1: the decoder does not work, 2: it is left alone, see video_check */
void ui_link(int connected, const char *head, const char *detail);     /* what the cable is doing, while there is no session */

#define LEFT_OPEN L"\\Temp\\AAProdigy-decoder.open"     /* there while a program has the 3.0's decoder open: vdp.c, graph30.c */

/* ---- vdp.c: the decoder of an IHU 3.0. All on one thread. ---- */
int vdp_open(int w, int h, int fps);                     /* 1: it runs, 0: it does not, -1: the car itself has it */
int vdp_give(const u8 *a, u32 an, const u8 *b, u32 bn);
int vdp_next(const u8 **y, const u8 **uv, u32 *row);     /* 1: a picture, valid until the next call, 0: none now, -1: it has given up */
void *vdp_copy(void *to, const void *from, size_t n);    /* from the video memory, a row or less */
void vdp_close(void);

/* ---- video.c ---- */
void video_start(int width, int height, int crop_x, int crop_y, int crop_w, int crop_h);     /* a new stream; once per session */
void video_push(const u8 *p, u32 n, u32 ts, int config);
void video_stop(void);
void video_end(u32 ms);                                /* the app is leaving: stops, and waits this long at most until the decoder is closed */
void video_check(void);                                /* at the start: did the last run end while the decoder was being opened? Then it is left alone */
void video_dare(void);                                 /* until the user wants it all the same */
extern volatile unsigned video_pictures;               /* how many have been decoded */
/* the newest picture: planes of w x h bytes and w/2 x h/2 pairs; 0: none. Drawing thread only; it stays valid until the next call. */
const u8 *video_take(const u8 **uv, int *w, int *h, int *fresh);

/* ---- screen.c ---- */
int screen_start(void);
void screen_place(int x, int y, int w, int h, int part);     /* part: as session_part */
void screen_holes(int x1, int y1, int x2, int y2, int r);   /* two round holes in it, through which the buttons of the page are seen; r 0: none */
int video_brightest(int from, int to);                 /* in these lines of the newest picture, 0 to 255; -1: there is none */
void screen_draw(void);
extern volatile unsigned screen_drawn;

/* ---- sound.c, mic.c ---- */
void sound_start(void);
void sound_data(int stream, const u8 *p, u32 n);
void sound_stream(int stream, int on);
void sound_focus(int wish);                            /* the phone's: AA_EV_AUDIO_FOCUS */
void sound_quiet(void);                                /* the session is over */
extern volatile int sound_ours;
int sound_mic_ours(void);                              /* 0: the car has it, or has taken it back */
int sound_mic(int on);                                 /* asks the car for its microphone, or gives it back; 1: it is ours */
void mic_start(void);
void mic_open(int on);

/* ---- car.c ---- */
void car_start(void);
void car_processes(int all);                           /* writes to the log what runs, and looks for the car's own Android Auto */
extern volatile int car_stock_app;
void *qvi(const char *name);                           /* a function of QtVictoriaIF.dll */

/* ---- dim.c: the driver display ---- */
void dim_start(void);
void dim_cover(const u8 *p, u32 n);                    /* the song's picture, a file; n 0: none */
void dim_cover_file(char *to, u32 cap);                /* where it is now, "": there is none */
void dim_again(void);                                  /* tell the car once more */

/* ---- map.c: the small map for it ---- */
#define MAP_VIEW AA_MAP_H                              /* the square in the middle of what the phone draws */
#define MAP_SIDE 120                                   /* of the still, a BMP; the car makes 100 of it */
#define MAP_BYTES (54 + MAP_SIDE * MAP_SIDE * 3)
void map_start(int start);
void map_push(const u8 *p, u32 n, int config);
int map_shown(void);
int map_take(u8 *to);                                  /* 1: a new one, MAP_BYTES */
void map_end(void);                                    /* the app closes */

/* ---- plane.c: the live map, on the driver display itself. All on map.c's thread but for the first two. ---- */
typedef struct { const u8 *y, *u, *v; int y_row, uv_row, w, h; } cluster_picture;     /* 4:2:0 in three planes, limited range */
void row_to_bgra(u32 *to, const u8 *y, const u8 *u, const u8 *v, int n);     /* convert.c */
void plane_check(void);                                /* at the start, as video_check */
void plane_dare(void);
int plane_held(void);                                  /* 1: left alone, as the last run ended while it was starting */
void plane_repair(void);                               /* once Qt is up: what a run that died has left on the driver display */
void plane_crash(void);                                /* from the crash handler */
void plane_stop(void);                                 /* the app closes: nothing goes on the display from now on */
int plane_busy(void);                                  /* 1: it has not been given back yet */
int plane_draw(const cluster_picture *p, int turn);   /* turn: with strip.c's card over it. 0: it does not work */
void plane_close(void);
void plane_forget(void);

/* ---- wheel.c: the voice button on the steering wheel ---- */
void wheel_start(void);
const volatile u32 *fdb_memory(const wchar_t *name, HANDLE *h);      /* the memories by which HMIManager calls the unit's programs, only to be read; 0: not there yet */
int fdb_number(const volatile u32 *info, const char *name);          /* a program's number in them, below 0: not there */
#ifdef __cplusplus
}
#endif
