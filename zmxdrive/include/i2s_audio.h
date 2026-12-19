#if !defined(I2S_SOUND)
#define I2S_SOUND

#define IOREG(X)  (*(volatile uint32_t *) (X))

#include "rasppi.h"
#define CM_BASE 0x101000 // Clock Manager Base Address
#define CM_PCMCTL0 IOREG(ARM_IO_BASE + CM_BASE + CM_PCMCTL)
#define CM_PCMDIV0 IOREG(ARM_IO_BASE + CM_BASE + CM_PCMDIV)

#define CM_PASSWD           (0x5a000000)
#define CM_PCMCTL_SRC_MASK  (0xfU)
#define CM_PCMCTL_SRC_OSC   (1U)
#define CM_PCMCTL_SRC_PLLA  (4U)
#define CM_PCMCTL_SRC_PLLC  (5U)
#define CM_PCMCTL_SRC_PLLD  (6U)
#define CM_PCMCTL_SRC_HDMI  (7U)
#define CM_PCMCTL_ENAB  (1U<<4)
#define CM_PCMCTL_KILL  (1U<<5)
#define CM_PCMCTL_BUSY  (1U<<7)
#define CM_PCMCTL_BUSYD (1U<<8)
#define CM_PCMCTL_MASH_NONE  (1U<<9)
#define CM_PCMCTL_MASH_2STG  (2U<<9)
#define CM_PCMCTL_MASH_3STG  (3U<<9)

//
// PCM / I2S registers
//
#define CS_A_STBY		(1 << 25)
#define CS_A_SYNC		(1 << 24)
#define CS_A_TXE		(1 << 21)
#define CS_A_TXD		(1 << 19)
#define CS_A_TXW		(1 << 17)
#define CS_A_TXERR		(1 << 15)
#define CS_A_TXSYNC		(1 << 13)
#define CS_A_DMAEN		(1 << 9)
#define CS_A_TXTHR__SHIFT	5
#define CS_A_RXCLR		(1 << 4)
#define CS_A_TXCLR		(1 << 3)
#define CS_A_TXON		(1 << 2)
#define CS_A_EN			(1 << 0)

#define MODE_A_CLKI		(1 << 22)
#define MODE_A_FSI		(1 << 20)
#define MODE_A_FLEN__SHIFT	10
#define MODE_A_FSLEN__SHIFT	0

#define TXC_A_CH1WEX		(1 << 31)
#define TXC_A_CH1EN		(1 << 30)
#define TXC_A_CH1POS__SHIFT	20
#define TXC_A_CH1WID__SHIFT	16
#define TXC_A_CH2WEX		(1 << 15)
#define TXC_A_CH2EN		(1 << 14)
#define TXC_A_CH2POS__SHIFT	4
#define TXC_A_CH2WID__SHIFT	0

#define DREQ_A_TX__SHIFT	8
#define DREQ_A_TX__MASK		(0x7F << 8)
#define CS_STBY   (1<<25)
#define CS_SYNC   (1<<24)
#define CS_RXSEX  (1<<23)
#define CS_RXF    (1<<22)
#define CS_TXE    (1<<21)
#define CS_RXD    (1<<20)
#define CS_TXD    (1<<19)
#define CS_RXR    (1<<18)
#define CS_TXW    (1<<17)
#define CS_RXERR  (1<<16)
#define CS_TXERR  (1<<15)
#define CS_RXSYNC (1<<14)
#define CS_TXSYNC (1<<13)
#define CS_DMAEN  (1<<9)
#define CS_RXTHR  (3<<7)
#define CS_TXTHR  (3<<5)
#define CS_RXCLR  (1<<4)
#define CS_TXCLR  (1<<3)
#define CS_TXON   (1<<2)
#define CS_RXON   (1<<1)
#define CS_EN     (1)

#define CS_RXTHR_SHFT 7
#define CS_TXTHR_SHFT 5

#define MODE_CLK_DIS (1<<28)
#define MODE_PDMN  (1<<27)
#define MODE_PDME  (1<<26)
#define MODE_FRXP  (1<<25)
#define MODE_FTXP  (1<<24)
#define MODE_CLKM  (1<<23)
#define MODE_CLKI  (1<<22)
#define MODE_FSM   (1<<21)
#define MODE_FSI   (1<<20)
#define MODE_FLEN  (0x1ff<<10)
#define MODE_FSLEN (0x1ff)

#define MODE_FLEN_SHFT 10

#define CH1WEX     (1<<31)
#define CH1EN      (1<<30)
#define CH1POS     (0x1ff<<20)
#define CH1WID     (0xf<<16)
#define CH2WEX     (1<<15)
#define CH2EN      (1<<14)
#define CH2POS     (0x1ff<<4)
#define CH2WID     (0xf)

#define SAMPLE_RATE 44100

#if defined(__cplusplus)
extern "C"
{
#endif
    int i2s_audio_sample_rate();
    void i2s_audio_init();
    int i2s_audio_tx();
    int i2s_audio_data(unsigned short ldata);
#if defined(__cplusplus)
}
#endif
#endif