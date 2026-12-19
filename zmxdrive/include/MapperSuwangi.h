//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// SuperSwangi - Game Master 2 Mapper
//-----------------------------------------------------------------------------------------------

class MapperSuperSwangi : public RPMP {
public:
	int size;
	int offset;
	int numBanks;
	MapperSuperSwangi(unsigned char *rom, int size)
	{
		this->ROM = rom;
		this->size = size;
		offset = - 0x8000;
		numBanks = size / 0x4000;
	}
	bool memRange(uint16_t addr) override
	{
		this->addr = addr;
		return (addr > 0x3fff && addr < 0xc000);
	}
	unsigned char getMemByte() override
	{
		return (addr < 0x8000 ? ROM[addr - 0x4000] : ROM[offset + addr]);
	}
	void setMemByte(unsigned char byte) override
	{
		if (addr == 0x8000)
			offset = (((byte >> 1) % numBanks) << 14) - 0x8000;
	};
};