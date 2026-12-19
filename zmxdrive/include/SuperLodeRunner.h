/*
Super Lode Runner is a rather weird cartridge. 
Again, never seen or tested the real cartridge so the ROM dump may be bad. 
However the ROM is writing to address 0000h (yes 0) without selecting it's own ROM in that page. 
So if this is correct, it's ignoring the slot-select signal. 
This game only seem to use the ROM in page 2 (8000h - BFFFh). 
By writing to address 0, the memory is changed in 16Kb blocks.
*/
//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// SuperLodeRunner - Super Lode Runner
#include "RomType.h"

class SuperLodeRunner : public RPMP {
public:
	int size;
	int offset;
	int numBanks;
	bool access;
	SuperLodeRunner(unsigned char *rom, int size)
	{
		this->ROM = rom;
		this->size = size;
		offset = -0x4000; 
		numBanks = (size / 0x4000);
		mapperid = ROM_SUPERLODERUNNER;
		access = false;
	}
	bool memRange(uint16_t addr) override
	{
		this->addr = addr;
		return ((addr > 0x3fff && addr < 0xc000));
	}
	bool globalWriteRange(uint32_t addr) override
	{
#if defined(RASPPI)		
		this->addr = addr;
		return (!(addr & MREQ) && (addr & RD) && !this->addr);
#else 
		return !((uint16_t) addr);
#endif
	}
	uint8_t getMemByte() override
	{
		static int a = 0;
		uint8_t value = (addr >= 0x8000 && addr < 0xc000 ? ROM[addr + offset] : ROM[addr-0x8000]);
		// if (!access)
		// 	printf("%04x:%02x\n", addr, value);
		// if (a++ > 5)
		// 	access = true;
		return value;
	}
	void setMemByte(unsigned char byte) override
	{
		if (addr == 0)
		{
			offset = ((byte % numBanks) << 14) - 0x8000;
//			printf("addr=%d\n", addr);
		}
	};
};

class SuperLodeRunner2 : public MapperAscii16k {
private:
	uint8_t bin[131072];
	int patch[240] = {
		3,128,4,64,9,0,10,0,129,243,130,33,131,172,132,64,133,17,134,218,135,254,136,1,137,5,139,237,140,176,141,205,142,56,143,1,144,15,145,15,146,230,147,3,148,79,149,6,151,33,152,193,153,252,154,9,155,79,156,126,157,230,158,128,159,177,160,79,161,35,162,35,163,35,164,35,165,126,166,230,167,12,168,177,169,50,170,219,171,254,172,201,173,247,175,177,176,64,177,201,178,243,179,49,181,215,182,205,183,56,184,1,185,15,186,15,187,230,188,3,189,79,190,6,192,33,193,193,194,252,195,9,196,79,197,126,198,230,199,128,200,177,201,79,202,35,203,35,204,35,205,35,206,126,207,230,208,12,209,177,210,38,211,128,212,205,213,36,215,175,216,50,218,96,219,50,221,112,222,195,224,129,287,112,9117,112,9127,112,9138,112,9148,112,9167,112,9177,112,9189,112,16689,112,30440,112,33073,112,41885,112,41895,112,41906,112,41916,112,41935,112,41945,112,41957,112,49457,112,61441,10,65841,112,82225,112,98581,112,128635,112,128648,112,128667,112,128677,112,128929,112,128938,112
	};
public:
	SuperLodeRunner2(unsigned char *rom, int size) : MapperAscii16k(rom, size)
	{
		memcpy(bin, rom, sizeof(bin));
		for(int i = 0; i < 120; i++)
			bin[patch[i*2]-1] = patch[i*2+1];
		this->ROM = bin;
		this->size = size;
	}
};