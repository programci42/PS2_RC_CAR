#include "wifi_i18n.h"
/* Existing role.elf HID protocol, independent asynchronous RPC client. */
#include "seda_relay_rpc.h"
#include "robot_control.h"
static SifRpcClientData_t robot_rpc __attribute__((aligned(64)));
static SedaRelayRpcPacket robot_packet __attribute__((aligned(64)));
extern unsigned char seda_relay_irx[];extern unsigned int size_seda_relay_irx;
static unsigned robot_bound,robot_pending,robot_index,robot_reset=1,robot_last_pad,robot_sync,robot_fault_reported,robot_module_error;
static unsigned robot_need_release=1;
static volatile unsigned robot_recover_wanted;
/* User confirmed R1 is physically unused: pulse once per ELF start, not
   on USB reconnection. All eight OFFs must be acknowledged first. */
static unsigned robot_startup_pulse=1,robot_seen_ready=~0u,robot_recovery_count;
static uint32_t robot_pulse_until;
static void robot_note_error(const char*s){if(robot.error_sink)robot.error_sink(robot.error_context,s);}
static const char*robot_board_name(void){return robot_packet.board==SEDA_RELAY_BOARD_DCT?"USBRelay":robot_packet.board==SEDA_RELAY_BOARD_SEDA?"Seda":"none";}
static void robot_log_packet(const char*event){char s[200];robot_packet.serial[sizeof(robot_packet.serial)-1]=0;snprintf(s,sizeof(s),"Relay %s: board=%s%d %s cmd=%d mode=%d result=%d status=%d ctrl=%d int=%d",event,robot_board_name(),robot_packet.channels,robot_packet.serial,robot_packet.command,robot_packet.mode,robot_packet.result,robot_packet.status,robot_packet.control_result,robot_packet.interrupt_result);robot_note_error(s);}
static uint32_t robot_poll_at,robot_deadline;
/* Remember the last acknowledged direction even across a neutral release.
   Only the opposite relay in that pair needs break-before-make. */
static unsigned robot_last_direction;
static uint32_t robot_pair_off_at[4];
static void robot_off_ack(unsigned mask,uint32_t now){unsigned i;
    for(i=0;i<4;i++)if(mask&(3u<<(2*i)))robot_pair_off_at[i]=now;}
static void robot_reset_off_ack(uint32_t now){
    /* After a fault/reconnect the prior physical direction may be unknown. */
    robot_last_direction=255;robot_off_ack(255,now);}
static void robot_usb_init(int load_saved){int result=0;robot_init(&robot);
    /* role.elf's saved group/mode/dead-time settings, read-only. */
    if(load_saved){char config[256]={0};int fd=open("mc0:/SYS-CONF/ROLECFG.TXT",O_RDONLY),n;
     if(fd>=0){n=read(fd,config,255);close(fd);if(n>0){const char*p;
       p=strstr(config,"leftgroup=");if(p)robot.left=atoi(p+10);
       p=strstr(config,"rightgroup=");if(p)robot.right=atoi(p+11);
       p=strstr(config,"deadms=");if(p)robot.deadms=atoi(p+7);
       p=strstr(config,"mode=");if(p)robot.mode=atoi(p+5);
     }}if(robot.left>3||robot.right>3||robot.left==robot.right){robot.left=0;robot.right=1;}
     if(robot.deadms>1000)robot.deadms=1000;
     if(robot.mode>=SEDA_RELAY_MODE_COUNT)robot.mode=9;}
    /* #4339 supersedes the legacy ROLECFG deadms value for this application. */
    robot.deadms=ROBOT_REVERSE_DEAD_MS;
    memset(&robot_rpc,0,sizeof(robot_rpc));
    if(SifExecModuleBuffer(seda_relay_irx,size_seda_relay_irx,0,0,&result)<0||result<0){robot_module_error=1;return;}
    if(SifBindRpc(&robot_rpc,SEDA_RELAY_RPC_ID,SIF_RPC_M_NOWAIT)>=0)robot_pending=3;
}
/* 0.4.76 (ChatGPT #4059): where a web relay command spends its time inside the PS2.
   Per acknowledged ON/OFF: R<n>+/- web=<HTTP arrival -> USB RPC start> usb=<RPC start -> board ack> ms.
   web is "-" when the RPC was not caused by a new web command (pad, reset, dead time already over). */
