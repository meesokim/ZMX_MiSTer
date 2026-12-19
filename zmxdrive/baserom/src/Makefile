CC = sdcc
ASM = sdasz80
LD = sdld
HEXBIN = makebin -s 65536
SOURCE=sview.asm
OBJS = $(SOURCE:%.asm=%.rel)

all: sview.rom

SRC=sview.asm

sview.rom: sview.bin
	dd skip=32768 count=16384 if=$< of=$@ iflag=skip_bytes,count_bytes

sview.bin: sview.ihx
	$(HEXBIN) $< $@

sview.ihx: $(OBJS)
	$(LD) -i  $@ $(OBJS)

%.rel: %.asm
	@echo "Compiling $Q"
	$(ASM) -j -l -s -o $(@:.asm=.rel) $<

clean:
	rm *.ihx *.rel *.rom *.bin
