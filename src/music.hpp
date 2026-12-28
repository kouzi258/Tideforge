#pragma once
#include "game.hpp"
#include <filesystem>
namespace forge {
// The mixer owns an uninterrupted 16th-note timeline. Brass, drums, bass and lead
// enter at shared musical boundaries, keeping existing release tails on transitions.
class Music {
public:
    static constexpr int rate=48000;
    void target(Mood next){requested=next;}
    void sound(Cue what,float pan=0,float volume=1);
    void render(std::span<std::int16_t> stereo);
    float musicLevel=.52f,effectsLevel=.63f;
    float tempo()const{return bpm;}
    Mood playing()const{return state;}
    int currentStep()const{return note;}
    std::uint64_t cursor()const{return samples;}
private:
    enum class Voice { Bass,Pad,Pluck,Reed,Drive,Brass,Kick,Snare,Hat,Sub,Noise,Laser,Blip,Chime };
    struct Tone {
        Voice type=Voice::Pluck;
        bool sfx=false;
        int age=0,duration=0;
        float phase=0,drift=0,increment=0,bend=0,left=0,right=0,lo=0,hi=0,attack=0,decay=0,amp=0;
    };
    std::array<Tone,96> voices{};
    std::array<float,16019> leftEcho{};
    std::array<float,19927> rightEcho{};
    unsigned seed=877312;
    std::uint64_t samples=0;
    double nextBeat=0;
    float bpm=92,lowL=0,lowR=0,oldL=0,oldR=0,vol=.52f,fxVol=.63f;
    int note=0,section=0;
    Mood requested=Mood::Build,state=Mood::Build;
    void tone(Voice t,float hz,float len,float gain,float pan=0,float bend=0,bool fx=false);
    void score();
    float wave(Tone& v,float noise);
};
void writeDemo(const std::filesystem::path& path);
}
