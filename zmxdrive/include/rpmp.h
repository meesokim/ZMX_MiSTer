
//-----------------------------------------------------------------------------------------------
// RPMP base class
//-----------------------------------------------------------------------------------------------
class SubSlotManager;
class MapperRAM;
MapperRAM *ram1mb;
class RPMP 
{
private:
	char filename[2048];
	char mappername[256];
	RPMP *outport;
	uint8_t value;	static uint8_t subslot;
	static uint8_t slotno;

public:
	int mapperid = -1;
	static RPMP *rdp[0x100];
	static RPMP *wrp[0x100];
	static bool rdpeek[0x100];
	uint16_t addr; 
	uint8_t *ROM;
	int size;
	uint8_t port;
	static float volume;
#if defined(OPENMSX)	
	static openmsx::RomRPMP *msx;
#endif
	bool isMapper(int mapper)
	{
		return (mapper == mapperid);
	}
	RPMP()
	{
		outport = 0;
		size = 0;
		ROM = 0;
		strcpy(mappername, "RPMP");
		strcpy(filename, "binary");
	}
	RPMP(uint8_t* rom, int size)
	{
		ROM = rom;
		this->size = size;
	}
	void setFileName(const char *name)
	{
		strcpy(filename, name);
	}
	const char *getFileName()
	{
		return filename;
	}
	void setMapperName(const char *str)
	{
		strcpy(mappername, str);
	}
	const char *getMapperName()
	{
		return mappername;
	}
	int ceil(int s)
	{
		for(int i = 1; i < 4 * 1024 * 1024; i = i << 1)
		{
			if (s <= i)
				return i;
		};
		return 0;
	};
	static void init()
	{
		for(int i=0; i < 256; i++)
		{
			rdp[i] = wrp[i] = 0;
			rdpeek[i] = false;
		}
	}
	virtual bool globalRange(uint32_t addr0) 
	{
		return false;
	}
	virtual bool globalReadRange(uint16_t addr0) 
	{
		return false;
	}
	virtual bool globalWriteRange(uint32_t addr0) 
	{
		return false;
	}
	virtual bool memRange(uint16_t addr0) 
	{
		return false;
	}
	virtual uint8_t getMemByte()
	{
		return 0xff;
	}
	virtual void setMemByte(uint8_t byte)
	{
		return;
	}
	void setRange(uint16_t addr0)
	{
		this->port = addr0 & 0xff;
	}
#if defined(RASPPI)	
	int checkIoRange(uint32_t g)
	{
		if (g & IORQ)
			return 0;
		port = addr = g;
		if (rdpeek[port]) // PEEK
			return 1;
		else if (!(g & RD) && rdp[port]) // INPUT
			return 2;
		else if ((g & RD) && wrp[port]) // OUTPUT
			return 3;
		return 0;
	}
#endif	
	bool inputRange(uint16_t addr0)
	{
		this->addr = addr0;
		this->port = addr0 & 0xff;
		return (rdp[this->port] != 0);
	}
	bool outputRange(uint16_t addr0)
	{
		this->addr = addr0;
		this->port = addr0 & 0xff;
		return (wrp[this->port] != 0);
	}
	bool peekRange(uint16_t addr0)
	{
		this->port = addr0 & 0xff;
		return rdpeek[port];
	}
	bool peek()
	{
		return rdpeek[port];
	}
	uint8_t getIoByte()
	{
		uint8_t value = 0xff;
		if (rdp[port])
			value = rdp[port]->getIoByte(port);
		return value;
	}
	void setIoByte(uint8_t byte) 
	{
		RPMP *wp =  wrp[port];
		// int r = 0;
		while(wp)
		{
			// if (port == 0x56)
			// 	r = 1;
			// else if (port == 0xa8)
			// 	r = 2;
			// else 
			// 	r = 3;
			// mvaddstrf(r,0,"%x:%02x:%02x\n", wp, port, byte);
			wp->setIoByte(port, byte);
			wp = wp->getOutPortChain();
		}		
	}
	void peekIoByte(uint8_t byte)
	{
		if (rdp[port])
			rdp[port]->peekIoByte(port, byte);
	}
	virtual void peekIoByte(uint8_t port, uint8_t byte)
	{

	}
	RPMP* setOutPortChain(RPMP *rpmp)
	{
		outport = rpmp;
		return this;
	}
	RPMP *getOutPortChain()
	{
		return outport;
	}
	void setPeekPort(uint8_t no)
	{
		rdp[no] = this;
		rdpeek[no] = 1;
#if !defined(RASPPI) && defined(OPENMSX)	
		if (msx) 
		{
			msx->register_peek_io(no);
			printf("peek port 0x%02x registered - %x\n", no, msx);
		}
		else
			printf("no msx object\n");
#else
		printf("peek port 0x%02x registered\n", no);
#endif
	}
	void setInputPort(uint8_t no)
	{
		if (rdp[no])
			return;
		rdp[no] = this;
		rdpeek[no] = 0;
#if !defined(RASPPI) && defined(OPENMSX)
//		printf("input port 0x%02x registered - %x\n", no, msx);
		if (msx) msx->register_io(false, no);
#else 
		printf("input port 0x%02x registered\n", no);
#endif
	}
	void setOutputPort(uint8_t no)
	{
		RPMP *wp = wrp[no];
		if (wp)
		{
			while(wp->getOutPortChain())
			{
				if (wp == this)
					return;
				wp = wp->getOutPortChain();
			}
			printf("%02x port output multiple registered:%x\n", no, this);
			wp->setOutPortChain(this);
		}
		else
		{
			// printf("%02x port output registered:%x\n", no, this);
			wrp[no] = this;
#if !defined(RASPPI) && defined(OPENMSX)
			printf("output port 0x%02x registered - %x\n", no, msx);
			if (msx) msx->register_io(true, no);
#endif
		}

	}
	virtual void install() {}
	virtual void uninstall() {}
	virtual uint16_t getEffect() { return 0;}
	void removeInputPort(uint8_t no)
	{
		rdp[no] = 0;
#if !defined(RASPPI) && defined(OPENMSX)	
		printf("input port 0x%02x unregistered - %x\n", no, msx);
		if (msx) msx->unregister_io(false, no);
#endif
	}
	void removeOutputPort(uint8_t no)
	{
		if (wrp[no])
			wrp[no] = wrp[no]->getOutPortChain();
#if !defined(RASPPI) && defined(OPENMSX)
		printf("output port 0x%02x unregistered - %x\n", no, msx);
		if (msx) msx->unregister_io(true, no);
#endif
	}	
	void removePeekPort(uint8_t no)
	{
		// if (rdpeek[no])
		// 	rdpeek[no] = rdpeek[no]->getPeekPortChain();
#if !defined(RASPPI) && defined(OPENMSX)	
		printf("peek port 0x%02x unregistered - %x\n", no, msx);
		if (msx) msx->unregister_peek_io(no);
#endif
	}		
//	virtual void setOutputByte(uint8_t byte) {};
	virtual void setIoByte(uint8_t port, uint8_t byte) {};
//	virtual uint8_t getInputByte() { return 0xff; };
	virtual uint8_t getIoByte(uint16_t port) { return 0xff; };
	virtual bool sndEnabled() { return false; };
	virtual int getWave() { return 0; };
	virtual void setTime(long time) {};
	virtual void idle() {};
	void setVolume(float amp) { volume = amp; /*printf("volume:%f\n", volume);*/};
	virtual void peekMemByte(uint8_t byte) {};
	virtual uint16_t getExecAddr()
	{
		return (ROM[0x3] << 8) + ROM[0x2];
	}
};

RPMP *RPMP::rdp[0x100];
RPMP *RPMP::wrp[0x100];
bool RPMP::rdpeek[0x100];
float RPMP::volume = 1.0f;
static SubSlotManager *ssm = 0;
#if defined(OPENMSX)	
openmsx::RomRPMP *RPMP::msx;
#endif