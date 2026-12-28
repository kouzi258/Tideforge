#include "audio.hpp"
#include <windows.h>
#include <xaudio2.h>
#include <wrl/client.h>
#include <atomic>
#include <thread>
#include <mutex>
#include <chrono>
namespace forge {
struct Audio::Impl {
    struct Clip {Cue id;float pan,volume;};
    std::mutex mutex;
    std::vector<Clip> pending;
    std::atomic<float> music=.45f,sfx=.62f;
    std::atomic<int> bpm=92,beat=0;
    std::atomic<Mood> playing=Mood::Build,requested=Mood::Build;
    std::atomic<bool> alive=false;
    bool silentOutput;
    std::jthread worker;
    explicit Impl(bool silent):silentOutput(silent),worker([this](std::stop_token stop){run(stop);}){}
    void run(std::stop_token stop){
        if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return;
        struct Com{~Com(){CoUninitialize();}} com;
        Microsoft::WRL::ComPtr<IXAudio2> engine;
        if(FAILED(XAudio2Create(&engine)))return;
        IXAudio2MasteringVoice* master=nullptr;
        if(FAILED(engine->CreateMasteringVoice(&master)))return;
        if(silentOutput&&FAILED(master->SetVolume(0))){master->DestroyVoice();return;}
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM,2,Music::rate,Music::rate*4,4,16,0};
        IXAudio2SourceVoice* src=nullptr;
        if(FAILED(engine->CreateSourceVoice(&src,&fmt))){master->DestroyVoice();return;}
        auto synth=std::make_unique<Music>();
        std::array<std::array<short,1536>,6> queue{};
        int next=0;alive=SUCCEEDED(src->Start());
        while(!stop.stop_requested()&&alive){
            XAUDIO2_VOICE_STATE info{};src->GetState(&info,XAUDIO2_VOICE_NOSAMPLESPLAYED);
            if(info.BuffersQueued>=5){
                std::this_thread::sleep_for(std::chrono::milliseconds(3));
                continue;
            }
            synth->target(requested.load());synth->musicLevel=music.load();synth->effectsLevel=sfx.load();
            {
                std::scoped_lock lock(mutex);
                for(auto& ev:pending)synth->sound(ev.id,ev.pan,ev.volume);
                pending.clear();
            }
            auto& data=queue[next];synth->render(data);
            XAUDIO2_BUFFER buf{};buf.AudioBytes=UINT32(sizeof(data));buf.pAudioData=reinterpret_cast<const BYTE*>(data.data());
            if(FAILED(src->SubmitSourceBuffer(&buf)))break;
            next=(next+1)%int(queue.size());
            bpm=int(std::round(synth->tempo()));playing=synth->playing();beat=synth->currentStep();
        }
        alive=false;src->Stop();src->DestroyVoice();master->DestroyVoice();
    }
};
Audio::Audio(bool silentOutput):impl(std::make_unique<Impl>(silentOutput)){}
Audio::~Audio()=default;
bool Audio::live()const{return impl->alive.load();}
int Audio::bpm()const{return impl->bpm.load();}
int Audio::beat()const{return impl->beat.load();}
Mood Audio::now()const{return impl->playing.load();}
void Audio::control(Mood m,float vol,float fx){impl->requested=m;impl->music=vol;impl->sfx=fx;}
void Audio::play(Cue c,float pan,float gain){
    if(!live())return;
    std::scoped_lock lock(impl->mutex);
    if(impl->pending.size()<40)impl->pending.push_back({c,pan,gain});
}
}
