//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// WdFdc - Western Digital Floppy Disk Controller
//-----------------------------------------------------------------------------------------------
//#define printf(fmt, ...) (0)
#if defined(RASPPI) && !defined(VFS)
#define FATFS_WRAPPER_REPLACE_STDIO
#include "fatfs_wrapper.h"
#endif
//#define MEMLOAD
class FloppyDisk {
private:
	char diskimg[1024*1024*2];
	FILE *f;
	int idx;
	int SIDE;
	int TRACK;
	int SECTOR;
	int SECSIZE;
	int side;
	int track;
	int sector;
	int pos;
	int length;
	int rsize;
public:
	uint8_t header[6];
	FloppyDisk(const char *filename)
	{
		f = NULL;
		if (filename)
			f = fopen(filename, "rb+");
		if (!f)
			f = fopen("test.dsk", "rb+");
		if (!f)
			f = fopen("test.dsk", "wb+");
		//printf("filename=%s, f=%x\n", filename, (uint32_t)f);
#if defined(MEMLOAD)		
		length = f ? fread(diskimg, 1, sizeof(diskimg), f) : 0;
#else
		if (f)
		{
			fseek(f, 0, SEEK_END);
			length = ftell(f);
		}
		else
		{
			length = 0;
		}
#endif		
		if (length <= 360 * 1024)
		{
			SIDE = 1;
		}
		else
		{
			SIDE = 2;
		}
		TRACK = 80;
		SECTOR = 9;
		SECSIZE = 512;
		printf("diskname=%s, length=%d, SIDE=%d\n", filename, length, SIDE);
		reset();
	}
	int getLength()
	{
		return length;
	}
	void reset()
	{
		track = 0;
		sector = 0;
		pos = 0;
	}
	int getSecSize()
	{
		return SECSIZE;
	}
	int getSector()
	{
		return sector;
	}
	int getSectors()
	{
		return SECTOR;
	}
	uint8_t *getHeader()
	{
		return header;
	}
	void setTrack(int track)
	{
		this->track = track;
	}
	int getTrack()
	{
		return track;
	}	
	void revTrack()
	{
		track--;
	}
	void advTrack()
	{
		track++;
	}
	uint8_t *seek(int SectorID)
	{
		if (SIDE < 2)
			side = 0;
		printf("seek0 - Side:%d, Track:%d, Sector:%d\n", side, track, SectorID);
		sector = SectorID;
//		pos = (((track * SECTOR * SIDE) + (side + 1) * (SectorID-1))) * SECSIZE;
		pos = (((track * SIDE + side) * SECTOR + (SectorID-1))) * SECSIZE;
		setPos(pos);
		return (uint8_t*)this;
	}
	uint8_t *seek(int Side, int SectorID)
	{
		if (SIDE < 2)
			side = 0;
		printf("seek1 	- Side:%d, Track:%d, Sector:%d\n", Side, track, SectorID);
		sector = SectorID;
//		pos = (Side * (TRACK * SECTOR) + ((track * SECTOR) + (SectorID-1))) * SECSIZE;
		pos = (((track * SIDE + Side) * SECTOR + (SectorID-1))) * SECSIZE;
		setPos(pos);
		return (uint8_t*)this;
	}
	void setSectorRead(int sec)
	{
		rsize = sec;
	}
	void setPos(int fpos)
	{
//		printf("fpos=%d\n", fpos);
		if (fpos > length)
			fpos = length - 1;
#if defined(MEMLOAD)
		pos = fpos;
		if (f)
			fread(diskimg+pos, SECSIZE, rsize, f);
#else		
		if (f)
			fseek(f, fpos, SEEK_SET);
#endif	
	}
	void write(uint8_t ch)
	{
		// if (sector < SECTOR)
		// 	pos++;
		// if (pos%SECSIZE==0)
		// {
		// 	if (sector == SECTOR)
		// 	{
		// 		pos--;
		// 		return;
		// 	}
		// 	sector++;
		// }
#if defined(MEMLOAD)
		diskimg[pos++] = ch;
#else		
		if (f)
		{
			fputc(ch, f);
			fflush(f);
		}
#endif	
	}
	uint8_t ss_r() { return side; }
	void ss_w(uint8_t side) { this->side = SIDE > 1 ? side:0; }
	uint8_t read()
	{
		uint8_t val;
#if defined(MEMLOAD)
		val = diskimg[pos++];
#else		
		val = f ? fgetc(f) : 0xff;
#endif
		return val;		
	}
	int idx_r() { return idx; } 	
	bool wpt_r() { return false; }	
	bool trk00_r() { return true; }	
};

