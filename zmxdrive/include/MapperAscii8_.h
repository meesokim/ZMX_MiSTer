//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// MapperAscii8 - ASCII8 Mapper
//-----------------------------------------------------------------------------------------------
class MapperAscii8k : public RPMP {
private:
	const static int PAGE_SIZE = 0x2000;
	int page8[8] = {-1,-1,0,0,0,0,-1,-1};
public:
	MapperAscii8k(uint8_t *rom, int size)
	{
		this->ROM = rom;
		this->size = size;
	}
	uint8_t getMemByte()
	{
		int page = page8[addr>>13] << 13;
		if (page >= 0)	
			return ROM[page | (addr & (PAGE_SIZE-1))];
		return 0x00;
	}
	void setMemByte(uint8_t byte)
	{
		if ((0x6000 <= addr) && (addr < 0x8000)) {
			uint8_t region = ((addr >> 11) & 3) + 2;
			page8[region] = byte;
		}
	}
};

class SRAM
{
private:
	uint8_t *mem;
	unsigned size;
public:
	SRAM(unsigned size)
	{
		this->size = size;
		this->mem = (uint8_t *) malloc(size);
	}
	uint8_t getByte(uint16_t addr)
	{
		return mem[addr & (size - 1)];
	}
	void setByte(uint16_t addr, uint8_t byte)
	{
		mem[addr & (size - 1)] = byte;
	}
	unsigned getSize()
	{
		return size;
	}
	uint8_t *getAddr(int offset)
	{
		return mem + offset;
	}
};
class MapperAscii8 : public RPMP {
private:
	static const unsigned BANK_SIZE = 0x2000;
	static const unsigned BANK_MASK = (BANK_SIZE-1);
	static const unsigned NUM_BANKS = (0x10000 / BANK_SIZE);
	uint8_t * page8[8] = {0, 0, 0, 0, 0, 0, 0, 0};
	const uint8_t sramEnableBit;
	const uint8_t sramPages;
	uint8_t sramEnabled;
	uint8_t sramBlock[NUM_BANKS];
	SRAM *sram;
	void setUnmapped(int i)
	{
		page8[i] = (uint8_t *)0;
	}
	void setRom(int i, int j)
	{
		page8[i] = &ROM[j << 13];
	}
	void setBank(int i, uint8_t *addr)
	{
		page8[i] = addr;
	}
public:
	enum SubType { ASCII8_8, KOEI_8, KOEI_32, WIZARDRY, ASCII8_2, ASCII8_32 };
	MapperAscii8(uint8_t *rom, int size, SubType subType) 
		: sramEnableBit((subType == WIZARDRY) ? 0x80 : size / BANK_SIZE)
	    , sramPages(((subType == KOEI_8) || (subType == KOEI_32)) ? 0x34 : 0x30)
	{
		unsigned sramsize = (subType == KOEI_32 || subType == ASCII8_32) ? 0x8000  // 32kB
	              : (subType == ASCII8_2) ? 0x0800  //  2kB
	                                      : 0x2000; //  8kB
		this->size = size;
		this->sram = new SRAM(sramsize);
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
	bool memRange(uint16_t address)
	{
		this->addr = address;
		return(address >= 0x4000 && address < 0xc000);
	}
	uint8_t getMemByte()
	{
		uint8_t bank = addr / BANK_SIZE;
		if ((1 << bank) & sramEnabled) {
			// read from SRAM (possibly mirror)
			uint16_t saddr = (sramBlock[bank] * BANK_SIZE)
					+ (addr & (sram->getSize() - 1) & BANK_MASK);
			return sram->getByte(saddr);
		} else {
			//printf("page=%d,%04x\n", addr >> 13, page8[addr >> 13]);
			if (page8[bank] != 0)
				return *(page8[bank] + (addr & BANK_MASK));
			return 0xff;
		}
	}
	void setMemByte(uint8_t byte)
	{
		if ((0x6000 <= addr) && (addr < 0x8000)) {
			// bank switching
			uint8_t region = ((addr >> 11) & 3) + 2;
			if (byte & sramEnableBit) {
				unsigned numBlocks = (sram->getSize() + BANK_MASK) / BANK_SIZE; // round up;
				sramEnabled |= (1 << region) & sramPages;
				sramBlock[region] = byte & (numBlocks - 1);
				//setBank(region, sram->getAddr(sramBlock[region] * BANK_SIZE));
				//printf("setBank:%d\n", region);
			} else {
				sramEnabled &= ~(1 << region);
				//printf("setRom:%d,%d\n", region, byte);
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

