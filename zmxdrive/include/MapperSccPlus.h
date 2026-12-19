//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// MapperKonami5 - KONAMI-SCC Mapper
//-----------------------------------------------------------------------------------------------

class MapperSccPlus : public RPMP {
private:
	int page4[8];// = {0, 0, 0, 0x2000, 0x4000, 0x6000, 0, 0};
	int banks = 0;
	SCC2 scc;
public:
	MapperSccPlus(uint8_t *rom, int size) 
	{
		scc.sccReset();
		scc.sccEnable(true);
		scc.setSccMode(true);
		scc.setVolume(volume);		
		page4[2] = 0x0;
		page4[3] = 0x2000;
		page4[4] = 0x4000;
		page4[5] = 0x6000;
		this->ROM = rom;
		this->banks = (size >> 13) - 1;
		printf("banks=%d\n", banks);
		this->size = size;
	};
	bool memRange(uint16_t address) override
	{
		this->addr = address;
		return (addr >= 0x3fff && addr < 0xc000);
	}
	uint8_t getMemByte() override
	{
		if (scc.sccEnabled() && addr >= 0xb800 && addr < 0xc000)
			return scc.sccRead(addr);
		return ROM[page4[((addr & 0xe000) >> 13)]  | (addr & 0x1fff)];
	} 
	void setMemByte(uint8_t byte) override
	{		
		if (scc.sccEnabled() && (0xb800 <= addr) && (addr < 0xc000)) {
			// write to SCC
			scc.sccWrite(addr, byte);
			return;
		}
		if ((addr & 0xF800) == 0x9000) {
			// SCC enable/disable
			bool enable = ((byte & 0x3F) == 0x3F);
			scc.sccEnable(enable);
//			printf("scc enabled:%s\n", enable? "true" : "false");
		}
		if ((addr & 0x1800) == 0x1000) {
			// page selection
			int region = (addr) >> 13;
			int bank = (byte > banks ? banks : byte);
			page4[region] = bank << 13;
			printf("addr=%04x,region=%d,bank=%d,banks=%d,value=%d\n", addr, region, bank, banks, byte);
		}
	}
	bool sndEnabled() override
	{
		return scc.notMute();
	}
	int getWave() override
	{
		return scc.getWave();
	}
	// void setVolume(float vol) override
	// {
	// 	scc.setVolume(vol);
	// }
};