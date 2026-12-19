//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// MapperZemina80 - Korean 64-in-1 and 80-in-1
/*
64-in-1 and 80-in-1
This Korean ROM cartridge is a 512Kb ROM with a lot of games on it.

Since the size of the mapper is 8Kb, the memory banks are:

	Bank 1: 4000h - 5FFFh
	Bank 2: 6000h - 7FFFh
	Bank 3: 8000h - 9FFFh
	Bank 4: A000h - BFFFh
And the address to change banks:

	Bank 1: 4000h
	Bank 2: 4001h
	Bank 3: 4002h
	Bank 4: 4003h
This information comes from the emulator sources which already have the mapper emulated and the contents of the ROM image. 
It hasn't been verified with any original version.
*/
//-----------------------------------------------------------------------------------------------
class MapperZemina80 : public RPMP {
private:
	int numBanks;
	int bank[4];
public:
	MapperZemina80(unsigned char *rom, int size)
	{
		this->ROM = rom;
		this->size = size;
		numBanks = (size/8192);
		bank[0] = bank[1] = bank[2] = bank[3] = 0;
	};
	bool memRange(uint16_t addr) override
	{
		this->addr = addr;
		return (addr > 0x3fff && addr < 0xc000);
	}
	unsigned char getMemByte() override
	{
		return ROM[bank[((addr & 0xe000) >> 13) - 2] + (addr & 0x1fff)];
	}
	void setMemByte(unsigned char byte) override
	{
		if ((addr & 0xfffc) == 0x4000)
		{
			bank[addr & 0x3] = ((byte % numBanks) << 13);
		}			
	}
};