static uint32_t robot_t_start;static unsigned robot_t_seq,robot_t_web=~0u,robot_board;
/* ismail #4316: gamepad button change -> relay acknowledged, shown as pad=<ms>. */
static uint32_t robot_pad_at;static unsigned robot_pad_last;
/* 0.4.95 (ismail #4322): every gamepad press gets one record in runtime.press_log:
   "#id b<buttons> on=<ms>" = first relay ON acknowledged <ms> after the press;
   "#id b<buttons> LOST hold=<ms> ..." = released before any relay turned on, with the
   state that blocked it (r ready, h halt, n release-required, x reset, p RPC pending,
   d desired mask, a applied mask). LOST presses also go to wifi.log. */
static struct{unsigned open,id,btn,flags;uint32_t at;}robot_press;
static void robot_press_note(const char*e){char*s=runtime.press_log;unsigned n=strlen(s);
 while(n+strlen(e)>=sizeof(runtime.press_log)){char*p=strchr(s,';');if(!p)break;memmove(s,p+1,strlen(p+1)+1);n=strlen(s);}
 snprintf(s+n,sizeof(runtime.press_log)-n,"%s",e);}
static unsigned robot_press_flags(void){return (robot.ready?1u:0)|(robot.halt?2u:0)|(robot_need_release?4u:0)|(robot_reset?8u:0)|(robot_pending?16u:0);}
static void robot_timing_note(unsigned cmd,uint32_t now){char e[40],*s=runtime.relay_timing;unsigned n=strlen(s);
 if(cmd==SEDA_RELAY_CMD_ALL_OFF)snprintf(e,sizeof(e),"ALL- pad=%lu usb=%lu;",(unsigned long)(now-robot_pad_at),(unsigned long)(now-robot_t_start));
 else if(robot_t_web==~0u&&(uint32_t)(now-robot_pad_at)<2000)snprintf(e,sizeof(e),"R%u%c pad=%lu usb=%lu;",cmd>16?cmd-16:cmd,cmd>16?'-':'+',(unsigned long)(now-robot_pad_at),(unsigned long)(now-robot_t_start));
 else if(robot_t_web==~0u)snprintf(e,sizeof(e),"R%u%c web=- usb=%lu;",cmd>16?cmd-16:cmd,cmd>16?'-':'+',(unsigned long)(now-robot_t_start));
 else snprintf(e,sizeof(e),"R%u%c web=%u usb=%lu;",cmd>16?cmd-16:cmd,cmd>16?'-':'+',robot_t_web,(unsigned long)(now-robot_t_start));
 while(n+strlen(e)>=sizeof(runtime.relay_timing)){char*p=strchr(s,';');if(!p)break;memmove(s,p+1,strlen(p+1)+1);n=strlen(s);}
 snprintf(s+n,sizeof(runtime.relay_timing)-n,"%s",e);}
