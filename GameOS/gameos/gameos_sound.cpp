#include "gameos.hpp"
#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
#include "utils/vec.h"
#include "utils/audio_pan.h"
#include "gos_mods.h"

static const DWORD INVALID_AUDIO_ID = -1;
static const DWORD MAX_VOLUME = 254;

// SDL3_mixer: each of the game's channels is a MIX_Track, and a sound is a
// MIX_Audio, which the mixer converts to its own format as it plays. Video
// sound has a track of its own, fed by an SDL_AudioStream.

// SDL2_mixer played every sound at the chunk's volume (50 of 128) times the
// channel's (Mix_Volume, at most 128): the same levels as a track's gain
static const float CHUNK_GAIN = 50.0f / 128.0f;

class gosAudio {

    public:

        static gosAudio* makeAudio(MIX_Audio* audio) {
            return new gosAudio(audio);
        }

        static void destroyAudio(gosAudio* paudio) {
            delete paudio;
        }

        MIX_Audio* mix_audio() const { return mix_audio_; }

    private:

        explicit gosAudio(MIX_Audio* audio): mix_audio_(audio) {}

        // a track still playing it keeps its own reference
        ~gosAudio() {
            MIX_DestroyAudio(mix_audio_);
        }

        MIX_Audio* mix_audio_;
};

class gosStreamedAudio {
    public:

        static gosStreamedAudio* makeStreamedAudio(SDL_AudioFormat fmt, int channels, int freq);
        static void destroyStreamedAudio(gosStreamedAudio* paudio);
        void queueData(const void* data, uint32_t size);
        // the mixer is going: its track goes with it, the stream stays
        void dropTrack() { MIX_DestroyTrack(track_); track_ = 0; }

    private:

        gosStreamedAudio():stream_(0), track_(0), silence_(), silence_bytes_(0) {}
        ~gosStreamedAudio() { }

        // the mixer asks for more than the video has sent: silence for the
        // rest, as SDL2's music hook mixed it, so the track never runs dry
        // (and stops) between two of the video's frames
        static void SDLCALL padWithSilence(void* user, SDL_AudioStream* stream, int additional_amount, int total_amount);

        SDL_AudioStream* stream_;
        MIX_Track* track_;
        // silence in the video's format, whole sample frames of it, filled
        // once: the mixer's thread only copies from it
        uint8_t silence_[4096];
        int silence_bytes_;
};

class SoundEngine {

    public:
        SoundEngine():frequency_(0), format_(SDL_AUDIO_UNKNOWN), channels_(0), chunksize_(0), mixer_(NULL), tracks_(), loop_options_(0), is_initialized_(false), channel_info_() {}
        bool init(int frequency, bool b_fmt_16_bit, bool b_fmt_signed, bool b_stereo);
        void update();
        void destroy();

        size_t addAudio(gosAudio* audio) {
            gosASSERT(audio);
            audioList_.push_back(audio);
            return audioList_.size()-1;
        }

        size_t addStreamedAudio(gosStreamedAudio* audio) {
            gosASSERT(audio);
            streamedAudioList_.push_back(audio);
            return streamedAudioList_.size()-1;
        }

        gosAudio* getAudio(DWORD audio_id) {
            // TODO: return default audio
            if(audio_id == INVALID_AUDIO_ID) {
                return NULL;
            }
            gosASSERT(audioList_.size() > audio_id);
            gosASSERT(audioList_[audio_id] != 0);
            return audioList_[audio_id];
        }

        gosStreamedAudio* getStreamedAudio(DWORD audio_id) {
            // TODO: return default audio
            if(audio_id == INVALID_AUDIO_ID) {
                return NULL;
            }
            gosASSERT(streamedAudioList_.size() > audio_id);
            gosASSERT(streamedAudioList_[audio_id] != 0);
            return streamedAudioList_[audio_id];
        }

