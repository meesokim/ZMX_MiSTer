#include "mv2audio.h"

#include <algorithm>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <memory>
#include <vector>
#include <cmath>

template<typename T>
static inline int16_t clamp16(T val) {
    if (val < -32768) return -32768;
    if (val > 32767) return 32767;
    return static_cast<int16_t>(val);
}

#if defined(RASPPI) || defined(NO_THREAD)
namespace std {
    class mutex {
    public:
        void lock() {}
        void unlock() {}
    };
    template<typename T>
    class lock_guard {
    public:
        explicit lock_guard(T&) {}
        ~lock_guard() {}
    };
}
#else
#include <mutex>
#endif

#if defined(_WIN32)
#include <windows.h>
#include <mmsystem.h>
#elif defined(RASPPI)
// Baremetal RASPPI
#else
#include <dlfcn.h>
#endif

#if defined(RASPPI) || defined(MISTER)
#define ZMX_HAS_MINIMP3 1
#define ZMX_HAS_MPG123 0
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"

#else
#define ZMX_HAS_MINIMP3 0
#define ZMX_HAS_MPG123 1

extern "C" {
struct mpg123_handle_struct;
typedef struct mpg123_handle_struct mpg123_handle;
enum mpg123_errors {
    MPG123_DONE = -12,
    MPG123_NEW_FORMAT = -11,
    MPG123_NEED_MORE = -10,
    MPG123_ERR = -1,
    MPG123_OK = 0
};
enum mpg123_channelcount {
    MPG123_MONO = 1,
    MPG123_STEREO = 2
};
enum mpg123_enc {
    MPG123_ENC_SIGNED_16 = 0x0d
};
enum mpg123_parms {
    MPG123_VERBOSE = 0,
    MPG123_FLAGS = 1,
    MPG123_ADD_FLAGS = 2
};
enum mpg123_param_flags {
    MPG123_QUIET = 0x20
};

typedef int (*pfn_mpg123_init)(void);
typedef void (*pfn_mpg123_exit)(void);
typedef mpg123_handle *(*pfn_mpg123_new)(const char* decoder, int *error);
typedef void (*pfn_mpg123_delete)(mpg123_handle *mh);
typedef int (*pfn_mpg123_param)(mpg123_handle *mh, enum mpg123_parms type, long value, double fvalue);
typedef int (*pfn_mpg123_open_feed)(mpg123_handle *mh);
typedef int (*pfn_mpg123_close)(mpg123_handle *mh);
typedef int (*pfn_mpg123_feed)(mpg123_handle *mh, const unsigned char *in, size_t size);
typedef int (*pfn_mpg123_read)(mpg123_handle *mh, unsigned char *out, size_t outsize, size_t *done);
typedef int (*pfn_mpg123_getformat)(mpg123_handle *mh, long *rate, int *channels, int *encoding);
typedef const char* (*pfn_mpg123_plain_strerror)(int errcode);
}

static pfn_mpg123_init p_mpg123_init = nullptr;
static pfn_mpg123_exit p_mpg123_exit = nullptr;
static pfn_mpg123_new p_mpg123_new = nullptr;
static pfn_mpg123_delete p_mpg123_delete = nullptr;
static pfn_mpg123_param p_mpg123_param = nullptr;
static pfn_mpg123_open_feed p_mpg123_open_feed = nullptr;
static pfn_mpg123_close p_mpg123_close = nullptr;
static pfn_mpg123_feed p_mpg123_feed = nullptr;
static pfn_mpg123_read p_mpg123_read = nullptr;
static pfn_mpg123_getformat p_mpg123_getformat = nullptr;
static pfn_mpg123_plain_strerror p_mpg123_plain_strerror = nullptr;

#define mpg123_init p_mpg123_init
#define mpg123_exit p_mpg123_exit
#define mpg123_new p_mpg123_new
#define mpg123_delete p_mpg123_delete
#define mpg123_param p_mpg123_param
#define mpg123_open_feed p_mpg123_open_feed
#define mpg123_close p_mpg123_close
#define mpg123_feed p_mpg123_feed
#define mpg123_read p_mpg123_read
#define mpg123_getformat p_mpg123_getformat
#define mpg123_plain_strerror p_mpg123_plain_strerror

#endif

