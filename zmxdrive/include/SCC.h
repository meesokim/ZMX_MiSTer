//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// SCC - SCC chip feature
//-----------------------------------------------------------------------------------------------

#define UInt8 uint8_t
#define Int8 char
#define UInt16 uint16_t
#define Int16 short
#define UInt32 uint32_t
#define Int32 int

typedef enum { SCC_NONE = 0, SCC_REAL, SCC_COMPATIBLE, SCC_PLUS } SccMode;
#define BASE_PHASE_STEP 0xA2566FBUL  /* = (1 << 28) * 3579545 / 32 / (44100 * 4) */
#define ROTATE_OFF 32
#define ROTATE_ON  28

class SCC {
private:
    SccMode mode;
    UInt8 deformReg;
    Int8 curWave[5];
    Int8 wave[5][32];
    UInt32 period[5];
    UInt32 phase[5];
    UInt32 phaseStep[5];
    int  volume[5];
    int  nextVolume[5];
    UInt8 enable;
    UInt16 bus;
    int rotate[5];
    int readOnly[5];
    Int32 oldSample[5];
    Int32 deformSample[5];
    Int32  daVolume[5];

public:
    SCC()
    {
//        sccReset();
        enable = false;
    }
    void sccEnable(UInt8 v) { enable = v;};
    UInt8 sccEnabled() { return enable; };
    UInt8 sccGetWave(UInt8 channel, UInt8 address)
    {
        UInt8 value = 0;
        if (rotate[channel] == ROTATE_OFF) {
            value = wave[channel][address & 0x1f];
        } 
        else {
            UInt8 periodCh = channel;
            int shift;

            //mixerSync(mixer);

            if ((deformReg & 0xc0) == 0x80) {
                if (channel == 4) {
                    periodCh = 3;
                }
            }
            else if (channel == 3 && mode != SCC_PLUS) {
                periodCh = 4;
            }

            shift = oldSample[periodCh] - deformSample[periodCh];

            value = wave[channel][(address + shift) & 0x1f];
        }
        bus = value;
        return value;
    }

    UInt8 sccGetFreqAndVol(UInt8 address)
    {
        address &= 0x0f;

        if (address < 0x0a) {
            // get period
            UInt8 channel = address / 2;
            if (address & 1) {
                return (UInt8)(period[channel] >> 8);
            } else {
                return (UInt8)(period[channel] & 0xff);
            }
        } else if (address < 0x0f) {
            // get volume
            return nextVolume[address - 0xa];
        } else {
            // get enable-bits
            return enable;
        }
    }

    void sccUpdateWave(UInt8 channel, UInt8 address, UInt8 value)
    {
        if (!readOnly[channel]) {
            UInt8 pos = address & 0x1f;

            bus = value;

            wave[channel][pos] = value;
            if ((mode != SCC_PLUS) && (channel == 3)) {
                wave[4][pos] = wave[3][pos];
            }
        }
    }

    void sccUpdateFreqAndVol(UInt8 address, UInt8 value)
    {
        address &= 0x0f;
        if (address < 0x0a) {
            UInt8 channel = address / 2;
            UInt32 p;

            // mixerSync(mixer);

            if (address & 1) {
                period[channel] = ((value & 0xf) << 8) | (period[channel] & 0xff);
            } 
            else {
                period[channel] = (period[channel] & 0xf00) | (value & 0xff);
            }
            if (deformReg & 0x20) {
                phase[channel] = 0;
            }
            p = period[channel];

            if (deformReg & 2) {
                p &= 0xff;
            }
            else if (deformReg & 1) {
                p >>= 8;
            }
            
            phaseStep[channel] = p > 0 ? BASE_PHASE_STEP / (1 + p) : 0;
            
            volume[channel] = nextVolume[channel];
            phase[channel] &= 0x1f << 23;
            oldSample[channel] = 0xff;
        } 
        else if (address < 0x0f) {
            nextVolume[address - 0x0a] = value & 0x0f;
        } 
        else {
            enable = value;
        }
    }

