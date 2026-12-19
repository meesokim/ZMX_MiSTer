#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void init_mp3(void);
void play_mp3(const uint8_t* block, size_t blockSize);
size_t pop_mp3_pcm(int16_t* outStereo, size_t maxStereoSamples);
size_t get_mp3_queued_samples(void);

/* WAV Audio Input & Mixing Functions */
int load_wav_input(const char* filepath);
int load_wav_input_data(const uint8_t* wavBytes, size_t size);
void start_wav_input(int loop);
void stop_wav_input(void);
void pause_wav_input(void);
void set_wav_input_volume(float volume);
float get_wav_input_volume(void);
int is_wav_input_playing(void);
size_t get_wav_input_position(void);
size_t get_wav_input_length(void);

void mix_audio_pcm(int16_t* destPcm, const int16_t* srcPcm, size_t numFrames, int numChannels, float volume);
void render_and_mix_wav_audio(int16_t* destPcm, size_t numFrames, int numChannels, int sampleRate);
void render_and_mix_mp3_audio(int16_t* destPcm, size_t numFrames, int numChannels, int sampleRate);
void render_and_mix_zmx_audio(int16_t* destPcm, size_t numFrames, int numChannels, int sampleRate);
void update_wav_audio_feeder(void);

#ifdef __cplusplus
}
#endif