static void robot_rpc_start(unsigned command,uint32_t now){
    if(command==1){robot_t_start=now;robot_t_web=~0u;if(http.control_seq!=robot_t_seq){robot_t_seq=http.control_seq;robot_t_web=(unsigned)(now-http.control_at);}}
    robot_sync=0;
    if(SifCallRpc(&robot_rpc,command,SIF_RPC_M_NOWAIT,&robot_packet,sizeof(robot_packet),&robot_packet,sizeof(robot_packet),0,0)<0){robot_note_error(WIFI_TR("Relay USB RPC start failed."));robot.ready=0;robot.halt=robot_need_release=robot.output_uncertain=1;robot.web=robot.timed=robot.desired=0;robot_reset=1;return;}
    robot_pending=command;robot_deadline=now+1300;     /* ismail #4267: was 2000 (R2 released 2 s late); IOP gives up at 1 s */
}
static void robot_usb_tick(unsigned pad,unsigned connected,unsigned online,uint32_t now){unsigned i;
    if(pad!=robot_pad_last){
        if(!robot_pad_last&&pad){robot_press.open=1;robot_press.id++;robot_press.btn=pad;robot_press.at=now;robot_press.flags=robot_press_flags();}
        else if(robot_pad_last&&!pad&&robot_press.open){char e[120];unsigned f=robot_press.flags,g=robot_press_flags();robot_press.open=0;
            snprintf(e,sizeof(e),"#%u b%x LOST hold=%lu at-press r%u h%u n%u x%u p%u at-release r%u h%u n%u x%u p%u d%x a%x;",robot_press.id,robot_press.btn,(unsigned long)(now-robot_press.at),
                     f&1,(f>>1)&1,(f>>2)&1,(f>>3)&1,(f>>4)&1,g&1,(g>>1)&1,(g>>2)&1,(g>>3)&1,(g>>4)&1,robot.desired,robot.applied);
            robot_press_note(e);robot_note_error(e);}
        robot_pad_last=pad;robot_pad_at=now;}
    if(robot_need_release){robot.halt=1;robot.web=robot.timed=0;if(!pad&&robot.ready&&!robot_reset)robot_need_release=0;}
    if(robot_last_pad&&!connected){robot.web=robot.timed=0;robot.halt=1;}robot_last_pad=connected;
    robot.maintenance=wifi_files_busy(&file_service);robot_tick(&robot,pad,connected,online,now);
    if(robot_startup_pulse<4){robot.desired=robot.web=robot.timed=0;robot.halt=robot_need_release=1;}
    robot.usb_reset=robot_reset;http.relay_ready=robot.ready&&!robot_reset;http.owner=robot.owner;http.mask=robot.applied;http.left=robot.left;http.right=robot.right;
    http.file_blocked=robot.applied||robot.desired||robot.web||robot.pad;
    if(robot_pending){
        if(SifCheckStatRpc(&robot_rpc)){if(robot_pending!=3&&(int32_t)(now-robot_deadline)>=0){robot.ready=0;robot.halt=robot_need_release=robot.output_uncertain=1;robot.web=robot.timed=robot.desired=0;if(!robot_fault_reported){robot_note_error(WIFI_TR("Relay USB RPC timeout; outputs uncertain."));robot_fault_reported=1;}}return;}
        if(robot_pending==3){robot_bound=robot_rpc.server!=0;robot_pending=0;robot_poll_at=now+250;return;}
        robot.usb_result=robot_packet.result;robot.usb_control=robot_packet.control_result;robot.usb_interrupt=robot_packet.interrupt_result;robot.usb_status=robot_packet.status;
        if(robot_pending==SEDA_RELAY_RPC_SEND_COMMAND){
            if(!robot_packet.result&&robot_packet.command)robot_timing_note(robot_packet.command,now);
            if(robot_packet.result){robot_log_packet("USB failure; outputs uncertain");if(robot_startup_pulse==2||robot_startup_pulse==3)robot_startup_pulse=4;robot.output_uncertain=1;robot_need_release=1;robot_fault_reported=1;robot.ready=0;robot.halt=1;robot.web=robot.timed=robot.desired=0;robot_reset=1;robot_index=0;robot_sync=0;}
            else if(robot_packet.command==SEDA_RELAY_CMD_ALL_OFF){robot_off_ack(robot.applied,now);robot.applied=0;robot.off_at=now;
                if(robot_reset){robot_reset_off_ack(now);robot_reset=0;robot_index=0;robot.output_uncertain=0;robot_note_error("Relay: all-OFF acknowledged in one transfer; release controls before driving.");}}
            else if(robot_packet.command>=17){robot_off_ack(robot.applied&(1u<<(robot_packet.command-17)),now);robot.applied&=~(1u<<(robot_packet.command-17));robot.off_at=now;if(robot_reset&&++robot_index==8){robot_reset_off_ack(now);robot_reset=0;robot_index=0;robot.output_uncertain=0;robot_note_error("Relay: all eight OFF commands acknowledged; release controls before driving.");}
                if(robot_startup_pulse==3&&robot_packet.command==17){robot_startup_pulse=4;robot_note_error("Relay startup: R1 OFF acknowledged; one-shot completed.");}}
            else {unsigned bit=robot_packet.command-1;robot_last_direction=(robot_last_direction&~(3u<<(bit&~1u)))|(1u<<bit);robot.applied|=1u<<bit;
                if(robot_press.open){char e[48];robot_press.open=0;snprintf(e,sizeof(e),"#%u b%x on=%lu;",robot_press.id,robot_press.btn,(unsigned long)(now-robot_press.at));robot_press_note(e);}if(robot_startup_pulse==1&&robot_packet.command==1){robot_startup_pulse=2;robot_pulse_until=now+100;robot_note_error("Relay startup: R1 ON acknowledged; waiting 100 ms.");}}
        }else {robot.ready=robot_packet.status==SEDA_RELAY_STATUS_READY;robot_board=robot_packet.board;
            /* The R1 startup pulse is wiring-specific to the Seda setup (R1 unused).
               On a USBRelay board R1 may drive a motor: never pulse it there. */
            if(robot.ready&&robot_packet.board==SEDA_RELAY_BOARD_DCT&&robot_startup_pulse==1){robot_startup_pulse=4;robot_note_error("Relay startup: USBRelay board, R1 pulse skipped.");}
            if((unsigned)robot_packet.status!=robot_seen_ready){robot_seen_ready=robot_packet.status;robot_log_packet(robot.ready?"detected/configured; clearing outputs":"connection lost/not ready");}
            if(robot_packet.interrupt_result>=0&&(unsigned)robot_packet.interrupt_result!=robot_recovery_count){robot_recovery_count=robot_packet.interrupt_result;if(robot_recovery_count)robot_log_packet("port recovery attempt");}
            if(!robot.ready){robot_need_release=1;robot.halt=1;robot.web=robot.timed=robot.desired=0;robot_reset=1;robot_index=0;robot_sync=0;}}
        robot_pending=0;
    }
    if(!robot_bound){
        if((int32_t)(now-robot_poll_at)>=0){robot_poll_at=now+250;if(SifBindRpc(&robot_rpc,SEDA_RELAY_RPC_ID,SIF_RPC_M_NOWAIT)>=0)robot_pending=3;}
        return;
    }
    if(robot_recover_wanted&&!robot.ready&&!robot.applied&&!robot.desired){robot_recover_wanted=0;memset(&robot_packet,0,sizeof(robot_packet));robot_reset=1;robot_index=0;robot_rpc_start(SEDA_RELAY_RPC_RECOVER,now);return;}
    if((int32_t)(now-robot_poll_at)>=0){memset(&robot_packet,0,sizeof(robot_packet));robot_poll_at=now+250;robot_rpc_start(SEDA_RELAY_RPC_GET_STATUS,now);return;}
    if(!robot.ready)return;
    memset(&robot_packet,0,sizeof(robot_packet));robot_packet.mode=robot.mode;
    /* Reset/off transitions always finish before any new relay is enabled. */
    /* USBRelay board: reset and full release use one all-OFF transfer, so both
       motor relays drop at the same moment (ismail #4267). Seda: one by one. */
    if(robot_reset){robot_packet.command=robot_board==SEDA_RELAY_BOARD_DCT?SEDA_RELAY_CMD_ALL_OFF:17+robot_index;robot_rpc_start(1,now);return;}
    if(robot_startup_pulse<4){
        if(robot_startup_pulse==1){if((uint32_t)(now-robot.off_at)<100)return;robot_packet.command=1;robot_rpc_start(1,now);return;}
        if(robot_startup_pulse==2&&(int32_t)(now-robot_pulse_until)>=0){robot_startup_pulse=3;robot_packet.command=17;robot_rpc_start(1,now);}return;
    }
    {unsigned off=robot.applied&~robot.desired;
     if(!robot.desired&&robot_board==SEDA_RELAY_BOARD_DCT&&(off&(off-1))){robot_packet.command=SEDA_RELAY_CMD_ALL_OFF;robot_rpc_start(1,now);return;}}
    for(i=0;i<8;i++)if((robot.applied&~robot.desired)&(1u<<i)){robot_packet.command=17+i;robot_rpc_start(1,now);return;}
    for(i=0;i<8;i++)if((robot.desired&~robot.applied)&(1u<<i)){
        if((robot_last_direction&(1u<<(i^1u)))&&
           (uint32_t)(now-robot_pair_off_at[i/2])<ROBOT_REVERSE_DEAD_MS)return;
        robot_packet.command=1+i;robot_rpc_start(1,now);return;}
    robot_sync=1;robot_fault_reported=0;
}