namespace {

std::mutex g_audioMutex;

std::vector<int16_t> g_wavAudioBuffer; // Stereo 16-bit PCM @ 44100Hz
size_t g_wavAudioPos = 0;
bool g_wavAudioPlaying = false;
bool g_wavAudioLoop = false;
float g_wavAudioVolume = 1.0f;
std::mutex g_wavAudioMutex;

std::vector<int16_t> g_mp3RingBuffer; // Stereo 16-bit PCM @ 44100Hz
std::mutex g_mp3Mutex;

struct WavHeaderInfo {
    uint16_t numChannels = 0;
    uint32_t sampleRate = 0;
    uint16_t bitsPerSample = 0;
    uint16_t audioFormat = 0;
    const uint8_t* pcmData = nullptr;
    size_t pcmDataSize = 0;
};

bool parseWavHeader(const uint8_t* data, size_t size, WavHeaderInfo& info)
{
    if (!data || size < 44) return false;

    if (std::memcmp(data, "RIFF", 4) != 0 || std::memcmp(data + 8, "WAVE", 4) != 0) {
        return false;
    }

    size_t offset = 12;
    bool foundFmt = false;
    bool foundData = false;

    while (offset + 8 <= size) {
        char chunkId[5] = {0};
        std::memcpy(chunkId, data + offset, 4);
        uint32_t chunkSize = *reinterpret_cast<const uint32_t*>(data + offset + 4);
        offset += 8;

        if (offset + chunkSize > size && std::memcmp(chunkId, "data", 4) != 0) {
            break;
        }

        if (std::memcmp(chunkId, "fmt ", 4) == 0 && chunkSize >= 16) {
            info.audioFormat   = *reinterpret_cast<const uint16_t*>(data + offset);
            info.numChannels   = *reinterpret_cast<const uint16_t*>(data + offset + 2);
            info.sampleRate    = *reinterpret_cast<const uint32_t*>(data + offset + 4);
            info.bitsPerSample = *reinterpret_cast<const uint16_t*>(data + offset + 14);
            foundFmt = true;
        } else if (std::memcmp(chunkId, "data", 4) == 0) {
            info.pcmData = data + offset;
            info.pcmDataSize = std::min<size_t>(chunkSize, size - offset);
            foundData = true;
            break;
        }
        offset += chunkSize;
    }

    return foundFmt && foundData && info.numChannels > 0 && info.sampleRate > 0;
}

bool processWavDataToStereo44k(const WavHeaderInfo& info, std::vector<int16_t>& outStereoPcm)
{
    outStereoPcm.clear();
    if (!info.pcmData || info.pcmDataSize == 0) return false;

    size_t bytesPerSample = info.bitsPerSample / 8;
    if (bytesPerSample == 0) return false;

    size_t totalSourceSamples = info.pcmDataSize / bytesPerSample;
    size_t sourceFrames = totalSourceSamples / info.numChannels;
    if (sourceFrames == 0) return false;

    std::vector<int16_t> srcStereo(sourceFrames * 2);

    for (size_t f = 0; f < sourceFrames; ++f) {
        for (int ch = 0; ch < 2; ++ch) {
            int srcCh = (ch < info.numChannels) ? ch : 0;
            size_t sampleIndex = f * info.numChannels + srcCh;
            const uint8_t* ptr = info.pcmData + sampleIndex * bytesPerSample;
            int32_t sampleVal = 0;

            if (info.bitsPerSample == 8) {
                sampleVal = (static_cast<int32_t>(*ptr) - 128) * 256;
            } else if (info.bitsPerSample == 16) {
                sampleVal = *reinterpret_cast<const int16_t*>(ptr);
            } else if (info.bitsPerSample == 24) {
                int32_t raw = (ptr[0]) | (ptr[1] << 8) | (ptr[2] << 16);
                if (raw & 0x800000) raw |= 0xFF000000;
                sampleVal = raw >> 8;
            } else if (info.bitsPerSample == 32) {
                if (info.audioFormat == 3) {
                    float fVal = *reinterpret_cast<const float*>(ptr);
                    sampleVal = static_cast<int32_t>(std::clamp(fVal * 32767.0f, -32768.0f, 32767.0f));
                } else {
                    sampleVal = (*reinterpret_cast<const int32_t*>(ptr)) >> 16;
                }
            }

            srcStereo[f * 2 + ch] = static_cast<int16_t>(std::clamp<int32_t>(sampleVal, -32768, 32767));
        }
    }

    if (info.sampleRate == 44100) {
        outStereoPcm = std::move(srcStereo);
        return true;
    }

    double ratio = 44100.0 / static_cast<double>(info.sampleRate);
    size_t targetFrames = static_cast<size_t>(sourceFrames * ratio);
    outStereoPcm.resize(targetFrames * 2);

    for (size_t f = 0; f < targetFrames; ++f) {
        double srcPos = static_cast<double>(f) / ratio;
        size_t idx0 = static_cast<size_t>(srcPos);
        size_t idx1 = std::min(idx0 + 1, sourceFrames - 1);
        double frac = srcPos - idx0;

        for (int ch = 0; ch < 2; ++ch) {
            double s0 = srcStereo[idx0 * 2 + ch];
            double s1 = srcStereo[idx1 * 2 + ch];
            double interp = s0 + frac * (s1 - s0);
            outStereoPcm[f * 2 + ch] = static_cast<int16_t>(std::clamp(interp, -32768.0, 32767.0));
        }
    }

    return true;
}

#if defined(_WIN32)
int g_audioLogEnabled = -1;

bool isAudioLogEnabled()
{
    if (g_audioLogEnabled < 0) {
        char value[8] = {0};
        DWORD len = GetEnvironmentVariableA("ZMX_AUDIO_LOG", value, sizeof(value));
        g_audioLogEnabled = (len > 0) ? 1 : 0;
    }
    return g_audioLogEnabled != 0;
}

void audioLog(const char* format, ...)
{
    if (!isAudioLogEnabled()) {
        return;
    }

    FILE* file = fopen("zmx_audio.log", "a");
    if (!file) {
        return;
    }

    va_list args;
    va_start(args, format);
    vfprintf(file, format, args);
    va_end(args);
    fprintf(file, "\n");
    fclose(file);
}
#else
void audioLog(const char* format, ...)
{
    (void)format;
}
#endif

#if defined(SDL_MAJOR_VERSION)
SDL_AudioDeviceID g_audioDevice = 0;
SDL_AudioSpec g_audioSpec{};
bool g_sdlReady = false;
bool g_audioReady = false;
int g_audioRate = 0;
int g_audioChannels = 0;

bool ensureAudioDevice(int rate, int channels)
{
    static bool openAttempted = false;
    if (openAttempted) {
        return g_audioReady;
    }
    openAttempted = true;

    if (rate <= 0) {
        rate = 44100;
    }
    if (channels != 1 && channels != 2) {
        channels = 2;
    }

    if (!g_sdlReady) {
        if (SDL_WasInit(SDL_INIT_AUDIO) == 0) {
            if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
                return false;
            }
        }
        g_sdlReady = true;
    }

