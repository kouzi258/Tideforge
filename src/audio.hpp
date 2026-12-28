#pragma once
#include "music.hpp"
#include <memory>
namespace forge {
class Audio {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    explicit Audio(bool silentOutput=false);
    ~Audio();
    bool live()const;
    void control(Mood mood,float music,float effects);
    void play(Cue id,float pan=0,float volume=1);
    int bpm()const;
    Mood now()const;
    int beat()const;
};
}
