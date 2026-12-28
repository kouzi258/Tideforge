#include "app.hpp"

namespace forge {
using namespace pvp;
namespace {
std::wstring crop(std::wstring_view s,int max,bool tail=false){
    if(int(s.size())<=max)return std::wstring(s);
    if(tail){
        auto pos=s.size()-max+1;
        if(s[pos]>=0xdc00&&s[pos]<=0xdfff)++pos;
        return L"…"+std::wstring(s.substr(pos));
    }
    if(s[max-2]>=0xd800&&s[max-2]<=0xdbff)--max;
    return std::wstring(s.substr(0,max-1))+L"…";
}
void inputBox(App& app,Rect box,Field field,std::wstring_view placeholder,float size=16){
    auto& n=*app.online;
    auto& art=app.art;
    bool focus=n.field==field;
    bool hot=box.contains(app.mouse);
    auto& value=field==Field::Endpoint?n.endpoint:field==Field::Name?n.name:field==Field::Code?n.code:n.draft;
    art.fill(box,focus&&n.editing?0x16445a:0x071a26,1,5);
    art.stroke(box,focus?gold:hot?cyan:0x395c6b,focus?1.6f:1.f,1,5);
    auto text=value+(focus?n.composition:L"");
    if(focus&&app.window){
        int width=1,height=1;SDL_GetWindowSize(app.window,&width,&height);
        SDL_Rect rect{int(box.x*width/app.w()),int(box.y*height/app.h()),int(box.w*width/app.w()),int(box.h*height/app.h())};
        SDL_SetTextInputArea(app.window,&rect,0);
    }
    bool empty=text.empty();
    if(!empty){
        float unit=field==Field::Endpoint?.58f:field==Field::Chat?.96f:1.f;
        text=crop(text,std::max(6,int((box.w-34)/(size*unit))),focus);
        if(focus&&!n.editing&&std::fmod(app.wall,1.f)<.6f)text+=L"│";
    }else text=placeholder;
    art.text(text,{box.x+13,box.y,box.w-25,box.h},size,empty?subtle:focus&&!n.composition.empty()?gold:paper,!empty&&field==Field::Code);
    app.zone(box,Op::NetField,int(field));
}
void mapPicture(Canvas& art,Rect r,bool large){
    auto& map=battlefield(large);
    auto pt=[&](P p){return XY{r.x+(p.x/map.spanX()+.5f)*r.w,r.y+(p.z/map.spanZ()+.5f)*r.h};};
    art.fill(r,0x113b50);
    constexpr int columns=112,rows=70;
    for(int z=0;z<rows;z++){
        int from=0;
        auto last=0u;
        for(int x=0;x<=columns;x++){
            P p{((x+.5f)/columns-.5f)*map.spanX(),((z+.5f)/rows-.5f)*map.spanZ()};
            RGB color=x==columns?0:map.shore(p)>0?0x376663:map.shore(p)>-2?0x255364:0x113b50;
            if(last!=color){
                if(last&&last!=0x113b50)art.fill({r.x+r.w*from/columns,r.y+z*r.h/rows,r.w*(x-from)/columns+.5f,r.h/rows+.46f},last);
                last=color;from=x;
            }
        }
    }
    for(int i=1;i<6;i++)art.fill({r.x+i*r.w/6,r.y,1,r.h},cyan,.08f);
    for(int i=1;i<4;i++)art.fill({r.x,r.y+i*r.h/4,r.w,1},cyan,.08f);
    for(auto& m:map.mines){auto at=pt(m.p);art.fill({at.x-2.1f,at.y-2.1f,4.2f,4.2f},gold);}
    for(int seat:{0,1}){
        auto at=pt(map.bases[seat]);
        art.circle(at,8.7f,8.7f,ink,0,.8f);art.circle(at,7,7,ownerColor(seat),1.6f);art.circle(at,3.3f,3.3f,ownerColor(seat));
    }
    art.stroke(r,0x426574);
}
std::wstring lineup(const Online& n){
    return std::wstring(n.room.rules.large?L"双岬海峡":L"断潮湾")+L"    ·    $"+num(n.room.rules.cash)+L"    ·    战争迷雾";
}
}
void App::drawOnline(){
    auto& n=*online;
    bool lobby=n.phase==Phase::Lobby;
    bool pending=n.phase==Phase::Hosting||n.phase==Phase::Connecting;
    float x=(w()-1032)*.5f,y=(h()-754)*.5f,l=x+35,r=x+555;
    art.gradient({0,0,w(),h()},0x03111c,0x06121c,.65f,.76f);
    art.fill({x,y,1032,754},0x091c29,.975f,10);
    art.stroke({x,y,1032,754},0x395c6b,1.4f,1,10);
    art.fill({l,y,68,4},gold);
    logo({l,y+30},38);
    art.text(lobby?L"对战房间":L"联机对战",{l+56,y+21,190,52},30,paper,true);
    art.text(lobby?lineup(n):L"1 对 1    /    标准遭遇战    /    战争迷雾",{l+226,y+26,530,47},16,cyan,true);
    button({x+843,y+27,154,41},lobby?L"退出房间   Esc":pending?L"取消连接   Esc":L"主菜单   Esc",Op::NetLeave);
    art.fill({l,y+91,962,1},trim);
    art.fill({x+520,y+116,1,543},trim);
    auto label=[&](float left,float top,std::wstring_view text){
        art.text(text,{left,y+top,432,34},18,paper,true);
    };
    if(!lobby){
        label(l,109,L"你的昵称");
        art.text(L"最多 12 个字符",{l+220,y+109,229,34},14,subtle,false,Align::Right);
        inputBox(*this,{l,y+150,449,50},Field::Name,L"输入昵称");
        label(l,217,L"选择阵营");
        for(int i:{0,1}){
            bool active=n.choice==Faction(i);
            Rect card{l+i*231,y+260,218,82};
            art.fill(card,active?0x183f48:0x0e2837,1,5);
            art.stroke(card,active?cyan:card.contains(mouse)?paper:trim,active?1.8f:1.f,1,5);
            art.portrait(K::Tank,2*i,{card.x+4,card.y+6,83,70});
            art.text(factionName(Faction(i)),{card.x+92,card.y+11,114,35},17,active?cyan:paper,true);
            art.text(i?L"机动与突击":L"装甲与防守",{card.x+92,card.y+42,114,26},14,subtle);
            zone(card,Op::NetFaction,i);
        }
        art.fill({l,y+368,449,1},trim);
        label(l,389,L"房主设置");
        art.text(L"加入时沿用房主的设置",{l+160,y+389,289,34},14,subtle,false,Align::Right);
        mapPicture(art,{l,y+441,203,143},n.options.large);
        button({l+222,y+441,108,39},L"断潮湾",Op::NetMap,0,!n.options.large);
        button({l+340,y+441,109,39},L"双岬海峡",Op::NetMap,1,n.options.large);
        art.text(n.options.large?L"大型海陆战场，适合长线扩张":L"紧凑海湾，适合初次交锋",{l+222,y+485,235,39},14,subtle);
        button({l+222,y+539,227,45},L"初始资金    $"+num(n.options.cash)+L"    ›",Op::NetCash,0,false,L"切换双方的起始资金");
        art.text(L"摧毁对方所有基地车和主要建筑即可获胜。",{l,y+606,449,41},15,subtle);
        label(r,109,L"局域网开房");
        art.text(L"同一网络下，一人开房，另一人粘贴邀请加入。",{r,y+145,442,37},15,subtle);
        button({r,y+195,442,55},L"在这台电脑上开房",Op::NetHost,0,false,L"仅允许本机建房，接受局域网玩家连接",17);
        art.fill({r,y+279,442,1},trim);
        label(r,298,L"连接服务器或加入房间");
        button({r+326,y+296,116,36},L"粘贴邀请",Op::NetPaste,1,false,L"Ctrl + V 也能填入完整邀请",14);
        art.text(L"服务器地址",{r,y+348,200,32},15,subtle);
        inputBox(*this,{r,y+386,442,50},Field::Endpoint,L"wss://域名 或 局域网 IP:端口");
        art.text(L"填写地址后可创建公网房间。加入还需房间码。",{r,y+440,442,33},14,subtle);
        art.text(L"六位房间码",{r,y+489,200,32},15,subtle);
        inputBox(*this,{r,y+526,190,54},Field::Code,L"例如  7G4W2A",17);
        button({r+203,y+526,239,54},L"加入房间",Op::NetJoin,0,true,L"连接到指定房间",17);
        button({r,y+597,442,49},L"在服务器上创建房间",Op::NetCreate,0,false,L"使用左侧的地图和起始资金");
    }else{
        label(l,110,L"房间码");
        art.text(wide(n.room.code),{l+90,y+99,253,59},31,gold,true);
        button({l+321,y+110,128,40},L"复制邀请",Op::NetCopy,0,true,L"复制地址和房间码，发送给你的对手");
        auto endpoint=n.host?n.ips[n.ip]+L":"+num(defaultPort):n.server.url();
        bool cycle=n.host&&n.ips.size()>1;
        art.text(crop(endpoint,cycle?31:46),{l,y+159,cycle?320.f:449.f,38},16,cyan,true);
        if(cycle)button({l+321,y+160,128,36},L"切换本机地址",Op::NetNextIP,0,false,L"选择和对方处于同一局域网的网卡",14);
        for(int i:{0,1}){
            auto& seat=n.room.players[i];bool self=n.room.seat==i;
            Rect box{l,y+218+i*115,449,103};
            RGB team=self?cyan:0xff997d;
            art.fill(box,self?0x123744:0x192d3d,1,6);
            art.fill({l,box.y+13,3,77},team);
            if(!seat.name.empty())art.portrait(K::Tank,int(seat.faction)*2+!self,{l+9,box.y+10,93,82});
            else art.text(L"＋",{l+9,box.y+10,93,82},29,subtle,true,Align::Center);
            auto title=seat.name.empty()?L"等待对手加入":wide(seat.name);
            art.text(title,{l+112,box.y+14,234,38},18,paper,true);
            auto tag=std::wstring(i?L"东侧":L"西侧")+(self?L" · 你":L" · 对手");
            if(!seat.name.empty())tag+=L"   /   "+std::wstring(factionName(seat.faction));
            art.text(tag,{l+112,box.y+53,280,31},14,team,true);
            auto state=seat.name.empty()?L"空位":!seat.connected?L"离线":seat.ready?L"已准备":L"未准备";
            art.text(state,{box.right()-98,box.y+15,79,36},15,seat.ready?good:subtle,true,Align::Right);
        }
        mapPicture(art,{l,y+470,171,103},n.room.rules.large);
        art.text(n.room.rules.large?L"双岬海峡":L"断潮湾",{l+193,y+468,240,38},20,paper,true);
        art.text(L"摧毁对手的基地车和主要建筑\n开局按 F 展开，按 O 聊天",{l+193,y+504,261,72},15,subtle);
        bool ready=n.room.players[n.room.seat].ready;
        button({l,y+600,449,54},n.countdown?L"即将开战   "+num(n.countdown)+L"    ·    取消准备":ready?L"取消准备    Space":L"准备战斗    Space",Op::NetReady,0,!ready,L"双方准备后倒计时 3 秒开战",18);
        drawConversation({r,y+109,442,545});
    }
    if(pending||n.recovering){
        buttons.clear();hint.clear();
        art.fill({x+1,y+93,1030,579},ink,.84f);
        button({x+843,y+27,154,41},L"取消连接   Esc",Op::NetLeave);
        art.text(n.recovering?L"连接中断，正在重连…":n.notice,{x+60,y+331,912,79},25,gold,true,Align::Center);
    }
    art.fill({l,y+681,962,1},trim);
    auto msg=n.notice.empty()?L"公网推荐使用 wss:// 加密连接。局域网邀请可直接按 Ctrl + V 粘贴。":n.notice;
    if(n.host&&n.ips.size()==1&&n.ips[0]==L"127.0.0.1")msg=L"未找到局域网地址，请检查网卡连接。当前仅本机可加入。";
    art.text(msg,{l,y+694,812,45},15,n.error?danger:subtle,true);
    if(n.phase==Phase::Setup)button({x+843,y+695,154,42},L"联机指南   F1",Op::Manual,0,false,L"打开本地新手与联机速查页",15);
    if(n.ping>=0)art.text(num(n.ping)+L" ms",{x+863,y+694,134,45},15,good,true,Align::Right);
}
void App::drawConversation(Rect box){
    auto& n=*online;
    auto x=box.x,y=box.y,width=box.w,bottom=box.bottom();
    art.text(n.scroll?L"历史消息   ·   滚轮向下返回":L"房间聊天",{x,y,width-147,36},18,paper,true);
    button({box.right()-131,y,131,35},n.mute?L"解除屏蔽":L"屏蔽对方",Op::NetMute,0,n.mute,L"只影响你看到的对方消息",14);
    Rect chat{x,y+50,width,box.h-170};
    art.fill(chat,0x061722,.95f,5);art.stroke(chat,trim,1,.78f,5);
    if(n.lines.empty()){
        art.text(L"消息只转发给同一房间里的玩家",{x+6,chat.center().y-39,width-12,36},16,subtle,true,Align::Center);
        art.text(L"支持中文输入，可用滚轮查看历史",{x+6,chat.center().y-1,width-12,32},14,subtle,false,Align::Center);
    }
    float cur=chat.bottom()-12;
    for(int i=int(n.lines.size())-1-n.scroll;i>=0;i--){
        auto& item=n.lines[i];
        bool self=item.seat==n.room.seat;
        std::vector<std::wstring> rows(1);
        float used=0;
        for(auto c:item.text){
            float size=c>=0xdc00&&c<=0xdfff?0:c<128?10.3f:16.5f;
            if(used+size>width-46){rows.emplace_back();used=0;}
            rows.back()+=c;used+=size;
        }
        auto height=37+22.f*rows.size();
        if(cur-height<chat.y+4)break;
        cur-=height;
        art.text((self?L"我  ·  ":L"对手  ·  ")+item.name,{x+18,cur,width-37,25},14,self?cyan:gold,true);
        for(int j=0;j<int(rows.size());++j)art.text(rows[j],{x+18,cur+25+j*22,width-36,23},15,paper);
    }
    auto step=(width+8)/3;
    const wchar_t* quick[]={L"准备好了",L"打得漂亮",L"再来一局？"};
    for(int i=0;i<3;++i)button({x+i*step,bottom-105,step-8,39},quick[i],Op::NetQuick,i,false,L"发送快捷消息",14);
    inputBox(*this,{x,bottom-52,width-100,52},Field::Chat,L"输入消息，Enter 发送",15.5f);
    button({box.right()-89,bottom-52,89,52},L"发送",Op::NetSend,0,true);
}
void App::drawChat(){
    auto& n=*online;float center=view.area.w*.5f;
    if(n.blocked()){
        Rect banner{center-221,156,442,52};
        art.fill(banner,0x282029,.96f,6);art.stroke(banner,gold,1.2f,1,6);
        art.text(n.recovering?L"连接中断，正在重连…":L"等待对方重连    "+num(n.waiting)+L" 秒    ·    对局暂停",banner,17,gold,true,Align::Center);
    }
    if(n.chatOpen){
        buttons.clear();hint.clear();
        Rect box{center-257,h()*.5f-245,514,579};
        art.fill(box,0x0a202e,.99f,8);art.stroke(box,0x4b7988,1.3f,1,8);
        drawConversation({box.x+20,box.y+18,box.w-40,box.h-95});
        button({box.x+20,box.bottom()-59,box.w-40,41},L"返回战场  Esc   ·   聊天期间对局继续",Op::NetChat,0,false,L"",14);
        return;
    }
    if(n.mute)return;
    float x=std::max(75.f,view.area.w-397);
    int rows=0;
    for(auto it=n.lines.rbegin();it!=n.lines.rend()&&rows<3;++it){
        if(wall-it->at>6)break;
        Rect tile{x,190+rows*39.f,380,35};
        art.fill(tile,ink,.9f,4);
        bool self=it->seat==n.room.seat;
        art.text(self?L"我":L"对手",{x+11,tile.y,46,35},14,self?cyan:gold,true);
        art.text(crop(it->text,20),{x+62,tile.y,305,35},14.5f,paper);
        zone(tile,Op::NetChat);++rows;
    }
}
void App::drawOnlineOverlay(){
    auto& n=*online;
    bool end=overlay==Overlay::End,confirm=overlay==Overlay::Return;
    float height=confirm?302.f:end?468.f:471.f;
    Rect box{(w()-532)*.5f,(h()-height)*.5f,532,height};
    auto x=box.x+34,y=box.y+32;
    float width=464;
    art.fill(box,0x0c202e,1,9);art.stroke(box,0x456677,1.3f,1,9);
    art.fill({x,y,54,4},gold);
    auto& g=sim();
    auto title=confirm?L"确认认输？":!end?L"联机菜单":g.winner==2?L"平局":g.winner==0?L"作战胜利":L"阵地失守";
    art.text(title,{x,y+15,width,54},29,paper,true);
    if(confirm){
        art.text(L"认输将结束本局，对手获胜。\n结算后可以留在房间内再战。",{x,y+77,width,77},17,subtle);
        button({x,y+179,223,53},L"继续战斗   Esc",Op::Back,0,true);
        button({x+241,y+179,223,53},L"确认认输",Op::NetConfirm);
        return;
    }
    art.text(lineup(n),{x,y+73,width,34},16,cyan,true);
    if(end){
        auto why=n.reason==Finish::Conceded?(g.winner==0?L"对手已认输":L"已认输"):
            n.reason==Finish::Disconnected?L"对手重连超时":n.reason==Finish::Limit?L"本局达到时长或容量上限":
            g.winner==2?L"双方同时失去最后据点":g.winner==0?L"敌方基地车和主要建筑已清除":L"我方失去最后据点";
        art.text(why,{x,y+114,width,36},18,gold,true);
        auto& s=g.sides[0];
        std::wstring stats[]={num(int(g.clock)/60)+L" 分 "+num(int(g.clock)%60)+L" 秒",num(s.kills),L"$"+num(s.earned)};
        const wchar_t* tags[]={L"对局时长",L"消灭目标",L"累计收入"};
        for(int i=0;i<3;i++){
            Rect cell{x+158*i,y+176,148,83};
            art.fill(cell,ink,1,5);
            art.text(tags[i],{cell.x,cell.y+7,148,28},14,subtle,true,Align::Center);
            art.text(stats[i],{cell.x,cell.y+35,148,40},19,paper,true,Align::Center);
        }
        button({x,y+289,width,51},n.socket?L"回房间再战   Enter":L"房间已断开，返回联机页   Enter",Op::NetLobby,0,true);
        button({x,y+352,width,49},L"退出房间   Esc",Op::NetLeave);
    }else{
        art.text(n.blocked()?L"等待重连，战场暂时冻结":L"打开菜单不会暂停联机对局。",{x,y+120,width,41},16,gold,true);
        auto other=wide(n.room.players[1-n.room.seat].name);
        art.text(L"对手    "+other+L"    /    "+factionName(g.factions[1]),{x,y+170,width,35},16,subtle);
        button({x,y+230,width,51},L"返回战场   Esc",Op::Resume,0,true);
        button({x,y+295,225,46},L"操作指南   F1",Op::Guide);
        button({x+239,y+295,225,46},L"操作与视听",Op::Settings);
        button({x,y+355,width,48},L"认输并结束本局",Op::NetYield);
    }
}
}
