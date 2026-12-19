all: disk.rom

disk0: disk1.mac driver.mac
	@echo "compiling ... $@"
	@../asm/sjasm $< $@ 
	@python3 ~/RPMP2/baserom/bin2str.py $@ > ~/RPMP2/common/$@.b
	@./make_define disk.lst

disk.rom: disk1.mac driver.mac
	@echo "compiling ... $@"
	../asm/sjasm disk1.mac $@ 
	python3 ../baserom/bin2str.py $@ > ../common/$@.b
	@echo "make drive_no.h"
	@./make_define disk.lst

clean:
	@rm -f disk.rom *.lst
