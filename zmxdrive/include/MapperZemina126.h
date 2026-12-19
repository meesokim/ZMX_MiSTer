//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// MapperZemina80 - Korean 126-in-1
/*
126-in-1
This Korean ROM cartridge is a 2048Kb ROM with a lot of games on it.

Since the size of the mapper is 16Kb, the memory banks are:

	Bank 1: 4000h - 7FFFh
	Bank 2: 8000h - BFFFh
And the address to change banks:

	Bank 1: 4000h
	Bank 2: 4001h
This information comes from the emulator sources which already have the mapper emulated and the contents of the ROM image. 
It hasn't been verified with any original version.
*/
//-----------------------------------------------------------------------------------------------
class MapperZemina126 : public RPMP {
private:
	int numBanks;
	int bank[2];
public:
	MapperZemina126(unsigned char *rom, int size)
	{
		this->ROM = rom;
		this->size = size;
		numBanks = (size/16384);
		bank[0] = 0;
		bank[1] = 0x4000;
	};
	bool memRange(uint16_t addr) override
	{
		this->addr = addr;
		return (addr > 0x3fff && addr < 0xc000);
	}
	unsigned char getMemByte() override
	{
		return ROM[bank[((addr & 0xd000) >> 14)-1] + (addr & 0x3fff)];
	}
	void setMemByte(unsigned char byte) override
	{
		if (addr == 0x4000)
			bank[0] = ((byte % numBanks) << 14);
		if (addr == 0x4001)
			bank[1] = ((byte % numBanks) << 14);
	}
};