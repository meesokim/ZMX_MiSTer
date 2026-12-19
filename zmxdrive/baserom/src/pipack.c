/**
    slpash.c
    Purpose: MSX1 Screen 2 Viewer

    @author Miso Kim
    @version 1.0 06/02/2019
*/
#include "msx.h"
#include "types.h"
#include "vdp_tms9918.h"
extern	void 	HMMC1( int pixeldatas, int X, int Y, int DX, int DY ); 						// High speed copy from RAM buffer to VRAM (size = DX*DY), X=0..255,Y=0..211
#include "heap.h"
#include <stdio.h>
#include <string.h>
#include "msx_fusion.h"

int cprintf(const char *format, ...);
void _printf(const char *format, va_list va);
void init_palette(void);
extern void copyPalette30(word address);
extern void RestoreSC5Palette(void);
extern void sprite_off(void);
extern const unsigned char src_msx3_alf[];
extern int src_msx3_alf_len;
#define CGFNT 0xf920
#define CSRSW 0xFCA9
#define MSXVER 0x2d
#define LIN40 0xF3ae
#define F3B0 0xf3b0
#define KEY_UP 30
#define KEY_DOWN 31
#define KEY_ENTER 13
#define KEY_TAB 8
#define poke(a, b) *(unsigned char *)a = b
#define pokew(a, b) *(unsigned int *)a = b

#define BUFFER_SIZE		2048
#define CMD_ADDR 0x7fff
#define MSX_ADDR 0x7ffe
#define EXE_ADDR 0x7ffc
#define JUMP_ADDR 0xd000
#define WRTVRM 0x4d
#define PAL_SRC_ADDR ((volatile uint8_t*)0xB000)
#define PAL_BYTES 30
#define FRAME_SRC_PATTERN 0x8000
#define FRAME_SRC_COLOR   0x9800
#define FRAME_COPY_SIZE   0x1800


void wait_vblank_once();
void copyvram();

void run1()
{
	volatile unsigned char *cmd = (uint8_t *)CMD_ADDR;
	uint8_t v;
	color(15,4,4);
	*cmd = 6;
	copyvram();
	for (v = 0; v < 60; v++) wait_vblank_once();
	__asm
	jp JUMP_ADDR
	__endasm;
}

