#pragma once

namespace forge {
// The standalone server is the only build with two human controllers.
// The ordinary game, replays and arena retain their original seat rules.
constexpr bool humanControls(int side){
#ifdef TIDEFORGE_PVP_SERVER
    return side==0||side==1;
#else
    return side==0;
#endif
}
}
