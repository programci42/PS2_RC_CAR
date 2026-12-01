/* Runs the production EE USB scheduler with asynchronous public RPC doubles. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include "robot_control.h"
unsigned wifi_language=1;
#include "robot_program.h"
#include "wifi_files.h"
#include "seda_relay_rpc.h"
#define SIF_RPC_M_NOWAIT 1
typedef struct {int server;} SifRpcClientData_t;
static RobotControl robot;
static WifiFiles file_service;
static struct {unsigned relay_ready,owner,mask,left,right,file_blocked,control_seq;uint32_t control_at;} http;
static struct {char relay_timing[160],press_log[400];} runtime;   /* 0.4.76 timing note target */
unsigned char seda_relay_irx[1];unsigned int size_seda_relay_irx=1;
static unsigned all_offs,card=2,mask=255,calls,checks,pending,now,off_time[8],fail_next,binds,writes,r1_ons,r1_on_at,mock_last_on;
static SedaRelayRpcPacket*reply;
static int mock_board=SEDA_RELAY_BOARD_SEDA;   /* board reported by the mocked IOP driver */
static int SifExecModuleBuffer(void*a,unsigned b,int c,void*d,int*e){(void)a;(void)b;(void)c;(void)d;*e=0;return 1;}
static int SifBindRpc(SifRpcClientData_t*c,unsigned id,int mode){(void)mode;if(id!=SEDA_RELAY_RPC_ID)exit(1);c->server=++binds>1;return 0;}
#define U(x) do{checks++;if(!(x)){printf("ROBOT_USB_TEST FAIL %d %s\n",__LINE__,#x);exit(1);}}while(0)
static int SifCallRpc(SifRpcClientData_t*c,unsigned cmd,int mode,void*send,unsigned ns,void*recv,unsigned nr,void*cb,void*arg){
 (void)c;(void)mode;(void)send;(void)ns;(void)nr;(void)cb;(void)arg;U(!pending);pending=cmd;reply=recv;calls++;return 0;}
