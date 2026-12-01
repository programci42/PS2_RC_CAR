#ifndef WIFI_SEED_H
#define WIFI_SEED_H
#include <stdint.h>
void wifi_seed_init(int mc_ready,int argc,char **argv);
int wifi_seed_nonce(const char *unused,uint8_t nonce[32]);
int wifi_seed_read_known(uint8_t *out,unsigned capacity);
int wifi_seed_known_path(char*out,unsigned capacity);
int wifi_storage_usb_init(void);
/* 0.4.81: shared owner of libmc's single operation (see wifi_seed.c) */
#define WIFI_MC_WAIT_MS 2000
#define WIFI_MC_TIMEOUT (-1000)
#define WIFI_MC_NOT_ISSUED (-1001)
int wifi_mc_idle(void);
int wifi_mc_wait(int issued,int is_open,unsigned line);
int wifi_seed_card_busy(void);   /* last wifi_seed_read_known failed because the card was busy/late */
int wifi_mc_wait_for(int issued,int is_open,unsigned line,int wait_ms);
void wifi_mc_status(unsigned*waiting,unsigned*timeouts,unsigned*recoveries,unsigned*line,int*result);
#endif
