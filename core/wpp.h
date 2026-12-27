/* wpp.h - what a phone and a head unit say to each other over Bluetooth before Android Auto runs over Wi-Fi: [length 2][type 2][protobuf], the high byte first.
 * The unit says where it listens, the phone asks for the Wi-Fi network, joins it, and connects there by TCP. */
#pragma once
#include "util.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { WPP_START = 1, WPP_ASKS = 2, WPP_NETWORK = 3, WPP_JOINED = 6, WPP_START_ANSWER = 7, WPP_PING = 8, WPP_PONG = 9 };
#define WPP_MOST 1024                                  /* of one message */
typedef struct { u8 b[4 + WPP_MOST]; int have; u32 skip; } wpp;
/* gives every whole message in it to `got`; what is longer than a message may be is passed over */
void wpp_feed(wpp *w, const u8 *p, int n, void (*got)(int type, const u8 *body, int len));
/* these write one message and return its length, or -1 if it does not fit */
int wpp_say(u8 *to, int cap, int type, const u8 *body, int len);
int wpp_start(u8 *to, int cap, const char *ip, int port);
int wpp_start_answer(u8 *to, int cap, const char *ip, int port);
int wpp_network(u8 *to, int cap, const char *name, const char *key, const char *mac);
int wpp_status(int type, const u8 *body, int len);     /* what WPP_JOINED and WPP_START_ANSWER say: 0 good, below it: why not */
/* "AA:BB:CC:DD:EE:FF" out of what somebody typed, with : or - or . or nothing between; 0: that is no address of a network */
int wpp_mac(char *to, const char *typed);
#ifdef __cplusplus
}
#endif
