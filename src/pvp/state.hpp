#pragma once
#include "wire.hpp"

namespace forge::pvp {
// A view belongs to exactly one seat for one match. On resume we discard
// the delta history but retain that seat's explored terrain.
struct Projection {
    Bytes previous;
    ByteMap known{World::cells};
    Bytes terrain;
    int revision=-1;
    std::array<Contact,4> alerts{};
    Group landing,aboard;
    void sample(const Game& g,int side);
    void write(Writer& out,const Game& g,int side);
};
struct Replica {
    Bytes previous;
    int revision=-1;
    void read(Reader& in,Game& g);
};
void encodeChanges(Writer& out,const Bytes& before,const Bytes& current);
Bytes decodeChanges(Reader& in,const Bytes& before);
}
