//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// DOS2ROM - DOS2 ROM
//-----------------------------------------------------------------------------------------------
class DOS2ROM : public RPMP {
public:
	int size;
	int offset;
	DOS2ROM(unsigned char *rom, int size)
	{
		this->ROM = rom;
		this->size = size;
		offset = - 0x4000; 
	}
	bool memRange(uint16_t addr) override
	{
		this->addr = addr;
		return true;
	}
	unsigned char getMemByte() override
	{
		if (addr >= 0x4000 && addr < 0x8000)
			return ROM[offset + addr];
		else
			return 0xff;
	}
	void setMemByte(unsigned char byte) override
	{
		if (addr == 0x7fee)
		{
			offset = ((byte & 3) << 14) - 0x4000;
			printf("offset:%d\n", byte);
		}
	};
};

