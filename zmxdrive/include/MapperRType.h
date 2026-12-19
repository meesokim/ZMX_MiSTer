//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// MapperRType - Special Mapper for R-Type
/*
This is a 3 megabit ROM cartridge. 
It's pretty weird actually, as all the data would easily fit into 2 megabit. 
A lot of pages are identical. I'm not sure the top 1 megabit is ever used...

Anyway, it's a 16Kb type mapper:

	Bank 1: 4000h - 7FFFh
	Bank 2: 8000h - BFFFh
And the address to change banks:

	Bank 1: Fixed at 0Fh or 17h
	Bank 2: 7000h - 7FFFh (7000h and 7800h used)
Addresses 6000h and 6800h are used somewhere in the code of the game, but this perticulair bit of code is never executed. 
These addresses don't seem to have effect on anything.

So the value you write selects a 16Kb page. 
Bit 4 selects the ROM chip. If bit 4 is low, bits 0 - 3 select a page. 
If bit 4 is high, bits 0 - 2 select a page from the other ROM chip.

But that's not all: page 0 of both ROM chips do not contain the entry code (with AB 'n stuff) of the game. 
Only the last page of both ROM chips contain the AB code (0Fh and 17h). These pages are identical. 
So there's a problem: what is the beginning of the ROM and what is the end? Which one of the two ROM chips comes first?
*/
//-----------------------------------------------------------------------------------------------
class MapperRType : public RPMP {
public:
	int size;
	int bank2Offset;
	MapperRType(unsigned char *rom, int size)
	{
		this->ROM = rom;
		this->size = size;
		bank2Offset = - 0x8000; 
	}
	bool memRange(uint16_t addr) override
	{
		this->addr = addr;
		return (addr > 0x3fff && addr < 0xc000);		
	}
	unsigned char getMemByte() override
	{
        return (addr < 0x8000 ? ROM[0x38000 + addr] : ROM[bank2Offset + addr]);
	}
	void setMemByte(unsigned char byte) override
	{
        if (addr >= 0x7000 && addr < 0x8000)
            bank2Offset = ((byte % 24) << 14) - 0x8000;
	};
};
