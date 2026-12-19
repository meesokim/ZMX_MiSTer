class MapperPAC : public RPMP {
private:
	unsigned char SRAM[0x2000];
	int sramActive = 0;
	int sramModified = 0;
public:
	MapperPAC();
	bool memRange(uint16_t addr) override
	{
		this->addr = addr;
		return (addr > 0x3fff && addr < 0x6000);
	}
	unsigned char getMemByte() override 
	{
        if (sramActive && addr >= 0x4000 && addr <= 0x5fff)
            return SRAM[addr - 0x4000];
        return 0xff; 		
	}
	void setMemByte(unsigned char byte) override
	{
        if (addr == 0x5ffe || addr == 0x5fff) {
            SRAM[addr - 0x4000] = byte;
            sramActive = SRAM[0x1ffe] == 0x4d && SRAM[0x1fff] == 0x69;
            return;
        }
        // SRAM write
        if (sramActive && addr >= 0x4000 && addr <= 0x5ffd) {
            SRAM[addr - 0x4000] = byte;
            if (!sramModified) {
                sramModified = true;
            }
        } 		
	}
};

