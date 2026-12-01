/* PS3 Eye camera for Wifi.elf (0.4.40, 14.11.2026, ismail #3811/#3815).
   Included by wifi.c (like robot_usb.h).

   Boot safety (problem register P-001, P-002): nothing camera related runs at
   boot. The first /camera request sets cam_wanted; the MAIN LOOP (cam_tick) then
   loads the IRX and binds its RPC without blocking. Only after that is the
   camera thread created. No IRX is ever loaded from a background thread.

   - camera thread (low priority): asks the IOP proxy for 2 KB payloads, builds
     the frame (src/cam_frame.c), encodes JPEG, publishes it for the live view,
     takes photos and appends video frames to an MJPEG AVI in RAM.
   - main loop (cam_tick): module load/bind and ALL card/USB writes (the native
     MC layer is not thread safe).
   - HTTP: /camera page, /camera/status, POST /camera/photo|record|pause|resume|stop|divider,
     binary /camera/frame.jpg, /camera/photo.jpg, /camera/video.avi.
   - Sound (0.4.60, ismail #3960): POST /camera/audio?on=1|0 from the web panel;
     GET /camera/audio.raw?from=N returns 16 kHz mu-law, X-Audio-End and X-Audio-Rate. Off by
     default: no USB, CPU or Wi-Fi cost until the button is pressed. Turns itself
     off 5 s after the browser stops fetching. */
#include "../iop/ps3eye/ps3eye_rpc.h"
#include "cam_jpeg.h"
#include "cam_avi.h"
#include "cam_frame.h"
#include "cam_gif.h"
extern unsigned char ps3eye_irx[];extern unsigned int size_ps3eye_irx;

#define CAM_SLOTS 3
#define CAM_SLOT_BYTES 65536
#define CAM_VIDEO_BYTES (12u<<20)
#define CAM_VIDEO_FRAMES 8192
#define CAM_LIVE_MS 4000
#define CAM_QUALITY 75

static SifRpcClientData_t cam_rpc __attribute__((aligned(64)));
static Ps3EyeStatus cam_st __attribute__((aligned(64)));
static Ps3EyeBulk cam_bulk __attribute__((aligned(64)));
static unsigned char cam_send[64] __attribute__((aligned(64)));
static unsigned char cam_yuyv[PS3E_FRAME_ALLOC] __attribute__((aligned(64)));
static unsigned char cam_slot[CAM_SLOTS][CAM_SLOT_BYTES] __attribute__((aligned(64)));
static unsigned char cam_photo[CAM_SLOT_BYTES] __attribute__((aligned(64)));
/* Reserve the recording buffer on demand, after the console has booted. */
static unsigned char *cam_video;
static uint32_t cam_index[CAM_VIDEO_FRAMES*2];
static unsigned char cam_stack[16384] __attribute__((aligned(16)));
static volatile int cam_slot_len[CAM_SLOTS],cam_slot_refs[CAM_SLOTS],cam_latest=-1;
static volatile unsigned cam_frames,cam_frame_ms,cam_loaded,cam_bound,cam_streaming,cam_present,cam_divider,cam_wanted,cam_load_failed;
static volatile int cam_iop_free_kb=-1;
static volatile unsigned cam_jpeg_ms,cam_fps10,cam_jpeg_bytes;   /* 0.4.74 (#4044): where the frame time goes */
static volatile int cam_usb_state,cam_usb_error,cam_usb_config,cam_sensor,cam_fail_reg;
static volatile uint32_t cam_live_at;
static volatile int cam_want_divider;
/* image orientation, default vertical flip: the camera is mounted upside down (ismail #3838) */
static volatile int cam_flip=CAM_FLIP_V|CAM_FLIP_H;   /* 180 deg: ismail #3917 */
static int cam_wb_cb16,cam_wb_cr16;
static int cam_sema=-1;
static char cam_error[96];

/* photo: dest 0 mc0, 1 mc1, 2 mass, 3 download */
static volatile struct {unsigned pending,seq,ready,dest,len;char path[40];} cam_ph;
/* recording: state 0 idle, 1 recording, 2 paused */
static volatile struct {unsigned state,seq,ready,dest,frames,saving,stop_wanted;uint32_t ms,started,resumed,written;char path[40];} cam_rec;
static CamAvi cam_avi;
/* 0.4.98 (ismail #4575): R1 in drive mode starts/stops an animated GIF on the memory
   card, named by date and time. The gamepad thread only bumps pad_r1_presses (wifi.c); the main
   loop (cam_tick) checks the card and starts/stops; the camera thread adds frames; the
   card writer copies the finished GIF once the recording has ended (0.4.100). Uses the AVI buffer, so
   GIF and AVI recording exclude each other. */
static CamGif cam_gif;
static volatile unsigned cam_gif_state,cam_gif_stop,cam_gif_saving,cam_gif_full;
/* 0.4.100 (ismail #4587-#4593): frames stay in RAM; the card is written once, after the
   recording ends, so the card is not kept busy while recording. A recording not stopped
   with R1 ends by itself after CAM_GIF_MAX_MS. */
#define CAM_GIF_MAX_MS 60000u
static unsigned cam_gif_done,cam_gif_dest;static uint32_t cam_gif_limit,cam_gif_started;
static char cam_gif_path[48];
/* 0.4.103 (ismail #4611): R1 records Motion-JPEG AVI (the live 320x240 JPEG frames, ~14.7 KB
   each) instead of a 160x120 GIF (a 320x240 dithered GIF measured ~28.9 KB per frame). Same
   RAM-only flow: cam_avi/cam_index are shared with the web recorder, which R1 excludes. */
