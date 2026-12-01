/* ismail #4374: "ismail" is preferred over every other known network; L2 rescans.
   Host test: real wifi_known.c / wifi_controls.c / wifi_app.c, stubbed PMK only. */
#include "wifi_known.h"
#include "wifi_controls.h"
#include <stdio.h>
#include <string.h>
static unsigned checks,fails;
#define U(c) do{checks++;if(!(c)){fails++;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
extern unsigned wifi_language;
/* PMK is not under test: mark which SSID it was derived for. */
int rtl_wpa_pmk(const uint8_t*pw,size_t pwn,const uint8_t*ssid,size_t sn,uint8_t pmk[32]){(void)pw;(void)pwn;memset(pmk,0,32);memcpy(pmk,ssid,sn>32?32:sn);return 0;}
static void ap(RtlScanList*l,const char*ssid,unsigned ch,int wpa2){RtlAccessPoint*a=&l->ap[l->count++];memset(a,0,sizeof(*a));
    a->ssid_length=(uint8_t)strlen(ssid);memcpy(a->ssid,ssid,a->ssid_length);a->channel=(uint8_t)ch;a->wpa2_ccmp_psk=(uint8_t)wpa2;}
int main(void){
    wifi_language=1;
    static const char csv[]="SSID;Sifre\r\nEv;evsifre123\r\nismail;telefon123\r\nOfis;ofissifre1\r\n";
    const uint8_t*c=(const uint8_t*)csv;size_t n=strlen(csv);RtlScanList l;unsigned sel;uint8_t pmk[32];
    /* 1. ismail on air (later channel, later CSV row) -> ismail wins */
    memset(&l,0,sizeof(l));ap(&l,"Ev",1,1);ap(&l,"Komsu",6,1);ap(&l,"ismail",11,1);
    U(wifi_known_select(c,n,&l,&sel,pmk)==1&&sel==2&&!memcmp(pmk,"ismail",6));
    U(wifi_known_preferred(c,n,&l)==2);
    /* 2. ismail not on air -> first other known network in CSV order */
    memset(&l,0,sizeof(l));ap(&l,"Ofis",3,1);ap(&l,"Ev",9,1);
    U(wifi_known_select(c,n,&l,&sel,pmk)==1&&sel==1&&!memcmp(pmk,"Ev",2));
    U(wifi_known_preferred(c,n,&l)==-1);
    /* 3. ismail heard but not WPA2 (e.g. WPA3-only) -> not chosen, fall back */
    memset(&l,0,sizeof(l));ap(&l,"ismail",6,0);ap(&l,"Ofis",3,1);
    U(wifi_known_select(c,n,&l,&sel,pmk)==1&&sel==1);U(wifi_known_preferred(c,n,&l)==-1);
    /* 4. ismail not in CSV -> plain CSV order, no preference */
    {static const char c2[]="Ev;evsifre123\r\nOfis;ofissifre1\r\n";memset(&l,0,sizeof(l));ap(&l,"ismail",1,1);ap(&l,"Ofis",2,1);
     U(wifi_known_select((const uint8_t*)c2,strlen(c2),&l,&sel,pmk)==1&&sel==1);U(wifi_known_preferred((const uint8_t*)c2,strlen(c2),&l)==-1);}
    /* 5. case-sensitive, exact length: "Ismail"/"ismail2" are not the preferred SSID */
    {static const char c3[]="Ismail;telefon123\r\nismail2;telefon123\r\nismail;telefon123\r\n";memset(&l,0,sizeof(l));ap(&l,"Ismail",1,1);ap(&l,"ismail2",2,1);
     U(wifi_known_preferred((const uint8_t*)c3,strlen(c3),&l)==-1);U(wifi_known_select((const uint8_t*)c3,strlen(c3),&l,&sel,pmk)==1&&sel==0);}
    /* 6. mark still flags every known AP (list labels unchanged) */
    {uint8_t f[RTL_SCAN_CAPACITY];memset(&l,0,sizeof(l));ap(&l,"Ev",1,1);ap(&l,"ismail",6,1);ap(&l,"Yabanci",7,1);
     U(wifi_known_mark(c,n,&l,f)==2&&f[0]&&f[1]&&!f[2]);}
    /* 7. L2 in drive mode: rescan only while not linked */
    {WifiControls k;WifiApp a;wifi_controls_init(&k);memset(&a,0,sizeof(a));a.state=WIFI_LIST;
     U(wifi_controls_input(&k,&a,WIFI_L2,1,10)==0&&k.rescan==1);
     wifi_controls_input(&k,&a,0,1,20);U(k.rescan==0);
     a.linked=1;wifi_controls_input(&k,&a,WIFI_L2,1,30);U(k.rescan==0);wifi_controls_input(&k,&a,0,1,40);
     a.linked=0;a.state=WIFI_SCANNING;wifi_controls_input(&k,&a,WIFI_L2,1,50);U(k.rescan==0);}
    /* 8. menu list while linked: first L2 warns, second within 3 s requests scan, late second only warns again */
    {WifiApp a;memset(&a,0,sizeof(a));a.state=WIFI_LIST;a.linked=1;a.scan.count=1;
     wifi_app_input(&a,WIFI_L2,1000);U(!a.rescan_request&&a.state==WIFI_LIST&&strstr(a.message,"L2 again"));
     wifi_app_input(&a,0,1100);wifi_app_input(&a,WIFI_L2,2500);U(a.rescan_request==1&&a.state==WIFI_LIST);
     a.rescan_request=0;wifi_app_input(&a,0,2600);wifi_app_input(&a,WIFI_L2,3000);U(!a.rescan_request);
     wifi_app_input(&a,0,3100);wifi_app_input(&a,WIFI_L2,7000);U(!a.rescan_request);
     /* not linked: L2 scans at once as before */
     a.linked=0;wifi_app_input(&a,0,7100);wifi_app_input(&a,WIFI_L2,7200);U(a.state==WIFI_SCANNING&&(a.actions&WIFI_DO_SCAN));}
    printf("PREFERRED_SSID_TEST %s checks=%u fails=%u ismail-first fallback-CSV-order wpa2-only exact-case mark L2-drive L2-confirm\n",fails?"FAIL":"PASS",checks,fails);
    return fails!=0;
}