static int SifCheckStatRpc(SifRpcClientData_t*c){unsigned i;(void)c;
 if(pending){reply->status=card;reply->result=fail_next?-2:0;reply->board=mock_board;
  if(pending==1&&!fail_next){unsigned k=reply->command;writes++;U(reply->mode==9);
   if(k==SEDA_RELAY_CMD_ALL_OFF){U(mock_board==SEDA_RELAY_BOARD_DCT);all_offs++;for(i=0;i<8;i++)if(mask&(1u<<i))off_time[i]=now;mask=0;}
   else if(k>=17&&k<=24){if(mask&(1u<<(k-17)))off_time[k-17]=now;mask&=~(1u<<(k-17));}
   else {unsigned bit=k-1;U(k>=1&&k<=8);if(mock_last_on&(1u<<(bit^1u)))U(now-off_time[bit^1u]>=ROBOT_REVERSE_DEAD_MS);
    mock_last_on=(mock_last_on&~(3u<<(bit&~1u)))|(1u<<bit);mask|=1u<<bit;if(k==1){r1_ons++;r1_on_at=now;}}
   for(i=0;i<4;i++)U(((mask>>(2*i))&3)!=3||k>=17);
  }pending=0;fail_next=0;
 }return 0;
}
#include "../ee/robot_usb.h"
static void run(unsigned pad,unsigned connected,unsigned net,unsigned ms){unsigned end=now+ms;for(;now<end;now+=10)robot_usb_tick(pad,connected,net,now);}
static void run_program(RobotProgram*p,unsigned buttons,unsigned ms){unsigned end=now+ms;for(;now<end;now+=10){robot.program_mask=rp_tick(p,buttons,!robot.halt,robot.applied,robot_sync&&!robot_pending&&!robot_reset,now);robot_usb_tick(buttons,1,1,now);}}
int main(void){unsigned before;robot_usb_init(0);run(0,0,1,1000);U(binds>=2&&robot.ready&&!robot_reset&&!mask);U(robot_startup_pulse==4&&r1_ons==1&&off_time[0]-r1_on_at>=100);
 U(robot_web(&robot,"forward?s=1",now)==0);run(0,0,1,300);U(mask==5);
 run(ROBOT_BACK,1,1,500);U(mask==10&&!robot.web);
 U(robot_web(&robot,"stop?s=2",now)==0);run(ROBOT_BACK,1,1,300);U(!mask);
 run(0,1,1,100);run(ROBOT_LEFT,1,1,500);U(mask==6);run(0,0,1,300);U(!mask);
 U(robot_web(&robot,"right?s=3",now)==0);run(0,0,1,300);U(mask==9);run(0,0,1,1300);U(!mask);
 before=calls;card=0;run(ROBOT_FORWARD,1,0,600);U(!robot.ready&&calls>before);
 card=2;run(0,1,1,600);U(robot.ready&&!mask);fail_next=1;run(ROBOT_FORWARD,1,1,400);run(0,0,1,500);U(!mask);
 {RobotProgram p;unsigned off;rp_default(&p,0,1);robot.program_mode=1;run_program(&p,0,300);run_program(&p,0x4000,500);U(mask==5);run_program(&p,0,300);U(!mask);
  memset(&p,0,sizeof(p));p.config.right=1;p.config.key[0].count=6;{uint8_t op[]={0,2,1,10,1,3};memcpy(p.config.key[0].op,op,6);}run_program(&p,0x4000,50);U(mask==1);run_program(&p,0,300);U(!mask);
  run_program(&p,0x4000,700);U(mask==2);off=off_time[0];U(now-off>=100);run_program(&p,0,300);U(!mask);}
 {RobotProgram p;unsigned k;rp_default(&p,3,1);robot.left=3;robot.right=1;for(k=0;k<4;k++){unsigned expected[]={68,72,132,136};run_program(&p,rp_buttons[k],500);U(mask==expected[k]);run_program(&p,0,100);U(!mask);}
  run_program(&p,0x1000,400);U(mask==136);fail_next=1;run_program(&p,0,10);run_program(&p,0,10);U(robot.output_uncertain&&robot.applied);run_program(&p,0x1000,700);U(!mask);run_program(&p,0,500);run_program(&p,0x1000,500);U(mask==136);run_program(&p,0,100);U(!mask);}
 run(0,1,1,200);U(!robot_web(&robot,"test64?s=4",now));run(0,1,1,300);U(mask==64);
 U(!robot_web(&robot,"test128?s=5",now));run(0,1,1,400);U(mask==128);
 U(!robot_web(&robot,"stop?s=6",now));run(0,1,1,300);U(!mask);
 U(!robot_web(&robot,"test64?s=7",now));run(0,1,1,300);U(mask==64);run(0,1,1,1300);U(!mask);
 /* A held input must not create periodic USB ON writes or a one-second
    transition. Exercise both real scheduler paths for a full minute. */
 {RobotProgram p;unsigned start;rp_default(&p,3,1);run_program(&p,0x4000,300);U(mask==68);start=writes;
  run_program(&p,0x4000,60000);U(mask==68&&writes==start);run_program(&p,0,300);U(!mask);}
 {unsigned start,seq=100;robot.program_mode=0;run(ROBOT_FORWARD,1,1,300);U(mask==68);start=writes;
  run(ROBOT_FORWARD,1,1,60000);U(mask==68&&writes==start);run(0,1,1,300);U(!mask);
  U(!robot_web(&robot,"forward?s=100",now));run(0,1,1,300);U(mask==68);start=writes;
  for(unsigned k=0;k<200;k++){char cmd[40];snprintf(cmd,sizeof(cmd),"forward?s=%u",++seq);U(!robot_web(&robot,cmd,now));run(0,1,1,300);U(mask==68&&writes==start);}
  U(!robot_web(&robot,"stop?s=1000",now));run(0,1,1,300);U(!mask);}
 /* ismail #4267 (USBRelay board): releasing both motor relays is one all-OFF
    transfer, so R1 and R2 drop at the same instant; a failed transfer recovers
    with all-OFF too instead of eight single OFFs. */
 {unsigned w,o;mock_board=SEDA_RELAY_BOARD_DCT;run(0,1,1,300);U(robot_board==SEDA_RELAY_BOARD_DCT);
  run(ROBOT_FORWARD,1,1,300);U(mask==68);w=writes;o=all_offs;run(0,1,1,30);
  U(!mask&&all_offs==o+1&&writes==w+1&&off_time[2]==off_time[6]);
  run(0,1,1,200);run(ROBOT_LEFT,1,1,300);U(mask==36||mask==132||mask==72||mask);run(0,1,1,300);U(!mask);
  robot.left=3;robot.right=1;run(ROBOT_FORWARD,1,1,300);U(mask==68);fail_next=1;o=all_offs;w=writes;{unsigned k,seen=0;for(k=0;k<50&&!seen;k++){run(0,1,1,10);seen=robot.output_uncertain&&robot_reset;}U(seen);}
  run(0,1,1,600);U(!mask&&!robot_reset&&all_offs>o&&writes-w<=2);
  run(ROBOT_FORWARD,1,1,300);U(mask==68);run(0,1,1,300);U(!mask);mock_board=SEDA_RELAY_BOARD_SEDA;}
 /* 0.4.95 press log: an executed press records on=<ms>; a press released while
    release-required blocks it records LOST with the blocking flags. */
 {robot.program_mode=0;runtime.press_log[0]=0;run(0,1,1,300);run(ROBOT_FORWARD,1,1,200);U(mask==68&&strstr(runtime.press_log," on="));run(0,1,1,300);U(!mask);
  robot_need_release=1;robot.halt=1;run(ROBOT_FORWARD,1,1,80);run(0,1,1,50);U(strstr(runtime.press_log,"LOST hold=80")&&strstr(runtime.press_log,"at-press r1 h1 n1"));
  run(0,1,1,300);run(ROBOT_FORWARD,1,1,200);U(mask==68);run(0,1,1,300);U(!mask);}
 printf("ROBOT_USB_TEST PASS checks=%u actual-EE-scheduler RPC=mock startup-off-break-before-make-pad-web-disconnect-fault-custom-sequence-wait-release all-face-buttons failed-OFF-preserves-mask requires-release 60s-pad-and-web-hold-no-redundant-USB-ON release-stops\n",checks);return 0;
}
