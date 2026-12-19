//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// MapperKonami4 - KONAMI Mapper
//-----------------------------------------------------------------------------------------------
class MapperKonami4 : public RPMP {
private:
	int page4[8] = {-1, -1, 0, 1, 2, 3, -1, -1};
	int numBanks = 0;
	int bank2Offset, bank3Offset, bank4Offset;
public:
	MapperKonami4(uint8_t *rom, int size)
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
		uint16_t page = page4[(addr >> 13)];
		if (page > -1)
			return ROM[(page << 13) | (addr & 0x1fff)];
		return 0xff;
	}
	void setMemByte(uint8_t value) override
	{
		if (addr >= 0x6000 && addr < 0xc000)	
			page4[addr >> 13] = value;
	}
}; 