        void deleteAudio(gosAudio* audio) {
            gosAudio::destroyAudio(audio);
            std::vector<gosAudio*>::iterator it = std::remove(audioList_.begin(), audioList_.end(), audio);
            audioList_.erase(it, audioList_.end());
        }

        // a skipped video's sound ends with it
        void deleteStreamedAudio(gosStreamedAudio* audio) {
            gosStreamedAudio::destroyStreamedAudio(audio);
            std::vector<gosStreamedAudio*>::iterator it = 
                std::remove(streamedAudioList_.begin(), streamedAudioList_.end(), audio);
            streamedAudioList_.erase(it, streamedAudioList_.end());
        }


        SDL_AudioFormat getFormat() const { return format_; }
        int getNumChannels() const { return channels_; }
        int getFrequency() const { return frequency_; }
        MIX_Mixer* getMixer() const { return mixer_; }
        // play options for a looping sound, made once
        SDL_PropertiesID getLoopOptions() const { return loop_options_; }
        MIX_Track* getTrack(int i) const {
            gosASSERT(i<NUM_CHANNELS); return tracks_[i];
        }

        gosAudio_ChannelInfo* getChannelsInfo() { return channel_info_; }
        const gosAudio_ChannelInfo* getChannelsInfo() const { return channel_info_; }

        gosAudio_ChannelInfo* getChannel(int i) {
            gosASSERT(i<NUM_CHANNELS); return &channel_info_[i];
        }
        const gosAudio_ChannelInfo* getChannel(int i) const {
            gosASSERT(i<NUM_CHANNELS); return &channel_info_[i];
        }

        static const int NUM_CHANNELS = 32;
    private:
        std::vector<gosAudio*> audioList_;
        std::vector<gosStreamedAudio*> streamedAudioList_;
        int frequency_; // Hz
        SDL_AudioFormat format_; // see SDL_audio.h
        int channels_; // mono/stereo
        int chunksize_;
        MIX_Mixer* mixer_;
        MIX_Track* tracks_[NUM_CHANNELS];
        SDL_PropertiesID loop_options_;

        bool is_initialized_;

        gosAudio_ChannelInfo channel_info_[NUM_CHANNELS];

};


bool SoundEngine::init(int frequency, bool b_fmt_16_bit, bool b_fmt_signed, bool b_stereo) {

    if(!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        STOP(("Failed to initialize SoundEngine: MSDL_InitSubSystem: %s\n", SDL_GetError()));
    }

    if(!MIX_Init()) {
        PAUSE(("Failed to initialize SoundEngine: MIX_Init: %s\n", SDL_GetError()));
    }

    frequency_ = frequency;
    if(b_fmt_16_bit) {
        format_ = SDL_AUDIO_S16LE;	// SDL3 has no unsigned 16-bit format; the game asks for signed
    } else {
        format_ = b_fmt_signed ? SDL_AUDIO_S8 : SDL_AUDIO_U8;
    }
    channels_ = b_stereo ? 2 : 1;
#ifdef __ANDROID__
    // the mixer thread has to keep up with the game at full load on the Quest
    chunksize_ = 2048;
#else
    chunksize_ = 1024;
#endif
    // the device's buffer, in sample frames (Mix_OpenAudio's chunk size);
    // SDL_AUDIO_DEVICE_SAMPLE_FRAMES in the environment still wins
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, std::to_string(chunksize_).c_str(), SDL_HINT_DEFAULT);

    SDL_AudioSpec requested;
    requested.format = format_;
    requested.channels = channels_;
    requested.freq = frequency_;
    mixer_ = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &requested);
    if(!mixer_) {
        PAUSE(("Failed to initialize SoundEngine: MIX_CreateMixerDevice: %s\n", SDL_GetError()));
    }

    // what the device gave, which can differ (WASAPI's channel count); the
    // mixer converts every sound to it
    SDL_AudioSpec actual;
    if(mixer_ && MIX_GetMixerFormat(mixer_, &actual)) {
        frequency_ = actual.freq;
        format_ = actual.format;
        channels_ = actual.channels;
        printf("Opened audio at %d Hz %d bit %s (%s), %d sample frames audio buffer\n", frequency_,
                (int)SDL_AUDIO_BITSIZE(format_),
                (channels_ > 2) ? "surround" : (channels_ > 1) ? "stereo" : "mono",
                SDL_GetAudioFormatName(format_),
                chunksize_);
    }

    for(int i=0;i<NUM_CHANNELS;++i) {
        tracks_[i] = mixer_ ? MIX_CreateTrack(mixer_) : NULL;
        if(tracks_[i])
            MIX_SetTrackGain(tracks_[i], CHUNK_GAIN);
    }

    loop_options_ = SDL_CreateProperties();
    SDL_SetNumberProperty(loop_options_, MIX_PROP_PLAY_LOOPS_NUMBER, -1);

    memset(&channel_info_, 0, sizeof(channel_info_));
    for(int i=0;i<NUM_CHANNELS;++i) {
        channel_info_[i].ePlayMode = gosAudio_Stop;
        channel_info_[i].fFrequency = 1.0f;
    }

    is_initialized_ = mixer_ != NULL;
    return is_initialized_;
}

