all: dsk2rom.b dsk2rom.b.h

dsk2rom.b: dsk2rom.rom
	python3 ../baserom/bin2str.py $< > $@

dsk2rom.b.h: dsk2rom.rom
	python3 ../baserom/bin2c.py $< > $@

dsk2rom.rom: dsk2rom.asm driver.asm diskrom.asm unpack.asm
	../asm/sjasm $< $@

clean:
	rm -f *.b *.rom *.lst
