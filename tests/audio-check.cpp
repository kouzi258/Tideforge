#include "audio.hpp"
#include <thread>
#include <chrono>
#include <iostream>
using namespace forge;
int main(){
    using namespace std::chrono;
    Audio probe(true);
    for(auto m:{Mood::Build,Mood::Battle,Mood::Pressure,Mood::Push,Mood::Contact,Mood::Win,Mood::Loss}){
        auto deadline=steady_clock::now()+seconds(7);
        probe.control(m,.45f,.5f);
        probe.play(Cue::Place);
        while(steady_clock::now()<deadline){
            if(probe.live()&&probe.now()==m&&probe.bpm()==tempos[int(m)])break;
            std::this_thread::sleep_for(milliseconds(25));
        }
        if(!probe.live()||probe.now()!=m||probe.bpm()!=tempos[int(m)])return 1;
        int lastStep=probe.beat();
        std::this_thread::sleep_for(milliseconds(410));
        if(!probe.live()||lastStep==probe.beat())return 2;
        std::cout<<"Muted master, state "<<int(m)<<" bpm "<<probe.bpm()<<" sequencer step "<<probe.beat()<<std::endl;
    }
    std::cout<<"All states reached via XAudio2"<<std::endl;
}
