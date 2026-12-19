extern "C" {
#include "zmxbus.h"
}

#include "headers.h"
#ifdef _WINDOWS
// Windows.h 포함 전에 BYTE 정의 충돌 방지
// #define NOMINMAX
#define WIN32_LEAN_AND_MEAN
// byte 타입 충돌 방지
#define byte win_byte_override
#include <windows.h>
#include <shlobj.h>
#undef byte
#endif

// static RPMP *rpmp;
static CRPMPROM16 *rpmprom;
static CRPMPLoader *loader = nullptr;
static bool direct_rom_mounted = false;
string rompath;

#include <fstream>
#include <iostream>
#include <sys/stat.h>
using namespace std;

static bool zmx_path_exists(const char *p) {
    struct stat st;
    return (p && p[0] && stat(p, &st) == 0);
}

static bool zmx_is_directory(const char *p) {
    struct stat st;
    return (p && p[0] && stat(p, &st) == 0 && S_ISDIR(st.st_mode));
}
#define ROMS "roms"
extern "C" {
void init(char path[]) 
{
    init_mp3();
#if defined(RASPPI)
    char pathBuf[512] = "SD:/roms";
    printf("[ZMXDrive] init: path='%s' (fixed for zmxdrive.zxb)\n", pathBuf);
    loader = new CRPMPLoader(pathBuf);
    rpmp = rpmprom = new CRPMPROM16(loader);
    rpmp->setVolume(0.7f);
    ssm = new SubSlotManager(rpmprom);
    // CRPMPROM16 constructor already runs initial getromlist() / getdrivelist() fallback
}
#else
    if (zmx_path_exists(ROMS))
    {
        strcpy(path, ROMS);
        cout << "ROMs directory found: " << path << endl;
    }
    else if (!path || !strlen(path) || !zmx_is_directory(path)) {
        ifstream fin;
        fin.open("zmxdrive.cfg", ios_base::in);
        if (fin.good()) {
            std::getline(fin, rompath);
            fin.close();
        }
#ifdef _WINDOWS
        // Windows 환경에서 폴더 선택 대화상자 표시
        // 먼저 드라이브 명이 "msx"인지 확인

        bool msx_drive_found = false;
        char drive_letter[4];
        char volume_name[MAX_PATH + 1];
        
        // 사용 가능한 모든 드라이브 검사
        DWORD drives = GetLogicalDrives();
        for (int i = 0; i < 26; i++) {
            if (drives & (1 << i)) {
                sprintf(drive_letter, "%c:\\", 'A' + i);
                if (GetDriveType(drive_letter) == DRIVE_REMOVABLE || 
                    GetDriveType(drive_letter) == DRIVE_FIXED) {
                    if (GetVolumeInformation(drive_letter, volume_name, MAX_PATH + 1, 
                                            NULL, NULL, NULL, NULL, 0)) {
                        if (_stricmp(volume_name, "msx") == 0) {
                            msx_drive_found = true;
                            path = _strdup(drive_letter);
                            printf("MSX drive found: %s\n", path);
                            
                            // 환경 변수 설정
                            char envVar[MAX_PATH + 8] = "SDCARD=";
                            strcat(envVar, path);
                            _putenv(envVar);
                            break;
                        }
                    }
                }
            }
        }
        // MSX 드라이브를 찾지 못한 경우 폴더 선택 대화상자 표시
        printf("rompath:%s\n", rompath.c_str());
        if (!msx_drive_found) {
            if (!rompath.length()) {
                BROWSEINFO bi = { 0 };
                bi.lpszTitle = "Select ROM Directory";
                bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
                
                LPITEMIDLIST pidl = SHBrowseForFolder(&bi);
                if (pidl) {
                    char szPath[MAX_PATH] = "";
                    if (SHGetPathFromIDList(pidl, szPath)) {
                        path = szPath;
                        // Windows에서는 setenv 대신 _putenv 사용
                        char envVar[MAX_PATH + 8] = "SDCARD=";
                        strcat(envVar, szPath);
                        printf("%s\n", envVar);
                        _putenv(envVar);
                    }
                    CoTaskMemFree(pidl);
                } else {
                    // 사용자가 취소하면 기본 경로 사용
                    path = (char*)".";
                }
                rompath = path;
                cout << "rompath:" << rompath << endl;
                ofstream fout("zmxdrive.cfg");
                fout << rompath << endl;
                fout.close();
            } else 
                strcpy(path, rompath.c_str());
        }
#else
        path = getenv("SDCARD");
        if (!path)
            path = (char*)".";
        cout << "PATH:" << path << endl;
#endif
    }
    
    loader = new CRPMPLoader(path);
    rpmp = rpmprom = new CRPMPROM16(loader);
    rpmp->setVolume(0.7f);
    ssm = new SubSlotManager(rpmprom);
    // CRPMPROM16 constructor already runs initial getromlist() / getdrivelist() fallback
    // printf("rpmp:%llx\n", rpmp);
}
#endif

