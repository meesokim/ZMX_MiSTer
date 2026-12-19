//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// WD2793 - FDC WD2793
//-----------------------------------------------------------------------------------------------

enum DRIVE {
    DRIVE_A,
    DRIVE_B,
    DRIVE_C,
    DRIVE_D
};

class WD2793 
{
	// public for serialize
	enum FSMState {
		FSM_NONE,
		FSM_SEEK,
		FSM_TYPE2_LOADED,
		FSM_TYPE2_NOT_FOUND,
		FSM_TYPE2_ROTATED,
		FSM_CHECK_WRITE,
		FSM_PRE_WRITE_SECTOR,
		FSM_WRITE_SECTOR,
		FSM_POST_WRITE_SECTOR,
		FSM_TYPE3_LOADED,
		FSM_TYPE3_ROTATED,
		FSM_WRITE_TRACK,
		FSM_READ_TRACK,
		FSM_IDX_IRQ
	};    
	struct Sector
	{
		// note: initialize to avoid UMR on savestate
		int addrIdx = 0;
		int dataIdx = 0;
		uint8_t track = 0;
		uint8_t head = 0;
		uint8_t sector = 0;
		uint8_t sizeCode = 0;
		bool deleted = false;
		bool addrCrcErr = false;
		bool dataCrcErr = false;
	};    
private:
    FILE *f;

    Sector sector;
    int dataCurrent;   // which uint8_t in track is next to be read/write
	int dataAvailable; // how many bytes left to read/write

	FSMState fsmState;
	uint8_t statusReg;
	uint8_t commandReg;
	uint8_t sectorReg;
	uint8_t trackReg;
	uint8_t dataReg;
	uint8_t dataOutReg;

	bool directionIn;
	bool immediateIRQ;
	bool lastWasA1;
	bool dataRegWritten;
	bool lastWasCRC;

	const bool isWD1770 = false;    
public:
    WD2793(const char *fname)
    {
        f = fopen(fname, "rw");      
    }
    WD2793()
    {
        f = fopen("test.dsk", "rw");      
    }    
    void seek()
    {

    }
    void step()
    {

    }
    void startType1Cmd()
    {

    }
    void startType2Cmd()
    {

    }
    void startType3Cmd()
    {

    }
    void startType4Cmd()
    {

    }
    uint8_t getStatusReg()
    {
        return statusReg;
    }
    uint8_t getSectorReg()
    {
        return sectorReg;
    }
    uint8_t getTrackReg()
    {
        return trackReg;
    }
    uint8_t getDataReg()
    {
        return dataReg;
    }
    bool diskChanged()
    {
        return false;
    }
    void setSide(uint8_t value)
    {

    }
    void setMotor(bool value)
    {

    }
    void setCommandReg(uint8_t value)
    {

    }
    void setTrackReg(uint8_t value)
    {

    }
    void setDataReg(uint8_t value)
    {

    }
    void setSectorReg(uint8_t value)
    {

    }    
    void selectDrive(DRIVE d)
    {

    }
    uint8_t getIRQ()
    {
        return 0;
    }
    uint8_t getDTRQ()
    {
        return 0;
    }
};

class ToshibaFDC : public RPMP {
private:
    WD2793 wd2793;
public:
    ToshibaFDC(uint8_t *rom, int size)
    {
        this->ROM = rom;
        this->size = size;
    }
    uint8_t getMemByte()
    {
        uint8_t value = 0;
        switch (addr) {
        case 0x7FF0:
            value = wd2793.getStatusReg();
            break;
        case 0x7FF1:
            value = wd2793.getTrackReg();
            break;
        case 0x7FF2:
            value = wd2793.getSectorReg();
            break;
        case 0x7FF3:
            value = wd2793.getDataReg();
            break;
        case 0x7FF6:
            value = 0xFE | (wd2793.diskChanged() ? 0 : 1);
            break;
        case 0x7FF7:
            value = 0xFF;
            if (wd2793.getIRQ())  value &= ~0x40;
            if (wd2793.getDTRQ()) value &= ~0x80;
            break;
        default:
            value = ROM[addr = 0x4000];
            break;
        }
        return value;        
    }
    void setMemByte(uint8_t value)
    {
        switch (addr) {
        case 0x7FF0:
            wd2793.setCommandReg(value);
            break;
        case 0x7FF1:
            wd2793.setTrackReg(value);
            break;
        case 0x7FF2:
            wd2793.setSectorReg(value);
            break;
        case 0x7FF3:
            wd2793.setDataReg(value);
            break;
        case 0x7FF4:
            wd2793.setSide((value & 0x01) != 0); // no effect on HX-F101 because it has single sided drive
            wd2793.setMotor((value & 0x02) != 0);
            break;
        case 0x7FF5:
            // Disk ROM only writes the values 0 or 1.
            wd2793.selectDrive((value & 1) ? DRIVE_B
                                                : DRIVE_A);
            break;
        case 0x7FF6:
            // Disk ROM writes '1' (to drive A) and shortly after '0' (to drive B).
            // TODO What does this do? Activate the 'disk is changed' state?
            //      And if so, does the written value matter?
            break;
        case 0x7FF7:
            // Probably no function, disk ROM doesn't write to this address.
            break;        
        }
    }
};