void easyrun()
{
	__asm
	ld hl, #CMD_ADDR
	xor a
	ld (hl), a
	; Wait ~0.9ms so FPGA rom_req=1 engages before reading 0x4000/0x8000
	ld b, #0
0$:
	djnz 0$
	ld hl, (#0x4000)
	ld de, #0x4241
	or a
	sbc hl, de
	jr nz, 1$
	ld hl, (#0x4002)
	jr 2$
1$:
	ld hl, (#0x8000)
	or a
	sbc hl, de
	jr nz, 3$
	ld hl, (#0x8002)
2$:
	ld sp, #0xf380
	ei
	jp (hl)
3$:
	rst 0
	__endasm;
}

void checkkey2()
{
	__asm;
	ld b, #8
    in a,(#0xAA)
    and a, #0xF0         
    or a,b           
    out (#0xAA),a
    in a,(#0xA9)
	cp a, #1
	ret nz
	__endasm;
	run1();
}
void copyvram()
{
	__asm;
	push af
	push hl
	push de
	push bc
	ld hl, #0x6000
	ld de, #0x0
	ld bc, #960
	call LDIRVM
	pop bc
	pop de
	pop hl
	pop af
	__endasm;
}
void menu();
/**
	ROM entry point
*/
void initscreen() {
	const unsigned int scraddr = 0x6000;
	volatile unsigned char *cmd = (uint8_t *)CMD_ADDR;
	unsigned int SIZE[4] = {40*24,80*26,80*26,68*48};
	unsigned int font = (unsigned int)(src_msx3_alf);
	unsigned int size = 40*24;
	char bc[4] = {4,6,12,13};
	char m = *(char *)(0x2d);
	memcpy((void*)JUMP_ADDR, easyrun, 150);
	checkkey2();
	init_palette();
	color(15, bc[m], 0);
	screen(0);
	*(char *)MSX_ADDR = m;
	m = 0;
	size = SIZE[0];
	Width(40);
	poke(CSRSW, 0);
	copyToVRAM(font+7, 0x800, 0x800);
	*cmd = 1;
	copyvram();	
}
void main(void) {
	initscreen();
	menu();
}

void wait_vblank_once()
{
	__asm
	di
	ld  a, (#MSXVER)
	or  a
	jr  z, VBL_SYNC
	xor a
	out (#0x99), a
	ld  a, #0x8F
	out (#0x99), a
VBL_SYNC:
	in  a, (#0x99)
	and #0x80
	jr  nz, VBL_READY
VBL_START:
	in  a, (#0x99)
	and #0x80
	jr  z, VBL_START
VBL_READY:
	__endasm;
}

void flip_display_page(uint8_t page)
{
	if (page == 0)
	{
		__asm
		ld  a, #0x03
		out (#0x99), a
		ld  a, #0x84
		out (#0x99), a
		ld  a, #0xFF
		out (#0x99), a
		ld  a, #0x83
		out (#0x99), a
		ld  a, #0x00
		out (#0x99), a
		ld  a, #0x8A
		out (#0x99), a
		__endasm;
	}
	else
	{
		__asm
		ld  a, #0x0B
		out (#0x99), a
		ld  a, #0x84
		out (#0x99), a
		ld  a, #0xFF
		out (#0x99), a
		ld  a, #0x83
		out (#0x99), a
		ld  a, #0x01
		out (#0x99), a
		ld  a, #0x8A
		out (#0x99), a
		__endasm;
	}
}

uint8_t display_page = 0;
uint8_t palette_shadow[PAL_BYTES];
uint8_t palette_shadow_valid = 0;


uint8_t palette_changed()
{
	uint8_t i;
	for (i = 0; i < PAL_BYTES; i++)
	{
		uint8_t v = PAL_SRC_ADDR[i];
		if (!palette_shadow_valid || palette_shadow[i] != v)
		{
			return 1;
		}
	}
	return 0;
}

char VDP[] = {0, 0x8e, 0, 0x40, 0, 0x8e, 0, 0x60, 0};
void sync_palette_shadow()
{
	uint8_t i;
	for (i = 0; i < PAL_BYTES; i++)
	{
		palette_shadow[i] = PAL_SRC_ADDR[i];
	}
	palette_shadow_valid = 1;
}

/* OTIR loop helper - Fully unrolled 256 times */
void fast_out_256(void) __naked
{
	__asm
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	outi
	ret
	__endasm;
}

void apply_palette() __naked
{
	__asm
	ld  a, #0x01
	out (#0x99), a
	ld  a, #0x90
	out (#0x99), a
	
	ld  hl, #0xB000
	ld  c, #0x9A
	ld  b, #30
pal_loop$:
	outi
	jp  nz, pal_loop$
	ret
	__endasm;
}

void frameswap(void) __naked
{
	__asm
    ld  a, (_display_page)
    or  a
    jr  nz, swap_to_page1

    ; --- Prepare for Page 0 (VRAM 0x4000/0x6000) ---
    ld  d, #1          ; Reg 14 = 1 (A16-A14)
    jr  start_swap

swap_to_page1:
    ; --- Prepare for Page 1 (VRAM 0x0000/0x2000) ---
    ld  d, #0          ; Reg 14 = 0

start_swap:
    ; Set VDP Register 14
    ld  a, d
    out (#0x99), a
    ld  a, #0x8E
    out (#0x99), a
    
    ; 1. Pattern Table Transfer (VRAM offset 0x0000, 6KB)
    xor a
    out (#0x99), a      ; Address Low = 0
    ld  a, #0x40        ; Address High = 0x00 + Write Mode(0x40)
    out (#0x99), a
    
    ld  hl, #0x8000     ; FRAME_SRC_PATTERN
    ld  c, #0x98        ; VDP Data Port
    ld  e, #24          ; 6KB / 256 = 24 blocks
p_loop$:
    call #0xD100        ; Unrolled 256x OUTI in MSX RAM (16 T-states/byte, 0 SPI wait)
    dec e
    jr  nz, p_loop$

    ; 2. Color Table Transfer (VRAM offset 0x2000, 6KB)
    xor a
    out (#0x99), a      ; Address Low = 0
    ld  a, #0x60        ; Address High = 0x20 + Write Mode(0x40)
    out (#0x99), a
    
    ld  hl, #0x9800     ; FRAME_SRC_COLOR
    ld  e, #24          ; 6KB / 256 = 24 blocks
c_loop$:
    call #0xD100        ; Unrolled 256x OUTI in MSX RAM
    dec e
    jr  nz, c_loop$

    ; Toggle display_page
    ld  a, (_display_page)
    xor #1
    ld  (_display_page), a
    ret
	__endasm;
}


void init_palette()
{
	if (*(volatile uint8_t *)MSXVER != 0)
	{
		RestoreSC5Palette();
	}

	palette_shadow_valid = 0;
}

void copyframe() {
	frameswap();
	wait_vblank_once();
	apply_palette();
	flip_display_page(display_page);
}

unsigned char check_stop_key(void) __naked
{
	__asm
	ld  a, #7
	out (#0xAA), a
	in  a, (#0xA9)
	cpl
	and a, #0x24
	jr  nz, 1$
	ld  a, #8
	out (#0xAA), a
	in  a, (#0xA9)
	cpl
	and a, #0x01
	jr  nz, 1$
	xor a
	ld  l, a
	ret
1$:
	ld  l, #1
	ret
	__endasm;
}

extern void ClearKeyBuffer(void);

void mv2play()
{
	volatile unsigned char *cmd = (uint8_t *)CMD_ADDR;
	uint8_t hw_mode = (*cmd == 5);
	__asm di __endasm;
	screen(2);
	sprite_off();
	display_page = 0;
	flip_display_page(0);
	if (hw_mode)
	{
		*(cmd-2) = 0;
		apply_palette();
		flip_display_page(0);
		while(1)
		{
			uint8_t next_page;
			uint8_t v;
			if (*cmd == 0 || check_stop_key())
			{
				*(cmd-2) = 0xFF;
				break;
			}
			next_page = display_page ^ 1;
			*(cmd-2) = next_page;
			if (*cmd == 0)
				break;
			for (v = 0; v < 4; v++) {
				wait_vblank_once();
				if (v == 0) {
					apply_palette();
					display_page = next_page;
					flip_display_page(display_page);
				}
				if (check_stop_key()) {
					*(cmd-2) = 0xFF;
					goto mv2_done;
				}
			}
		}
mv2_done:;
	}
	else
	{
		memcpy((void *)0xD100, (const void *)fast_out_256, 513);
		copyToVRAM(0x8000, 0x0000, 0x1800);
		copyToVRAM(0x9800, 0x2000, 0x1800);
		copyToVRAM(0x8000, 0x4000, 0x1800);
		copyToVRAM(0x9800, 0x6000, 0x1800);
		apply_palette();
		*cmd = 0;
		while(1)
		{
			copyframe();
			*(cmd-2) = 0;
			if (*cmd == 0 || check_stop_key())
			{
				*(cmd-2) = 0xFF;
				break;
			}
		}
	}
	ClearKeyBuffer();
	initscreen();
	ClearKeyBuffer();
	__asm ei __endasm;
}

void menu()
{
	volatile unsigned char *cmd = (uint8_t *)CMD_ADDR;
	while(1)
	{
		copyvram();
		*cmd = getch();
		if (*cmd == 2)
		 	run1();
		else if (*cmd == 4 || *cmd == 5)
			mv2play();
	};
}
