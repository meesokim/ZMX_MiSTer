//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// MapperZemina90 - Korean ROM cartridge
/*
90-in-1
This Korean ROM cartridge is a 1024Kb ROM with a lot of games on it. 
It's not a standard mapper, as it uses an I/O port to control it: 77h

Since the size of the mapper is 16Kb, the memory banks are:

	Bank 1: 4000h - 7FFFh
	Bank 2: 8000h - BFFFh
The value to write to the I/O port is formatted like this:

bit      |  0 |  1 |  2 |  3 |  4 |  5 |    6   |      7     |
--------------------------------------------------------------
function | R0 | R1 | R2 | R3 | R4 | R5 | Mirror | Sequential |
If bit 7 is reset, bits 0 - 5 select the ROM page which will be mirrored in both bank 1 and 2. Bit 6 is ignored in this case. If bit 7 is set, bits 0 - 5 select the ROM page which will select the ROM page which will be set in bank 1. The next ROM page is selected in bank 2. When bit 6 is set bank 2 will select the same ROM page as bank 0, though the two 8Kb area's of that ROM page will be swapped.

This information comes from the emulator sources which already have the mapper emulated and the contents of the ROM image. It hasn't been verified with any original version.
*/

class MapperZemina90 : public RPMP {
private:
	int bank[2];
	int bank2Swap = 0;
public:
	MapperZemina90(const unsigned char *rom, int size)
	{
		this->ROM = (uint8_t*) rom;
		this->size = size;
		bank[0] = -0x4000;
		bank[1] = -0x8000;
		setOutputPort(0x77);
		printf("setOutputPort(0x77)\n");
	};
	bool memRange(uint16_t addr) override
	{
		this->addr = addr;
		return (addr > 0x3fff && addr < 0xc000);
	}
	unsigned char getMemByte() override
	{
        if (addr < 0x8000)
            return ROM[bank[0] + addr];
        if (addr < 0xc000)
			return bank2Swap
					   ? ROM[(bank[1] + addr) ^ 0x2000] // Swap first and last 8K blocks
					   : ROM[bank[1] + addr];
		return 0xff;
	}
	void setIoByte(uint8_t port, unsigned char byte) override
	{
		int page = (byte & 0x3f);
        int mode = byte >> 6;    // mode 0, 1: bank1 and bank2 on same page; mode 2: bank 1 = page & ~1, bank 2 = page | 1; mode 3: bank2 = bank1 with 8K blocks swapped
        if (mode == 2) {
            bank[0] = ((page & 0x3e) << 14) - 0x4000;
            bank[1] = ((page | 0x01) << 14) - 0x8000;
        } else {
            bank[0] = (page << 14) - 0x4000;
            bank[1] = (page << 14) - 0x8000;
        }
        bank2Swap = (mode == 3);
		printf("setOutputPort(0x%02x) <= 0x%02x\n", port, byte);
	}
};