    if (g_audioReady && g_audioRate == rate && g_audioChannels == channels) {
        return true;
    }

    if (g_audioReady && g_audioDevice != 0) {
        SDL_CloseAudioDevice(g_audioDevice);
        g_audioDevice = 0;
        g_audioReady = false;
    }

    SDL_AudioSpec want{};
    want.freq = rate;
    want.format = AUDIO_S16SYS;
    want.channels = static_cast<Uint8>(channels);
    want.samples = 2048;
    want.callback = nullptr;

    g_audioDevice = SDL_OpenAudioDevice(nullptr, 0, &want, &g_audioSpec, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE | SDL_AUDIO_ALLOW_CHANNELS_CHANGE);
    if (g_audioDevice == 0) {
        return false;
    }

    SDL_PauseAudioDevice(g_audioDevice, 0);
    g_audioReady = true;
    g_audioRate = g_audioSpec.freq;
    g_audioChannels = g_audioSpec.channels;
    return true;
}

void queuePcm(const uint8_t* pcm, std::size_t pcmBytes)
{
    if (!pcm || pcmBytes == 0 || !g_audioReady || g_audioDevice == 0) {
        return;
    }

    std::vector<uint8_t> mixedBuf;
    const uint8_t* finalPcm = pcm;

    {
        std::lock_guard<std::mutex> lock(g_wavAudioMutex);
        if (g_wavAudioPlaying && !g_wavAudioBuffer.empty()) {
            mixedBuf.assign(pcm, pcm + pcmBytes);
            int16_t* samples = reinterpret_cast<int16_t*>(mixedBuf.data());
            size_t totalSamples = pcmBytes / sizeof(int16_t);
            int channels = (g_audioChannels > 0) ? g_audioChannels : 2;
            size_t frames = totalSamples / channels;

            float vol = g_wavAudioVolume;
            size_t totalFrames = g_wavAudioBuffer.size() / 2;

            for (size_t f = 0; f < frames; ++f) {
                if (g_wavAudioPos >= totalFrames) {
                    if (g_wavAudioLoop) {
                        g_wavAudioPos = 0;
                    } else {
                        g_wavAudioPlaying = false;
                        break;
                    }
                }

                int16_t wavL = g_wavAudioBuffer[g_wavAudioPos * 2];
                int16_t wavR = g_wavAudioBuffer[g_wavAudioPos * 2 + 1];

                int32_t mixL = samples[f * channels] + static_cast<int32_t>(wavL * vol);
                samples[f * channels] = clamp16(mixL);

                int rCh = (channels > 1) ? 1 : 0;
                int32_t mixR = samples[f * channels + rCh] + static_cast<int32_t>(wavR * vol);
                samples[f * channels + rCh] = clamp16(mixR);

                g_wavAudioPos++;
            }
            finalPcm = mixedBuf.data();
        }
    }

    Uint32 queued = SDL_GetQueuedAudioSize(g_audioDevice);
    const Uint32 maxQueueBytes = static_cast<Uint32>(g_audioSpec.freq * g_audioSpec.channels * sizeof(int16_t) * 2);
    if (queued > maxQueueBytes) {
        SDL_ClearQueuedAudio(g_audioDevice);
    }

    SDL_QueueAudio(g_audioDevice, finalPcm, static_cast<Uint32>(pcmBytes));
}
#elif defined(_WIN32)
HWAVEOUT g_waveOut = nullptr;
bool g_audioReady = false;
int g_audioRate = 0;
int g_audioChannels = 0;
unsigned long g_waveBlocks = 0;
unsigned long g_waveBytes = 0;

struct WaveBlock {
    WAVEHDR header{};
    std::vector<uint8_t> data;
};

std::vector<std::unique_ptr<WaveBlock>> g_pendingBlocks;
size_t g_pendingBytes = 0;
const size_t g_maxPendingBytes = 176400 * 3;