#define WD1793_COMMAND 0
#define WD1793_STATUS  0
#define WD1793_TRACK   1
#define WD1793_SECTOR  2
#define WD1793_DATA    3
#define WD1793_SYSTEM  4
#define WD1793_READY   4

#define WD1793_IRQ     0x80
#define WD1793_DRQ     0x40

                           /* Common status bits:               */
#define F_BUSY     0x01    /* Controller is executing a command */
#define F_READONLY 0x40    /* The disk is write-protected       */
#define F_NOTREADY 0x80    /* The drive is not ready            */

                           /* Type-1 command status:            */
#define F_INDEX    0x02    /* Index mark detected               */
#define F_TRACK0   0x04    /* Head positioned at track #0       */
#define F_CRCERR   0x08    /* CRC error in ID field             */
#define F_SEEKERR  0x10    /* Seek error, track not verified    */
#define F_HEADLOAD 0x20    /* Head loaded                       */

                           /* Type-2 and Type-3 command status: */
#define F_DRQ      0x02    /* Data request pending              */
#define F_LOSTDATA 0x04    /* Data has been lost (missed DRQ)   */
#define F_ERRCODE  0x18    /* Error code bits:                  */
#define F_BADDATA  0x08    /* 1 = bad data CRC                  */
#define F_NOTFOUND 0x10    /* 2 = sector not found              */
#define F_BADID    0x18    /* 3 = bad ID field CRC              */
#define F_DELETED  0x20    /* Deleted data mark (when reading)  */
#define F_WRFAULT  0x20    /* Write fault (when writing)        */

#define C_DELMARK  0x01
#define C_SIDECOMP 0x02
#define C_STEPRATE 0x03
#define C_VERIFY   0x04
#define C_WAIT15MS 0x04
#define C_LOADHEAD 0x08
#define C_SIDE     0x08
#define C_IRQ      0x08
#define C_SETTRACK 0x10
#define C_MULTIREC 0x10

#define S_DRIVE    0x03
#define S_RESET    0x04
#define S_HALT     0x08
#define S_SIDE     0x10
#define S_DENSITY  0x20

class WdFdc {
private:
	FloppyDisk *floppy;
	enum { TM_GEN, TM_CMD, TM_TRACK, TM_SECTOR };
	enum {
		// General "doing nothing" state
		IDLE,

		// Main states - the commands
		RESTORE,
		SEEK,
		STEP,
		READ_SECTOR,
		READ_TRACK,
		READ_ID,
		WRITE_TRACK,
		WRITE_SECTOR,

		// Sub states, plus the reset-time restore request

		SPINUP,
		SPINUP_WAIT,
		SPINUP_DONE,

		SETTLE_WAIT,
		SETTLE_DONE,

		DATA_LOAD_WAIT,
		DATA_LOAD_WAIT_DONE,

		SEEK_MOVE,
		SEEK_WAIT_STEP_TIME,
		SEEK_WAIT_STEP_TIME_DONE,
		SEEK_WAIT_STABILIZATION_TIME,
		SEEK_WAIT_STABILIZATION_TIME_DONE,
		SEEK_DONE,

		WAIT_INDEX,
		WAIT_INDEX_DONE,

		SCAN_ID,
		SCAN_ID_FAILED,

		SECTOR_READ,
		SECTOR_WRITE,
		TRACK_DONE,

		INITIAL_RESTORE,

		// Live states