unsigned char msxread(int cmd, unsigned short addr) 
{
    unsigned char b = 0;
    bool ret = false;
    if (cmd == RD_IO || cmd == WR_IO)
        ret = rpmp->inputRange(addr);
    else
        ret = rpmp->memRange(addr);
    b = ret ? rpmp->getMemByte() : 0xff;
    return b;
}

void msxwrite(int cmd, unsigned short addr, unsigned char value)
{
    if (cmd == RD_IO || cmd == WR_IO)
    {
        if (rpmp->outputRange(addr))
            rpmp->setIoByte(value);
    }
    else
    {
        if (rpmp->memRange(addr))
            rpmp->setMemByte(value);
    }
}

}

// Weak C++ symbols resolved when linked into Main_MiSTer
__attribute__((weak)) uint16_t spi_uio_cmd_cont(uint16_t cmd);
__attribute__((weak)) uint16_t fpga_spi(uint16_t word);
__attribute__((weak)) void DisableIO(void);
__attribute__((weak)) void EnableIO(void);

static void zmx_prepare_plain_rom_64k(const uint8_t *data, size_t size, std::vector<uint8_t> &buf64k)
{
    buf64k.assign(0x10000, 0xFF);
    if (!data || size == 0) return;

    if (size >= 0x10000) {
        memcpy(buf64k.data(), data, 0x10000);
        return;
    }

    uint16_t initAddr = (size >= 4) ? (uint16_t)(data[2] | (data[3] << 8)) : 0;
    uint16_t textAddr = (size >= 10) ? (uint16_t)(data[8] | (data[9] << 8)) : 0;
    bool ab0 = (size >= 2 && data[0] == 'A' && data[1] == 'B');
    bool ab4000 = (size >= 0x4002 && data[0x4000] == 'A' && data[0x4001] == 'B');

    if (size == 0xC000) {
        if (ab0 && initAddr >= 0x4000 && !ab4000) {
            memcpy(buf64k.data() + 0x4000, data, 0xC000);
        } else {
            memcpy(buf64k.data(), data, 0xC000);
        }
    } else if (size == 0x8000) {
        if (ab0 && (initAddr < 0x8000) && !ab4000) {
            // Standard 32KB ROM at 0x4000 - 0xBFFF
            memcpy(buf64k.data() + 0x4000, data, 0x8000);
        } else {
            // Mirrored 32KB ROM (e.g. Page 0+1 or Page 2+1 with 'AB' at 0x4000 or initAddr >= 0x8000)
            memcpy(buf64k.data() + 0x0000, data + 0x0000, 0x4000);
            memcpy(buf64k.data() + 0x4000, data + 0x4000, 0x4000);
            memcpy(buf64k.data() + 0x8000, data + 0x0000, 0x4000);
            memcpy(buf64k.data() + 0xC000, data + 0x4000, 0x4000);
        }
    } else if (size <= 0x4000) {
        size_t base_page = 0x4000;
        if ((initAddr >= 0x8000 && initAddr < 0xC000) ||
            (initAddr == 0 && textAddr >= 0x8000 && textAddr < 0xC000)) {
            base_page = 0x8000;
        } else if (initAddr > 0 && initAddr < 0x4000) {
            base_page = 0x0000;
        }
        for (size_t off = 0; off < 0x4000; off++) {
            buf64k[base_page + off] = data[off % size];
        }
    } else {
        size_t copy_len = (size <= 0xC000) ? size : 0xC000;
        memcpy(buf64k.data() + 0x4000, data, copy_len);
    }
}

