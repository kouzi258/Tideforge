// Post-match only. Included before a private copy of combat.cpp by fortaudit8.py.
// Reads the exact projectile owner and target while both are available. No
// changes to the simulation, replay, AI, or the game's executable.
#include "arena/arena.hpp"
#include <cstdio>
#include <exception>
#include <set>

namespace {
std::set<std::pair<int,int>> touches;
void recordImpact(const forge::Game& game, int side, forge::Id from,
                  const forge::Entity& target, bool killed) {
    using namespace forge;
    if ((side!=0 && side!=1) || target.side!=1-side) return;
    // Delayed shells can still deal damage after the weapon is destroyed.
    const Entity* src=from>0 && size_t(from)<=game.entities.size() ?
        &game.entities[from-1] : game.find(from);
    const K gun=src && src->side==side ? src->kind : K::None;
    const bool towerHit=tower(gun);
    const Entity* host=src && gun!=K::None && src->carrier ? game.find(src->carrier) : nullptr;
    const bool inHouse=host && host->kind==K::House && !host->fieldFort;
    const bool first=towerHit && touches.emplace(side,from).second;
    if (!killed && !first) return;
    // Negative identifiers denote public map objects. Never call a transport
    // or an engineer's temporary fort a civilian garrison.
    std::printf("%d,%d,%d,%d,%d,%d,%d,%d,%d,%.3f,%.3f,%d,%d,%d,%d\n",
        game.frame,side,from,int(gun),int(towerHit),inHouse?int(src->carrier):0,
        target.id,int(target.kind),int(killed),double(target.p.x),double(target.p.z),
        target.bounty(),int(militaryUnit(target.kind)),int(target.reinforcement),
        int(tower(target.kind)));
}
}

int wmain(int argc, wchar_t** argv) {
    if (argc!=2) return 2;
    try {
        forge::arena::Playback film(argv[1]);
        while (film.tick()) {}
        if (!film.finished()) return 3;
        std::puts(film.report().c_str());
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr,"%s\n",e.what());
        return 4;
    }
}