		SEARCH_ADDRESS_MARK_HEADER,
		READ_HEADER_BLOCK_HEADER,
		READ_DATA_BLOCK_HEADER,
		READ_ID_BLOCK_TO_LOCAL,
		READ_ID_BLOCK_TO_DMA,
		READ_ID_BLOCK_TO_DMA_BYTE,
		SEARCH_ADDRESS_MARK_DATA,
		SEARCH_ADDRESS_MARK_DATA_FAILED,
		READ_SECTOR_DATA,
		READ_SECTOR_DATA_BYTE,
		READ_TRACK_DATA,
		READ_TRACK_DATA_BYTE,
		WRITE_TRACK_DATA,
		WRITE_BYTE,
		WRITE_BYTE_DONE,
		WRITE_SECTOR_PRE,
		WRITE_SECTOR_PRE_BYTE
	};	
	enum {
		BUSY 	 	= 0x01,
		INDEX  	 	= 0x02,
		S_DRQ  		= 0x02,
		S_IP   	 	= 0x02,
		TRACK00   	= 0x04,
		LOST_DATA 	= 0x04,
		CRC_ERROR   = 0x08,
		SEEK_ERROR  = 0x10,
		RECORD_NOT_FOUND = 0x10,
		HEAD_LOADED = 0x20,
		RECORD_TYPE = 0x20, // WD1770, WD1772
		S_DDM  		= 0x20,
		S_WF   		= 0x20, // WD1773
		WRITE_PROTECTED   = 0x40,
		NOT_READY	 = 0x80,
		S_MON  		= 0x80  // WD1770, WD1772
	};	
	bool dden, status_type_1, intrq, drq, hld, hlt, enp, mr, ready_hooked;	
	uint8_t command, track, sector, data, status, intrq_cond;
	int last_dir;
	uint8_t R[5];        /* Registers */
	uint8_t Drive;       /* Current disk # */
	uint8_t Side = 0;        /* Current side # */
//	uint8_t Track[4];    /* Current track # */
	uint8_t LastS;       /* Last STEP direction */
	uint8_t IRQ;         /* 0x80: IRQ pending, 0x40: DRQ pending */
	uint8_t Wait;        /* Expiration counter */
	uint8_t Cmd;         /* Last command */	
	uint8_t *Ptr;