static uint32_t cam_r1_first;
/* ChatGPT #4616: 1 while cam_avi/cam_video hold an R1 video; /camera/video.avi then serves nothing */
static volatile unsigned cam_avi_r1;
typedef struct {const unsigned char*p;int slot;uint32_t pos;} CamStream;
#define CAM_AUD_RING 65536u                    /* 4 s of 16 kHz mu-law (0.4.74) */
static unsigned char cam_aud[CAM_AUD_RING];
static Ps3EyeAudio cam_audio __attribute__((aligned(64)));
static volatile uint32_t cam_aud_end,cam_aud_at;
static uint32_t cam_rec_apos;                 /* recording: audio ring position already in the AVI */
static volatile int cam_rec_armed;              /* 0.4.68: the recording clock starts at the first frame */
static uint32_t cam_aud_poll_at;
/* 0.4.83 (ismail #4084): raw microphone capture for tools/audio_layout.py */
static unsigned char cam_probe[1024];static volatile int cam_probe_wanted,cam_probe_ready;
static volatile int cam_aud_layout,cam_want_layout,cam_aud_setrate,cam_aud_unmute;   /* 0.4.84: microphone channel layout in use / requested */
static unsigned char cam_rec_abuf[8192];
static volatile int cam_aud_wanted,cam_aud_on,cam_aud_err,cam_aud_dropped,cam_aud_packets,cam_aud_bad,cam_aud_cbs,cam_aud_last;
static CamStream cam_streams[RTL_HTTP_CLIENTS*2];
static int cam_video_sending(void){unsigned i;for(i=0;i<sizeof(cam_streams)/sizeof(cam_streams[0]);i++)if(cam_video&&cam_streams[i].p==cam_video)return 1;return 0;}

static const char*cam_dest_name(unsigned d){return d==0?"mc0":d==1?"mc1":d==2?"mass":"download";}
static int cam_dest_parse(const char*t){const char*p=strstr(t,"dest=");if(!p)return 3;p+=5;
 return !strncmp(p,"mc0",3)?0:!strncmp(p,"mc1",3)?1:!strncmp(p,"mass",4)?2:!strncmp(p,"download",8)?3:-1;}
/* Any thread may set the text; only the main loop (cam_tick) writes it to the log. */
static volatile unsigned cam_error_seq;
static void cam_set_error(const char*s){snprintf(cam_error,sizeof(cam_error),"%s",s);cam_error_seq++;}

/* camera thread only (after cam_bound) */
static int cam_call(int fn,int send_n,void*recv,int recv_n){
 int r=SifCallRpc(&cam_rpc,fn,0,cam_send,send_n,recv,recv_n,0,0);if(r<0)return -1;InvalidDCache(recv,(char*)recv+recv_n);return 0;}
static void cam_take_status(void){
 static unsigned attach_generation;
 if(cam_st.magic!=PS3E_MAGIC)return;
 if((cam_present&&!cam_st.configured)||attach_generation!=cam_st.attach_generation){
  WaitSema(cam_sema);cam_latest=-1;SignalSema(cam_sema);
  attach_generation=cam_st.attach_generation;
 }
 cam_present=cam_st.configured;cam_streaming=cam_st.streaming;cam_divider=cam_st.divider;cam_iop_free_kb=cam_st.iop_free_kb;
 cam_usb_state=cam_st.state;cam_usb_error=cam_st.usb_error;cam_usb_config=cam_st.config_result;
 cam_sensor=cam_st.sensor_id;cam_fail_reg=cam_st.fail_reg;
}
static int cam_status(void){if(cam_call(PS3E_RPC_STATUS,16,&cam_st,sizeof(cam_st)))return -1;cam_take_status();return cam_st.magic==PS3E_MAGIC?0:-1;}
static int cam_cmd(int fn,int arg){*(int*)cam_send=arg;if(cam_call(fn,16,&cam_st,sizeof(cam_st)))return -1;cam_take_status();return 0;}
static int cam_read(int len){*(int*)cam_send=len;if(cam_call(PS3E_RPC_BULK,16,&cam_bulk,sizeof(cam_bulk)))return -1;return cam_bulk.result==0?cam_bulk.len:-1;}
/* camera thread only: every 100 ms start/stop the microphone or fetch its data
   (the IOP keeps 512 ms, so frame grabbing between polls loses nothing). */
static void cam_audio_poll(void){static uint32_t retry_at;static int last_dropped;uint32_t now=millis();int cmd,i;
 if((uint32_t)(now-cam_aud_poll_at)<100)return;cam_aud_poll_at=now;
 if(cam_aud_wanted&&(uint32_t)(now-cam_aud_at)>5000)cam_aud_wanted=0;
 {int want=cam_aud_wanted||cam_rec.state;      /* 0.4.67: recordings carry sound (ismail #4005) */
 if(!want&&!cam_aud_on)return;
 cmd=want?(cam_aud_on?2:1):0;}
 if(cmd==2&&cam_want_layout){cmd=0x100|cam_want_layout;cam_want_layout=0;}
 if(cmd==1&&(int32_t)(now-retry_at)<0)return;
 if(cmd==0&&cam_rec.state)return;
 *(int*)cam_send=cmd;if(cam_call(PS3E_RPC_AUDIO,16,&cam_audio,sizeof(cam_audio)))return;
 cam_aud_on=cam_audio.on;cam_aud_err=cam_audio.error;cam_aud_layout=cam_audio.layout;cam_aud_setrate=cam_audio.setrate;cam_aud_unmute=cam_audio.unmute;if(cmd>=0x100)cmd=2;cam_aud_dropped=cam_audio.dropped;cam_aud_packets=cam_audio.packets;
 cam_aud_bad=cam_audio.bad_packets;cam_aud_cbs=cam_audio.callbacks;cam_aud_last=cam_audio.last;
 {static int fails;if(cam_audio.len>0&&cmd==2)fails=0;
  if(cam_audio.error==-3&&!cam_audio.on&&cmd==2){retry_at=now+1000;
   if(++fails>=5){fails=0;cam_aud_wanted=0;cam_set_error("Microphone sent no data; sound turned off.");}}}
 if(cmd==1&&!cam_audio.on){retry_at=now+3000;cam_set_error("Microphone could not be started.");}
 /* 0.4.68 (ChatGPT #4010): bytes the IOP had to drop come back as silence, so the
    sound keeps its timing against the video instead of getting shorter. */
 {int d=cam_audio.dropped-last_dropped;last_dropped=cam_audio.dropped;
  if(d>0){uint32_t e=cam_aud_end;if(d>(int)CAM_AUD_RING)d=CAM_AUD_RING;for(i=0;i<d;i++)cam_aud[(e+i)%CAM_AUD_RING]=0xff;cam_aud_end=e+d;}}
 if(cam_audio.len>0&&cam_audio.len<=PS3E_AUDIO_MAX){uint32_t e=cam_aud_end;for(i=0;i<cam_audio.len;i++)cam_aud[(e+i)%CAM_AUD_RING]=cam_audio.data[i];cam_aud_end=e+cam_audio.len;
  /* 0.4.74: a full reply means the poll was late and more is waiting: the next call fetches at once */
  if(cmd==2&&cam_audio.len==PS3E_AUDIO_MAX)cam_aud_poll_at=now-1000;}
 /* raw capture (separate request; the normal data above is already taken) */
 if(cam_probe_wanted&&cam_aud_on&&cmd==2){*(int*)cam_send=3;if(!cam_call(PS3E_RPC_AUDIO,16,&cam_audio,sizeof(cam_audio))&&cam_audio.len==(int)sizeof(cam_probe)){memcpy(cam_probe,cam_audio.data,sizeof(cam_probe));cam_probe_ready=1;cam_probe_wanted=0;}}}

