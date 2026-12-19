//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// DSK2ROM - Disk Image file to ROM (KonamiSCC mapper)
//-----------------------------------------------------------------------------------------------

class DSK2ROM : public MapperKonami5 {
private:
    uint16_t sectors;
    const char *dsk2rom =
    #include "dsk2rom.b"        
    ;
public:
	void makerun()
	{
		this->ROM[0] = 0;
	}
    DSK2ROM(uint8_t *rom, int size) : MapperKonami5(rom, size)
    {
        int length = sizeof(dsk2rom)-1;
        this->ROM = (uint8_t *) malloc(size+length);//new (uint8_t [size + length]);
        memcpy(ROM, dsk2rom, length);
        memcpy(ROM+length, rom, size);
        this->size = length + size;
    };
	bool memRange(uint16_t address) override
	{
		this->addr = address;
		if (addr > 0x3fff && addr < 0xc000)
			return true;
		return false;
	} 
	void setMemByte(uint8_t byte) override
    {
        if (addr == 0x7f0d)
        {
            sectors = byte;
        } else if (addr == 0x7f0e)
        {
            sectors = (byte << 8) + (sectors & 0xff);
            printf("sectors:%d\n", sectors);
        }
        else
            MapperKonami5::setMemByte(byte);
    }
};
