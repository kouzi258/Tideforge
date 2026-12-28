#pragma once
#include "game.hpp"
#include <memory>

namespace forge {
enum class Lesson { Deploy, Mine, Power, Income, Barracks, Infantry, Engineer, Capture, Protocol, Group, Advance, Assault, Complete };
struct Tutorial {
    Lesson step=Lesson::Deploy;
    bool folded=false,extra=false,advanced=false,spotted=false;
    int roster=0;
    int squad=1;
    Id relay=0,enemyBase=0;
    P assembly{5,-14};
    float arrived=0;
    std::unique_ptr<Game> checkpoint;
    P objective(const Game&)const;
    int trained(const Game&)const;
    bool done(const Game&);
};
}