/* camera thread: read the microphone now, whatever the 100 ms pacing says */
static void cam_audio_drain(void){cam_aud_poll_at=millis()-1000;cam_audio_poll();}
/* camera thread: append the sound gathered since the last call to the recording */
static int cam_rec_audio_append(void){uint32_t end=cam_aud_end,k;
 if((uint32_t)(end-cam_rec_apos)>CAM_AUD_RING)cam_rec_apos=end-CAM_AUD_RING;
 while(cam_rec_apos!=end){uint32_t m=end-cam_rec_apos;if(m>sizeof(cam_rec_abuf))m=sizeof(cam_rec_abuf);
  for(k=0;k<m;k++)cam_rec_abuf[k]=cam_aud[(cam_rec_apos+k)%CAM_AUD_RING];
  if(cam_avi_add_audio(&cam_avi,cam_rec_abuf,m)<0)return -1;
  cam_rec_apos+=m;}
 return 0;}

/* Pick a slot nobody is sending; never the latest (a client may be about to take it). */
static int cam_free_slot(void){int i,s=-1;WaitSema(cam_sema);for(i=0;i<CAM_SLOTS;i++)if(i!=cam_latest&&!cam_slot_refs[i]){s=i;break;}SignalSema(cam_sema);return s;}

static CamFrame cam_fr;
static int cam_grab(void){uint32_t t0=millis();int n,rs,reads=0,shorts;
 if(!cam_streaming||!cam_st.streaming){if(cam_cmd(PS3E_RPC_START,0)||!cam_st.streaming){cam_set_error("Camera could not be started.");return -1;}}
 cam_frame_init(&cam_fr,cam_yuyv,PS3E_FRAME_BYTES);t0=millis();
 while(reads++<1500&&(uint32_t)(millis()-t0)<8000){
  cam_audio_poll();
  n=cam_read(PS3E_PAYLOAD);
  if(n<0){cam_status();return -1;}
  if(!n){DelayThread(2000);continue;}
  if(cam_frame_feed(&cam_fr,cam_bulk.data,n,&rs)){cam_frame_ms=millis()-t0;if(cam_flip)cam_yuyv_flip(cam_yuyv,PS3E_W,PS3E_H,cam_flip);cam_yuyv_white_balance(cam_yuyv,PS3E_W,PS3E_H,&cam_wb_cb16,&cam_wb_cr16);return 0;}
  if(rs&&cam_read(rs)<0)return -1;
  shorts=cam_fr.short_frames;
  if(shorts>=6){                               /* camera faster than the bus: slow it down */
   int d=cam_divider<63?(int)(cam_divider*2+1>63?63:cam_divider*2+1):63;char e[96];
   snprintf(e,sizeof(e),"Camera too fast for USB 1.1; speed divider set to %d.",d);cam_set_error(e);
   cam_cmd(PS3E_RPC_CONFIG,d);cam_cmd(PS3E_RPC_START,0);return -2;}
 }
 return -3;}