// video sound goes straight from its stream to the mixer: nothing to move
void SoundEngine::update() {
}

void SoundEngine::destroy() {

    // the game destroys its streamed audio itself, as before
    for(size_t i = 0; i < streamedAudioList_.size(); ++i)
        streamedAudioList_[i]->dropTrack();

    for(int i=0; i<NUM_CHANNELS;++i) {
        MIX_DestroyTrack(tracks_[i]);	// stops it
        tracks_[i] = NULL;
    }

    std::vector<gosAudio*>::iterator it = audioList_.begin();
    for(;it!=audioList_.end();++it) {
            gosAudio::destroyAudio(*it);
    }
    audioList_.clear();

    SDL_DestroyProperties(loop_options_);
    loop_options_ = 0;
    MIX_DestroyMixer(mixer_);
    mixer_ = NULL;
    MIX_Quit();
    SDL_QuitSubSystem(SDL_INIT_AUDIO);

    is_initialized_ = false;
}

SoundEngine* g_sound_engine = NULL;

gosStreamedAudio* gosStreamedAudio::makeStreamedAudio(SDL_AudioFormat fmt, int channels, int freq) {

    // the track converts it to the mixer's format
    SDL_AudioSpec spec;
    spec.format = fmt;
    spec.channels = channels;
    spec.freq = freq;
    SDL_AudioStream *stream = SDL_CreateAudioStream(&spec, &spec);

    if (stream == NULL) {
        PAUSE(("SDL_CreateAudioStream: Failed to create stream: %s\n", SDL_GetError()));
        return 0;
    }

    gosStreamedAudio* audio = new gosStreamedAudio();
    audio->stream_ = stream;
    memset(audio->silence_, SDL_GetSilenceValueForFormat(fmt), sizeof(audio->silence_));
    const int frame_bytes = SDL_AUDIO_FRAMESIZE(spec);
    audio->silence_bytes_ = frame_bytes > 0 ? (int)sizeof(audio->silence_) / frame_bytes * frame_bytes : 0;
    SDL_SetAudioStreamGetCallback(stream, padWithSilence, audio);
    // no mixer (no sound device): the video plays silent
    MIX_Mixer* mixer = g_sound_engine->getMixer();
    audio->track_ = mixer ? MIX_CreateTrack(mixer) : NULL;
    if(audio->track_) {
        // full level, as SDL2's music hook was
        if(!MIX_SetTrackAudioStream(audio->track_, stream) || !MIX_PlayTrack(audio->track_, 0))
            PAUSE(("Streamed audio: %s\n", SDL_GetError()));
    }
    return audio;
}