	int  WRLength;    /* Data left to write */
	int  RDLength;    /* Data left to read */	
	bool Verbose = true;
	// Main-state handling functions
	uint8_t m_control;
	uint8_t m_side_control;
	void update_sso()
	{
		//floppy->ss_w((command & 0xf == 0xa) ? 1 : 0);
		printf("side=%d\n", floppy->ss_r());
	}
	void seek_start(int state)
	{
		uint8_t V = command;
		switch (state)
		{
			case RESTORE:
				floppy->setTrack(0); //Track[Drive]=0;
				R[0] = F_INDEX|F_TRACK0|(V&C_LOADHEAD? F_HEADLOAD:0);
				R[1] = 0;
				IRQ  = WD1793_IRQ;
				break;
			case SEEK:
				/* Reset any executing command */
				RDLength=WRLength=0;
				if(Verbose) printf("SEEK:%d\n", R[3]);
				floppy->setTrack(R[3]);
				R[0] = F_INDEX
					  | (floppy->getTrack()? 0:F_TRACK0)
					  | (command&C_LOADHEAD? F_HEADLOAD:0);
				R[1] = floppy->getTrack();
				IRQ  = WD1793_IRQ;
				break;
			case STEP:
				/* Either store or fetch step direction */
				if(V&0x40) LastS=V&0x20; else V=(V&~0x20)|LastS;
				/* Step the head, update track register if requested */
				if(V&0x20) { floppy->revTrack(); }
				else floppy->advTrack();
				/* Update track register if requested */
				if(V&C_SETTRACK) R[1]=floppy->getTrack();
				/* Update status register */
				R[0] = F_INDEX|(floppy->getTrack()? 0:F_TRACK0);
				// @@@ WHY USING J HERE?
				//                  | (J&&(V&C_VERIFY)? 0:F_SEEKERR);
				/* Generate IRQ */
				IRQ  = WD1793_IRQ;     
				break;
		}
		status_type_1 = true;
	}
	void read_sector_start()
	{
		uint8_t V = command;
		if(Verbose) printf("WD1793: READ-SECTOR%s %c:%d:%d:%d (%02Xh)\n",V&0x10? "S":"",'A'+Drive,floppy->ss_r(),R[1],R[2],V);
		/* Seek to the requested sector */
		floppy->seek(R[2]);
		/* If seek successful, set up reading operation */
		if(false)
		{
			if(Verbose) printf("WD1793: READ ERROR\n");
			R[0]     = (R[0]&~F_ERRCODE)|F_NOTFOUND;
			IRQ      = WD1793_IRQ;
		}
		else
		{
			RDLength = floppy->getSecSize()
						* (V&0x10? (floppy->getSector()-R[2]+1):1);
			R[0]    |= F_DRQ;
			IRQ      = WD1793_DRQ;
			Wait     = 255;
		}
		if (Verbose) printf("read_sector_start(%d)\n", RDLength);
	}
	void read_track_start()
	{
		if(Verbose) printf("read_track_start()\n");
	}
	void read_id_start()
	{
		uint8_t V = command;
		if(Verbose) printf("WD1793: READ-ADDRESS (%02Xh)\n",V);
		update_sso();
		/* Read first sector address from the track */
		for(int J=0;J<256;++J)
		{
		  Ptr=floppy->seek(J);
		  if(Ptr) break;
		}
		/* If address found, initiate data transfer */
		if(!Ptr)
		{
			if(Verbose) printf("WD1793: READ-ADDRESS ERROR\n");
			R[0]    |= F_NOTFOUND;
			IRQ      = WD1793_IRQ;
		}
		else
		{
			Ptr      = floppy->getHeader();
			RDLength = 6;
			R[0]    |= F_BUSY|F_DRQ;
			IRQ      = WD1793_DRQ;
			Wait     = 255;
		}
		if(Verbose) printf("read_id_start()\n");
	}
	void write_track_start()
	{
		if(Verbose) printf("write_track_start()\n");
	}
	void write_sector_start()
	{
		uint8_t V = command;
		if(Verbose) printf("WD1793: WRITE-SECTOR%s %c:%d:%d:%d (%02Xh)\n",V&0x10? "S":"",'A'+Drive,Side,R[1],R[2],V);
		/* Seek to the requested sector */
		floppy->seek(R[2]);
		/* If seek successful, set up writing operation */
		if(false)
		{
			if(Verbose) printf("WD1793: WRITE ERROR\n");
			R[0]     = (R[0]&~F_ERRCODE)|F_NOTFOUND;
			IRQ      = WD1793_IRQ;
		}
		else
		{
			WRLength = floppy->getSecSize() * (V&0x10? (floppy->getSector()-R[2]+1):1);
			if (Verbose) printf("WRLength:%d, sector:%d, target sector:%d\n", WRLength, floppy->getSector(),  R[2]);
			R[0]    |= F_BUSY|F_DRQ;
			IRQ      = WD1793_DRQ;
			Wait     = 255;
		}		
		if (Verbose) printf("write_sector_start()\n");
	}
	void interrupt_start()
	{
        /* Reset any executing command */
		command &= 0xf0;
        RDLength=WRLength=0;
        /* Either reset BUSY flag or reset all flags if BUSY=0 */
        if(R[0]&F_BUSY) R[0]&=~F_BUSY;
        else  R[0]=floppy->getTrack()?0:F_TRACK0;
        /* Cause immediate interrupt if requested */
        if(command&C_IRQ) IRQ=WD1793_IRQ;
		if(Verbose) printf("interrupt_start(%02x),%02x\n", command, R[0]);
		R[0] = 0x24; 
	}
public:
	WdFdc(FloppyDisk *fd)
	{
		this->floppy = fd;
		ready_hooked = true;
		track = 0x00;
		sector = 0x01;
		data = 0x00;
	}
	void cmd_w(uint8_t val)
	{
		command = val;
		if(Verbose) printf("cmd_w(%02x)\n", command);
		IRQ=0;
		if ((command & 0xf0) == 0xd0)
		{
			interrupt_start();
			return;
		}
		R[0]=0x00;
		switch(command & 0xf0) {
		case 0x00:
			last_dir = 1;
			if(Verbose) printf("seek_start(RESTORE)\n");
			seek_start(RESTORE);
			break;
		case 0x10:
			last_dir = data > track	 ? 0 : 1;
			if(Verbose) printf("seek_start(SEEK)\n");
			seek_start(SEEK);
			break;
        case 0x20: /* STEP */
        case 0x30: /* STEP-AND-UPDATE */
        case 0x40: /* STEP-IN */
        case 0x50: /* STEP-IN-AND-UPDATE */
        case 0x60: /* STEP-OUT */
        case 0x70: /* STEP-OUT-AND-UPDATE */
			if(Verbose) printf("seek_start(STEP)\n");
			seek_start(STEP);
			break;
		case 0x80:
		case 0x90:
			read_sector_start();
			break;
		case 0xa0:
		case 0xb0:
			write_sector_start();
			break;
		case 0xc0:
			read_id_start();
			break;
		case 0xe0:
			read_track_start();
			break;
		case 0xf0:
			write_track_start();
			break;
		}
	}
	uint8_t status_r()
	{
#if 1	
		static uint8_t pstatus;
		uint8_t A=R[0];
		/* If no disk present, set F_NOTREADY */
		if(command<0x80)
		{
			/* Keep flipping F_INDEX bit as the disk rotates (Sam Coupe) */
			R[0]=(R[0]^F_INDEX)&(F_INDEX|F_BUSY|F_NOTREADY|F_READONLY);//|F_TRACK0
		}
		else
		{
			/* When reading status, clear all bits but F_BUSY and F_NOTREADY */
			R[0]&=F_BUSY|F_NOTREADY|F_READONLY|F_DRQ;
		}
		status = A;
#endif		
		if(Verbose & (pstatus != status)) printf("status_r(%02x)\n", status);
		pstatus = status;
		return status;
	}
	bool is_ready() { return true; }