static void cam_thread(void*arg){(void)arg;
 cam_status();
 for(;;){uint32_t now=millis();int live=(uint32_t)(now-cam_live_at)<CAM_LIVE_MS,rec=cam_rec.state==1||cam_gif_state==1,slot,n;
  cam_audio_poll();
  if(cam_want_divider){int d=cam_want_divider;cam_want_divider=0;cam_cmd(PS3E_RPC_CONFIG,d);if(cam_streaming)cam_cmd(PS3E_RPC_START,0);}
  if(cam_rec.stop_wanted&&cam_rec.state==1&&!cam_rec_armed){cam_audio_drain();cam_rec_audio_append();}
  if(cam_rec.stop_wanted&&cam_rec.state){unsigned dur=cam_rec.ms+(cam_rec.state==1?(uint32_t)(millis()-cam_rec.resumed):0);cam_rec.ms=dur;
   if(cam_avi_finish(&cam_avi,dur)<0)cam_set_error("Video could not be finished.");
   cam_rec.state=0;cam_rec.stop_wanted=0;cam_rec.ready=cam_rec.dest==3;cam_rec.saving=cam_rec.dest!=3;continue;}
  if(cam_gif_stop&&cam_gif_state==1){if(cam_avi.frames&&cam_avi_finish(&cam_avi,millis()-cam_r1_first)<0)cam_set_error("R1 video could not be finished.");cam_gif_state=0;cam_gif_stop=0;continue;}
  if(!live&&!rec&&!cam_ph.pending){
   /* idle: stop the camera (frees the USB bus for Wi-Fi), poll rarely */
   if(cam_streaming)cam_cmd(PS3E_RPC_STOP,0);else{static uint32_t at;if((uint32_t)(now-at)>2000){at=now;cam_status();}}
   DelayThread(cam_aud_wanted||cam_aud_on?50000:200000);continue;}
  if(!cam_present){cam_status();DelayThread(300000);continue;}
  if(cam_grab()<0){DelayThread(300000);continue;}
  slot=cam_free_slot();if(slot<0){DelayThread(20000);continue;}
  {uint32_t j0=millis();n=cam_jpeg_yuyv(cam_yuyv,PS3E_W,PS3E_H,CAM_QUALITY,cam_slot[slot],CAM_SLOT_BYTES);cam_jpeg_ms=millis()-j0;}if(n<0){cam_set_error("JPEG encoding failed.");continue;}
  if(cam_gif_state==1&&!cam_gif_stop){if(!cam_avi.frames)cam_r1_first=millis();
   if(cam_avi_add(&cam_avi,cam_slot[slot],(uint32_t)n)<0){cam_gif_full=1;cam_gif_stop=1;cam_set_error("R1 video: memory card space or buffer full; recording finished.");}}
  {static uint32_t f_at;static unsigned f_n;uint32_t t=millis();cam_jpeg_bytes=n;f_n++;if(!f_at)f_at=t;else if((uint32_t)(t-f_at)>=2000){cam_fps10=f_n*10000u/(uint32_t)(t-f_at);f_n=0;f_at=t;}}
  cam_slot_len[slot]=n;WaitSema(cam_sema);cam_latest=slot;SignalSema(cam_sema);cam_frames++;
  if(cam_ph.pending){memcpy(cam_photo,cam_slot[slot],n);cam_ph.len=n;cam_ph.seq++;cam_ph.pending=0;cam_ph.ready=1;cam_ph.path[0]=0;
   if(cam_ph.dest==3)snprintf((char*)cam_ph.path,sizeof(cam_ph.path),"download");}
  if(cam_rec.state==1&&cam_rec_armed){
   /* first frame of the recording: the camera is streaming now (a cold start blocks
      the IOP for ~3 s and the microphone queue overflows meanwhile, ChatGPT #4010).
      Clock and sound start here. */
   cam_rec_armed=0;cam_audio_drain();cam_rec_apos=cam_aud_end;cam_rec.ms=0;cam_rec.resumed=cam_rec.started=millis();}
  if(cam_rec.state==1){if(cam_avi_add(&cam_avi,cam_slot[slot],n)<0){cam_set_error("Recording buffer full; recording finished.");cam_rec.stop_wanted=1;}
   else{cam_rec.frames=cam_avi.frames;
    /* sound gathered since the previous frame follows the frame */
    if(cam_rec_audio_append()<0){cam_set_error("Recording buffer full; recording finished.");cam_rec.stop_wanted=1;}}}
  else if(cam_rec.state==2)cam_rec_apos=cam_aud_end;   /* paused: no sound from the pause */
 }
}

/* Boot: no module, no thread, no RPC. */
static void cam_start(void){cam_live_at=millis()-CAM_LIVE_MS;}

/* P-030 (ChatGPT #3992, ismail #3988): the camera driver is loaded only after the
   cached USB inventory (refreshed every 5 s by the main loop) lists a fully
   enumerated 1415:2000. 0.4.58 and 0.4.64 froze right after loading it while the
   camera had not got a USB address (enumeration stage 2, no response). */
static int cam_usb_seen(void){unsigned i;if(!usb_log_at)return 0;
 for(i=1;i<USB_INVENTORY_MAX;i++)if(usb_logged.device[i].present&&usb_logged.device[i].vid==0x1415&&usb_logged.device[i].pid==0x2000)return 1;return 0;}
/* Main loop only: load the IRX and bind its RPC without blocking, then start the thread. */
static void cam_service(uint32_t now){static unsigned bind_pending,binds;static uint32_t bind_at;
 if(!cam_wanted||cam_bound||cam_load_failed)return;
 if(!cam_loaded&&!cam_usb_seen())return;          /* not plugged in or not enumerated yet: try again later */
 if(!cam_loaded){int result=0;ee_sema_t s;
  if(SifExecModuleBuffer(ps3eye_irx,size_ps3eye_irx,0,0,&result)<0||result<0){cam_load_failed=1;cam_set_error("Camera driver could not be loaded.");return;}
  memset(&s,0,sizeof(s));s.init_count=1;s.max_count=1;cam_sema=CreateSema(&s);if(cam_sema<0){cam_load_failed=1;return;}
  cam_loaded=1;memset(&cam_rpc,0,sizeof(cam_rpc));bind_pending=0;binds=0;}
 if(bind_pending&&SifCheckStatRpc(&cam_rpc))return;
 if(bind_pending&&cam_rpc.server){ee_thread_t t;int id;bind_pending=0;
  memset(&t,0,sizeof(t));t.func=cam_thread;t.stack=cam_stack;t.stack_size=sizeof(cam_stack);t.gp_reg=&_gp;t.initial_priority=90;
  id=CreateThread(&t);if(id<0||StartThread(id,0)<0){if(id>=0)DeleteThread(id);cam_load_failed=1;cam_set_error("Camera thread could not be started.");return;}
  cam_bound=1;return;}
 if((uint32_t)(now-bind_at)<50)return;
 if(++binds>200){cam_load_failed=1;cam_set_error("Camera driver did not answer.");return;}
 bind_at=now;if(SifBindRpc(&cam_rpc,PS3E_RPC_ID,SIF_RPC_M_NOWAIT)>=0)bind_pending=1;}