void SDLCALL gosStreamedAudio::padWithSilence(void* user, SDL_AudioStream* stream, int additional_amount, int total_amount) {
    (void)total_amount;
    const gosStreamedAudio* audio = static_cast<const gosStreamedAudio*>(user);
    // the amount is whole frames of the video's format; so is each piece
    while(additional_amount > 0 && audio->silence_bytes_ > 0) {
        const int n = std::min(additional_amount, audio->silence_bytes_);
        if(!SDL_PutAudioStreamData(stream, audio->silence_, n))
            return;
        additional_amount -= n;
    }
}

void gosStreamedAudio::destroyStreamedAudio(gosStreamedAudio* paudio) {
    MIX_DestroyTrack(paudio->track_);	// stops it first
    paudio->track_ = 0;
    SDL_DestroyAudioStream(paudio->stream_);
    paudio->stream_ = 0;
    delete paudio;
}

void gosStreamedAudio::queueData(const void* data, uint32_t size) {
    if(!SDL_PutAudioStreamData(stream_, data, size)) {
        SPEW(("[AUDIO]", "SDL_PutAudioStreamData: Failed to put audio data to stream\n"));
    }
}

////////////////////////////////////////////////////////////////////////////////
// possibly pass parameters
bool gos_CreateAudio() {
    if(!g_sound_engine) {
        g_sound_engine = new SoundEngine();
        return g_sound_engine->init(44100/2, true, true, true);
    }
    return true;
}

void gos_UpdateAudio() {
    if(g_sound_engine) {
        g_sound_engine->update();
    }
}

////////////////////////////////////////////////////////////////////////////////
void gos_DestroyAudio() {
    if(g_sound_engine) {
        g_sound_engine->destroy();
        delete g_sound_engine;
        g_sound_engine = NULL;
    }
}

//////////////////////////////////////////////////////////////////////////////////
// Creates a resource to be played later
//
void __stdcall gosAudio_CreateResource( HGOSAUDIO* hgosaudio, enum gosAudio_ResourceType res_type, const char* file_name, gosAudio_Format* ga_wf, void* data, int size, bool only2D)
{
    gosASSERT(hgosaudio);
    gosASSERT((res_type == gosAudio_UserMemory && data && ga_wf) || (res_type == gosAudio_StreamedFile && file_name));

	//WORD  wFormatTag;				// Waveform-audio format type. 1=PCM, 2=Microsoft ADPCM.
	//WORD  nChannels; 				// 1=Mono, 2=Stereo.
    //DWORD nSamplesPerSec;			// Sample rate, 11025Hz, 22050Hz or 44100Hz.
	//DWORD nAvgBytesPerSec;          // Normally, nBlockAlign * nSamplesPerSec
	//WORD  nBlockAlign; 				// Normally, wBitsPerSample / 8 * nChannels
    //WORD  wBitsPerSample;			// Bits per sample for the wFormatTag format type. If wFormatTag is 1 (PCM), then wBitsPerSample should be equal to 8 or 16.
	//WORD  cbSize;					// Size, in bytes, of extra format information appended to the end of the WAVEFORMATEX structure. For PCM's, this should be set to 0. For ADPCM, this should be set to 32.

    MIX_Mixer* mixer = g_sound_engine->getMixer();
    MIX_Audio* mix_audio = NULL;

    if(res_type == gosAudio_StreamedFile) {

        // an active mod's copy first (gos_mods.h)
        const std::string mod_path = gos_ResolveReadPath(file_name);
        file_name = mod_path.c_str();

#ifdef __ANDROID__
        // SDL on Android looks for a relative path in the internal folder and
        // the APK's assets, not the current directory (android_prepare)
        std::string android_path;
        const char* android_dir = SDL_GetAndroidExternalStoragePath();
        if(android_dir && file_name[0] != '/') {
            android_path = std::string(android_dir) + "/" + file_name;
            file_name = android_path.c_str();
        }
#endif

        // decoded whole, as Mix_LoadWAV did
        mix_audio = MIX_LoadAudio(mixer, file_name, true);
        if(NULL == mix_audio) {
            // PAUSE, not SPEW, which a release build compiles out: silent music
            // and voices have to show up in the log
            PAUSE(("gosAudio_CreateResource: Failed to load %s, %s\n", file_name, SDL_GetError()));
            *hgosaudio = NULL;
            return;
        }

    } else {
        gosASSERT(res_type == gosAudio_UserMemory);
        // 8-bit PCM is unsigned
        SDL_AudioSpec spec;
        spec.freq = ga_wf->nSamplesPerSec;
        spec.format = ga_wf->wBitsPerSample==8 ? SDL_AUDIO_U8 : SDL_AUDIO_S16LE;
        spec.channels = ga_wf->nChannels;
        // copied: the caller keeps its buffer
        mix_audio = MIX_LoadRawAudio(mixer, data, (size_t)size, &spec);
        if(NULL == mix_audio) {
            PAUSE(("gosAudio_CreateResource: MIX_LoadRawAudio: %s\n", SDL_GetError()));
            *hgosaudio = NULL;
            return;
        }
    }

    gosAudio* paudio = gosAudio::makeAudio(mix_audio);
    g_sound_engine->addAudio(paudio);
    *hgosaudio = paudio;
}