    void sccUpdateDeformation(UInt8 value)
    {
        int channel;

        if (value == deformReg) {
            return;
        }

        // mixerSync(mixer);

        deformReg = value;
        
        for (channel = 0; channel < 5; channel++) {
            deformSample[channel] = oldSample[channel];
        }

        if (mode != SCC_REAL) {
            value &= ~0x80;
        }

        switch (value & 0xc0) {
            case 0x00:
                for (channel = 0; channel < 5; channel++) {
                    rotate[channel]   = ROTATE_OFF;
                    readOnly[channel] = 0;
                }
                break;
            case 0x40:
                for (channel = 0; channel < 5; channel++) {
                    rotate[channel]   = ROTATE_ON;
                    readOnly[channel] = 1;
                }
                break;
            case 0x80:
                for (channel = 0; channel < 3; channel++) {
                    rotate[channel]   = ROTATE_OFF;
                    readOnly[channel] = 0;
                }
                for (channel = 3; channel < 5; channel++) {
                    rotate[channel]   = ROTATE_ON;
                    readOnly[channel] = 1;
                }
                break;
            case 0xC0:
                for (channel = 0; channel < 3; channel++) {
                    rotate[channel]   = ROTATE_ON;
                    readOnly[channel] = 1;
                }
                for (channel = 3; channel < 5; channel++) {
                    rotate[channel]   = ROTATE_OFF;
                    readOnly[channel] = 1;
                }
                break;
        }
    }

    void sccReset() {
        int channel;

        if (mode != SCC_REAL) {
            sccSetMode(SCC_COMPATIBLE);
        }

        for (channel = 0; channel < 5; channel++) {
            curWave[channel]    = 0;
            phase[channel]      = 0;
            phaseStep[channel]  = 0;
            volume[channel]     = 0;
            nextVolume[channel] = 0;
            rotate[channel]     = ROTATE_OFF;
            readOnly[channel]   = 0;
            daVolume[channel]   = 0;
            oldSample[channel]  = 0xff;
        }

        deformReg = 0;
        enable      = 0xFF;
        bus         = 0xFFFF;
    }

    void sccSetMode(SccMode newMode)
    {
        mode = newMode;
    }

    UInt8 sccRead(UInt8 address)
    {
        switch (mode) {

        case SCC_REAL:
            if (address < 0x80) {
                return sccGetWave(address >> 5, address);
            } 
            
            if (address < 0xa0) {
                return sccGetFreqAndVol(address);
            } 
            
            if (address < 0xe0) {
                return 0xff;
            }

            sccUpdateDeformation(0xff);

            return 0x0;

        case SCC_COMPATIBLE:
            if (address < 0x80) {
                return sccGetWave(address >> 5, address);
            } 
            
            if (address < 0xa0) {
                return sccGetFreqAndVol(address);
            }
            
            if (address < 0xc0) {
                return sccGetWave(4, address);
            } 

            if (address < 0xe0) {
                sccUpdateDeformation(0xff);
                return 0x0;
            }
    
            return 0x0;

        case SCC_PLUS:
            if (address < 0xa0) {
                return sccGetWave(address >> 5, address);
            } 
            
            if (address < 0xc0) {
                return sccGetFreqAndVol(address);
            } 
            
            if (address < 0xe0) {
                sccUpdateDeformation(0xff);
                return 0x0;
            }
		default:
            return 0x0;
        }

        return 0x0;
    }

    void sccWrite(UInt8 address, UInt8 value)
    {
        //mixerSync(mixer);
        //printf("%02x: %02x\n", address, value);
        switch (mode) {
        case SCC_REAL:
            if (address < 0x80) {
                sccUpdateWave(address >> 5, address, value);
                return;
            } 
            
            if (address < 0xa0) {
                sccUpdateFreqAndVol(address, value);
                return;
            } 
            
            if (address < 0xe0) {
                return;
            }

            sccUpdateDeformation(value);
            return;

        case SCC_COMPATIBLE:
            if (address < 0x80) {
                sccUpdateWave(address >> 5, address, value);
                return;
            } 
            
            if (address < 0xa0) {
                sccUpdateFreqAndVol(address, value);
                return;
            } 
            
            if (address < 0xc0) {
                return;
            } 
            
            if (address < 0xe0) {
                sccUpdateDeformation(value);
                return;
            } 

            return;

        case SCC_PLUS:
            if (address < 0xa0) {
                sccUpdateWave(address >> 5, address, value);
                return;
            } 
            
            if (address < 0xc0) {
                sccUpdateFreqAndVol(address, value);
                return;
            } 
            
            if (address < 0xe0) {
                sccUpdateDeformation(value);
                return;
            }
		default:
            return;
        }
    }

};