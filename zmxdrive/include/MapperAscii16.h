//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// MapperAscii16 - ASCII16 Mapper
//-----------------------------------------------------------------------------------------------

class MapperAscii16k : public RPMP
{
private:
	const static int PAGESIZE = 0x4000;
public:
	unsigned page4[4];
	void setUnmapped(int i)
	{
		page4[i] = -1;
	}
	void setRom(int i, int j)
	{
		page4[i] = j << 14;
	}
	MapperAscii16k(uint8_t *rom, int size) 
	{
		this->ROM = rom;
		this->size = size;
		reset();
	}		
	void reset()
	{
		setUnmapped(0);
		setRom(1, 0);
		setRom(2, 0);
		setUnmapped(3);		
	}
	bool memRange(uint16_t address) override
	{
		this->addr = address;
		return (addr > 0x3fff && addr < 0xc000);
	}
	uint8_t getMemByte() override
	{
		return ROM[page4[(addr >> 14)] | (addr & 0x3fff)];
	}
	void setMemByte(uint8_t byte) override
	{	
		if ((0x6000 <= addr) && (addr < 0x7800) && !(addr & 0x0800)) {
			uint8_t region = ((addr >> 12) & 1) + 1;
			setRom(region, byte);
		}
	}
};

class MapperAscii16k_2 : public RPMP 
{
private:
	volatile int page4[4];
	SRAM *sram;
	volatile uint8_t sramEnabled;	
	void setUnmapped(int i)
	{
		page4[i & 3] = -1;
	}
	void setRom(int i, int j)
	{
		page4[i & 3] = j << 14;
	}
public:
	MapperAscii16k_2(uint8_t *rom, int size) {
		this->ROM = rom;
		this->size = size;
		sramEnabled = 0;
		this->sram = new SRAM(0x800);
		printf("sram size=%d\n", sram->getSize());
		// fflush(stdout);
		reset();
	};
	void reset()
	{
		setUnmapped(0);
		setRom(1, 0);
		setRom(2, 0);
		setUnmapped(3);		
	}
	bool memRange(uint16_t address) override
	{
		this->addr = address;
		return (addr > 0x3fff && addr < 0xc000);
	}		
	uint8_t getMemByte() override
	{
		if ((1 << (addr >> 14)) & sramEnabled) 
		{
			return sram->getByte(addr);
		}
		if (page4[(addr >> 14)] >= 0)
			return ROM[page4[(addr >> 14)] | (addr & 0x3fff)];
		return 0xff;
	}
	void setMemByte(uint8_t value) override
	{
		if ((0x6000 <= addr) && (addr < 0x7800) && !(addr & 0x0800)) {
			// bank switch
			uint8_t region = ((addr >> 12) & 1) + 1;
			if (value == 0x10) {
				// SRAM block
				sramEnabled |= (1 << region);
			} else {
				// ROM block
				setRom(region, value);
				sramEnabled &= ~(1 << region);
			}
		} else {
			// write sram
			if ((1 << (addr >> 14)) & sramEnabled & 0x04) {
				sram->setByte(addr, value);
			}
		}
	}
};