/* ---- writer: main loop only ------------------------------------------------ */
static struct {unsigned active,kind,stage,dest,hdr;uint32_t written,size;char part[48],final[40];} cam_w;
static unsigned cam_next_no[3][2];
static WfEntry cam_list[64];
static int cam_pick_name(unsigned dest,const char*prefix,const char*ext,char*out,unsigned cap){
 const char*root=dest==0?"mc0:/":dest==1?"mc1:/":"mass:/";int n,i,kind=prefix[0]=='V',best=cam_next_no[dest][kind];
 n=file_service.io.list(file_service.io.ctx,root,cam_list,64);if(n==-1)return -1;
 for(i=0;i<(n>0?n:0);i++){int v;if(!strncmp(cam_list[i].name,prefix,4)&&sscanf(cam_list[i].name+4,"%d",&v)==1&&v>best)best=v;}
 if(best>=9999)return -1;cam_next_no[dest][kind]=best+1;snprintf(out,cap,"%s%s%04d.%s",root,prefix,best+1,ext);return 0;}
static void cam_w_fail(const char*s){if(cam_w.part[0])file_service.io.remove(file_service.io.ctx,cam_w.part);cam_w.active=0;
 if(cam_w.kind==2){cam_gif_saving=0;if(cam_gif_state==1)cam_gif_stop=1;snprintf(app.message,sizeof(app.message),"%s",WIFI_TR("R1: video could not be written to the memory card."));app.dirty=1;}
 else if(cam_w.kind)cam_rec.saving=0;cam_set_error(s);}
/* main loop only (card calls are not thread safe) */
#define GIF_NO(msg) do{snprintf(app.message,sizeof(app.message),"%s",WIFI_TR(msg));app.dirty=1;runtime_error(&runtime,msg);return;}while(0)
static void cam_gif_request(void){int type=0,space=0,fmt=0,port;uint32_t reserve;
 if(cam_gif_state==1){cam_gif_stop=1;snprintf(app.message,sizeof(app.message),"%s",WIFI_TR("R1: stopping video, writing to the memory card..."));app.dirty=1;runtime_info(&runtime,"R1: video stop requested");return;}
 cam_wanted=1;
 if(cam_gif_saving||cam_w.active)GIF_NO("R1: previous recording is still being written; try again.");
 if(cam_rec.state||cam_rec.saving||cam_video_sending())GIF_NO("R1: a web video recording is in progress; video not started.");
 if(!cam_usb_seen())GIF_NO("R1: camera not found on USB; video not started.");
 if(cam_load_failed)GIF_NO("R1: camera driver failed; video not started.");
 if(wifi_files_busy(&file_service))GIF_NO("R1: memory card busy (file transfer); video not started.");
 /* MC1 if it holds a formatted card, otherwise MC0. MC0 keeps 600 KB for the log and settings (P-003). */
 for(port=1;port>=0;port--){if(wifi_files_native_card_info(port,&type,&space,&fmt)>=-1&&fmt&&space>0)break;}
 if(port<0)GIF_NO("R1: no formatted memory card; video not started.");
 reserve=port?64u*1024u:600u*1024u;
 if((uint32_t)space*1024u<=reserve+64u*1024u)GIF_NO("R1: not enough free space on the memory card; video not started.");
 cam_gif_limit=(uint32_t)space*1024u-reserve;if(cam_gif_limit>CAM_VIDEO_BYTES)cam_gif_limit=CAM_VIDEO_BYTES;
 if(!cam_video){cam_video=memalign(64,CAM_VIDEO_BYTES);if(!cam_video)GIF_NO("R1: not enough memory for video recording.");}
 cam_avi_r1=1;cam_rec.ready=0;cam_rec.path[0]=0;   /* the buffer is about to hold R1: drop the old web recording */
 if(cam_avi_begin(&cam_avi,cam_video,cam_gif_limit,cam_index,CAM_VIDEO_FRAMES*2,PS3E_W,PS3E_H))GIF_NO("R1: not enough free space on the memory card; video not started.");
 cam_gif_dest=(unsigned)port;cam_gif_path[0]=0;
 if(runtime.clock_valid){time_t t=(time_t)(runtime.epoch+(uint32_t)(millis()-runtime.epoch_at)/1000+3*3600);struct tm*tm=gmtime(&t);   /* Turkey, UTC+3 */
  if(tm)snprintf(cam_gif_path,sizeof(cam_gif_path),"mc%d:/%04d-%02d-%02d_%02d-%02d-%02d.avi",port,tm->tm_year+1900,tm->tm_mon+1,tm->tm_mday,tm->tm_hour,tm->tm_min,tm->tm_sec);}
 if(!cam_gif_path[0]&&cam_pick_name((unsigned)port,"R1V_","avi",cam_gif_path,sizeof(cam_gif_path)))snprintf(cam_gif_path,sizeof(cam_gif_path),"mc%d:/R1V_%lu.avi",port,(unsigned long)(millis()/1000));
 cam_gif_full=0;cam_gif_stop=0;cam_gif_saving=1;cam_live_at=cam_gif_started=millis();cam_gif_state=1;
 {char m[140];snprintf(m,sizeof(m),"R1: video recording started -> %s (limit %lu KB, 60 s%s)",cam_gif_path,(unsigned long)(cam_gif_limit/1024),runtime.clock_valid?"":", clock not set");runtime_info(&runtime,m);}
 snprintf(app.message,sizeof(app.message),"%s",WIFI_TR("R1: video recording... press R1 again to stop"));app.dirty=1;}
