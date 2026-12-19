//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// MapperGameMaster2 - Game Master 2 Mapper
//-----------------------------------------------------------------------------------------------
class MapperGameMaster2 : public RPMP {
private:
	uint8_t *page8[8];
//	unsigned char SRAM[0x2000];
	uint8_t *sram;
	int sramModified = 	0;
	bool sramEnabled = false;
public:
	MapperGameMaster2(unsigned char *rom, int size){
		this->ROM = rom;
		this->size = size;
		this->sram = new uint8_t[0x2000];
		for(int i=0; i < 8; i++)
			page8[i] = &ROM[i * 0x1000];
	};
	bool memRange(uint16_t addr) override
	{
		this->addr = addr;
		return (addr > 0x3fff && addr < 0xc000);		
	}
	unsigned char getMemByte() override
	{
		uint16_t paddr = (addr - 0x4000);
		return *(page8[(paddr >> 12)] + (paddr & 0xfff));
	}
	void setBank(uint8_t region, uint8_t *addr)
	{
		page8[region] = addr;
	}
	void setRom(uint8_t region, uint8_t page)
	{
		page8[region] = &ROM[page*0x1000];
	}	
	void setMemByte(unsigned char value) override
	{
		uint16_t sramOffset = 0;
		if ((0x6000 <= addr) && (addr < 0xB000)) {
			if (!(addr & 0x1000)) {
				uint8_t region = addr >> 12; // 0x6, 0x8 or 0xA
				if (region == 0x0A) {
					sramEnabled = (value & 0x10) != 0;
				}
				if (value & 0x10) {
					// switch SRAM
					sramOffset = (value & 0x20) ? 0x1000: 0x0000;
					setBank(region,     &(sram[sramOffset]));
					setBank(region + 1, &(sram[sramOffset]));
				} else {
					// switch ROM
					setRom(region,     2 * (value & 0x0F));
					setRom(region + 1, 2 * (value & 0x0F) + 1);
				}
			}
		} else if ((0xB000 <= addr) && (addr < 0xC000)) {
			// write SRAM
			if (sramEnabled) {
				sram[sramOffset | (addr & 0x0FFF)] = value;
			}
		}
	}
};