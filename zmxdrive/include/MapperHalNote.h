//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// MapperHalNote - HalNote Mapper
//-----------------------------------------------------------------------------------------------

class MapperHalNote : public RPMP {
public:
	int size;
	int offset;
	int numBanks;
	int banks[4];
	int subBanks[2];
	int sramEnabled;
	int subBankEnabled;
	unsigned char SRAM[16384];
	MapperHalNote(unsigned char *rom, int size)
	{
		this->ROM = rom;
		this->size = size;
		offset = - 0x8000;
		numBanks = size / 16384;
		banks[0] = -0x4000;
		banks[1] = -0x6000;
		banks[2] = -0x8000;
		banks[3] = -0xa000;
		subBanks[0] = 0x80000-0x7000;
		subBanks[1] = 0x80000-0x7800;
	}
	bool memRange(uint16_t addr) override
	{
		this->addr = addr;
		return (addr < 0xc000);
	}
	unsigned char getMemByte() override
	{
		switch(addr & 0xe000)
		{
			// SRAM
			case 0x0000:
			case 0x2000:
				return sramEnabled ? SRAM[addr] : 0xff;
			case 0x4000:
				return ROM[banks[0] + addr];
			case 0x6000:
				// SubBanks
				if (addr > 0x7000 && subBankEnabled)
					return ROM[(addr < 0x7800 ? subBanks[0] : subBanks[1]) + addr];
				return ROM[banks[1] + addr];
			case 0x8000:
				return ROM[banks[2] + addr];
			case 0xa000:
				return ROM[banks[3] + addr];
			default:
				return 0xff;
		}
		return 0xff;
	}
	void setMemByte(unsigned char byte) override
	{
		switch (addr) 
		{
			case 0x4fff:
				banks[0] = ((byte & 0x7f) << 13) - 0x4000;
				sramEnabled = (byte & 0x80) != 0;
				break;
			case 0x6fff:
				banks[1] = ((byte & 0x7f) << 13) - 0x6000;
				sramEnabled = (byte & 0x80) != 0;
				break;
			case 0x8fff:
				banks[2] = ((byte & 0x7f) << 13) - 0x8000;
				break;
			case 0xafff:
				banks[2] = ((byte & 0x7f) << 13) - 0xa000;
				break;
			case 0x77ff:
				subBanks[0] = (byte << 11) - 0x7000 + 0x80000;
				break;
			case 0x7fff:
				subBanks[1] = (byte << 11) - 0x7800 + 0x80000;
				break;
		};
	};
};