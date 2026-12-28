#pragma once
#include <string>

namespace forge::pvp {
inline std::wstring lanEvent(unsigned long pid,bool stop){
    return std::wstring(stop?L"Local\\Tideforge_Stop_":L"Local\\Tideforge_Ready_")+std::to_wstring(pid);
}
constexpr bool privateIp(unsigned a,unsigned b){
    return a==10||a==127||(a==172&&b>=16&&b<32)||(a==192&&b==168)||(a==169&&b==254);
}
}
