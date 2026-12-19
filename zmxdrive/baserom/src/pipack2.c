/**
    slpash.c
    Purpose: MSX1 Screen 2 Viewer

    @author Miso Kim
    @version 1.0 06/02/2019
*/
#include "msx.h"
#include "types.h"
#include "vdp_tms9918.h"
#include "heap.h"
#include <stdio.h>
#include <string.h>
#include "msx_fusion.h"

static int cprintf(const char *format, ...);
static void _printf(const char *format, va_list va);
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


void run1()
{
	color(15,4,4);
	Cls();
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
	ld de, (#EXE_ADDR)
	ld de, (#EXE_ADDR)
	ld (#EXE_ADDR), de
	ld a, (#CMD_ADDR)
	ld h, d
	ld l, e
	ld sp,(0xdee0)
	ld a, #0xf1
	ld (#0xf673), a
	pop af
	jp (hl)
	ret
	// check 8000h
	ld  hl,#0x8000
	ld a, (hl)
	cp #'A'
	jr nz, .check2
	inc hl
	ld a, (hl)
	cp #'B'
	jr nz, .check2
	ld hl,(#0x8002)
	ld a, h
	cp #0x80
	jr c, .check2
	cp #0xa0
	jr nc, .check2
	jp (hl)
	// check 4000h
.check2:
	ld hl,#0x4000
	ld a, (hl)
	cp #'A'
	jr nz, .check3
	inc hl
	ld a, (hl)
	cp #'B'
	jr nz, .check3
	pop af
	// 2=-> normal 3-> special (skip 4142 symbol)
	cp #2
	jr nz, .check4
	ld  hl,#0x400f
	ld a, (hl)
	cp #'D'
	jr nz, .check4
	ld sp,(0xdee0)
	ld a, #0xf1
	ld (#0xf673), a
	pop af
	ret
	// jr nz, .check3
	// dec hl
	// ld a, (hl)
	// cp #'B'
	// jr nz, .check3
.check4:
	ld hl, (#0x40)
	ld a, #0x40
	cp h
	jr nc, .check1
	ld a, #0xf
	cp l
	jr nc, .check3
.check1:	
	// ld  a, #0xa8
    // ld  c, a
	// ld  a, (0xf000)
	// out (c), a	
	ld  sp,(0xdee0)
	pop af
	// ld  bc, #1
	ld	hl,(#0x4002)
	// ld  ix,(0x4002)
	// ld  d, h
	// ld  e, l
	jp (hl)
.check3:
	cp #'D'
	jr nz, .check5
	ld sp,(0xdee0)
	ld a, #0xf1
	ld (#0xf673), a
	pop af
	// ld hl,(#0x4002)
	// jp (hl)
	ret
.check5:
	ld a, #0x0
	jp 0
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

void menu();
/**
	ROM entry point
*/
void main(void) {
	memcpy((void*)JUMP_ADDR, easyrun, 150);
	checkkey2();
	// __asm;
	// di
	// ld a, (#0x2D)
	// ld (#0xbffe), a
	// __endasm;
	menu();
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
volatile unsigned char *cmd = (uint8_t *)CMD_ADDR;

void initscreen()
{
	const unsigned int scraddr = 0x6000;
	unsigned int SIZE[4] = {40*24,80*26,80*26,68*48};
	unsigned int font = (unsigned int)(src_msx3_alf);
	unsigned int size = 40*24;
	char bc[4] = {4,6,12,13};
	char m = *(char *)(0x2d);
	color(15, bc[m], 0);
	screen(0);
	*(char *)MSX_ADDR = m;
	poke(CSRSW, 1);
	m = 0;
	size = SIZE[0];
	Width(40);
	copyToVRAM(font+7, 0x800, 0x800);
	*cmd = 1;
	copyvram();
}

void mv2play()
{
	screen(2);
	while(1)
	{
		copyToVRAM(0x8000, 0x0, 0x1800);
		copyToVRAM(0x9800, 0x2000, 0x1800); 
		copyToVRAM(0xb000, 0x1B80, 30);
		*(cmd-2) = 0;
		if (*cmd == 0)
			break;
	}
	initscreen();
}

void menu()
{
	const unsigned int scraddr = 0x6000;
	unsigned int SIZE[4] = {40*24,80*26,80*26,68*48};
	unsigned int font = (unsigned int)(src_msx3_alf);
	unsigned int size = 40*24;
	char bc[4] = {4,6,12,13};
	char m = *(char *)(0x2d);
	color(15, bc[m], 0);
	screen(0);
	*(char *)MSX_ADDR = m;
	poke(CSRSW, 1);
	m = 0;
	size = SIZE[0];
	Width(40);
	copyToVRAM(font+7, 0x800, 0x800);
	*cmd = 1;
	copyvram();
	while(1)
	{
		copyvram();
		*cmd = getch();
		if (*cmd == 2)
		 	run1();
		else if (*cmd == 4)
			mv2play();
	};
}