void logWaveError(const char* where, MMRESULT code)
{
    char text[MAXERRORLENGTH] = {0};
    if (waveOutGetErrorTextA(code, text, MAXERRORLENGTH) != MMSYSERR_NOERROR) {
        audioLog("%s failed code=%u", where, (unsigned)code);
        return;
    }
    audioLog("%s failed code=%u msg=%s", where, (unsigned)code, text);
}

void clearPendingBlocks()
{
    for (auto& block : g_pendingBlocks) {
        if (!block) {
            continue;
        }
        waveOutUnprepareHeader(g_waveOut, &block->header, sizeof(block->header));
    }
    g_pendingBlocks.clear();
    g_pendingBytes = 0;
}

void cleanupDoneBlocks()
{
    if (g_pendingBlocks.empty()) {
        return;
    }

    for (auto it = g_pendingBlocks.begin(); it != g_pendingBlocks.end();) {
        WaveBlock* block = it->get();
        if (!block) {
            it = g_pendingBlocks.erase(it);
            continue;
        }

        if ((block->header.dwFlags & WHDR_DONE) != 0) {
            waveOutUnprepareHeader(g_waveOut, &block->header, sizeof(block->header));
            if (g_pendingBytes >= block->data.size()) {
                g_pendingBytes -= block->data.size();
            } else {
                g_pendingBytes = 0;
            }
            it = g_pendingBlocks.erase(it);
            continue;
        }

        ++it;
    }
}

bool ensureAudioDevice(int rate, int channels)
{
    if (rate <= 0) {
        rate = 44100;
    }
    if (channels != 1 && channels != 2) {
        channels = 2;
    }

    if (g_audioReady && g_audioRate == rate && g_audioChannels == channels) {
        return true;
    }

    if (g_waveOut != nullptr) {
        waveOutReset(g_waveOut);
        cleanupDoneBlocks();
        clearPendingBlocks();
        waveOutClose(g_waveOut);
        g_waveOut = nullptr;
        g_audioReady = false;
    }

    WAVEFORMATEX waveFormat{};
    waveFormat.wFormatTag = WAVE_FORMAT_PCM;
    waveFormat.nChannels = static_cast<WORD>(channels);
    waveFormat.nSamplesPerSec = static_cast<DWORD>(rate);
    waveFormat.wBitsPerSample = 16;
    waveFormat.nBlockAlign = static_cast<WORD>(waveFormat.nChannels * (waveFormat.wBitsPerSample / 8));
    waveFormat.nAvgBytesPerSec = waveFormat.nSamplesPerSec * waveFormat.nBlockAlign;

    MMRESULT openRc = waveOutOpen(&g_waveOut, WAVE_MAPPER, &waveFormat, 0, 0, CALLBACK_NULL);
    if (openRc != MMSYSERR_NOERROR) {
        logWaveError("waveOutOpen", openRc);
        g_waveOut = nullptr;
        return false;
    }

    MMRESULT volumeRc = waveOutSetVolume(g_waveOut, 0xFFFFFFFFu);
    if (volumeRc != MMSYSERR_NOERROR) {
        logWaveError("waveOutSetVolume", volumeRc);
    }

    g_audioReady = true;
    g_audioRate = rate;
    g_audioChannels = channels;
    g_waveBlocks = 0;
    g_waveBytes = 0;
    g_pendingBytes = 0;
    g_pendingBlocks.clear();
    audioLog("waveOutOpen ok rate=%d channels=%d", rate, channels);
    return true;
}

void queuePcm(const uint8_t* pcm, std::size_t pcmBytes)
{
    if (!pcm || pcmBytes == 0 || !g_audioReady || g_waveOut == nullptr) {
        return;
    }

    cleanupDoneBlocks();

    if (g_pendingBytes + pcmBytes > g_maxPendingBytes) {
        audioLog("waveOut backlog pending=%zu drop=%zu", g_pendingBytes, pcmBytes);
        return;
    }

    std::vector<uint8_t> mixedBuf;
    const uint8_t* finalPcm = pcm;

    {
        std::lock_guard<std::mutex> lock(g_wavAudioMutex);
        if (g_wavAudioPlaying && !g_wavAudioBuffer.empty()) {
            mixedBuf.assign(pcm, pcm + pcmBytes);
            int16_t* samples = reinterpret_cast<int16_t*>(mixedBuf.data());
            size_t totalSamples = pcmBytes / sizeof(int16_t);
            int channels = (g_audioChannels > 0) ? g_audioChannels : 2;
            size_t frames = totalSamples / channels;

            float vol = g_wavAudioVolume;
            size_t totalFrames = g_wavAudioBuffer.size() / 2;

            for (size_t f = 0; f < frames; ++f) {
                if (g_wavAudioPos >= totalFrames) {
                    if (g_wavAudioLoop) {
                        g_wavAudioPos = 0;
                    } else {
                        g_wavAudioPlaying = false;
                        break;
                    }
                }

                int16_t wavL = g_wavAudioBuffer[g_wavAudioPos * 2];
                int16_t wavR = g_wavAudioBuffer[g_wavAudioPos * 2 + 1];

                int32_t mixL = samples[f * channels] + static_cast<int32_t>(wavL * vol);
                samples[f * channels] = clamp16(mixL);

                int rCh = (channels > 1) ? 1 : 0;
                int32_t mixR = samples[f * channels + rCh] + static_cast<int32_t>(wavR * vol);
                samples[f * channels + rCh] = clamp16(mixR);

                g_wavAudioPos++;
            }
            finalPcm = mixedBuf.data();
        }
    }

    std::unique_ptr<WaveBlock> block(new WaveBlock());
    block->data.assign(finalPcm, finalPcm + pcmBytes);
    block->header.lpData = reinterpret_cast<LPSTR>(block->data.data());
    block->header.dwBufferLength = static_cast<DWORD>(block->data.size());

    MMRESULT prepareRc = waveOutPrepareHeader(g_waveOut, &block->header, sizeof(block->header));
    if (prepareRc != MMSYSERR_NOERROR) {
        logWaveError("waveOutPrepareHeader", prepareRc);
        return;
    }

    MMRESULT writeRc = waveOutWrite(g_waveOut, &block->header, sizeof(block->header));
    if (writeRc != MMSYSERR_NOERROR) {
        logWaveError("waveOutWrite", writeRc);
        waveOutUnprepareHeader(g_waveOut, &block->header, sizeof(block->header));
        return;
    }

    g_pendingBytes += block->data.size();
    g_pendingBlocks.push_back(std::move(block));

    g_waveBlocks++;
    g_waveBytes += static_cast<unsigned long>(pcmBytes);
}
#else
bool ensureAudioDevice(int rate, int channels)
{
    (void)rate;
    (void)channels;
    return false;
}

