#pragma once
/* Wi-Fi station, clock sync and HTTPS GET. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void net_init(void);                                   /* once, before anything else */
void net_connect(const char *ssid, const char *pass);  /* keeps retrying in the background */
bool net_connected(void);
uint32_t net_down_seconds(void);                       /* 0 while connected */
bool net_time_synced(void);
/* Times the connection was lost this boot, and the longest outage (the current one too). */
void net_drop_stats(uint32_t *drops, uint32_t *longest_s);

/* While paused the station doesn't retry on its own. Setup pauses it so background
 * reconnects don't move the setup hotspot to another channel. */
void net_set_paused(bool paused);
void net_forget(void);                                 /* disconnect, stop retrying */

typedef enum { NET_JOIN_OK, NET_JOIN_NOT_FOUND, NET_JOIN_BAD_PASSWORD, NET_JOIN_TIMEOUT } net_join_t;
/* Switch to this network and wait until it has an IP address. */
net_join_t net_connect_wait(const char *ssid, const char *pass, int timeout_ms);

typedef struct {
    char ssid[33];
    int rssi;
    int channel;
    bool open;
} net_ap_t;
/* Blocking scan (~2 s). Distinct named networks, strongest first. */
int net_scan(net_ap_t *out, int max);

/* GET url into buf (NUL-terminated). Returns body length, or -1 on any failure
 * (network, TLS, non-200, too big). */
/* Failed requests in a row, seconds since the last good one (since boot if none), and
 * the last failure ("ESP_ERR_HTTP_CONNECT", "HTTP 503", "too big"; "none"). */
void net_https_health(uint32_t *streak, uint32_t *since_ok_s, const char **last_err);

int net_https_get(const char *url, char *buf, size_t cap);