extern "C" {

static RomTransferCallback g_rom_transfer_cb = nullptr;
static Mv2FrameCallback g_mv2_frame_cb = nullptr;
static Mv2StopCallback g_mv2_stop_cb = nullptr;
static Mv2SwapCallback g_mv2_swap_cb = nullptr;
static Mv2AudioLevelCallback g_mv2_audio_level_cb = nullptr;

static int zmx_spi_send_rom(const uint8_t *data, size_t size, int mapper_type, int slot)
{
    const uint8_t *send_data = data;
    size_t send_size = size;
    std::vector<uint8_t> plain_buf;

    if (mapper_type == MISTER_MAPPER_PLAIN && size <= 0x10000) {
        zmx_prepare_plain_rom_64k(data, size, plain_buf);
        send_data = plain_buf.data();
        send_size = plain_buf.size();
    }

    if (g_rom_transfer_cb) {
        return g_rom_transfer_cb(send_data, (unsigned int)send_size, mapper_type, slot);
    }

    if (spi_uio_cmd_cont && fpga_spi && EnableIO && DisableIO) {
        printf("[ZMX] Starting SPI ROM stream to MSX_MiSTer (slot 0x%02X, mapper %d, %zu bytes)...\n",
               slot & 0xFF, mapper_type, send_size);
        // Ensure any open CMD_ZMX_POLL SPI transaction is closed before starting ROM transfer
        DisableIO();

        EnableIO();
        spi_uio_cmd_cont(CMD_ZMX_ROM_START);
        fpga_spi(((mapper_type & 0x07) << 8) | (slot & 0xFF));
        DisableIO();

        EnableIO();
        spi_uio_cmd_cont(CMD_ZMX_ROM_DATA);
        for (size_t i = 0; i < send_size; i += 2) {
            uint16_t word = send_data[i];
            if (i + 1 < send_size) {
                word |= ((uint16_t)send_data[i + 1]) << 8;
            } else {
                word |= 0xFF00;
            }
            fpga_spi(word);
            for (volatile int d = 0; d < 80; d++) asm volatile("");
        }
        DisableIO();

        EnableIO();
        spi_uio_cmd_cont(CMD_ZMX_ROM_END);
        fpga_spi(0);
        DisableIO();

        printf("[ZMX] SPI ROM delivery complete. MSX_MiSTer booting game directly in hardware!\n");
        return 0;
    }
    printf("[ZMX] SPI hardware functions not linked in this binary.\n");
    return 0;
}

void zmx_set_rom_transfer_callback(RomTransferCallback cb)
{
    g_rom_transfer_cb = cb;
}

void zmx_set_mv2_callbacks(Mv2FrameCallback frame_cb, Mv2StopCallback stop_cb)
{
    g_mv2_frame_cb = frame_cb;
    g_mv2_stop_cb = stop_cb;
}

void zmx_set_mv2_swap_callback(Mv2SwapCallback swap_cb)
{
    g_mv2_swap_cb = swap_cb;
}

void zmx_set_mv2_audio_level_callback(Mv2AudioLevelCallback level_cb)
{
    g_mv2_audio_level_cb = level_cb;
}

int zmx_has_mv2_callback(void)
{
    return (g_mv2_frame_cb != nullptr) ? 1 : 0;
}

int zmx_send_mv2_frame(const unsigned char *vram_12k, int page, const short *pcm_stereo, int pcm_samples)
{
    if (g_mv2_frame_cb) {
        return g_mv2_frame_cb(vram_12k, page, pcm_stereo, pcm_samples);
    }
    return -1;
}

void zmx_swap_mv2_bank(int bank)
{
    if (g_mv2_swap_cb) {
        g_mv2_swap_cb(bank);
    }
}

int zmx_get_mv2_audio_level(void)
{
    if (g_mv2_audio_level_cb) {
        return g_mv2_audio_level_cb();
    }
    return -1;
}

void zmx_mv2_stop_notify(void)
{
    if (g_mv2_stop_cb) {
        g_mv2_stop_cb();
    }
}

int zmx_transfer_rom_to_mister(const unsigned char *data, unsigned int size, int mapper_type, int slot)
{
    printf("[ZMX] zmx_transfer_rom_to_mister: size=%u, mapper=%d, slot=%d\n", size, mapper_type, slot);
    if (!data || size == 0) return -1;
    return zmx_spi_send_rom(data, size, mapper_type, slot);
}

int zmx_mount_rom(const char *filepath)
{
    printf("[ZMX] zmx_mount_rom: %s\n", filepath ? filepath : "null");
    if (!filepath || !strlen(filepath)) return 0;

    if (!loader) {
        char dir[512] = ".";
        strncpy(dir, filepath, sizeof(dir) - 1);
        char *slash = strrchr(dir, '/');
        if (slash) *slash = '\0';
        loader = new CRPMPLoader(dir);
        rpmp = rpmprom = new CRPMPROM16(loader);
        ssm = new SubSlotManager(rpmprom);
    }

    RPMP *new_rpmp = loader->load((char*)filepath, false);
    if (!new_rpmp) {
        printf("[ZMX] Failed to load ROM: %s\n", filepath);
        return 0;
    }

    int mtype = get_mister_mapper_type(new_rpmp->getMapperName());
    zmx_transfer_rom_to_mister(new_rpmp->ROM, new_rpmp->size, mtype, 0x80 /* Auto-select active ZMX slot */);

    direct_rom_mounted = true;

    printf("[ZMX] Successfully delivered ROM to MSX_MiSTer: %s (%dKB, Mapper: %s)\n",
           new_rpmp->getFileName(), new_rpmp->size / 1024, new_rpmp->getMapperName());
    return 1;
}

void zmx_umount_rom()
{
    direct_rom_mounted = false;
    if (spi_uio_cmd_cont && fpga_spi && EnableIO && DisableIO) {
        DisableIO();
        EnableIO();
        spi_uio_cmd_cont(CMD_ZMX_ROM_UNMOUNT);
        fpga_spi(0);
        DisableIO();
    }
    if (rpmprom) {
        rpmp = rpmprom;
        if (ssm) ssm->set(0, rpmp);
        rpmp->install();
        printf("[ZMX] Unmounted direct ROM, restored launcher\n");
    }
}

void reset() 
{
    if (!direct_rom_mounted && rpmp != rpmprom)
    {
        rpmp = rpmprom;
    }
    else if (rpmp)
    {
        rpmp->install();
    }
}

void zmx_plugin_idle(void)
{
    if (!direct_rom_mounted && rpmp) {
        rpmp->idle();
    }
}

int zmx_load_wav_input(const char* filepath)
{
    return load_wav_input(filepath);
}

void zmx_start_wav_input(int loop)
{
    start_wav_input(loop);
}

void zmx_stop_wav_input(void)
{
    stop_wav_input();
}

void zmx_set_wav_volume(float volume)
{
    set_wav_input_volume(volume);
}

void zmx_mix_audio_pcm(int16_t* destPcm, const int16_t* srcPcm, size_t numFrames, int numChannels, float volume)
{
    mix_audio_pcm(destPcm, srcPcm, numFrames, numChannels, volume);
}

void zmx_render_and_mix_mp3_audio(int16_t* destPcm, size_t numFrames, int numChannels, int sampleRate)
{
    render_and_mix_mp3_audio(destPcm, numFrames, numChannels, sampleRate);
}

void zmx_render_and_mix_audio(int16_t* destPcm, size_t numFrames, int numChannels, int sampleRate)
{
    render_and_mix_zmx_audio(destPcm, numFrames, numChannels, sampleRate);
}
}