#undef GIF_NO
static void cam_tick(uint32_t now){static uint32_t at;static unsigned logged;const unsigned char*src;uint32_t size,n;int r;
 if(logged!=cam_error_seq){logged=cam_error_seq;if(cam_error[0])runtime_error(&runtime,cam_error);}
 if(pad_r1_presses!=cam_gif_done){cam_gif_done=pad_r1_presses;cam_gif_request();}
 /* ChatGPT #4597: now was read before cam_gif_request set cam_gif_started=millis(); use the
    current clock and a signed difference so a start in this same call never counts as expired */
 if(cam_gif_state==1&&!cam_gif_stop&&cam_gif_time_up(cam_gif_started,millis(),CAM_GIF_MAX_MS)){cam_gif_stop=1;runtime_info(&runtime,"R1: video time limit (60 s) reached; recording finished.");
  snprintf(app.message,sizeof(app.message),"%s",WIFI_TR("R1: 60 s limit reached; video is being saved..."));app.dirty=1;}
 /* camera thread never started (driver still loading or failed): close the GIF here */
 if(cam_gif_stop&&cam_gif_state==1&&!cam_bound){if(cam_avi.frames)cam_avi_finish(&cam_avi,millis()-cam_r1_first);cam_gif_state=0;cam_gif_stop=0;}
 /* ChatGPT #4581: stopped before the first camera frame -> no file, say so */
 if(cam_gif_saving&&!cam_gif_state&&!cam_avi.frames&&!(cam_w.active&&cam_w.kind==2)){cam_gif_saving=0;cam_gif_full=0;runtime_error(&runtime,"R1: video stopped before the first camera frame; no file written.");
  snprintf(app.message,sizeof(app.message),"%s",WIFI_TR("R1: no camera frame yet; video not saved."));app.dirty=1;}
 if(cam_gif_full&&!cam_gif_state&&cam_gif_saving){cam_gif_full=0;snprintf(app.message,sizeof(app.message),"%s",WIFI_TR("R1: video stopped: card space or buffer full."));app.dirty=1;}
 cam_service(now);
 if((uint32_t)(now-at)<4)return;at=now;
 if(!cam_w.active){
  if(cam_ph.ready&&cam_ph.dest<3&&!cam_ph.path[0]){cam_w.kind=0;cam_w.dest=cam_ph.dest;cam_w.size=cam_ph.len;}
  else if(cam_rec.saving&&cam_rec.dest<3){cam_w.kind=1;cam_w.dest=cam_rec.dest;}
  else if(cam_gif_saving&&cam_avi.frames&&cam_avi.finished&&!cam_gif_state){cam_w.kind=2;cam_w.dest=cam_gif_dest;}   /* card written once, after the recording */
  else return;
  if(wifi_files_busy(&file_service))return;
  if(cam_w.kind==2)snprintf(cam_w.final,sizeof(cam_w.final),"%s",cam_gif_path);
  else if(cam_pick_name(cam_w.dest,cam_w.kind?"VID_":"CAM_",cam_w.kind?"AVI":"JPG",cam_w.final,sizeof(cam_w.final))){
   if(cam_w.kind==1)cam_rec.saving=0;else snprintf((char*)cam_ph.path,sizeof(cam_ph.path),"-");cam_set_error("Cannot open the selected storage (card/USB missing or unformatted).");return;}
  snprintf(cam_w.part,sizeof(cam_w.part),"%s.part",cam_w.final);cam_w.written=0;cam_w.stage=0;cam_w.active=1;}
 if(wifi_files_busy(&file_service))return;
 src=cam_w.kind?cam_video:cam_photo;size=cam_w.kind==2?cam_avi.size:cam_w.kind?cam_avi.size:cam_w.size;
 if(cam_w.stage==0){                          /* copy bytes as they arrive (video grows while recording) */
  if(cam_w.written<size){n=size-cam_w.written;if(n>4096)n=4096;
   r=file_service.io.write(file_service.io.ctx,cam_w.part,cam_w.written,src+cam_w.written,n,cam_w.written==0);
   if(r!=(int)n){cam_w_fail("Write failed: storage full or removed.");return;}cam_w.written+=n;if(cam_w.kind==1)cam_rec.written=cam_w.written;return;}
  if(cam_w.kind==1&&!cam_avi.finished)return;    /* still recording */
  cam_w.stage=cam_w.kind==1?1:2;return;}
 if(cam_w.stage==1){                          /* AVI: rewrite the header now that sizes are known */
  r=file_service.io.write(file_service.io.ctx,cam_w.part,0,cam_video,CAM_AVI_HEADER,0);
  if(r!=CAM_AVI_HEADER){cam_w_fail("Write failed: storage full or removed.");return;}cam_w.stage=2;return;}
 if(wifi_files_native_flush()<0||file_service.io.rename(file_service.io.ctx,cam_w.part,cam_w.final)<0){cam_w_fail("Could not finish the file.");return;}
 if(cam_w.kind==2){char m[110];cam_gif_saving=0;snprintf(m,sizeof(m),"R1 video saved: %s (%u frames, %lu bytes)",cam_w.final,(unsigned)cam_avi.frames,(unsigned long)cam_avi.size);runtime_info(&runtime,m);
  snprintf(app.message,sizeof(app.message),"%s%.60s",WIFI_TR("R1: video saved: "),cam_w.final);app.dirty=1;}
 else if(cam_w.kind){snprintf((char*)cam_rec.path,sizeof(cam_rec.path),"%s",cam_w.final);cam_rec.saving=0;cam_rec.ready=1;}
 else snprintf((char*)cam_ph.path,sizeof(cam_ph.path),"%s",cam_w.final);
 cam_w.active=0;cam_w.part[0]=0;}

/* ---- HTTP -------------------------------------------------------------------- */
static int cam_auth(const char*h){const char*p=h;const char*k="x-ps2-control: 1";unsigned i;while((p=strstr(p,"\r\n"))!=0){p+=2;if(!strncmp(p,"\r\n",2))break;for(i=0;k[i]&&p[i]&&tolower((unsigned char)p[i])==k[i];i++);if(!k[i]&&p[i]=='\r')return 1;}return 0;}
static void cam_json_base(char*out,unsigned cap);
static void cam_json(char*out,unsigned cap){unsigned n;cam_json_base(out,cap);n=strlen(out);
 if(n>1&&out[n-1]=='}')snprintf(out+n-1,cap-n+1,",\"gif\":{\"state\":%u,\"frames\":%u,\"bytes\":%lu,\"committed\":%lu,\"limit\":%lu,\"saving\":%u,\"path\":\"%s\"}}",
  cam_gif_state,(unsigned)cam_avi.frames,(unsigned long)cam_avi.size,(unsigned long)cam_avi.size,(unsigned long)cam_gif_limit,cam_gif_saving,cam_gif_path);}
