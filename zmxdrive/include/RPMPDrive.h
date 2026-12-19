//#define DRIVE_NO 0x75E4
#include "drive_no.h"
#if defined(RASPPI) && !defined(VFS)
#define FATFS_WRAPPER_REPLACE_STDIO
#include "fatfs_wrapper.h"
#endif
#define RW_ADDR (DRIVE_NO+1)
#define SECTOR_ADDR (DRIVE_NO+2)
#define BUFFER_ADDR (DRIVE_NO+4)
//#define CHG_DRIVE (BUFFER_ADDR+0x200)
#define READ 0
#define WRITE 1
#define ROMSIZE 16384

class CRPMPLoader;
class RPMPDrive : public RPMP
{
private:
    uint8_t drive = 0;
    uint8_t cmd = 0;
    uint8_t *buffer;
    uint8_t *bin;
    uint16_t sectors;
    int binsize;
    // int page = 0;
    CRPMPLoader *loader;
    MapperRAM *ram;
    RPMP *sram;
    uint8_t subslot = 0;
    uint8_t slotno = 0;
    int page[4];
    uint8_t map;
    uint8_t disk_changed = 1;
    const char *rom = {
    #include "disk.rom.b"        
    };
    const char* rd_raw = {
    #include "fdd_rd.b"
    };    
    const char* insert_raw = {
    #include "fdd_insert.b"    
    };
	int kscan = 0;
	unsigned char scan[22];
	int idx = 11;    
    FILE *f;
    SCC2 scc;
    int effect_pos = -1; 
    int effect_size = 0;
    const int rd_size = 22528/2;
    const int insert_size = 34742/2;
    uint16_t *effect_raw = (uint16_t *)rd_raw; 
public:
	RPMPDrive(char **files, int len) 
	{
    f = fopen(files[0], "rb+");
        this->ROM = new uint8_t[ROMSIZE];
        memcpy(ROM, rom, ROMSIZE);
        this->size = ROMSIZE;
        this->buffer = ROM + BUFFER_ADDR - 0x4000;
	    scc.sccReset();
        scc.setVolume(volume);
	}
	RPMPDrive(uint8_t *bin, int len, char *name=(char*)"\n", bool extram = false, CRPMPLoader *loader = 0) 
	{
        this->bin = bin;
        this->binsize = len;
        this->ROM = new uint8_t[ROMSIZE];
        memcpy(ROM, rom, ROMSIZE);
        set_title(name);
        this->size = ROMSIZE;       
        this->buffer = ROM + BUFFER_ADDR - 0x4000;
        this->loader = loader;
        page[0] = page[1] = page[2] = page[3] = 0;
        sram = 0;
//        ROM[14] = 'B';
        ROM[15] = 'D';
        this->ram = (extram ? new MapperRAM(1024 * 1024) : 0);
		memset(scan, 0xff, 22);
        effect_raw = (uint16_t*)rd_raw;
        effect_pos = -1;
        effect_size = rd_size;
	}
	bool memRange(uint16_t address) override
	{
		this->addr = address;
        slotno = page[addr >> 14];
        if (slotno==3 && ram)
            ram->memRange(addr);
//		return (addr > 0x3fff && addr < 0xc000);
		return true;
	}
    void set_title(char *title)
    {
        strcpy((char*)(ROM+TITLE_POS-0x4000), title);
    }
	uint8_t getMemByte() override
	{
        uint8_t byte = 0xff;
        if (addr == 0xffff)
            return map ^ 0xff;
        if (slotno==3 && ram)
        {
            return ram->getMemByte();
        }
        if (slotno != 0)
            return -1;
        if (scc.sccEnabled() && addr >= 0x9800 && addr < 0xa000)
            byte = scc.sccRead(addr);
        // if (addr == BUFFER_ADDR || addr == BUFFER_ADDR + 0x1ff)
        // 	printf("%02x,", ROM[(addr & 0x3fff)]);
        else if (addr == CHG_DRIVE)
        {
            // printf("drive_changed:%02x\n", disk_changed);
            byte = disk_changed;
            // disk_changed = 1;
        }
        else if (addr >= 0x4000 & addr < 0xc000)
            byte = ROM[(addr & 0x3fff)];
        return byte;
	}
	void setMemByte(uint8_t byte) override
	{
        if (addr == 0xffff)
        {
            map = byte;
            page[0] = (map >> 0) & 3;
            page[1] = (map >> 2) & 3;
            page[2] = (map >> 4) & 3;
            page[3] = (map >> 6) & 3;
            return;
        }
        if (slotno==3 && ram)
        {
            ram->setMemByte(byte);
            return;
        }
        if (slotno != 0)
            return;
        // if (addr >= DRIVE_NO && addr < (BUFFER_ADDR + 0x200))
        //     printf("addrW:%04x, %02x\n", addr, byte);
        if (scc.sccEnabled() && (0x9800 <= addr) && (addr < 0xA000)) {
            // write to SCC
            scc.sccWrite(addr, byte);
        }
        else if ((addr & 0xF800) == 0x9000) {
            // SCC enable/disable
            bool enable = ((byte & 0x3F) == 0x3F);
            scc.sccEnable(enable);
            //	printf("scc enabled:%s\n", enable? "true" : "false");
        }        
        else if (addr == DRIVE_NO)
        {
            if (drive != byte)
            {
                drive = byte;
                // printf("drive(%04x):%d\n", addr, drive);
            }
        }
        else if (addr == RW_ADDR)
        {
            cmd = byte;
            // printf("cmd:%d s=%d\n", cmd, sectors);
            if (cmd == READ)
                dskread(sectors);
            else if (cmd == WRITE)
                dskwrite(sectors);
        }
        else if (addr == SECTOR_ADDR)
        {
            sectors = byte;
        }
        else if (addr == SECTOR_ADDR+1)
        {
            sectors |= (byte << 8);
        }
        else if (addr == CHG_DRIVE)
        {
            // printf("drive changed to:%d\n", byte);
        }
        else if (addr >= BUFFER_ADDR && addr < (BUFFER_ADDR + 0x200))
        {
            buffer[addr - BUFFER_ADDR] = byte;	
        }
	}
	void check_key()
    {
        
    }
	void peekIoByte(uint8_t port, uint8_t value) override
	{
		if (kscan == 0)
		{
			for(int i = 0; i < 11; i ++)
			{
				if (scan[i] != scan[i+11])
				{
					check_key();
					break;
				}
			}
		}
		if (kscan >= 0 && kscan < 12)
		{
			scan[kscan+idx] = value;
		}
	}	    
	void setIoByte(uint8_t port, uint8_t value) override
	{
		switch (port)
		{
			case 0xaa:
				kscan = value & 0xf;
				if (kscan == 0)
					idx = (idx == 0 ? 11 : 0);
				break;
		}
	}    
	bool sndEnabled() override
	{
		return scc.notMute() && scc.sccEnabled();
	} 
	int getWave() override
	{
		return scc.getWave();
	}
	// void setVolume(float vol) override
	// {
	// 	scc.setVolume(vol);
	// }       
    void dskread(uint16_t sectors)
    {
        if (effect_raw != (const unsigned short *)rd_raw)
        {
            effect_size = rd_size;
            effect_raw = (uint16_t *)rd_raw;
            effect_pos = 0;
        }
        else if ((effect_pos < 0) || (effect_pos > effect_size/1.3))
            effect_pos = 0;
        if (bin)
        {
            memcpy(buffer, bin+sectors*512, 512);
        }
        else
        {
            if (f)
            {
            fseek(f, sectors * 512, SEEK_SET);
            fread(buffer, 512, 1, f);
            }
        }
        // printf("%02x read sector #%d(%d,%d,%d)\n", buffer[0], sectors+1, (sectors)%9+1, (sectors)/18, (sectors)/9%2);
    }
    void dskwrite(uint16_t sectors)
    {
        // printf("write sectors #%d\n", sectors);
        if (bin)
        {
            memcpy(bin+sectors*512, buffer, 512);
        }
        else
        {
            if (f)
            {
            fseek(f, sectors * 512, SEEK_SET);
            fwrite(buffer, 512, 1, f);
            fflush(f);
            }
        }
    }
    uint16_t getExecAddr()
    {
        return 0;
    }
    void install() override
    {
		setOutputPort(0xaa);
		setPeekPort(0xa9);
        effect_raw = (uint16_t*)rd_raw;
        effect_pos = -1;
        effect_size = rd_size;
    }
    void uninstall() override
    {
		removePeekPort(0xa9);        
		removeOutputPort(0xaa);
        if (ram) ram->uninstall();
    }
    uint16_t getEffect() override
    {
        if ((effect_pos < 0)  || (effect_pos >= effect_size))
        {
            effect_pos = -1;
            return 0;
        }
        return ((uint16_t *)rd_raw)[effect_pos++];
    }
};