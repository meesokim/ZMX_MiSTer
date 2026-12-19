//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// MapperHolyQuran - HolyQuran Mapper
//-----------------------------------------------------------------------------------------------


class MapperHolyQuran : public RPMP
{
private:
    int page8[8] = {-1,-1,0,0,0,0,-1,-1};

public:
    MapperHolyQuran(uint8_t *rom, int size)
    {
        this->ROM = rom;
        this->size = size;
    }

    uint8_t getMemByte() override
    {
        short page = page8[addr >> 13];
        if (page> -1)
            return ROM[(page * 0x2000) | (addr & 0x1fff)];        
        return 0xff;
    }

    void setMemByte(uint8_t value) override
    {
        if ((0x5000 <= addr) && (addr < 0x6000)) {
            uint8_t region = ((addr >> 10) & 3) + 2;
            page8[region] = value;
		    printf("region=%d, value=%d\n", region, value);
            fflush(stdout);
        }
    }
};

class MapperHarryFox : public RPMP
{
private:
    int page2[2] = {0, 1};
public:
    MapperHarryFox(uint8_t *rom, int size)
    {
        this->ROM = rom;
        this->size = size;
    }
    uint8_t getMemByte() override
    {
        return ROM[page2[addr >= 0x8000 ? 1 : 0] * 0x4000 + (addr & 0x3fff)];
    }
    bool memRange(uint16_t addr) override
    {
        this->addr = addr;
        return (addr >= 0x4000 && addr < 0xc000);
    }
    void setMemByte(uint8_t value) override
    {
        if ((0x6000 <= addr) && (addr < 0x7000)) {
            page2[0] = 2 * (value & 1) + 0;
        } else if ((0x7000 <= addr) && (addr < 0x8000)) {
            page2[1] = 2 * (value & 1) + 1;
        }
    }
};