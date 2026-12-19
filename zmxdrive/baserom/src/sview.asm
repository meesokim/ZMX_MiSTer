.area _HEADER (ABS)
; Reset vector
	.org 0x8000
	.db  0x41
	.db  0x42
	.dw  main 
	.dw  0x0000
	.dw  0x0000
	.dw  0x0000
	.dw  0x0000
	.dw  0x0000
	.dw  0x4142
    .org  #0x8D57
 		IN   A,(#0xA8)
 		LD   HL,#_subslot3
 		LD   D,A
 		LD   A,#0B00111111
 		AND  D
 		LD   C,A
 		LD   B,#4
 		DI 
2$:	LD   A,B
 		DEC  A
 		SLA  A
 		SLA  A
 		SLA  A
 		SLA  A
 		SLA  A
 		SLA  A
 		ADD  A,C
 		OUT  (#0xA8),A
 		LD   A,(HL)
 		DEC  HL
 		CPL 
 		LD   (#0xFFFF),A
 		DJNZ 2$
 		LD   A,D
 		OUT  (#0xA8),A
 		EI 
 		RET
salcxt:
 		IN   A,(#0xA8)
 		LD   HL,#_ramsslot
 		LD   D,A
 		LD   A,#0B00111111
 		AND  D
 		LD   C,A
 		LD   B,#4
 		DI 
 0$:	LD   A,B		; Copy slots info
 		DEC  A			; to variables
 		SLA  A
 		SLA  A
 		SLA  A
 		SLA  A
 		SLA  A
 		SLA  A
 		ADD  A,C
 		OUT  (#0xA8),A
 		LD   A,(#0xFFFF)
 		DEC  HL
 		LD   (HL),A
 		DJNZ 0$
 		LD   A,D
 		OUT  (#0xA8),A
 		LD   B,#0B00110000
 		AND  B
 		SRL  A
 		SRL  A
 		SRL  A
 		SRL  A
 		LD   (#_ramslot),A		; Indicate the RAM slot
 		LD   A,(#0xFFFF)
 		LD   C,#0B11110000
 		AND  C
 		LD   C,A
 		SRL  A
 		SRL  A
 		SRL  A
 		SRL  A
 		ADD  A,C
 		CPL 
 		LD   (#0xFFFF),A		; Set RAM slot to RAM RAM RAM RAM
		LD   (#_ramsslot),A		; Save variable
 		EI 
 		RET 

 		.org  0x8DD1
 		LD   DE,(#_adroffs)	; Address of copy
 		LD   HL,#_curslot		; Configure SLOT
 		LD   C,(HL)
 		LD   HL,#_curpage
 		LD   B,(HL)		; Load current page
 		XOR  A
 		CP   B
 		LD   A,#0B00000011	; If page is 0
 		JR   Z,SLT0
 		SLA  C
 		SLA  C
 		SLA  C
 		SLA  C
 		LD   A,(#_ramslot)
 		LD   B,A
 		LD   A,(#_curslot)
 		CP   B
 		JR   NZ,PGII		; If slot is not RAM, go to PGII
 SLRAM:	LD   A,(#_ramsslot)
 		LD   (#0xC200),A
 		LD   C,A
 		LD   A,#0B11001111
 		AND  C
 		LD   B,A
 		LD   A,(#_cursslot)
 		SLA  A
 		SLA  A
 		SLA  A
 		SLA  A
 		ADD  A,B
 		LD   (#0xFFFF),A
 		LD   C,#1
 		LD   HL,#0x4000
		LD   DE,#0x8000
 		JR   _LOOP		; Use of "JR" necessary due to code replication at C000 
 PGII:	LD   A,#0B00110000	; If page 2
 SLT0:	LD   HL,#_slotconf
 		LD   B,(HL)
 		CPL 
 		AND  B
 		ADD  A,C
 		OUT  (#0xA8),A
 		LD   C,#0		; Indicates that it is not RAM+PG2
 		LD   HL,#0x4000
 _LOOP:
 1$:	LD   A,(DE)
 		LD   (HL),A
 		INC  HL
 		INC  DE
 		XOR  A
 		CP   L
 		JR   NZ,1$
 		LD   A,#0x80
 		CP   H
 		JR   NZ,1$
 		XOR  A
 		CP   C
 		JR   Z,_LOOP1
 		LD   A,(#0xC200)
 		LD   (#0xFFFF),A
 		RET 
_LOOP1:	LD   A,B
 		OUT  (#0xA8),A
 		RET 

 		.org  0x9000
 		LD   DE,#0x8E45		; Address of compressed screen
 		LD   HL,#1
 INICIO:	LD   A,(DE)
 		OR   #0
 		JR   Z,_LOOP3
 		LD   B,A
 		INC  DE
 		LD   A,(DE)
 _LOOP2:     CALL 0x004D
 		INC  HL
 		DJNZ _LOOP2
 		INC  DE
 		JR   INICIO
_LOOP3:
	    RET 

 		.org  0x9018
 		LD   DE,(#_adroffs)	; Memory position
 		CALL TESTE		; Test to adjust to 0x4000
 		LD   HL,#268		; Initial position of text
 		EXX 			; Chage registers
 		LD   B,#16		; 16 text lines
 		LD   HL,#242		; Hexadecimal inital position
 LE:	EXX 			; Change back registers
 		LD   B,#8
 LI:	LD   A,(DE)
 		LD   C,A
 		CP   #33			; Start to print text
 		JP   C,DOT
 		CP   #127
 		JR   C,NDOT
 DOT:	LD   A,#46
 NDOT:	CALL #0x004D
 		INC  DE
 		INC  HL			; End of print
 		LD   A,C
 		EXX 			; Change registers
 		LD   C,A
 		AND  #0B11110000		; Start hexadecimal print
 		SRL  A
 		SRL  A
 		SRL  A
 		SRL  A
 		CP   #10
 		JR   C,NUM1
 		ADD  A,#7
 NUM1:	ADD  A,#48
 		CALL #0x004D
 		LD   A,C
 		AND  #0B00001111
 		CP   #10
 		JR   C,NUM2
 		ADD  A,#7
 NUM2:	ADD  A,#48
 		INC  HL
 		CALL #0x004D
 		INC  HL
 		INC  HL			; End of hexadecimal print
 		EXX 			; Change back registers
 		DJNZ LI
 		EXX 			; Change registers
 		LD   DE,#16		; Next hexadecimal line
 		ADD  HL,DE
 		EXX 			; Change back registers
 		PUSH DE
 		LD   DE,#32
 		ADD  HL,DE
 		POP  DE
 		EXX 			; Change registers
 		DJNZ LE
 		EXX 			; Change back registers
 		RET 
 TESTE:	LD   HL,#_curpage
 		LD   A,(HL)
 		LD   B,#1		; Check if page is 1
 		CP B
 		RET Z			; Return if true
 		LD   B,#1
 		CP   B
 		JR   NZ,AK2
 		LD   HL,#0x4000		; If page is 0, add 4000 to address
 AK1:	ADD  HL,DE		; Fix address topage 1
 		LD   D,H
 		LD   E,L
 		RET 
 AK2:	LD   HL,#0xC000		; If page is 2, add C000 to address
 		LD   B,#2
 		CP   B
 		JR   Z,AK1
 		LD HL,#0x8000		; If page is 3, add 8000 to address
		JR AK1

 		.org  0x909B
 		LD   HL,#_block		; Print current block
 		LD   A,(HL)
 		LD   D,#1
 		LD   E,A
 		LD   HL,#168
 		CALL END
 		JR   E2
 END:	LD   A,E
 		SRL  A
 		SRL  A
 		SRL  A
 		SRL  A
 		CALL ASCII
 		CALL #0x004D
 END2:	LD   A,E
 		AND  #0B00001111
 		CALL ASCII
 		INC  HL
 		CALL #0x004D
 		RET 
 ASCII:	CP   #10
 		JR   C,NUM3
 		ADD  A,#7
 NUM3:	ADD  A,#48
 		RET 
 E2:	LD   DE,(#_adroffs)	; Print current address
 		LD   HL,#127
 		ADD  HL,DE
 		LD   B,H
 		LD   C,L
 		LD   HL,#178
 		CALL END
 		LD   HL,#176
 		LD   E,D
 		CALL END
 		LD   D,B
 		LD   E,C
 		LD   HL,#183
 		CALL END
 		LD   HL,#181
 		LD   E,D
 		CALL END
 		LD   HL,#_curslot		; Print current slot
 		LD   A,(HL)
 		LD   E,A
 		LD   HL,#86
 		CALL END2
 		LD   HL,#_cursslot		; Print current subslot
 		LD   A,(HL)
 		LD   E,A
 		LD   HL,#88
 		CALL END2
 		LD   HL,#_curpage		; Print current page
 		LD   A,(HL)		; and the limits (?000-?FFF)
 		LD   B,A
 		XOR  A
 		CP   B
 		JR   NZ,P1
 		LD   DE,#0x0003
 		JR   PP
 P1:	LD   A,#1
 		CP   B
 		JR   NZ,P2
 		LD   DE,#0x0407
 		JR   PP
 P2:	LD   A,#2
 		CP   B
 		JR   NZ,P3
 		LD   DE,#0x080B
 		JR   PP
 P3:	LD   A,#3
 		LD   DE,#0x0C0F
 PP:	LD   HL,#106
 		CALL END2
 		LD   E,D
 		LD   HL,#101
 		CALL END2
 		LD   HL,#98
 		LD   E,B
 		CALL END2
 		RET 

 		.org  0x9145
mudaslt:         
 		LD   A,(#_ramsslot)		; * Set to RAM RAM RAM RAM
 		LD   (#0xFFFF),A		; *
 		DI			; Disable interruptions
 		LD   A,(#_ramslot)		; *
 		LD   B,A		; *
 		LD   A,(#_curslot)		; *  Check if slot is RAM
 		CP   B			; *
 		JP   NZ,NORM		; *  and the page is 2
 		LD   B,#2		; *
 		LD   A,(#_curpage)		; *  If yes, call routine at C000
 		CP   B			; *
 		JP   NZ,NORM		; *
 		CALL 0xC000		; *
		EI			; Enable interruptions
 		RET 
 NORM:	LD   HL,#_slotconf
 		LD   A,(HL)
 		JP   ENASS		; Call change subslots routine
 INI:	LD   HL,#_curpage		; Check current page
 		LD   B,(HL)
 		LD   D,B
 		LD   A,#2
 		CP   B
 		JR   NZ,N1		; If page is NOT 2, then go to N1
 D0:	CALL #0xC000		; If it is, call the routine at C000 (page 3)
 		JR   .FIM4
 N1:	XOR  A			; 
 		CP   B			; If page is 0 then
 		JR   NZ,N2		; Call routine at page 3
 		JR   D0			;
 N2:	LD   HL,#_curslot
 		LD   C,(HL)
 		LD   A,#3
 LI1:	SLA  C
 		SLA  C
 		SLA  A
 		SLA  A
 		DJNZ LI1
 LF1:	CPL 
 		LD   B,A
 		IN   A,(#0xA8)
 		AND  B
 		OR   C
 		OUT  (#0xA8),A		; Make slot active on page 0 or 3
 		LD   A,#3
 		CP   D
 		JR   Z,COPY		; If page is 3 then set copy to C000
 		JR   .FIM4		; Else end
 COPY:	LD   DE,#0xC000
 		LD   HL,#0x4000
 L3:	LD   A,(DE)
 		LD   (HL),A
 		INC  DE
 		INC  HL
 		XOR  A
 		CP   E
 		JR   NZ,L3
 		CP   D
 		JR   NZ,L3
 		LD   HL,#_slotconf
 		LD   A,(HL)
 		OUT  (#0xA8),A
 .FIM4:	CALL RCRAM
 		EI 
 		RET 
 ENASS:	LD   HL,#_curslot		; Change to required subslot
 		LD   C,(HL)		; (B002 e B003)
 		LD   B,#3
 ENL1:	SLA  C
 		SLA  C
 		DJNZ ENL1
 		LD   B,#0B00111111
 		AND  B
 		ADD  A,C
 		OUT  (#0xA8),A		; Make SLxxxxxx
 		LD   HL,#_curpage
 		LD   B,(HL)
 		LD   HL,#_cursslot
 		LD   D,(HL)
 		XOR  A
 		CP   B
 		LD   A,#3
 		JR   Z,ENN1
 ENL2:	SLA  D
 		SLA  D
 		SLA  A
 		SLA  A
 		DJNZ ENL2
 ENN1:	CPL 
 		LD   C,A
 		LD   HL,#0xFFFF
 		LD   A,(HL)
 		CPL 
 		AND  C
 		ADD  A,D
 		LD   (HL),A
 		LD   HL,#_slotconf
 		LD   A,(HL)
 		OUT  (#0xA8),A
 		JP   INI		; Forbidden the use of stacks (RET) here (slot RAM.x) 
 RETSS:	IN   A,(#0xA8)		; Recover slot
 		LD   D,A
 		LD   HL,#_curslot
 		LD   C,(HL)
 		LD   B,#3
 REL1:	SLA  C
 		SLA  C
 		DJNZ REL1
 		LD   B,#0B00111111
 		AND  B
 		ADD  A,C
 		OUT  (#0xA8),A
 		XOR  A
 		LD   HL,#0xFFFF
 		LD   (HL),A
 		LD   A,D
 		OUT  (#0xA8),A
 		RET 
 RCRAM:	LD   A,(#_curpage)
 		LD   B,#1
 		CP   B
 		RET  Z			; If page is 1, back
 		LD   A,(#_curslot)
 		LD   B,A
 		LD   A,(#_ramslot)
 		CP   B			; The current slot is RAM?
 		JP   NZ,RETSS		; If not, got to RETSS
 RCR:	LD   A,(#_ramsslot)		; If it is, recover RAM subslots
 		LD   (#0xFFFF),A
 		RET 

 		.org  0x9230
main:
 		CALL 0x6C		; INITTXT (Screen 0)
 		LD   HL,#0xFCA9		; *
 		LD   A,#1		; * Hide cursor 
 		LD   (HL),A		; *
 		LD   DE,#0x8E0C		; % 
 		LD   HL,#0xC000		; %
 		LD   B,#0x39		; % Copy "copyslot"
 SLFC:	LD   A,(DE)		; % to page 3
 		LD   (HL),A		; % 
 		INC  DE			; %
 		INC  HL			; %
 		DJNZ SLFC		; %
 		CALL 0x9000		; Extract and print the screen
		CALL salcxt		; Call "salcxt"
 		IN   A,(#0xA8)		; *
 		LD   B,A		; *
 		LD   A,#0B00110000	; * Get slots configuration
 		AND  B			; * and chage the format to
 		SRL  A			; * RAM RAM RAM ROM 
 		SRL  A			; *  3   2   1   0   
 		OR   B			; *
 		OUT  (#0xA8),A		; *
 		LD   HL,#_slotconf		; % Notify slots configuration 
 		LD   (HL),A		; % to B000
 		XOR  A			; Clear register A
 		LD   B,#6		; *
 LP1:	INC  HL			; * Clear all variables
 		LD   (HL),A		; * from B001 to B006
 		DJNZ LP1		; *
 		CALL mudaslt		; Routine "Muda Slot" (change slot)
 TECL:	CALL 0x9018		; Routine "Dump de Memoria" (memory dump)
 		CALL 0x909B		; Routine "Informacoes" (informations)
 		CALL 0x9F		; CHGET - wait for key pressed
 		LD   B,A		; % 
 		LD   B,#0x1B		; % 
 		CP   B			; % 
 		JR   Z,ESC		; % 
 		LD   B,#0x1D		; % 
 		CP   B			; % 
 		JR   Z,ESQ		; % 
 		LD   B,#0x1C		; % 
 		CP   B			; % 
 		JR   Z,DIR		; % 
 		LD   B,#0x1E		; % 
 		CP   B			; % 
 		JP   Z,CIMA		; % 
 		LD   B,#0x1F		; % 
 		CP   B			; % 
 		JP   Z,BAIXO		; % 
 		LD   B,#0x53		; % Switch (key)
 		CP   B			; % {
 		JP   Z,S		; %   case ...
 		LD   B,#0x73		; % }
 		CP   B			; % 
 		JP   Z,S		; % 
 		LD   B,#0x50		; % 
 		CP   B			; % 
 		JP   Z,P		; % 
 		LD   B,#0x70		; % 
 		CP   B			; % 
 		JP   Z,P		; % 
 		LD   B,#0x55		; % 
 		CP   B			; % 
 		JP   Z,U		; % 
 		LD   B,#0x75		; % 
 		CP   B			; % 
 		JP   Z,U		; % 
 		JP   TECL		; % 
 ESC:	LD   HL,#_slotconf		; *
 		LD   A,(HL)		; *
 		LD   B,A		; *
 		LD   A,#0B11110000	; * Case Esc:
 		AND  B			; * Recover original slots configuration,
 		OUT  (#0xA8),A		; * clear the screen an exit
		CALL ZEROSS		; * 
 		XOR  A			; *
 		CALL 0xC3		; *
		CALL 0x8D92		; * Recover context (recctx)
		XOR  A			; *
		LD   (#0xFCA9),A		; * Recover system variable
 		RET 			; *
 ESQ:	LD   HL,#_block		; % 
 		LD   B,(HL)		; % 
 		LD   A,#0xFB		; % 
 		ADD  A,B		; % 
 		LD   B,#0xFB		; % 
 		CP   B			; % 
 		JP   Z,TECL		; % 
 		JP   C,ESQ1		; % Case Esq: (esquerda = left)
 		LD   A,#1		; % Go back 5 memory pages
 ESQ1:	LD   (HL),A		; % 
 		LD   DE,(#_adroffs)	; % 
 		JR   C,ESQ2		; % 
 		LD   L,#1		; % 
 		LD   A,#0xF0		; % 
 		AND  D			; % 
 		LD   H,A		; % 
 		JR   ESQ3		; % 
 ESQ2:	LD   HL,#0xFD80		; % 
 		ADD  HL,DE		; % 
 ESQ3:	LD   (#_adroffs),HL	; % 
 		CALL 0x9018		; % 
 		JP   TECL		; % 
 DIR:	LD   HL,#_block		; * 
 		LD   B,(HL)		; * 
 		LD   A,#5		; * 
 		ADD  A,B		; * 
 		LD   B,#0x84		; * 
 		CP   B			; * 
 		JP   Z,TECL		; * 
 		LD   B,#0x7F		; * 
 		CP   B			; * 
 		JP   C,D1		; * 
 		LD   A,#0x7F		; * Case Dir: (direita = right)
 D1:	LD   (HL),A		; * Go foward 5 memory pages
 		LD   DE,(#_adroffs)	; * 
 		JR   C,D2		; * 
 		LD   L,#0x80		; * 
 		LD   A,#0xF0		; * 
 		AND  D			; * 
 		LD   D,#0xF		; * 
 		ADD  A,D		; * 
 		LD   H,A		; * 
 		JR   D3			; * 
 D2:	LD   HL,#0x0280		; * 
 		ADD  HL,DE		; * 
 D3:	LD   (#_adroffs),HL	; * 
 		CALL 0x9018		; * 
 		JP   TECL		; * 
 CIMA:	LD   HL,#_block		; % 
 		LD   B,(HL)		; % 
 		XOR  A			; % 
 		CP   B			; % 
 		JP   Z,TECL		; % 
 		DEC  B			; % Case Cima: (up)
 		LD   (HL),B		; % Go back 1 page 
 		LD   DE,(#_adroffs)	; % 
 		LD   HL,#0xFF80		; % 
 		ADD  HL,DE		; % 
 		LD   (#_adroffs),HL	; % 
 		CALL 0x9018		; % 
 		JP   TECL		; % 
 BAIXO:	LD   HL,#_block		; * 
 		LD   B,(HL)		; * 
 		LD   A,#0x7F		; * 
 		CP   B			; * 
 		JP   Z,TECL		; * 
 		INC  B			; * Case Baixo: (down)
 		LD   (HL),B		; * Go foward 1 page
 		LD   DE,(#_adroffs)	; * 
 		LD   HL,#0x0080		; * 
 		ADD  HL,DE		; * 
 		LD   (#_adroffs),HL	; * 
 		CALL 0x9018		; * 
 		JP   TECL		; * 
 S:	LD   HL,#_curslot		; % 
 		LD   A,(HL)		; % 
 PUS:	INC  A			; %   
 		LD   B,#4		; % 
 		CP   B			; % Case S:
 		JR   NZ,S1		; % Go to next slot
 		XOR  A			; % 
 S1:	LD   (HL),A		; % 
 		CALL INISLT		; % 
 		CALL mudaslt		; % 
 		JP   TECL		; % 
 U:	LD   HL,#_cursslot		; * Case U:
 		LD   A,(HL)		; * Go to next subslot
 		JR   PUS		; * 
 P:	    LD   HL,#_curpage		; % Case P:
 		LD   A,(HL)		; % Go to next page
 		JR   PUS		; % 
 INISLT:	LD   HL,#_curpage		; * 
 		LD   B,(HL)		; * 
 		LD   HL,#_adroffs1		; * 
 		XOR  A			; * 
 		CP   B			; * 
 		JR   NZ,INI2		; * 
 		LD   (HL),A		; * 
 		JR   BACK		; * 
 INI2:	LD   A,#1		; * 
 		CP   B			; * Routine to perform
 		JR   NZ,INI3		; * some adjustments
 		LD   A,#0x40		; * 
 		LD   (HL),A		; * 
 		JR   BACK		; * 
 INI3:	LD   A,#2		; * 
 		CP   B			; * 
 		JR   NZ,INI4		; * 
 		LD   A,#0x80		; * 
 		LD   (HL),A		; * 
 		JR   BACK		; * 
 INI4:	LD   A,#0xC0		; * 
 		LD   (HL),A		; * 
 BACK:	DEC  HL			; * 
 		XOR  A			; * 
 		LD   (HL),A		; * 
 		LD   HL,#_block		; * 
 		LD   (HL),A		; * 
 		RET 			; *
 ZEROSS:	LD   B,A		; % 
 		LD   C,#0B00111111	; % 
 		AND  C			; % 
 		LD   HL,#0xFFFF		; % This routine recover
 		DI			; % the initial slots
 		OUT  (#0xA8),A		; % configuration
 		XOR  A			; %  
 		LD   (HL),A		; % 
 		LD   A,B		; % 
 		OUT  (#0xA8),A		; % 
 		EI
 		RET

        .org    #0xC200

_slotconf::        
        .db 0
_curpage::
        .db 0
_curslot::
        .db 0
_cursslot::
        .db 0
_adroffs::
        .db 0
_adroffs1::
        .db 0
_block::
        .db 0
_ramslot::
        .db 0
_subslot0::
        .db 0
_subslot1::
        .db 0
_subslot2::
        .db 0
_subslot3::
        .db 0
_ramsslot::
        .db 0
