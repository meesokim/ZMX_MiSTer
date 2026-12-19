#ifndef ZMXBUS_H
#define ZMXBUS_H

#define RD_SLTSL1 0x00
#define RD_SLTSL2 0x10
#define RD_MEM    0x20
#define RD_IO     0x02
#define WR_SLTSL1 0x01
#define WR_SLTSL2 0x11
#define WR_MEM    0x21
#define WR_IO     0x03

// Backward compatibility definitions
#define RD_SLOT1  RD_SLTSL1
#define RD_SLOT2  RD_SLTSL2
#define WR_SLOT1  WR_SLTSL1
#define WR_SLOT2  WR_SLTSL2

// SPI commands for ZMX Bridge
#define CMD_ZMX_POLL        0x68
#define CMD_ZMX_ADDR        0x69
#define CMD_ZMX_RESP        0x6A
#define CMD_ZMX_ROM_START   0x78
#define CMD_ZMX_ROM_DATA    0x79
#define CMD_ZMX_ROM_END     0x7A
#define CMD_ZMX_ROM_UNMOUNT 0x7B
#define CMD_ZMX_MV2_FRAME   0x7C
#define CMD_ZMX_MV2_AUDIO   0x7D
#define CMD_ZMX_MV2_STOP    0x7E

// MSX_MiSTer Hardware Mapper IDs (megaram.vhd)
#define MISTER_MAPPER_KONAMI_SCC 0
#define MISTER_MAPPER_ASCII8     1
#define MISTER_MAPPER_KONAMI4    2
#define MISTER_MAPPER_ASCII16    3
#define MISTER_MAPPER_PLAIN      4
#define MISTER_MAPPER_GENERIC8   5

#define MSXREAD "msxread"
#define MSXWRITE "msxwrite"
#define MSXRESET "reset"
#define MSXINIT "init"

#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned char (*ReadfnPtr)(int, unsigned short);
typedef void (*WritefnPtr)(int, unsigned short, unsigned char);
typedef void (*InitfnPtr)(char *);
typedef void (*ResetfnPtr)(void);
typedef int (*RomTransferCallback)(const unsigned char *data, unsigned int size, int mapper_type, int slot);
typedef int (*Mv2FrameCallback)(const unsigned char *vram_12k, int page, const short *pcm_stereo, int pcm_samples);
typedef void (*Mv2StopCallback)(void);
typedef void (*Mv2SwapCallback)(int bank);
typedef int (*Mv2AudioLevelCallback)(void);

int zmx_transfer_rom_to_mister(const unsigned char *data, unsigned int size, int mapper_type, int slot);
void zmx_set_rom_transfer_callback(RomTransferCallback cb);
void zmx_set_mv2_callbacks(Mv2FrameCallback frame_cb, Mv2StopCallback stop_cb);
void zmx_set_mv2_swap_callback(Mv2SwapCallback swap_cb);
void zmx_set_mv2_audio_level_callback(Mv2AudioLevelCallback level_cb);
int zmx_has_mv2_callback(void);
int zmx_send_mv2_frame(const unsigned char *vram_12k, int page, const short *pcm_stereo, int pcm_samples);
void zmx_swap_mv2_bank(int bank);
int zmx_get_mv2_audio_level(void);
void zmx_mv2_stop_notify(void);

#ifdef __cplusplus
}
#endif

#endif