void queuePcm(const uint8_t* pcm, std::size_t pcmBytes)
{
    (void)pcm;
    (void)pcmBytes;
}
#endif

#if ZMX_HAS_MPG123
mpg123_handle* g_mpg = nullptr;
long g_rate = 44100;
int g_channels = 2;
int g_encoding = MPG123_ENC_SIGNED_16;
bool g_mpgReady = false;

bool loadMpg123Library()
{
    static bool loaded = false;
    if (loaded) return true;

    void* h = nullptr;
#if defined(_WIN32)
    h = (void*)LoadLibraryA("libmpg123-0.dll");
    if (!h) h = (void*)LoadLibraryA("mpg123.dll");
#else
    h = dlopen("libmpg123.so.0", RTLD_LAZY | RTLD_GLOBAL);
    if (!h) h = dlopen("libmpg123.so", RTLD_LAZY | RTLD_GLOBAL);
#endif
    if (!h) return false;

#if defined(_WIN32)
#define LOAD_SYM(name) p_##name = (pfn_##name)GetProcAddress((HMODULE)h, #name)
#else
#define LOAD_SYM(name) p_##name = (pfn_##name)dlsym(h, #name)
#endif

    LOAD_SYM(mpg123_init);
    LOAD_SYM(mpg123_exit);
    LOAD_SYM(mpg123_new);
    LOAD_SYM(mpg123_delete);
    LOAD_SYM(mpg123_param);
    LOAD_SYM(mpg123_open_feed);
    LOAD_SYM(mpg123_close);
    LOAD_SYM(mpg123_feed);
    LOAD_SYM(mpg123_read);
    LOAD_SYM(mpg123_getformat);
    LOAD_SYM(mpg123_plain_strerror);

    if (p_mpg123_init && p_mpg123_new && p_mpg123_feed && p_mpg123_read) {
        loaded = true;
        return true;
    }
    return false;
}

bool ensureMpg123()
{
    if (g_mpgReady) {
        return true;
    }

    if (!loadMpg123Library()) {
        audioLog("loadMpg123Library failed");
        return false;
    }

    if (mpg123_init() != MPG123_OK) {
        audioLog("mpg123_init failed");
        return false;
    }

    int err = MPG123_OK;
    g_mpg = mpg123_new(nullptr, &err);
    if (!g_mpg) {
        audioLog("mpg123_new failed err=%d", err);
        mpg123_exit();
        return false;
    }

    int openRc = mpg123_open_feed(g_mpg);
    (void)openRc;
    g_mpgReady = true;
    audioLog("mpg123 ready");
    return true;
}
#endif

#define MP3_RING_SAMPLES 131072
static int16_t s_mp3Ring[MP3_RING_SAMPLES];
static size_t s_mp3WritePos = 0;
static size_t s_mp3ReadPos = 0;
static size_t s_mp3Available = 0;

static inline void pushStereoSample(int16_t l, int16_t r) {
    if (s_mp3Available + 2 > MP3_RING_SAMPLES) {
        s_mp3ReadPos = (s_mp3ReadPos + 2) & (MP3_RING_SAMPLES - 1);
        s_mp3Available -= 2;
    }
    s_mp3Ring[s_mp3WritePos] = l;
    s_mp3Ring[(s_mp3WritePos + 1) & (MP3_RING_SAMPLES - 1)] = r;
    s_mp3WritePos = (s_mp3WritePos + 2) & (MP3_RING_SAMPLES - 1);
    s_mp3Available += 2;
}

