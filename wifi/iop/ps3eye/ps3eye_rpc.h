#ifndef PS3EYE_RPC_H
#define PS3EYE_RPC_H
/* PS3 Eye (OV534 + OV772x, USB 1415:2000) IOP proxy <-> EE (0.4.40).
   The IOP keeps no frame buffer (IOP RAM is small and shared with Wi-Fi, pad,
   relay and storage modules). The EE asks for one bulk payload at a time and
   assembles frames itself (src/cam_frame.c).
   The IRX is loaded ONLY from the EE main thread and only when the camera page
   is used (problem register P-001). */
#define PS3E_RPC_ID 0x50533345      /* 'PS3E' */
#define PS3E_RPC_STATUS 1
#define PS3E_RPC_BULK 2              /* send: int len (64..2048, multiple of 64); recv: Ps3EyeBulk */
#define PS3E_RPC_START 3             /* initialise (first time, ~3 s) and start streaming */
#define PS3E_RPC_STOP 4              /* stop streaming, LED off */
#define PS3E_RPC_CONFIG 5            /* send: int divider (sensor CLKRC 0x11, 1..63); applied at next START */
/* 0.4.60 microphone (ismail #3960). The camera exposes USB audio interface 2,
   alternate 1: mono 16-bit PCM, 16 kHz, isochronous IN 0x84, 40 bytes/frame
   (ChatGPT read the descriptor on the real camera, #3959). The IOP converts it to
   16 kHz G.711 mu-law (16 KB/s; 8 kHz until 0.4.73, ismail #4044 muffled sound). send: int 0 stop, 1 start, 2 read; recv: Ps3EyeAudio */
#define PS3E_RPC_AUDIO 6             /* send: int 0 stop, 1 start, 2 read, 3 raw capture (0.4.83: 1 KB of unprocessed packets),
                                        0x100|n = set layout n (1, 2, 4) then read (0.4.84) */
#define PS3E_AUDIO_MAX 4096
#define PS3E_AUDIO_RATE 16000
#define PS3E_CHUNK 3072              /* 0.4.37 test job only */
#define PS3E_MAGIC 0x45594534
#define PS3E_W 320
#define PS3E_H 240
#define PS3E_FRAME_BYTES (PS3E_W * PS3E_H * 2)
#define PS3E_FRAME_ALLOC 163840
#define PS3E_PAYLOAD 2048

#define PS3E_STATE_NO_DEVICE 0
#define PS3E_STATE_CONNECTED 1
#define PS3E_STATE_INIT 2
#define PS3E_STATE_STREAMING 3
#define PS3E_STATE_IDLE 4            /* initialised, streaming off */
#define PS3E_STATE_FAILED 5

typedef struct {
    int magic, state, register_result, dev_id, configured, config_result;
    int usb_error, fail_reg, timeouts, sccb_fail, sensor_id, divider, streaming, starts;
    int iop_free_kb, iop_largest_kb, bulk_reads;
    unsigned attach_generation;
    /* 0.4.83 (ismail #4084): microphone format from the USB Audio descriptor of
       interface 2 alt 1 (0 = not found); raw_len = bytes in the raw capture */
    int aud_channels, aud_subframe, aud_bits, aud_rate, aud_maxpkt;
    int aud_setrate, aud_unmute;     /* 0.4.89: 1 = accepted, 0 = not sent, <0 = -1000 - usb result */
    int pad[7];
} Ps3EyeStatus;                      /* 32 ints = 128 bytes */

typedef struct {
    int len, result, pad[2];
    unsigned char data[PS3E_PAYLOAD];
} Ps3EyeBulk;                        /* 2064 bytes */

typedef struct {
    int len, on, error, dropped, packets, bad_packets, callbacks, last; /* last = cc<<16 | length of the last packet */
    int layout, setrate, unmute, pad3;              /* 0.4.84: channels per 64-byte packet in use (1, 2, 4) */
    unsigned char data[PS3E_AUDIO_MAX]; /* 16 kHz mu-law */
} Ps3EyeAudio;                       /* 2080 bytes */
#endif
