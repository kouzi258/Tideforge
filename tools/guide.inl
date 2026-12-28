// Compiled into TideForgeGuide. No browser, JavaScript runtime, web service
// or external font is needed to regenerate the offline handbook.
std::string utf8(std::wstring_view source){
    const int length=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,source.data(),int(source.size()),nullptr,0,nullptr,nullptr);
    if(!length)throw std::runtime_error("Could not encode manual");
    std::string data(length,'\0');
    WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,source.data(),int(source.size()),data.data(),length,nullptr,nullptr);
    return data;
}
std::wstring quote(std::wstring_view s){
    std::wstring result=L"\"";
    for(auto ch:s)switch(ch){
        case L'"':result+=L"\\\"";break;
        case L'\\':result+=L"\\\\";break;
        case L'<':result+=L"\\u003c";break;
        case L'\n':result+=L"\\n";break;
        case L'\r':break;
        case L'\t':result+=L"\\t";break;
        default:result+=ch;
    }
    return result+L"\"";
}
std::wstring origin(K k,Faction f){
    auto& t=rule(k,f);
    if(building(k)){
        if(k==K::Base)return L"基地车展开";
        std::wstring out=rule(K::Base,f).shortName;
        if(requirement(k)!=L"指挥部")out+=L" · 需"+requirement(k);
        return out;
    }
    std::wstring out=rule(t.factory,f).shortName;
    if(tier(k)>=2)out+=L" · 需研究所";
    if(tier(k)>=3)out+=L"和实验室";
    return out;
}
std::string guideData(){
    std::wostringstream out;
    out<<L"{\"armors\":[";
    for(int j=0;j<armorCount;++j)out<<(j?L",":L"")<<quote(armorNames[j]);
    out<<L"],\"weapons\":[";
    for(int i=0;i<=damageKinds;++i)out<<(i?L",":L"")<<quote(hitNames[i]);
    out<<L"],\"matrix\":[";
    for(int i=0;i<damageKinds;i++){
        out<<(i?L",[":L"[");
        for(int a=0;a<armorCount;++a)out<<(a?L",":L"")<<damageTable[i][a];
        out<<L"]";
    }
    out<<L"],\"units\":[";
    for(int id=0;id<kinds;++id){
        K k=K(id);
        bool defence=std::find(std::begin(defenses),std::end(defenses),k)!=std::end(defenses);
        auto category=building(k)?(defence?1:0):infantry(k)?2:ship(k)?4:flying(k)?5:3;
        const wchar_t* domain=landOnly(k)?L"陆地":afloat(k)?L"海面":flying(k)?(fixedWing(k)?L"固定翼 · 占用机位":L"旋翼 · 免机位"):
            building(k)?L"陆地或水面":amphibious(k)?L"两栖":L"陆地";
        out<<(id?L",":L"")<<L"{\"id\":"<<id<<L",\"category\":"<<category
           <<L",\"tier\":"<<tier(k)<<L",\"domain\":"<<quote(domain)
           <<L",\"crush\":["<<crushLevelFor(k,false)<<L","<<crushLevelFor(k,true)<<L","<<crushThreshold(k)
           <<L"],\"rounds\":"<<magazine(k)<<L",\"service\":"<<(magazine(k)?serviceTime(k):0)<<L",\"factions\":[";
        for(auto f:{Faction::Seawall,Faction::Gale}){
            const auto& t=rule(k,f);
            const auto& advice=tactic(k,f);
            Entity unit;unit.faction=f;unit.kind=k;
            bool wing=f==Faction::Gale;
            bool area=rangedSkill(k)&&k!=K::Mortar;
            out<<(wing?L",":L"")
               <<L"{\"name\":"<<quote(t.name)<<L",\"short\":"<<quote(t.shortName)<<L",\"origin\":"<<quote(origin(k,f))
               <<L",\"title\":"<<quote(t.summary)<<L",\"skill\":"<<quote(t.action)<<L",\"hint\":"<<quote(t.hint)
               <<L",\"advice\":"<<quote(advice.use)<<L",\"threat\":"<<quote(advice.threat)
               <<L",\"loss\":"<<lossValue(k,t.cost)<<L",\"cost\":"<<t.cost<<L",\"seconds\":"<<t.seconds<<L",\"hp\":"<<t.hp<<L",\"power\":"<<t.power
               <<L",\"ranks\":["<<rankThreshold(t.cost,1)<<L","<<rankThreshold(t.cost,2)<<L","<<rankThreshold(t.cost,3)<<L"]"
               <<L",\"width\":"<<t.width<<L",\"depth\":"<<t.depth<<L",\"armor\":"<<int(t.armor)
               <<L",\"speed\":"<<t.speed<<L",\"speedBay\":"<<t.speed*travelFactor(k,false)
               <<L",\"speedStrait\":"<<t.speed*travelFactor(k,true)<<L",\"vision\":"<<t.sight<<L",\"cooldown\":"<<cooldownFor(k,f)
               <<L",\"hit\":"<<int(t.hit)<<L",\"damage\":"<<t.baseDamage<<L",\"barrels\":"<<(unit.doubleShot()?2:1)
               <<L",\"delay\":"<<t.interval<<L",\"minRange\":"<<lowRange(k)<<L",\"range\":"<<t.range
               <<L",\"blast\":"<<munitionRadius(k,t.hit)<<L",\"friendly\":"<<int(friendlyFire(t.hit))
               <<L",\"burst\":"<<(area?burstSize(k):0)<<L",\"special\":"<<(area?unit.payload(t.hit,true):0)
               <<L",\"match\":[";
            for(int a=0;a<armorCount;a++){
                Hit ammo=unit.weapon(Armor(a));
                int n=ammo==Hit::None?0:unit.payload(ammo);
                out<<(a?L",":L"")<<L"["<<int(ammo)<<L","<<n<<L","<<baseHit(ammo,Armor(a),n)<<L"]";
            }
            out<<L"]";
            if(k==K::Tank)out<<L",\"alternate\":["<<int(wing?Hit::ATGM:Hit::HE)<<L","<<tankCharge(wing)
                <<L","<<tankReach(wing)<<L","<<tankCycle(wing)<<L"]";
            out<<L"}";
        }
        out<<L"]}";
    }
    out<<L"]}";
    return utf8(out.str());
}
std::string readGuideFile(const std::filesystem::path& path,bool binary=false){
    std::ifstream input(path,binary?std::ios::binary:std::ios::in);
    if(!input)throw std::runtime_error("Missing handbook input");
    return {std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>{}};
}
std::string embedPng(const std::string& bytes){
    constexpr char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    if(bytes.size()<24||bytes.substr(1,3)!="PNG")throw std::runtime_error("Missing portrait sheet");
    std::string encoded;
    encoded.reserve((bytes.size()+2)/3*4);
    for(size_t i=0;i<bytes.size();i+=3){
        unsigned x=static_cast<unsigned char>(bytes[i])<<16;
        if(i+1<bytes.size())x+=static_cast<unsigned char>(bytes[i+1])<<8;
        if(i+2<bytes.size())x+=static_cast<unsigned char>(bytes[i+2]);
        encoded+=alphabet[x>>18];encoded+=alphabet[(x>>12)&63];
        encoded+=i+1<bytes.size()?alphabet[(x>>6)&63]:'=';
        encoded+=i+2<bytes.size()?alphabet[x&63]:'=';
    }
    return encoded;
}
std::string handbook(const std::filesystem::path& layout,const std::filesystem::path& sheet,const std::filesystem::path& encounters){
    auto page=readGuideFile(layout);
    auto inject=[&](std::string_view key,const std::string& content){
        auto where=page.find(key);
        if(where==page.npos||page.find(key,where+1)!=page.npos)throw std::runtime_error("Expected one handbook placeholder");
        page.replace(where,key.size(),content);
    };
    auto duels=readGuideFile(encounters);
    if(duels.find_first_not_of("abcdefghijklmnopqrstuvwxyz_0123456789,.-|\n")!=std::string::npos||
       std::count(duels.begin(),duels.end(),'\n')!=2305||!duels.ends_with("\n"))
        throw std::runtime_error("Incomplete engagement data. Run tools/measure.ps1");
    inject("__ENGAGEMENTS__",duels);
    inject("__ROSTERS__",guideData());
    auto library=std::filesystem::absolute(layout).parent_path().parent_path();
    // Embed the public map exports, so the offline view and the bot API
    // always agree about mine pads, water, beaches and service buildings.
    using nlohmann::json;
    json theater=json::array();
    for(auto name:{std::string("bay"),std::string("strait")}){
        auto map=json::parse(readGuideFile(library/"arena/data"/(name+".json")));
        auto grid=json::parse(readGuideFile(library/"arena/data"/(name+"-grid.json")));
        if(map.at("stations").size()!=3||map.at("facilities").size()!=7)
            throw std::runtime_error("Run TideforgeMCP --export arena/data before building the handbook");
        map["terrain"]=grid.at("terrain");
        theater.push_back(std::move(map));
    }
    json constants=json::parse(readGuideFile(library/"arena/data/constants.json"));
    json settings={{"maps",theater},{"rate",constants.at("load_value")},{"cycle",constants.at("mine_cycle_seconds")},
                   {"amount",constants.at("station_income")},{"period",constants.at("station_period")},
                   {"prize",constants.at("supply_first_capture")}};
    auto geo=settings.dump();
    if(geo.find('<')!=std::string::npos)throw std::runtime_error("Invalid map exports");
    inject("__RESOURCE_MAPS__",geo);
    auto protocols=readGuideFile(library/"arena/data/protocols.json");
    if(protocols.find('<')!=std::string::npos)throw std::runtime_error("Invalid protocol table");
    inject("__PROTOCOLS__",protocols);
    inject("__PORTRAITS__",embedPng(readGuideFile(sheet,true)));
    return page;
}