//////////////////////////////////////////////////////////////////////////////////
// Destroy a resource; any sounds currently playing using the ResourceID will be
//  stopped.
//  Any memory the SoundAPI associated with the resource will be freed.
//
void __stdcall gosAudio_DestroyResource( HGOSAUDIO* hgosaudio )
{
    if (!hgosaudio || !*hgosaudio)
        return;
    gosAudio* audio = (gosAudio*)*hgosaudio;
    *hgosaudio = NULL;
    // gosASSERT is compiled out: the engine can already be gone at shutdown,
    // which freed every resource itself
    if (!g_sound_engine)
        return;

    gosAudio_ChannelInfo* pci = g_sound_engine->getChannelsInfo();
    for(int i=0; i<g_sound_engine->NUM_CHANNELS;++i) {
        if(pci[i].hAudio == audio) {
            MIX_StopTrack(g_sound_engine->getTrack(i), 0);
            pci[i].hAudio = NULL;
            pci[i].ePlayMode = gosAudio_Stop;
        }
    }
    // Freed whether or not a channel still holds it: a resource no channel
    // held (or held after another was assigned) used to leak.
    g_sound_engine->deleteAudio(audio);
}

HGOSSTREAMEDAUDIO gosAudio_CreateStreamedResource(const gosAudio_Format* ga_wf)
{
    uint32_t src_freq = ga_wf->nSamplesPerSec;
    gosASSERT(ga_wf->wBitsPerSample==8 || ga_wf->wBitsPerSample==16 || ga_wf->wBitsPerSample==32);
    SDL_AudioFormat src_fmt = ga_wf->wBitsPerSample==8 ? SDL_AUDIO_U8 :
        ga_wf->wBitsPerSample == 32 ? SDL_AUDIO_F32LE : SDL_AUDIO_S16LE;
    uint32_t src_channels = ga_wf->nChannels;

    gosStreamedAudio* paudio = gosStreamedAudio::makeStreamedAudio(src_fmt, src_channels, src_freq);
    if(!paudio) {
        PAUSE(("makeStreamedAudio: Failed to create audio resource\n"));
        return 0;
    }
    g_sound_engine->addStreamedAudio(paudio);
    return paudio;
}

void gosAudio_DestroyStreamedResource( HGOSSTREAMEDAUDIO* hgosaudio )
{
    gosASSERT(g_sound_engine && hgosaudio);
    gosStreamedAudio* audio = *hgosaudio;
    *hgosaudio = NULL;
    g_sound_engine->deleteStreamedAudio(audio);
}

void gosAudio_EnqueueSamples(HGOSSTREAMEDAUDIO hgosaudio, void* buf, int bytes) {

    gosASSERT(g_sound_engine && hgosaudio);
    gosStreamedAudio* audio = hgosaudio;
    audio->queueData(buf, bytes);
}


