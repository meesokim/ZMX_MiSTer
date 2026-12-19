#if !defined(RASPPI)
int mvaddstrf(int y, int x, const char *ptr, ...)
{
   va_list var;
   char buffer[2048];
   va_start (var, ptr);
   vsnprintf (buffer, sizeof(buffer) - 1, ptr, var);
   va_end (var);
   strcat(buffer, "\r");
   printf(buffer);
   return 0;
}  
// #else
// #if !defined(printf)
// #define printf addstrf
// #endif
#endif
static RPMP *rpmp;
class SubSlotManager : public RPMP {
private:
    RPMP *cart[4];
    uint8_t page[4];
    RPMP *def;
    uint8_t ffff;
    uint16_t addr;
    int slot;
    RPMP *subslot;
    bool addrffff = false;
    int carts;
    uint64_t reset_time;
public:
    SubSlotManager(RPMP *rpmp)
    {
        carts = 0;
        def = rpmp;
        for(int i = 0; i < 4; i++)
            cart[i] = 0;
        set(0, rpmp);
        reset_time = 0;
        reset(0);
    }
    int curslot()
    {
        return slot;
    }
    void reset(uint32_t time)
    {
        ffff = 0x00;
        slot = 0;
        subslot = 0;
        if (cart[0] != def)
            cart[0] = def;
        // ::old_rpmp = ::rpmp;
        if (rpmp)
            rpmp->uninstall();
        ::rpmp = def;
#if defined (RASPPI) && !defined(VFS)        
        // reset_count = CNT;
        // uint32_t duration = 0;
        // // if (duration > 10)
        // // {
        // // }
        reset_time = 0;
        // printf("%d secs from the reset(%d)\n", duration, time);
        clear();
        addstrf("ever4MSX  Loader 2022");
#endif
    }
    bool memRange(uint16_t addr) override
    {
        return (addr == 0xffff);
    }
    uint8_t getMemByte() override
    {
        uint8_t value = ffff ^ 0xff;
//        printf("rffff=%02x\n", value);
        return value;
    }
    void setMemByte(uint8_t value) override
    {
        if (ffff != value)
        {
            ffff = value;
            // printf("wffff=%02x\n", value);
            for(int i = 0; i < 4; i++)
                page[i] = (ffff >> (i << 1)) & 3;
            // printf("%x/%x/%x/%x\n",page[0],page[1],page[2],page[3]);
        }
    }
    void set(int slot_no, RPMP* rpmp)
    {
        if ((!rpmp) && cart[slot_no])
            carts--;
        else if (!cart[slot_no] && rpmp)
            carts++;
        cart[slot_no] = rpmp;
        // if (rpmp)
        //     printf("carts=%d, no=%d, %s\n", carts, slot_no, rpmp->getMapperName());
        // else
        //     printf("carts=%d, no=%d, None\n", carts, slot_no);
    }
    RPMP *addr2slot(uint32_t g)
    {
#if defined (RASPPI)        
        if ((g & SLTSL))
            return 0;
#endif            
        if (carts < 2)
            return cart[0];
        addr = g;
        return (addr == 0xffff ? this : cart[page[addr >> 14]]);
    }
};

