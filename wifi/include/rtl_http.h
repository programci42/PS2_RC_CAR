/* SPDX-License-Identifier: MIT. Bounded IPv4/TCP HTTP status service. */
#ifndef RTL_HTTP_H
#define RTL_HTTP_H
#include <stdint.h>
#include "wifi_files.h"
#define RTL_HTTP_CLIENTS 8           /* 0.4.75: was 4; live video + sound + status filled them and control SYNs were dropped */
#define RTL_HTTP_REQUEST_MAX 4096
#define RTL_HTTP_WINDOW_SEGMENTS 6   /* response segments in flight (was 1: stop-and-wait) */
typedef struct {
    unsigned state,mss,window,request_size,response_size,response_sent,retries;
    uint8_t mac[6],ip[4];uint16_t port;
    uint32_t receive,next,unacked,last,active;
    unsigned flags,length,offset,ack_pending;
    char request[RTL_HTTP_REQUEST_MAX+1],response[29000];
    unsigned header_size;WfReply resource;
    /* 0.4.56 sliding window for response data (go-back-N): sequence number of
       response byte 0, next byte offset to send, FIN sent, retransmit timer. */
    uint32_t seq0,rto_at;unsigned sent,data_started,fin_sent;
} RtlHttpClient;
typedef struct {
    uint8_t mac[6],ip[4];uint32_t seed,requests,responses;
    RtlHttpClient client[RTL_HTTP_CLIENTS];
    int (*control)(void *,const char *,uint32_t);void *control_context;
    unsigned relay_ready,owner,mask,left,right;
    WifiFiles *files;unsigned file_blocked;
    int (*api)(void*,const char*,const char*,const char*,const uint8_t*,unsigned,uint32_t,char*,unsigned);void *api_context;
    void (*error_sink)(void*,const char*);
    /* Binary media from RAM (camera): 1 = reply filled, -1 = not available yet, 0 = not mine. */
    int (*media)(void*,const char*,const char*,WfReply*);void *media_context;
    unsigned single_peer,peer_valid;uint8_t peer_ip[4];uint32_t peer_at;
    char last_request[72];
    unsigned media_turn;
    uint32_t control_at;unsigned control_seq;
    unsigned peer_progress;           /* 0.4.78: the peer acknowledged something we sent (proof our frames arrive) */   /* 0.4.76: when the last accepted /drive/ command arrived */              /* 0.4.75: round-robin among streaming replies */
} RtlHttp;
void rtl_http_init(RtlHttp *,const uint8_t mac[6],const uint8_t ip[4],uint32_t seed);
void rtl_http_rx(RtlHttp *,const uint8_t *,unsigned,uint32_t now);
/* One Ethernet frame; only call when the radio TX queue is free. */
int rtl_http_tx(RtlHttp *,uint32_t now,uint8_t *,unsigned capacity);
void rtl_http_close_all(RtlHttp *);
#endif