//////////////////////////////////////////////////////////////////////////////////
// This prepares the channel for a specific type of sound playback. Optimally,
// allocate only the properties that will need modification. Use a bitwise'd group
// of gosAudio_Properties to set what is needed.
//
void __stdcall gosAudio_AllocateChannelSliders( int Channel, DWORD properties)
{
    gosASSERT(g_sound_engine);
    gosASSERT(g_sound_engine->NUM_CHANNELS > Channel);
    gosAudio_ChannelInfo* ci = g_sound_engine->getChannel(Channel);
    if(!ci)
        return;

    ci->dwProperties = properties;
    // do some real work here?
}

static void setChannelFrequency(int channel, gosAudio_ChannelInfo* ci, float ratio)
{
    // SDL3_mixer's range; the comparison also turns NaN into 1
    ratio = ratio > 0.0f ? std::clamp(ratio, 0.01f, 100.0f) : 1.0f;
    if(ratio == ci->fFrequency)
        return;
    ci->fFrequency = ratio;
    MIX_SetTrackFrequencyRatio(g_sound_engine->getTrack(channel), ratio);
}

//////////////////////////////////////////////////////////////////////////////////
// Prepare a channel to play a resource of any type. Its pitch goes back to
// normal: set gosAudio_Frequency after this, for this sound only.
//
void __stdcall gosAudio_AssignResourceToChannel( int Channel, HGOSAUDIO hgosaudio)
{
    gosASSERT(g_sound_engine);
    gosASSERT(g_sound_engine->NUM_CHANNELS > Channel);
    gosAudio_ChannelInfo* ci = g_sound_engine->getChannel(Channel);
    if(!ci)
        return;

    // this should only assign resource to channel but not play it
    gosAudio* audio = (gosAudio*)hgosaudio;
    ci->hAudio = audio;
    setChannelFrequency(Channel, ci, 1.0f);
}

//////////////////////////////////////////////////////////////////////////////////
// Get and Set functions only operate if a channel has the property enabled
//  Channel number -1 used in SetVolume and SetPanning will alter the windows master
//  volume and balance
void __stdcall gosAudio_SetChannelSlider( int Channel, enum gosAudio_Properties prop, float value1, float value2, float value3)
{
    gosASSERT(g_sound_engine);
    gosASSERT(g_sound_engine->NUM_CHANNELS > Channel);
    gosAudio_ChannelInfo* ci = g_sound_engine->getChannel(Channel);
    if(!ci)
        return;

    switch(prop) {
        case gosAudio_Common: break; //?
        case gosAudio_Volume:
        {
            ci->fVolume = saturate(value1);
            // Mix_Volume(Channel, fVolume * MAX_VOLUME) took at most 128
            const float volume = saturate(ci->fVolume * MAX_VOLUME / 128.0f);
            MIX_SetTrackGain(g_sound_engine->getTrack(Channel), volume * CHUNK_GAIN);
            break;
        }
        case gosAudio_Panning:
        {
            ci->fPanning = value1; // -1 ... +1
            // Balance only: the track's gain is the volume, so the pan never
            // has to know it. (255, 255) at centre is no panning at all, as
            // Mix_SetPanning(255, 255) unregistered the effect.
            const StereoLevels levels = panToStereoLevels(ci->fPanning);
            if(levels.left == 255 && levels.right == 255) {
                MIX_SetTrackStereo(g_sound_engine->getTrack(Channel), NULL);
            } else {
                const MIX_StereoGains gains = { levels.left / 255.0f, levels.right / 255.0f };
                MIX_SetTrackStereo(g_sound_engine->getTrack(Channel), &gains);
            }
            break;
        }
        case gosAudio_Frequency: setChannelFrequency(Channel, ci, value1); break;
        default:
            PAUSE(("Slider not supported yet\n"));
    }
}

