/* HMMC implementation (V9938 high-speed RAM->VRAM copy)
 * Signature: HMMC(void *pixeldata, unsigned int DX, unsigned int DY, unsigned int NX, unsigned int NY)
 * This is a naked function implemented in inline Z80 assembly.
 */
#include "vdp_graph2.h"

void HMMC1( int pixeldata, unsigned int DX, unsigned int DY, unsigned int NX, unsigned int NY) __naked
{
    pixeldata,DX,DY,NX,NY;
__asm

        push ix 
        ld ix,#0
        add ix,sp

        ld  l,4(ix)   ; Load *buffer PixelData address
        ld  h,5(ix)  
        di 

        ; NOTE: some projects call _VDPready; if present it should be used.
        ; Here we proceed to set the HMMC registers directly.

        ld     a,#36
        out    (#0x99),a
        ld     a,#128+#17
        out    (#0x99),a    ;R#17 := 36

        ld     c,#0x9b
        ld     a,6(ix)  ; DX low
        out    (c),a    ; R36 DX low byte
        ld     a,7(ix)  ; DX high
        out    (c),a    ; R37 DX high byte
        ld     a,8(ix)  ; DY low
        out    (c),a    ; R38 DY low byte
        ld     a,9(ix)  ; DY high
        out    (c),a    ; R39 DY high byte
        ld      a,10(ix)    ; NX low
        out    (c),a    ; R40 NX low byte
        ld      a,11(ix)    ; NX high
        out    (c),a    ; R41 NX high byte
        ld      a,12(ix)    ; NY low
        out    (c),a    ; R42 NY low byte
        ld      a,13(ix)    ; NY high
        out    (c),a    ; R43 NY high byte     

        ld a,(hl)       ; data adress to register 44 (point to first data byte)
        out    (c),a    ; R44 
        xor a
        out    (c),a    ; R45 Parameters  DIX=DIY=VRAM expansion0 
        ld  a,#0b11110000
        out (c),a       ; R46 command to do it

        ld  a,#128+#44
        out (#0x99),a
        ld  a,#128+#17
        out (#0x99),a       ; VDP(17)<=44

         ld  a,#2           ; Read Status Register #2
         out (#0x99),a
         ld  a,#0x8f
         out (#0x99),a
         inc hl
   loopHMMC:
       
         in  a,(#0x99)

         rra
         jp nc, exitHMMC    ; is CE finish ?

         outi

         jp loopHMMC

  exitHMMC:
        xor a
        
        out (#0x99),a
        ld  a,#0x8f
        ei
        out (#0x99),a
        
        pop ix
        ret


__endasm;
}