void pushMp3Pcm(const uint8_t* pcmBytesData, size_t pcmBytes, int rate, int channels)
{
    if (!pcmBytesData || pcmBytes == 0) return;

    size_t numSamples = pcmBytes / sizeof(int16_t);
    if (numSamples == 0) return;

    if (channels <= 0) channels = 2;
    size_t srcFrames = numSamples / channels;
    if (srcFrames == 0) return;

    const int16_t* srcSamples = reinterpret_cast<const int16_t*>(pcmBytesData);

    std::lock_guard<std::mutex> lock(g_mp3Mutex);

    if (rate == 44100 || rate <= 0) {
        for (size_t f = 0; f < srcFrames; ++f) {
            int16_t l = srcSamples[f * channels];
            int16_t r = (channels > 1) ? srcSamples[f * channels + 1] : l;
            pushStereoSample(l, r);
        }
    } else {
        uint32_t step = (static_cast<uint64_t>(rate) << 16) / 44100;
        size_t targetFrames = (static_cast<uint64_t>(srcFrames) * 44100) / rate;
        uint32_t pos = 0;
        for (size_t f = 0; f < targetFrames; ++f) {
            size_t idx0 = pos >> 16;
            size_t idx1 = (idx0 + 1 < srcFrames) ? idx0 + 1 : srcFrames - 1;
            int32_t frac = pos & 0xFFFF;

            int16_t s0_l = srcSamples[idx0 * channels];
            int16_t s0_r = (channels > 1) ? srcSamples[idx0 * channels + 1] : s0_l;
            int16_t s1_l = srcSamples[idx1 * channels];
            int16_t s1_r = (channels > 1) ? srcSamples[idx1 * channels + 1] : s1_l;

            int32_t mixL = s0_l + ((frac * (s1_l - s0_l)) >> 16);
            int32_t mixR = s0_r + ((frac * (s1_r - s0_r)) >> 16);
            pushStereoSample(clamp16(mixL), clamp16(mixR));
            pos += step;
        }
    }
}

#if ZMX_HAS_MPG123
void decodeAndQueue(const uint8_t* mp3, std::size_t mp3Bytes)
{
    if (!mp3 || mp3Bytes == 0) {
        return;
    }
    if (!ensureMpg123()) {
        return;
    }

    int feedRc = mpg123_feed(g_mpg, mp3, mp3Bytes);

    size_t outCapacity = 16384;
    std::vector<uint8_t> pcm(outCapacity);
    size_t totalOut = 0;

    int maxLoops = 100;
    while (maxLoops-- > 0) {
        size_t outDone = 0;
        int rc = mpg123_read(g_mpg, pcm.data(), outCapacity, &outDone);

        if (rc == MPG123_NEW_FORMAT) {
            mpg123_getformat(g_mpg, &g_rate, &g_channels, &g_encoding);
            audioLog("mpg123 format rate=%ld channels=%d encoding=%d", g_rate, g_channels, g_encoding);
        }

        if (outDone > 0) {
            totalOut += outDone;
            pushMp3Pcm(pcm.data(), outDone, static_cast<int>(g_rate), g_channels);
            queuePcm(pcm.data(), outDone);
        }

        if (rc == MPG123_NEED_MORE || rc == MPG123_DONE || (outDone == 0 && rc != MPG123_OK && rc != MPG123_NEW_FORMAT)) {
            break;
        }
    }
    audioLog("decodeAndQueue in=%zu out=%zu", mp3Bytes, totalOut);
}
#elif ZMX_HAS_MINIMP3
static mp3dec_t g_mp3d;
static bool g_mp3d_inited = false;
static uint8_t s_mp3StreamBuf[65536];
static size_t s_mp3StreamLen = 0;

void decodeAndQueue(const uint8_t* mp3, std::size_t mp3Bytes)
{
    if (!mp3 || mp3Bytes == 0) return;
    if (!g_mp3d_inited) {
        mp3dec_init(&g_mp3d);
        g_mp3d_inited = true;
        s_mp3StreamLen = 0;
    }

    if (s_mp3StreamLen + mp3Bytes > sizeof(s_mp3StreamBuf)) {
        s_mp3StreamLen = 0;
    }
    memcpy(s_mp3StreamBuf + s_mp3StreamLen, mp3, mp3Bytes);
    s_mp3StreamLen += mp3Bytes;

    size_t offset = 0;
    while (s_mp3StreamLen - offset >= 512) {
        mp3dec_frame_info_t info;
        int16_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
        int samples = mp3dec_decode_frame(&g_mp3d, s_mp3StreamBuf + offset, s_mp3StreamLen - offset, pcm, &info);
        if (info.frame_bytes <= 0) {
            break;
        }
        if (samples > 0) {
            pushMp3Pcm(reinterpret_cast<const uint8_t*>(pcm),
                       samples * info.channels * sizeof(int16_t),
                       info.hz, info.channels);
        }
        offset += info.frame_bytes;
    }

    if (offset > 0) {
        if (offset < s_mp3StreamLen) {
            memmove(s_mp3StreamBuf, s_mp3StreamBuf + offset, s_mp3StreamLen - offset);
            s_mp3StreamLen -= offset;
        } else {
            s_mp3StreamLen = 0;
        }
    }
}
#endif

}

