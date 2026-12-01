#ifndef SEDA_RELAY_RPC_H
#define SEDA_RELAY_RPC_H

#define SEDA_RELAY_RPC_ID 0x5344524c

#define SEDA_RELAY_RPC_SEND_COMMAND 1
#define SEDA_RELAY_RPC_GET_STATUS   2
#define SEDA_RELAY_RPC_RECOVER      4
#define SEDA_RELAY_RPC_READY_SIGNAL 5

/* SEND_COMMAND numbers: 1..8 ON, 17..24 OFF, 32 = every relay OFF in one USB
   transfer (USBRelay board only; ismail #4267: R2 released ~2 s after R1). */
#define SEDA_RELAY_CMD_ALL_OFF 32

#define SEDA_RELAY_MODE_AUTO             0
#define SEDA_RELAY_MODE_CTRL_OUT_IF_9    1
#define SEDA_RELAY_MODE_CTRL_FEAT_IF_9   2
#define SEDA_RELAY_MODE_CTRL_OUT_DEV_9   3
#define SEDA_RELAY_MODE_INT_9            4
#define SEDA_RELAY_MODE_INT_8            5
#define SEDA_RELAY_MODE_INT_65           6
#define SEDA_RELAY_MODE_CTRL_OUT_IF_65   7
#define SEDA_RELAY_MODE_CTRL_OUT_IF_9_I5 8
#define SEDA_RELAY_MODE_INT_PAYLOAD8     9
#define SEDA_RELAY_MODE_CTRL_OUT_PAYLOAD8 10
#define SEDA_RELAY_MODE_CTRL_FEAT_PAYLOAD8 11
#define SEDA_RELAY_MODE_COUNT            12

#define SEDA_RELAY_STATUS_DISCONNECTED 0
#define SEDA_RELAY_STATUS_CONNECTED    1
#define SEDA_RELAY_STATUS_READY        2

#define SEDA_RELAY_OK                0
#define SEDA_RELAY_ERR_NOT_READY    -1
#define SEDA_RELAY_ERR_USB          -2
#define SEDA_RELAY_ERR_BAD_COMMAND  -3

/* Which relay board the IOP driver found by itself (no user setting). */
#define SEDA_RELAY_BOARD_NONE 0
#define SEDA_RELAY_BOARD_SEDA 1   /* Seda Elektronik 178E:07D9 */
#define SEDA_RELAY_BOARD_DCT  2   /* "USBRelayN" V-USB HID board 16C0:05DF (dcttech/usb_relay_device.dll) */

typedef struct {
    int result;
    int command;
    int mode;
    int status;
    int control_result;
    int interrupt_result;
    int board;          /* SEDA_RELAY_BOARD_* */
    int channels;       /* relays on the board (8 for Seda) */
    int relay_state;    /* DCT: bitmask read back from the board, -1 unknown */
    char serial[12];    /* DCT: 5-character board serial, NUL terminated (pads the packet to 48 bytes: SIF DMA moves 16-byte blocks) */
} SedaRelayRpcPacket;

#endif