static void cam_json_base(char*out,unsigned cap){uint32_t ms=cam_rec.ms+(cam_rec.state==1?(uint32_t)(millis()-cam_rec.resumed):0);char err[120];device_quote(err,sizeof(err),cam_error);
 snprintf(out,cap,"{\"usbSeen\":%d,\"present\":%u,\"loaded\":%u,\"wanted\":%u,\"loadFailed\":%u,\"iopFreeKb\":%d,\"width\":%d,\"height\":%d,\"streaming\":%u,\"frames\":%u,\"frameMs\":%u,\"jpegMs\":%u,\"jpegBytes\":%u,\"fpsX10\":%u,\"divider\":%u,\"flip\":%d,\"error\":\"%s\","
  "\"usbState\":%d,\"usbError\":%d,\"usbConfigResult\":%d,\"sensorId\":%d,\"failReg\":%d,"
  "\"audio\":{\"format\":{\"channels\":%d,\"subframe\":%d,\"bits\":%d,\"rate\":%d,\"maxPacket\":%d,\"setRate\":%d,\"unmute\":%d},\"probeReady\":%d,\"layout\":%d,\"wanted\":%d,\"on\":%d,\"error\":%d,\"bytes\":%lu,\"packets\":%d,\"dropped\":%d,\"bad\":%d,\"callbacks\":%d,\"last\":%d},"
  "\"photo\":{\"seq\":%u,\"pending\":%u,\"ready\":%u,\"dest\":\"%s\",\"bytes\":%u,\"path\":\"%s\"},"
  "\"recording\":{\"state\":%u,\"seq\":%u,\"ready\":%u,\"dest\":\"%s\",\"frames\":%u,\"ms\":%lu,\"bytes\":%lu,\"free\":%lu,\"saving\":%u,\"written\":%lu,\"audioBytes\":%lu,\"path\":\"%s\"}}",
  cam_usb_seen(),cam_present,cam_bound,cam_wanted,cam_load_failed,cam_iop_free_kb,PS3E_W,PS3E_H,cam_streaming,cam_frames,cam_frame_ms,cam_jpeg_ms,cam_jpeg_bytes,cam_fps10,cam_divider,cam_flip,err,
  cam_usb_state,cam_usb_error,cam_usb_config,cam_sensor,cam_fail_reg,
  cam_st.aud_channels,cam_st.aud_subframe,cam_st.aud_bits,cam_st.aud_rate,cam_st.aud_maxpkt,cam_aud_setrate,cam_aud_unmute,cam_probe_ready,cam_aud_layout,cam_aud_wanted,cam_aud_on,cam_aud_err,(unsigned long)cam_aud_end,cam_aud_packets,cam_aud_dropped,cam_aud_bad,cam_aud_cbs,cam_aud_last,
  cam_ph.seq,cam_ph.pending,cam_ph.ready,cam_dest_name(cam_ph.dest),cam_ph.len,cam_ph.path,
  cam_rec.state,cam_rec.seq,cam_rec.ready,cam_dest_name(cam_rec.dest),cam_rec.frames,(unsigned long)ms,(unsigned long)cam_avi.size,
  (unsigned long)(cam_avi.cap>cam_avi.size?cam_avi.cap-cam_avi.size:0),cam_rec.saving,(unsigned long)cam_rec.written,(unsigned long)cam_avi.audio_bytes,cam_rec.path);}
static int cam_api(const char*m,const char*t,const char*h,char*out,unsigned cap){int d;
 if(!strncmp(t,"/camera/",8))cam_wanted=1;
 if(!strcmp(t,"/camera/status")){if(strcmp(m,"GET"))return 405;cam_json(out,cap);return 200;}
 if(strncmp(t,"/camera/",8))return 0;
 if(!strncmp(t,"/camera/frame.jpg",17)||!strncmp(t,"/camera/photo.jpg",17)||!strncmp(t,"/camera/video.avi",17)||!strncmp(t,"/camera/audio.raw",17)||!strncmp(t,"/camera/audio-probe.bin",23))return 0;
 if(strcmp(m,"POST")||!cam_auth(h)||strstr(h,"cross-site"))return 403;
 if(!cam_bound){snprintf(out,cap,"%s",WIFI_TR("Camera driver is not running."));return 503;}
 cam_error[0]=0;
 if(!strncmp(t,"/camera/photo",13)){if((d=cam_dest_parse(t))<0)return 400;if(cam_ph.pending||(cam_w.active&&!cam_w.kind))return 409;
  cam_ph.dest=d;cam_ph.ready=0;cam_ph.path[0]=0;cam_ph.pending=1;cam_live_at=millis();}
 else if(!strncmp(t,"/camera/record",14)){if((d=cam_dest_parse(t))<0)return 400;if(cam_rec.state||cam_rec.saving||cam_rec.stop_wanted||(cam_w.active&&cam_w.kind)||cam_video_sending()||cam_gif_state||cam_gif_saving)return 409;
  if(!cam_video){
   cam_video=memalign(64,CAM_VIDEO_BYTES);
   if(!cam_video){
    cam_set_error("Not enough memory for video recording.");
    snprintf(out,cap,"Not enough memory for video recording.");
    return 503;
   }
  }
  cam_avi_r1=0;if(cam_avi_begin(&cam_avi,cam_video,CAM_VIDEO_BYTES,cam_index,CAM_VIDEO_FRAMES*2,PS3E_W,PS3E_H))return 500;
  cam_rec.dest=d;cam_rec.ready=0;cam_rec.frames=0;cam_rec.ms=0;cam_rec.written=0;cam_rec.path[0]=0;cam_rec.seq++;cam_rec_apos=cam_aud_end;cam_rec_armed=1;cam_rec.resumed=cam_rec.started=millis();cam_rec.state=1;cam_error[0]=0;}
 else if(!strncmp(t,"/camera/audio?layout=",21)){d=atoi(t+21);if(d!=1&&d!=2&&d!=4)return 400;cam_want_layout=d;cam_aud_wanted=1;cam_aud_at=millis();}
 else if(!strncmp(t,"/camera/audio?on=",17)){if(t[17]!='0'&&t[17]!='1')return 400;cam_aud_wanted=t[17]=='1';cam_aud_at=millis();}
 else if(!strncmp(t,"/camera/flip?mode=",18)){d=atoi(t+18);if(d<0||d>3)return 400;cam_flip=d;}
 else if(!strncmp(t,"/camera/divider?value=",22)){d=atoi(t+22);if(d<1||d>63)return 400;cam_want_divider=d;cam_divider=d;}
 else if(!strcmp(t,"/camera/pause")){if(cam_rec.state!=1)return 409;cam_rec.ms+=(uint32_t)(millis()-cam_rec.resumed);cam_rec.state=2;}
 else if(!strcmp(t,"/camera/resume")){if(cam_rec.state!=2)return 409;cam_rec.resumed=millis();cam_rec.state=1;}
 else if(!strcmp(t,"/camera/stop")){if(!cam_rec.state)return 409;cam_rec.stop_wanted=1;}
 else return 404;
 cam_json(out,cap);return 200;}