/* Provide fallback definitions when mpg123 is not available */
#if !ZMX_HAS_MPG123
long g_rate = 44100;
int g_channels = 2;
int g_encoding = 0;
#endif

extern "C" void init_mp3(void)
{
    audioLog("init_mp3 called");
    std::lock_guard<std::mutex> lock(g_mp3Mutex);
    s_mp3WritePos = 0;
    s_mp3ReadPos = 0;
    s_mp3Available = 0;
#if ZMX_HAS_MINIMP3
    mp3dec_init(&g_mp3d);
    g_mp3d_inited = true;
    s_mp3StreamLen = 0;
#endif
#if defined(SDL_MAJOR_VERSION) || defined(_WIN32)
    std::lock_guard<std::mutex> lockAudio(g_audioMutex);
    if (!ensureAudioDevice(static_cast<int>(g_rate), g_channels)) {
        audioLog("init_mp3 ensureAudioDevice failed");
        return;
    }
#endif

#if ZMX_HAS_MPG123
    ensureMpg123();
#endif
}

extern "C" void play_mp3(const uint8_t* block, std::size_t blockSize)
{
    if (!block || blockSize < 2) {
        audioLog("play_mp3 invalid block size=%zu", blockSize);
        return;
    }

    const uint8_t mp3Code = block[0];
    if (mp3Code == 0) {
        audioLog("play_mp3 empty audio code=0");
        return;
    }

    const std::size_t mp3Len = static_cast<std::size_t>(mp3Code) * 32;
    if (blockSize < (1 + mp3Len)) {
        audioLog("play_mp3 invalid len code=%u blockSize=%zu", (unsigned)mp3Code, blockSize);
        return;
    }

    audioLog("play_mp3 code=%u len=%zu hdr=%02x %02x %02x %02x", (unsigned)mp3Code, mp3Len,
             block[1], block[2], block[3], block[4]);

#if ZMX_HAS_MPG123 || ZMX_HAS_MINIMP3
    decodeAndQueue(block + 1, mp3Len);
#else
    (void)mp3Len;
#endif
}

/* --- WAV Audio Input & Mixing API Implementation --- */

extern "C" size_t pop_mp3_pcm(int16_t* outStereo, size_t maxStereoSamples)
{
    if (!outStereo || maxStereoSamples == 0) return 0;
    std::lock_guard<std::mutex> lock(g_mp3Mutex);
    size_t availPairs = s_mp3Available / 2;
    size_t count = (availPairs < maxStereoSamples) ? availPairs : maxStereoSamples;
    for (size_t i = 0; i < count; ++i) {
        outStereo[i * 2]     = s_mp3Ring[s_mp3ReadPos];
        outStereo[i * 2 + 1] = s_mp3Ring[(s_mp3ReadPos + 1) & (MP3_RING_SAMPLES - 1)];
        s_mp3ReadPos = (s_mp3ReadPos + 2) & (MP3_RING_SAMPLES - 1);
        s_mp3Available -= 2;
    }
    return count;
}

extern "C" size_t get_mp3_queued_samples(void)
{
    std::lock_guard<std::mutex> lock(g_mp3Mutex);
    return s_mp3Available / 2;
}

extern "C" int load_wav_input_data(const uint8_t* wavBytes, size_t size)
{
    WavHeaderInfo info;
    if (!parseWavHeader(wavBytes, size, info)) {
        return 0;
    }
    std::lock_guard<std::mutex> lock(g_wavAudioMutex);
    if (!processWavDataToStereo44k(info, g_wavAudioBuffer)) {
        return 0;
    }
    g_wavAudioPos = 0;
    g_wavAudioPlaying = true;
    return 1;
}

extern "C" int load_wav_input(const char* filepath)
{
    if (!filepath || !filepath[0]) return 0;
    FILE* f = fopen(filepath, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 44) { fclose(f); return 0; }
    std::vector<uint8_t> buf(sz);
    size_t r = fread(buf.data(), 1, sz, f);
    fclose(f);
    if (r != static_cast<size_t>(sz)) return 0;
    return load_wav_input_data(buf.data(), buf.size());
}

extern "C" void start_wav_input(int loop)
{
    std::lock_guard<std::mutex> lock(g_wavAudioMutex);
    g_wavAudioLoop = (loop != 0);
    g_wavAudioPlaying = !g_wavAudioBuffer.empty();
}

extern "C" void stop_wav_input(void)
{
    std::lock_guard<std::mutex> lock(g_wavAudioMutex);
    g_wavAudioPlaying = false;
    g_wavAudioPos = 0;
}

extern "C" void pause_wav_input(void)
{
    std::lock_guard<std::mutex> lock(g_wavAudioMutex);
    g_wavAudioPlaying = false;
}

extern "C" void set_wav_input_volume(float volume)
{
    std::lock_guard<std::mutex> lock(g_wavAudioMutex);
    g_wavAudioVolume = std::clamp(volume, 0.0f, 2.0f);
}

extern "C" float get_wav_input_volume(void)
{
    std::lock_guard<std::mutex> lock(g_wavAudioMutex);
    return g_wavAudioVolume;
}

