//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// SimpleROM - Kilo ROM pack 
//-----------------------------------------------------------------------------------------------
#if !defined(SIMPLE_ROM)
#define SIMPLE_ROM
class MapperMirrored : public RPMP
{
	uint16_t wrap_addr = 0;
public:
	MapperMirrored(uint8_t *rom, uint32_t size)
	{
//		if (size == 0x10000)
		{
			ROM = rom;
			this->size = size;
			printf("mirrored -> normal: %d(%04x)\n", this->size, this->size);
		}			
	}
	bool memRange(uint16_t addr) override
	{
		this->addr = addr;
		return true;
	}		
	uint8_t getMemByte() override
	{
		uint8_t value;
		if (size == 0xc000)
			value = addr < size ? ROM[addr] : 0xff;
		else if (size == 0x8000)
			value = ROM[addr % size];
		else
			value = ROM[addr & (size - 1)];
//		printf("%04x:%02x\n", addr, value);
		return value;
	}

};

class SimpleROM : public RPMP
{
	uint16_t start = 0;
	uint16_t range0 = 0x4000;
	uint16_t range1 = 0x8000;
public:
	SimpleROM(uint8_t *rom, uint32_t size, bool autoexec = false)
	{
		ROM = rom;
		uint16_t *addrs = (uint16_t *)rom;
		this->size = size;
		start = rom[3] << 8 | rom[2];
		int start1 = rom[9] << 8 | rom[8];
		for(int i = 0; i < 16; i++)
			printf("%02x ", rom[i]);
		printf("\n");
		printf("start=%04x (%04x)\n", start, size);
		if (size <= 0x4000)
		{
			if (start == 0 && start1)
				start = start1;
			if (start > range1) {
				range0 += 0x4000;
				range1 = range0 + size;
			}
		}
		else
		{
			if (size > 0x4000)
				range1 = 0xc000;
		}
		if (autoexec && size < 0x10000)
		{
			if (start >= (range0+0x10) && (addrs[1] != 0) && addrs[7] == 0)
			{
				setAutoStart();
			} 
			else
			{
				if (addrs[1] == 0 && addrs[4] > range0 && addrs[4] < range1 )
				{
//					addrs[1] = addrs[4];
//					setAutoStart();
				}
			}
		} 
		printf("range: 0x%04x ~ 0x%04x (%d),(%d)\n", range0, range1, size, autoexec);
		printf("start: 0x%04x 0x%02x\n", start, (start & 0xff));
	}
	void setAutoStart()
	{
		ROM[15] = 'A';
		ROM[14] = 'B';
		printf("autostart enabled\n");
	}		
	bool memRange(uint16_t address) override
	{
		this->addr = address;
		if (size > 0x8000)
			return true;
		if (address >= range0 && address < range1)
		{
			return true;
		}
		return false;
	}
	uint8_t getMemByte() override
	{
		if (size == 0x10000)
			return ROM[addr];
		else if (size <= 0x4000)
			return ROM[addr & 0x3fff];
		return ROM[addr - 0x4000];
	}	
};
#endif