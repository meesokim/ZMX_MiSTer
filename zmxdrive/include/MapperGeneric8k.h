//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// MapperGeneric8k- Generic 8K Mapper
//-----------------------------------------------------------------------------------------------
class MapperGeneric8k : public RPMP {
private:
	int page4[8] = {0, 0, 0, 1<<13, 2<<13, 3<<13, 0, 0};
	int numBanks = 0;
public:
	MapperGeneric8k(uint8_t *rom, int size)
	{
		this->ROM = rom;
		this->size = size;
		numBanks = size/0x2000;
	};
	bool memRange(uint16_t addr) override
	{
		this->addr = addr;
		return (addr > 0x3fff && addr < 0xc000);
	}
	uint8_t getMemByte() override
	{
		return ROM[page4[(addr & 0xe000) >> 13] | (addr & 0x1fff)];
	}
	void setMemByte(uint8_t value) override
	{
		page4[(addr & 0xe000) >> 13] = (value % numBanks) << 13;
	}
}; 

class MapperGeneric16k : public RPMP {
private:
	static const int PAGESIZE = 0x4000;
	int page2[8] = {-1, 0, 1, -1};
	int numBanks = 0;
public:
	MapperGeneric16k(uint8_t *rom, int size) 
	{
		this->ROM = rom;
		this->size = size;
		numBanks = size/PAGESIZE;
	};
	bool memRange(uint16_t addr) override
	{
		this->addr = addr;
		return (addr > 0x3fff && addr < 0xc000);
	}
	uint8_t getMemByte() override
	{
		int page = page2[(addr & 0xe000) >> 14];
		if (page > -1)
			return ROM[(page << 14) | (addr & (PAGESIZE-1))];
		return 0xff;
	}
	void setMemByte(uint8_t value) override
	{
		page2[(addr & 0xe000) >> 14] = value;
	}
}; 

class MapperMSXWrite : public RPMP {
private:
	static const int PAGESIZE = 0x4000;
	int page4[4] = {-1, 0, 0, -1};
	int numBanks = 0;
public:
	MapperMSXWrite(uint8_t *rom, int size)
	{
		this->ROM = rom;
		this->size = size;
		numBanks = size/PAGESIZE;
	};
	uint8_t getMemByte() override
	{
		int page = page4[(addr & 0xe000) >> 14];
		if (page > -1)
			return ROM[(page << 14) | (addr & (PAGESIZE-1))];
		return 0xff;
	}
	void setMemByte(uint8_t value) override
	{
		if (((0x6000 <= addr) && (addr < 0x7800) && !(addr & 0x0800)) ||
			(addr == 0x6FFF) || (addr == 0x7FFF)) {
			uint8_t region = ((addr >> 12) & 1) + 1;
			page4[region] = value;
		}
	}
}; 