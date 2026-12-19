//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// MapperKonami5 - KONAMI-SCC Mapper
//-----------------------------------------------------------------------------------------------

#define MSX_HZ 3579545
#define SAMPLE_RATE 44100
#define SOUND_SAMPLE_RATE SAMPLE_RATE
class SCC2 {
private:
	bool en = false;
    struct ModeReg {
		unsigned int bank1 : 1;
		unsigned int bank2 : 1;
		unsigned int bank3 : 1;
		unsigned int none  : 1;
		unsigned int momory_mode : 1;
		unsigned int sound_mode : 1;
		unsigned int padding : 2;
	};
	union mode_u {
		ModeReg mode;
		uint8_t data;
	};
	struct scc1 {
		int8_t wave[4][32];
		uint16_t freq[5];
		uint8_t vol[5];
		uint8_t onoff;
		uint8_t none[0x50];
		uint8_t test[0x10];
	};
	struct scc2 {
		int8_t wave[5][32];
		uint16_t freq[5];
		uint8_t vol[5];
		uint8_t onoff;
		uint8_t none[0x20];
		uint8_t test[0x10];
		uint8_t none2[0x10];
	};
	union scc_u {
		scc1 scc;
		scc2 sccp;
		int8_t d8[0x100];
	};
	scc_u data;
	int sccTime = 0;
	int count = 0;
	float amp = 1.0f;
public:
	mode_u sccmode;
	int offsetReg;
	int mapperReg;
	SCC2() {
	}
	void sccReset()
	{
		memset(data.d8, 4*32+10, 0x100);
		sccmode.data = 0;
		data.scc.onoff = 0;
		sccTime = 0;
		en = false;
	}
	void sccMode(uint8_t byte)
	{
		sccmode.data = byte;
	}
	uint8_t sccMode()
	{
		return sccmode.data;
	}
	void sccEnable(bool b)
	{
		en = b;
//		printf("scc enable:%s\n", b ? "true" : "false");
	}
	bool notMute()
	{
		return (data.scc.onoff & 0x1f);
	}
	bool sccEnabled()
	{
		return en;
	}
	void setSccMode(bool v)
	{
		sccmode.mode.sound_mode = v;
	}
	uint8_t sccRead(uint8_t addr0)
	{
		if (addr0 >= 0x90 && addr0 < 0xa0)
			return data.d8[addr0 - 0x10];
		else if (addr0 >= 0xa0 && addr0 < 0xe0)
			return 0xff;
		return data.d8[addr0];
	}
	void sccWrite(uint8_t addr0, uint8_t byte)
	{
		data.d8[addr0] = byte;
	}
	void setVolume(float amp)
	{
		this->amp = amp <= 0 ? 1.0f : amp;
		printf("scc volume: %f\n", amp);
	}
	int getWave()
	{
		int wav = 0;
		sccTime++;
		if (sccmode.mode.sound_mode == 0)
		{
			if (data.scc.onoff & 0x1f)
			{
				for(int c=0;c < 5;c++)
				{
					if (data.scc.onoff & (1 << c))
					{
						int freq = (data.scc.freq[c] & 0xfff)+1;
						int tone = (sccTime) * MSX_HZ / freq / (SOUND_SAMPLE_RATE);
						int val = data.scc.wave[c%4][(tone & 0x1f)];
						int vol = (data.scc.vol[c] & 0x0f);
						wav += (val * vol);
					};
				}
			}
		}
		else
		{
			if (data.sccp.onoff & 0x1f)
			{
				for(int c=0;c < 5;c++)
				{
					if (data.sccp.onoff & (1 << c))
					{
						int freq = ((uint16_t)(data.sccp.freq[c] & 0xfff)+1);
						int tone =  (float)sccTime * MSX_HZ / freq / (SOUND_SAMPLE_RATE);
						int val = data.sccp.wave[c][((int)tone) & 0x1f];
						int vol = (data.sccp.vol[c] & 0x0f);
						wav += (val * vol);
					};
				}
			}
		}
		return int(wav * amp);
	}
};
#define QUEUELEN 2048
class MapperKonami5 : public RPMP {
private:
	int page4[8];// = {0, 0, 0, 0x2000, 0x4000, 0x6000, 0, 0};
	int banks = 0;
	SCC2 scc;
public:
	MapperKonami5(uint8_t *rom, int size) 
	{
		scc.sccReset();
		// printf("Konami scc volume:%f\n", volume);
		scc.setVolume(volume);
		page4[2] = 0;
		page4[3] = 0x2000;
		page4[4] = 0x4000;
		page4[5] = 0x6000;
		this->ROM = rom;
		this->banks = size >> 13;
		this->size = size;
	};
	bool memRange(uint16_t address) override
	{
		this->addr = address;
		return (addr >= 0x3fff && addr < 0xc000);
	}
	uint8_t getMemByte() override
	{
		if (scc.sccEnabled() && addr >= 0x9800 && addr < 0xa000)
			return scc.sccRead(addr);
		return ROM[page4[((addr & 0xe000) >> 13)]  | (addr & 0x1fff)];
	} 
	void setMemByte(uint8_t byte) override
	{
		if ((addr < 0x5000) || (addr >= 0xC000)) {
			return;
		}	
		if (scc.sccEnabled() && (0x9800 <= addr) && (addr < 0xA000)) {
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
			page4[addr >> 13] = (byte % banks) << 13;
//			printf("bank:%d\n", (byte % banks));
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

class DACSound {
public:
	DACSound()
	{

	}
	void writeDAC(uint8_t value)
	{

	}
	void dacReset()
	{

	}
};

class AMDFlash {
public:
	uint8_t read(uint16_t addr)
	{
		return 0xff;
	}
	void write(uint16_t addr, uint8_t value)
	{
	}
};

class MapperKonamiUltimateCollection : public RPMP {
private:
	int page4[4];// = {0, 0, 0, 0x2000, 0x4000, 0x6000, 0, 0};
	int banks = 0;	
	SCC2 scc;
	DACSound dac;
	AMDFlash flash;
	bool isKonamiSCCmode()         const { return (scc.mapperReg & 0x20) == 0; }
	bool isFlashRomWriteEnabled()  const { return (scc.mapperReg & 0x10) != 0; }
	bool isBank0Disabled()         const { return (scc.mapperReg & 0x08) != 0; }
	bool isMapperRegisterEnabled() const { return (scc.mapperReg & 0x04) == 0; }
	bool areBankRegsEnabled()      const { return (scc.mapperReg & 0x02) == 0; }	
public:
	MapperKonamiUltimateCollection(uint8_t *rom, int size)
	{
		this->ROM = rom;
		this->size = size;
		for (int bank = 0; bank < 4; ++bank) {
			page4[bank] = bank;
		}

	}
	void reset()
	{
		scc.sccReset();
		dac.dacReset();
	}
	bool memRange(uint16_t address) override
	{
		this->addr = address;
		return (addr >= 0x3fff && addr < 0xc000);
	}
	bool isSCCAccess()
	{
		if (scc.sccMode() & 0x10) 
			return false;
		if (addr & 0x0100) 
			return false;
		if (scc.sccMode() & 0x20)
			return  (page4[3] & 0x80) && (0xB800 <= addr) && (addr < 0xBFFE);
		return ((page4[2] & 0x3F) == 0x3F) && (0x9800 <= addr) && (addr < 0x9FFE);
	}
	uint16_t getFlashAddr(unsigned addr) const
	{
		uint16_t page8kB = (addr >> 13) - 2;
		if (page8kB >= 4) return (unsigned short)(-1); // outside [0x4000, 0xBFFF]

		uint8_t bank = page4[page8kB] + scc.offsetReg; // wrap at 8 bit
		return ((scc.mapperReg & 0xC0) << (21 - 6)) | (banks << 13) | (addr & 0x1FFF);
	}
	uint8_t getMemByte() override
	{
		if (isSCCAccess()) {
			return scc.sccRead(addr & 0xFF);
		}
		unsigned flashAddr = getFlashAddr(addr);
		return (flashAddr != (unsigned short)(-1)) ? flash.read(flashAddr) : 0xFF; // unmapped read
	} 
	void setMemByte(uint8_t byte) override
	{
		unsigned page8kB = (addr >> 13) - 2;
		if (page8kB >= 4) return; // outside [0x4000, 0xBFFF]

		// There are several overlapping functional regions in the address
		// space. A single write can trigger behaviour in multiple regions. In
		// other words there's no priority amongst the regions where a higher
		// priority region blocks the write from the lower priority regions.
		// This only goes for places where the flash is 'seen', so not for the
		// SCC registers

		if (isSCCAccess()) {
			scc.sccWrite(addr & 0xFF, byte);
			return; // write to SCC blocks write to other functions
		}

		// address is calculated before writes to other regions take effect
		unsigned flashAddr = getFlashAddr(addr);

		// Mapper and offset registers
		if (isMapperRegisterEnabled()) {
			if (addr == 0x7FFF) {
				scc.mapperReg = byte;
			} else if (addr == 0x7FFE) {
				scc.offsetReg = byte;
			}
		}
		// DAC
		if (isBank0Disabled() && (addr < 0x6000) && ((addr & 0x0010) == 0)) {
			dac.writeDAC(byte);
		}

		if (areBankRegsEnabled()) {
			// Bank-switching
			if (isKonamiSCCmode()) {
				// Konami-SCC
				if ((addr & 0x1800) == 0x1000) {
					// [0x5000,0x57FF] [0x7000,0x77FF]
					// [0x9000,0x97FF] [0xB000,0xB7FF]
					// Masking of the mapper bits is done on write
					page4[page8kB] = byte;
				}
			} else {
				// Konami
				if (isBank0Disabled() && (addr < 0x6000)) {
					// Switching 0x4000-0x5FFF disabled (only Konami mode).
				} else {
					// [0x5000,0x57FF] asymmetric!!!
					// [0x6000,0x7FFF] [0x8000,0x9FFF] [0xA000,0xBFFF]
					if (!((addr < 0x5000) || ((0x5800 <= addr) && (addr < 0x6000)))) {
						// Masking of the mapper bits is done on write
						page4[page8kB] = byte;
					}
				}
			}

			// SCC mode register
			if ((addr & 0xFFFE) == 0xBFFE) {
				scc.sccmode.data = byte;
				scc.setSccMode((byte & 0x20));
			}
		}

		if ((flashAddr != unsigned(-1)) && isFlashRomWriteEnabled()) {
			flash.write(flashAddr, byte);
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

};