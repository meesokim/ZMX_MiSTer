//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// DSKFILES - DSK file loader ROM (DOS1)
//-----------------------------------------------------------------------------------------------
#if defined(RASPPI)
#include <algorithm>
#include <iostream>
#else
#include "direntwin.h"
#include <unistd.h>
#endif
#define DPBTABLE 0x7494
class DSKFILESROM : public RPMP {
struct dpbtable {
    uint8_t media;
    uint16_t track;
    uint8_t sector;
    uint8_t side;
    uint8_t size;
    uint8_t size1;
    uint16_t w0;
    uint8_t b1;
    uint8_t b2;
    uint16_t w3;
    uint16_t w4;
    uint8_t b5;
    uint16_t w6; 
};
    dpbtable dpbtable_360k{ 0xf8, 512, 0xf, 4, 1, 2, 1, 2, 112, 12, 355, 2, 5};
private:
    char dskfiles[16385] = {
    #include "dskfiles.b"        
    };
    char DSKFILES[1024];
    FloppyDisk *dsk[4];
    uint8_t cmd, sectors, drive;
    int secpos;
    int secbytes;
public:
    DSKFILESROM(char *dskfile)
    {
        dsk[0] = new FloppyDisk(dskfile);
        if (dsk[0] && dsk[0]->getLength() == 368640 )
        {
            memcpy(dskfiles+(DPBTABLE & 0x3fff), &dpbtable_360k, sizeof (dpbtable));
        }
        this->ROM = (uint8_t *) dskfiles;
        this->size = 16384;
        memset(DSKFILES, 0, 1024);
        scanfiles();
    }
    void scanfiles()
    {
        DSKFILES[0] = 0;
#if defined(RASPPI)
		FRESULT fr;     /* Return value */
		DIR dj;         /* Directory search object */
		FILINFO fno;    /* File information */
        fr = f_findfirst(&dj, &fno, "", "*.dsk");
        int no = 0;
        while (fr == FR_OK && fno.fname[0]) {
            char *fname = fno.fname;
            if (strlen(DSKFILES) + strlen(fname) < 1024)
            {
                sprintf(DSKFILES+strlen(DSKFILES), "%d. %s\r\n", ++no, fname);
            }
            else
                return;
			fr = f_findnext(&dj, &fno);               /* Search for next item */                
        } 
#else        
#if 0
        struct dirent **list;        
        int count=scandir(".", &list, filter, alphasort);
		if (count>0)
		{
            int fno = 0;
			for(int k = 0; k < count; k++)
			{
				char *fname = list[k]->d_name;
                if (strlen(DSKFILES) + strlen(fname) < 1024)
                {
                    sprintf(DSKFILES+strlen(DSKFILES), "%d. %s\r\n", ++fno, fname);
                    //strcat(DSKFILES, fname);
                    //strcat(DSKFILES, "\r\n");
                }
                else
                    return;
			}
		}
#endif		
#endif                
    }
#define DSKBUF  (0x7f00)
#define DSKCMD  (0x7800)
#define DSKDATA (DSKCMD+10)
// #define printf(...) 
	bool memRange(uint16_t address) override
	{
		this->addr = address;
		return (0x3fff < addr && addr < 0x8000);
	}
    uint8_t getMemByte() override
    {
        if (addr >= DSKBUF)
            return DSKFILES[addr - 0x7f00];
        else if (addr == DSKDATA)
        {
            if (dsk[drive])
            {
                uint8_t r =  dsk[drive]->read();
//                if (secpos == 0 && secbytes == sectors * 512)
//                    r = 0;
                secbytes--;
                if (secbytes)
                    printf("%02x,", r);
                else
                    printf("%02x\n", r);
                return r;
            }
            else
            {
                printf("--,");
                return 0xff;
            }
            
        }
        return ROM[addr & 0x3fff];
    }
    void setMemByte(uint8_t value) override
    {
        if (addr >= DSKCMD)
        {
            switch (addr - DSKCMD)
            {
                case 0:
                    drive = value;
                    printf("drive=%d\n", drive);
                    break;
                case 1:
                    cmd = value;
                    printf("cmd=%s\n", (value ? "write" : "read"));
                    break;
                case 2:
                    sectors = value;
                    secbytes = sectors * 512;
					if (dsk[drive])
						dsk[drive]->setSectorRead(sectors);
                    printf("sectors=%d\n", sectors);
                    break;
                case 3:
                    secpos = (secpos & 0xff00) | (0xff & value);
                    break;
                case 4:
                    secpos = (secpos & 0xff) | ((0xff & value) << 8);
                    printf("secpos=%d\n", secpos);
                    if (dsk[drive])
                        dsk[drive]->setPos(secpos*512);
                    break;
                case 10:
                    if (dsk[drive] && cmd)
                        dsk[drive]->write(value);
            }
        }
    }
#if !defined(RASPPI)    
    static int filter(const struct dirent *dirent)
    {
        if(!(strstr(dirent->d_name, ".dsk")))
            return 0;
        return 1;
    }
#endif    
};