/* Binary replies stream straight from RAM; a live slot stays locked until the client finishes. */
static int cam_stream_read(void*s,uint32_t off,void*out,unsigned n){memcpy(out,((CamStream*)s)->p+off,n);return (int)n;}
static int cam_aud_read(void*s,uint32_t off,void*out,unsigned n){CamStream*c=s;unsigned char*o=out;unsigned i;for(i=0;i<n;i++)o[i]=cam_aud[(c->pos+off+i)%CAM_AUD_RING];return (int)n;}
static void cam_stream_close(void*s){CamStream*c=s;if(c->slot>=0){WaitSema(cam_sema);if(cam_slot_refs[c->slot]>0)cam_slot_refs[c->slot]--;SignalSema(cam_sema);}c->p=0;c->slot=-1;}
static int cam_media(void*ctx,const char*m,const char*t,WfReply*r){CamStream*s=0;unsigned i;(void)ctx;
 if(strncmp(t,"/camera/",8)||(strcmp(m,"GET")&&strcmp(m,"HEAD")))return 0;
 cam_wanted=1;
 if(strncmp(t,"/camera/frame.jpg",17)&&strncmp(t,"/camera/photo.jpg",17)&&strncmp(t,"/camera/video.avi",17)&&strncmp(t,"/camera/audio.raw",17)&&strncmp(t,"/camera/audio-probe.bin",23))return 0;
 for(i=0;i<sizeof(cam_streams)/sizeof(cam_streams[0]);i++)if(!cam_streams[i].p){s=cam_streams+i;break;}
 memset(r,0,sizeof(*r));
 if(!s){r->status=503;return -1;}
 s->slot=-1;s->pos=0;
 if(!strncmp(t,"/camera/audio-probe.bin",23)){r->status=503;cam_aud_at=millis();if(!cam_probe_ready){cam_probe_wanted=1;return -1;}
  cam_probe_ready=0;s->p=cam_probe;r->size=sizeof(cam_probe);snprintf(r->type,sizeof(r->type),"application/octet-stream");
  r->status=200;r->stream=s;r->read=cam_stream_read;r->close=cam_stream_close;return 1;}
 if(!strncmp(t,"/camera/audio.raw",17)){const char*q=strstr(t,"from=");uint32_t end=cam_aud_end,start,from;
  cam_aud_at=millis();r->status=503;
  if(!q||q[5]=='-'||!(q[5]>='0'&&q[5]<='9'))start=end>1600?end-1600:0;    /* first call: start 100 ms back */
  else{from=(uint32_t)strtoul(q+5,0,10);start=(uint32_t)(end-from)<=CAM_AUD_RING-4096?from:(end>1600?end-1600:0);}
  if((uint32_t)(end-start)>16384)start=end-16384;
  snprintf(r->extra,sizeof(r->extra),"X-Audio-End: %lu\r\nX-Audio-Rate: %u\r\n",(unsigned long)end,(unsigned)PS3E_AUDIO_RATE);
  if(end==start)return -1;
  s->p=cam_aud;s->pos=start;r->size=end-start;snprintf(r->type,sizeof(r->type),"audio/basic");
  r->status=200;r->stream=s;r->read=cam_aud_read;r->close=cam_stream_close;return 1;}
 if(!strncmp(t,"/camera/frame.jpg",17)){int l;cam_live_at=millis();r->status=503;if(cam_sema<0)return -1;WaitSema(cam_sema);l=cam_latest;if(l>=0)cam_slot_refs[l]++;SignalSema(cam_sema);
  if(l<0)return -1;s->slot=l;s->p=cam_slot[l];r->size=cam_slot_len[l];snprintf(r->type,sizeof(r->type),"image/jpeg");}
 else if(!strncmp(t,"/camera/photo.jpg",17)){if(!cam_ph.ready||!cam_ph.len)return -1;s->p=cam_photo;r->size=cam_ph.len;snprintf(r->type,sizeof(r->type),"image/jpeg");
  snprintf(r->extra,sizeof(r->extra),"Content-Disposition: attachment; filename=\"ps2-photo-%u.jpg\"\r\n",cam_ph.seq);}
 else {if(!cam_rec.ready||cam_rec.state||!cam_avi.finished||cam_avi_r1||cam_gif_state||cam_gif_saving)return -1;s->p=cam_video;r->size=cam_avi.size;snprintf(r->type,sizeof(r->type),"video/x-msvideo");
  snprintf(r->extra,sizeof(r->extra),"Content-Disposition: attachment; filename=\"ps2-video-%u.avi\"\r\n",cam_rec.seq);}
 r->status=200;r->stream=s;r->read=cam_stream_read;r->close=cam_stream_close;return 1;}