extern "C" int is_wav_input_playing(void)
{
    std::lock_guard<std::mutex> lock(g_wavAudioMutex);
    return g_wavAudioPlaying ? 1 : 0;
}

extern "C" size_t get_wav_input_position(void)
{
    std::lock_guard<std::mutex> lock(g_wavAudioMutex);
    return g_wavAudioPos;
}

extern "C" size_t get_wav_input_length(void)
{
    std::lock_guard<std::mutex> lock(g_wavAudioMutex);
    return g_wavAudioBuffer.size() / 2;
}

extern "C" void mix_audio_pcm(int16_t* destPcm, const int16_t* srcPcm, size_t numFrames, int numChannels, float volume)
{
    if (!destPcm || !srcPcm || numFrames == 0 || numChannels == 0) return;
    size_t totalSamples = numFrames * numChannels;
    for (size_t i = 0; i < totalSamples; ++i) {
        int32_t mixed = destPcm[i] + static_cast<int32_t>(srcPcm[i] * volume);
        destPcm[i] = clamp16(mixed);
    }
}

extern "C" void render_and_mix_wav_audio(int16_t* destPcm, size_t numFrames, int numChannels, int sampleRate)
{
    (void)sampleRate;
    std::lock_guard<std::mutex> lock(g_wavAudioMutex);
    if (!g_wavAudioPlaying || g_wavAudioBuffer.empty() || !destPcm || numFrames == 0) {
        return;
    }

    float vol = g_wavAudioVolume;
    size_t totalFrames = g_wavAudioBuffer.size() / 2;

    for (size_t f = 0; f < numFrames; ++f) {
        if (g_wavAudioPos >= totalFrames) {
            if (g_wavAudioLoop) {
                g_wavAudioPos = 0;
            } else {
                g_wavAudioPlaying = false;
                break;
            }
        }

        int16_t wavL = g_wavAudioBuffer[g_wavAudioPos * 2];
        int16_t wavR = g_wavAudioBuffer[g_wavAudioPos * 2 + 1];

        int32_t mixL = destPcm[f * numChannels] + static_cast<int32_t>(wavL * vol);
        destPcm[f * numChannels] = clamp16(mixL);

        int rCh = (numChannels > 1) ? 1 : 0;
        int32_t mixR = destPcm[f * numChannels + rCh] + static_cast<int32_t>(wavR * vol);
        destPcm[f * numChannels + rCh] = clamp16(mixR);

        g_wavAudioPos++;
    }
}

extern "C" void render_and_mix_mp3_audio(int16_t* destPcm, size_t numFrames, int numChannels, int sampleRate)
{
    (void)sampleRate;
    if (!destPcm || numFrames == 0 || numChannels == 0) return;

    std::lock_guard<std::mutex> lock(g_mp3Mutex);
    size_t availableFrames = s_mp3Available / 2;
    if (availableFrames == 0) return;

    size_t framesToMix = (numFrames < availableFrames) ? numFrames : availableFrames;

    for (size_t f = 0; f < framesToMix; ++f) {
        int16_t mp3L = s_mp3Ring[s_mp3ReadPos];
        int16_t mp3R = s_mp3Ring[(s_mp3ReadPos + 1) & (MP3_RING_SAMPLES - 1)];
        s_mp3ReadPos = (s_mp3ReadPos + 2) & (MP3_RING_SAMPLES - 1);

        int32_t mixL = destPcm[f * numChannels] + mp3L;
        destPcm[f * numChannels] = clamp16(mixL);

        int rCh = (numChannels > 1) ? 1 : 0;
        int32_t mixR = destPcm[f * numChannels + rCh] + mp3R;
        destPcm[f * numChannels + rCh] = clamp16(mixR);
    }

    s_mp3Available -= framesToMix * 2;
}

extern "C" void render_and_mix_zmx_audio(int16_t* destPcm, size_t numFrames, int numChannels, int sampleRate)
{
    render_and_mix_mp3_audio(destPcm, numFrames, numChannels, sampleRate);
    render_and_mix_wav_audio(destPcm, numFrames, numChannels, sampleRate);
}

extern "C" void update_wav_audio_feeder(void)
{
#if defined(SDL_MAJOR_VERSION)
    if (!g_audioReady || g_audioDevice == 0) return;

    {
        std::lock_guard<std::mutex> lock(g_wavAudioMutex);
        if (!g_wavAudioPlaying || g_wavAudioBuffer.empty()) return;
    }

    Uint32 queued = SDL_GetQueuedAudioSize(g_audioDevice);
    Uint32 targetMinBytes = static_cast<Uint32>(g_audioSpec.freq * g_audioSpec.channels * sizeof(int16_t) * 0.1);
    if (queued < targetMinBytes) {
        size_t frames = 1024;
        int channels = (g_audioChannels > 0) ? g_audioChannels : 2;
        std::vector<int16_t> silence(frames * channels, 0);
        queuePcm(reinterpret_cast<const uint8_t*>(silence.data()), silence.size() * sizeof(int16_t));
    }
#endif
}

