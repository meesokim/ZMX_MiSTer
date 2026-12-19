class MapperRAM : public RPMP {
private:
	int page[4];
	int size;
	unsigned char readx;
public:
	unsigned char *RAM;
	MapperRAM(int size) 
	{
		this->RAM = (unsigned char *) malloc(size);
		memset(RAM, 0x0, size);
		page[0] = 3;
		page[1] = 2;
		page[2] = 1;
		page[3] = 0;
		this->size = size;
		readx = 0xff & ~((size >> 14) - 1);
		install();
	}
	bool memRange(uint16_t addr) override
	{
		this->addr = addr;
		return true;
	}
	int getAddress(unsigned short addr)
	{
		return  (page[addr >> 14] << 14) | (addr & 0x3fff);
	}
	uint8_t getMemByte() override
	{
		int raddr = getAddress(addr);
		return raddr < size ? RAM[raddr] : 0xff;
	}
	void setMemByte(unsigned char byte) override
	{
		int raddr = getAddress(addr);
		if (raddr < size)
			RAM[raddr] = byte;
	}
	void setIoByte(uint8_t port, uint8_t byte) override
	{
		// printf("page[%d]=%02x\n", a, byte);
		if (port >= 0xfc)
		{
			page[(port & 0xff) - 0xfc] = byte;
		}
	}
	unsigned char getIoByte(uint16_t port) override
	{
		unsigned char a = port - 0xfc;
		if (port >= 0xfc)
			return page[a] | readx;
		return 0xff;
	}
	void install() override
	{
		for(int i=0xfc; i <= 0xff; i++) 
		{
			setOutputPort(i);
//			setInputPort(i);
		}
	}
	void uninstall() override
	{
		for(int i=0xfc; i <= 0xff; i++) 
		{
			removeOutputPort(i);
			removeInputPort(i);
		}		
	}
};

class MapperRAMex : public MapperRAM 
{
private:
	int slot;
	int subslot;
	int subpage[4];
	int mainpage[4];
	int raddr;
	int size;
	int pg;
	int value;
public:
	MapperRAMex(int size, int slot, int subslot) : MapperRAM(size)
	{
		this->size = size;
		this->slot = slot;
		this->subslot = subslot;
		setOutputPort(0xa8);
		// setPeekAddress(0xffff);
	}
	bool range(uint32_t g)
	{
#if defined(RASPPI)		
		if (g & MREQ)
			return false;
#endif
		this->addr = g;
		int pg = (addr >> 14);
		if (slot == mainpage[pg])
		{
			if (addr == 0xffff)
				return true;
			else if ((subslot == subpage[pg]) && ((raddr = getAddress(addr)) > 0xffff))
				return true;
		}
		return false;
		// ((slot == mainpage[pg]) && (subslot == subpage[pg]) && ((raddr = getAddress(addr)) > 0xffff));
	}
	// bool memRange(uint16_t addr) override
	// {
	// 	this->addr = addr;
	// 	int pg = (addr >> 14);
	// 	return ((slot == mainpage[pg]) && (subslot == subpage[pg]) && ((raddr = getAddress(addr)) > 0xffff)));
	// }	
	uint8_t getMemByte() override
	{
		return RAM[raddr];
	}
	void setMemByte(uint8_t value) override
	{
		RAM[raddr] = value;
	}
	void setIoByte(uint8_t port, uint8_t value) override
	{
		if (port == 0xa8)
		{
			for(int i = 0; i < 4; i++)
			{
				mainpage[i] = (value >> (i << 1)) & 3;
			}	
		}
		else
			MapperRAM::setIoByte(port, value);
	}
	void peekMemByte(uint8_t value) override
	{
		if (this->value != value)
		{
			for(int i = 0; i < 4; i++)
			{
				subpage[i] = (value >> (i << 1)) & 3;
			}
			this->value = value;
//			printf("%02x\n", value);			
		}
	}
};