void __stdcall gosAudio_GetChannelSlider( int Channel, enum gosAudio_Properties prop, float* value1, float* value2, float* value3)
{
    gosASSERT(g_sound_engine);
    gosASSERT(g_sound_engine->NUM_CHANNELS > Channel);
    gosAudio_ChannelInfo* ci = g_sound_engine->getChannel(Channel);
    if(!ci)
        return;

    gosASSERT(value1);

    switch(prop) {
        case gosAudio_Common: break; //?
        case gosAudio_Volume: *value1 = ci->fVolume; break;
        case gosAudio_Panning: *value1 = ci->fPanning; break; // -1 ... +1
        case gosAudio_Frequency: *value1 = ci->fFrequency; break; // 1 is as recorded
        default:
            PAUSE(("Slider not supported yet\n"));
    }
}

//////////////////////////////////////////////////////////////////////////////////
// Play, Loop, Stop, Pause, or Continue a particular channel
//
void __stdcall gosAudio_SetChannelPlayMode( int Channel, enum gosAudio_PlayMode ga_pm )
{
    gosASSERT(g_sound_engine);
    gosASSERT(g_sound_engine->NUM_CHANNELS > Channel);
    gosAudio_ChannelInfo* ci = g_sound_engine->getChannel(Channel);
    if(!ci)
        return;

    ci->ePlayMode = ga_pm;

    switch(ga_pm) {
        case gosAudio_PlayOnce:
        case gosAudio_Loop:
        {
            gosAudio* audio = (gosAudio*)ci->hAudio;
            MIX_Track* track = g_sound_engine->getTrack(Channel);
            if(audio && track) {
                // from the start, as Mix_PlayChannel did. Unlike SDL2_mixer's
                // channel effects, a track's stereo gains (the panning) stay
                // set across a replay: only MIX_SetTrackStereo changes them.
                // Setting the audio again would rebuild its decoder: a replay
                // of the same sound only needs MIX_PlayTrack, which seeks to 0
                if(MIX_GetTrackAudio(track) != audio->mix_audio())
                    MIX_SetTrackAudio(track, audio->mix_audio());
                const SDL_PropertiesID options = ci->ePlayMode == gosAudio_Loop ? g_sound_engine->getLoopOptions() : 0;
                if(!MIX_PlayTrack(track, options))
                    printf("MIX_PlayTrack(%d): %s\n", Channel, SDL_GetError());
                else
                    printf("MIX_PlayTrack(%d)\n", Channel);
            }
            break;
        }
        case gosAudio_Pause:
        {
            MIX_PauseTrack(g_sound_engine->getTrack(Channel));
            break;
        }
        case gosAudio_Continue:
        {
            MIX_ResumeTrack(g_sound_engine->getTrack(Channel));
            break;
        }
        case gosAudio_Stop:
        {
            MIX_StopTrack(g_sound_engine->getTrack(Channel), 0);
            break;
        }
    }
}

//////////////////////////////////////////////////////////////////////////////////
// Stop a channel over so many seconds. It counts as playing until then.
//
void __stdcall gosAudio_FadeOutChannel( int Channel, float seconds )
{
    if(!g_sound_engine || Channel < 0 || Channel >= g_sound_engine->NUM_CHANNELS)
        return;
    MIX_Track* track = g_sound_engine->getTrack(Channel);
    if(track)
        MIX_StopTrack(track, MIX_TrackMSToFrames(track, (Sint64)(seconds * 1000.0f)));
}

//////////////////////////////////////////////////////////////////////////////////
// Determine the current play mode of a channel
//
gosAudio_PlayMode __stdcall gosAudio_GetChannelPlayMode( int Channel )
{
    gosASSERT(g_sound_engine);
    gosASSERT(g_sound_engine->NUM_CHANNELS > Channel);
    gosAudio_ChannelInfo* ci = g_sound_engine->getChannel(Channel);
    if(!ci) {
        return gosAudio_PlayOnce;
    }
    // Mix_Playing counted a paused channel as playing
    MIX_Track* track = g_sound_engine->getTrack(Channel);
    int playing = track && (MIX_TrackPlaying(track) || MIX_TrackPaused(track));
    return playing ? ci->ePlayMode : gosAudio_Stop;
}