	void track_w(uint8_t val)
	{
		if(!(R[0]&F_BUSY)) 
			floppy->setTrack(R[1]=val);
		if(Verbose) printf("track_w(%d)\n", val);
	}
	uint8_t track_r()
	{
		status &=~HEAD_LOADED;
		if(Verbose) printf("track_r(%d)\n", track);
		return floppy->getTrack();
	}

	void sector_w(uint8_t val)
	{
		if(!(R[0]&F_BUSY)) sector=R[2]=val;
		R[0]&=~F_INDEX;
		if(Verbose) printf("sector_w(%d)\n", sector);
	}
	uint8_t sector_r()
	{
		sector = R[2];
		if(Verbose) printf("sector_r(%d)\n", sector);
		return sector;
	}
	
	void data_w(uint8_t val)
	{
		uint8_t V = val;
		if(!WRLength)
		{ if(Verbose) printf("WD1793: EXTRA DATA WRITE (%02Xh)\n",V); }
		else
		{
			/* Write data */
			//*Ptr++=V;
			floppy->write(V);
			//printf("%02x,", V);
			/* Decrement length */
			if(--WRLength)
			{
				/* Reset timeout watchdog */
				Wait=255;
				/* Advance to the next sector as needed */
				if(!(WRLength&(floppy->getSecSize()-1))) ++R[2];
			}
			else
			{
				/* Write completed */
				if(Verbose) printf("WD1793: WRITE COMPLETED\n");
				R[0]&= ~(F_DRQ|F_BUSY);
				IRQ  = WD1793_IRQ;
			}
			// if (!WRLength)
			// 	printf("\n");
		}
		/* Save last written value */
		R[3]=V;
//		if(Verbose) printf("data_w(%d)\n", data);
	}
	uint8_t data_r()
	{
		if(!RDLength)
		{ if(Verbose) printf("WD1793: EXTRA DATA READ\n"); }
		else
		{
			/* Read data */
			R[3]=floppy->read();
			/* Decrement length */
			if(--RDLength)
			{
			  /* Reset timeout watchdog */
			  Wait=255;
			  printf("%02x,", R[3]);
			  /* Advance to the next sector as needed */
			  if(!(RDLength&(floppy->getSecSize()-1))) ++R[2];
			}
			else
			{
			  /* Read completed */
			  printf("\n");
			  if(Verbose) printf("WD1793: READ COMPLETED\n");
			  R[0]&= ~(F_DRQ|F_BUSY);
			  IRQ  = WD1793_IRQ;
			}
		}
//		if(Verbose) printf("data_r(%d)\n", data=R[3]);
		return(R[3]);
	}
	uint8_t system_r()
	{
		/* After some idling, stop read/write operations */
		if(Wait)
		if(!--Wait)
		{
		  if(Verbose) printf("WD1793: COMMAND TIMED OUT\n");
		  RDLength=WRLength=0;
		  R[0] = (R[0]&~(F_DRQ|F_BUSY))|F_LOSTDATA;
		  IRQ  = WD1793_IRQ;
		}
		/* Done */
		return(IRQ | F_BUSY);		
	}
	void reset()
	{
		R[4] = S_RESET|S_HALT;
	}
	void system_w(uint8_t value)
	{
		uint8_t V = value;
		if((R[4]^V)&V&S_RESET) reset();
		/* Set disk #, side #, ignore the density (@@@) */
		Drive = V&S_DRIVE;
		Side  = !(V&S_SIDE);
		floppy->ss_w(Side);
		printf("system side=%d\n", Side);
		/* Save last written value */
		R[4]  = V;
	}
	void control_w(uint8_t value)
	{
		m_control = value;
		if (floppy)
		{
//			floppy->mon_w((m_control & 0x08) ? 0 : 1);
			floppy->ss_w((m_control & 0x02) ? 1 : 0);
			printf("control %02x, side=%d\n", m_control, floppy->ss_r());
		}		
	}
	void side_control_w(uint8_t value)
	{
		m_side_control = value;
		floppy->ss_w(m_side_control & 1);
	}
	
