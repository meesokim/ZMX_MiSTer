//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// MapperAscii8 - ASCII8 Mapper
//-----------------------------------------------------------------------------------------------
#if defined(RASPPI) && !defined(VFS)
#define FATFS_WRAPPER_REPLACE_STDIO
#include "fatfs_wrapper.h"
#endif

class MapperAscii8k : public RPMP {
private:
	const static int PAGESIZE = 0x2000;
	int page8[8] = {-1,-1,0,0,0,0,-1,-1};
public:
	char *getMapperName() { return (char*)"MapperAscii8k";}
	MapperAscii8k(uint8_t *rom, int size)
	{
		this->ROM = rom;
		this->size = size;
	}
	bool memRange(uint16_t address) override
	{
		this->addr = address;
		return (addr > 0x3fff && addr < 0xc000);
	}
	uint8_t getMemByte() override
	{
		int page = page8[addr>>13] << 13;
		if (page >= 0)	
			return ROM[page | (addr & (PAGESIZE-1))];
		return 0x00;
	}
	void setMemByte(uint8_t byte) override
	{
		if ((0x6000 <= addr) && (addr < 0x8000)) {
			uint8_t region = ((addr >> 11) & 3) + 2;
			//assert(region < 8);
			page8[region] = byte;
		}
	}
};

#define SRAM_FILE 
class SRAM
{
private:
	unsigned size;
	uint8_t *mem;
#if defined(SRAM_FILE)
	FILE *f;
	char SRAM_FILENAME[2048];
#endif	
public:
	SRAM(unsigned size, const char *romfile = "test")
	{
		this->size = size;
		this->mem = (uint8_t *) malloc(size);
		memset(mem, 0, size);
#if defined(SRAM_FILE)
		sprintf(SRAM_FILENAME, "%s.sram", romfile);
		f = fopen(SRAM_FILENAME, "rb+");
		if (f)
			fread(mem, 1, size, f);
		else
			f = fopen(SRAM_FILENAME, "wb+");
#endif		
	}
	uint8_t getByte(uint16_t addr)
	{
		return mem[addr % size];
	}
	void setByte(uint16_t addr, uint8_t byte)
	{
		static int cnt = 0;
		mem[addr % size] = byte;
#if defined(SRAM_FILE)
		if (f)
		{
			fseek(f, addr % size, SEEK_SET);
			fputc(byte, f);
			if (!(++cnt % 512))
				fflush(f);
		}
#endif
	}
	unsigned getSize()
	{
		return size;
	}
	~SRAM()
	{
#if defined(SRAM_FILE)		
		if (f)
			fclose(f);
#endif			
	}
};
class MapperAscii8 : public RPMP {
private:
	static const unsigned BANK_SIZE = 0x2000;
	static const unsigned BANK_MASK = (BANK_SIZE-1);
	static const unsigned NUM_BANKS = (0x10000 / BANK_SIZE);
	int page8[8] = {0, 0, 0, 0, 0, 0, 0, 0};
	const uint8_t sramEnableBit;
	const uint8_t sramPages;
	uint8_t sramEnabled;
	uint8_t sramBlock[NUM_BANKS];
	SRAM *sram;
	void setUnmapped(int i)
	{
		page8[i] = -1;
	}
	void setRom(int i, int j)
	{
		page8[i] = j << 13;
	}
public:
	enum SubType { ASCII8_8, KOEI_8, KOEI_32, WIZARDRY, ASCII8_2, ASCII8_32 };
	MapperAscii8(uint8_t *rom, int size, SubType subType, const char *romname = "test")
		: sramEnableBit((subType == WIZARDRY) ? 0x80 : size / BANK_SIZE)
	    , sramPages(((subType == KOEI_8) || (subType == KOEI_32)) ? 0x34 : 0x30)
	{
		unsigned sramsize = (subType == KOEI_32 || subType == ASCII8_32) ? 0x8000  // 32kB
	              : (subType == ASCII8_2) ? 0x0800  //  2kB
	                                      : 0x2000; //  8kB
		this->size = ceil(size);
		this->sram = new SRAM(sramsize, romname);
		this->ROM = rom;
		reset();
	};
	void reset()
	{
		setUnmapped(0);
		setUnmapped(1);
		for (int i = 2; i < 6; i++) {
			setRom(i, 0);
		}
		setUnmapped(6);
		setUnmapped(7);
		sramEnabled = 0;
	}
	bool memRange(uint16_t address) override
	{
		this->addr = address;
		return (addr >= 0x4000 && addr < 0xc000);
	}
	uint8_t getMemByte() override
	{
		uint8_t bank = addr >> 13;
		if ((1 << bank) & sramEnabled) {
			// read from SRAM (possibly mirror)
			uint16_t saddr = (sramBlock[bank] * BANK_SIZE)
					+ (addr & (sram->getSize() - 1) & BANK_MASK);
			uint8_t b = sram->getByte(saddr);
			//fprintf(stdout, "0x%03x:%02x\n", saddr, b);
			return b;
		} else {
			//printf("page=%d,%04x\n", addr >> 13, page8[addr >> 13]);
			if (page8[addr >> 13] >= 0)
				return ROM[page8[addr >> 13] | (addr & 0x1fff)];
			return 0xff;
		}
	}
	void setMemByte(uint8_t byte) override
	{
		if ((0x6000 <= addr) && (addr < 0x8000)) {
			// bank switching
			uint8_t region = ((addr >> 11) & 3) + 2;
			if (byte & sramEnableBit) {
				unsigned numBlocks = (sram->getSize() + BANK_MASK) / BANK_SIZE; // round up;
				sramEnabled |= (1 << region) & sramPages;
				sramBlock[region] = byte & (numBlocks - 1);
			} else {
				sramEnabled &= ~(1 << region);
				//printf("%d,%d\n", region, byte);
				setRom(region, byte);
			}
		} else {
			uint8_t bank = addr / BANK_SIZE;
			if ((1 << bank) & sramEnabled) {
				// write to SRAM (possibly mirror)
				uint16_t saddr = (sramBlock[bank] * BANK_SIZE)
						+ (addr & (sram->getSize() - 1) & BANK_MASK);
				sram->setByte(saddr, byte);
			}
		}

	}
};

