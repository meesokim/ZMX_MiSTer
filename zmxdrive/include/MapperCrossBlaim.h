//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// MapperCrossBlaim - MapperCrossBlaim ROM pack 
//-----------------------------------------------------------------------------------------------
class MapperCrossBlaim : public RPMP
{
    int page[4];
    int p;
public:
	MapperCrossBlaim(uint8_t *rom, uint32_t size)
	{
		ROM = rom;
		this->size = size;
        page[0] = page[2] = page[3] = 1;	
        page[1] = 0;
	}		
	bool memRange(uint16_t address) override
	{
		this->addr = address;
        p = addr >> 14;
		return true;
	}
	uint8_t getMemByte() override
	{
        if (page[p] >= 0)
    		return ROM[(page[p] << 14) | (addr & 0x3fff)];
        return 0xff;
	}	
    void setMemByte(uint8_t byte) override
    {
        switch (byte & 3)
        {
            case 0:
            case 1:
                page[0] = page[2] = page[3] = 1;
                page[1] = 0;
                break;
            case 2:
                page[0] = page[3] = -1;
                page[1] = 0;
                page[2] = 2;
                break;
            case 3:
                page[0] = page[3] = -1;
                page[1] = 0;
                page[2] = 3;
        }
    }
};