	uint8_t side_control_r()
	{
		return 0xfe | (m_side_control & 0x01);
	}
	
	uint8_t control_r()
	{
		return 0xbf;
	}

	void write(offs_t reg, uint8_t val)
	{
		switch(reg) {
		case 0: cmd_w(val); break;
		case 1: track_w(val); break;
		case 2: sector_w(val); break;
		case 3: data_w(val); break;
		case 4: side_control_w(val); break;
		case 5: control_w(val); break;
		}
	}
	uint8_t read(offs_t reg)
	{
		switch(reg) {
		case 0: return status_r();
		case 1: return track_r();
		case 2: return sector_r();
		case 3: return data_r();
		case 4: return side_control_r();
		case 5: return control_r();
		case 7: return 0x3f | (1 ? 0 : 0x40) | (0 ? 0 : 0x80);
		}
		return 0xff;		
	}		
};

class FloppyDrive : public RPMP {
	WdFdc *fdc;
public:
	FloppyDrive(uint8_t *rom, int size, const char *diskname = "Bernard in the City (19xx)(-)(ES).dsk")
	{
		this->ROM = rom;
		this->size = size;
		this->fdc = new WdFdc(new FloppyDisk(diskname));
	}
	bool memRange(uint16_t addr) override
	{
		this->addr = addr;
		return (0x3fff < addr && addr < 0xc000);
	}
	uint8_t getMemByte() override
	{
		if (addr >= 0x7ff0 && addr < 0x7ff8)
			return fdc->read(addr - 0x7ff0);
		if (addr >= 0x7ff8 && addr < 0x8000)
			return fdc->read(addr - 0x7ff8);
		if (addr >= 0xbff8 && addr < 0xc000)
			return fdc->read(addr - 0xbff8);
		return ROM[0x3fff & addr];
	}
	void setMemByte(uint8_t value) override
	{
		if (addr >= 0x7ff0 && addr < 0x7ff8)
			fdc->write(addr - 0x7ff0, value);
		if (addr >= 0x7ff8 && addr < 0x8000)
			fdc->write(addr - 0x7ff8, value);
		if (addr >= 0xbff8 && addr < 0xc000)
			fdc->write(addr - 0xbff8, value);
	}
};
#undef printf
