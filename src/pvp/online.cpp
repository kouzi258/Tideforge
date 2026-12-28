#include "app.hpp"

namespace forge {
using namespace pvp;
namespace {
std::wstring explanation(pvp::Error error){
    switch(error){
    case pvp::Error::Version:return L"双方版本不同，请使用同一版游戏和服务器。";
    case pvp::Error::Missing:return L"这个房间不存在，请核对服务器地址和房间码。";
    case pvp::Error::Full:return L"房间已满，或正在为掉线玩家保留席位。";
    case pvp::Error::Started:return L"对局已经开始，请等本局结束后再加入。";
    case pvp::Error::Expired:return L"重连席位已失效，请重新加入房间。";
    case pvp::Error::Busy:return L"服务器房间已满，稍后再试。";
    case pvp::Error::LocalOnly:return L"局域网房间由房主创建，其他玩家请填写房间码加入。";
    case pvp::Error::Rate:return L"操作太快，请稍等片刻。";
    default:return L"服务器拒绝了请求，请核对地址和游戏版本。";
    }
}
std::wstring connectionError(int code){
    if(code==12007)return L"找不到服务器，请检查地址。";
    if(code==12175||code==12037||code==12038||code==12045)return L"无法验证服务器证书，请检查域名和证书。";
    if(code>=100&&code<=599)return L"服务器未接受 WebSocket 连接，检查 /ws 路径。HTTP "+std::to_wstring(code);
    return L"连接失败，请检查服务器地址、端口和网络。"+(code>0?L"  "+std::to_wstring(code):L"");
}
}
void Online::status(std::wstring line,bool problem){notice=std::move(line);error=problem;}
std::wstring Online::invitation()const{
    auto url=host&&!ips.empty()?ips[ip]+L":"+std::to_wstring(defaultPort):server.url();
    return url+L"#"+wide(room.code);
}
void Online::reset(){
    if(socket&&!room.code.empty())socket->send(packet(Msg::Leave));
    socket.reset();host.reset();
    room={};replica={};phase=Phase::Setup;field=Field::None;
    lines.clear();ips.clear();pending.clear();draft.clear();composition.clear();
    first=resume=recovering=chatOpen=mute=editing=false;
    ip=ack=sequence=waiting=countdown=unread=scroll=0;ping=-1;lastPing=nextChat=0;
    status(L"");
}
void Online::join(bool create){
    Writer hello(create?Msg::Create:Msg::Join);
    hello(utf8(name),choice);
    if(create)options.wire(hello);else hello(utf8(code));
    since=lastReceive=SDL_GetTicks();
    phase=Phase::Connecting;status(L"正在连接服务器…");
    socket=std::make_unique<Socket>(server,hello.finish());
}
void App::enterOnline(){
    if(spectator||page!=Page::Menu)return;
    closeDuel();lesson.reset();resetCampaign();editFunds();resetInput();buttons.clear();
    online=std::make_unique<Online>();
    online->name=playerName;online->endpoint=lastAddress;online->choice=player;
    online->options.cash=startFunds;
    front=FrontPanel::Online;matchError.clear();layout();
}
void App::leaveOnline(bool toRoot){
    if(!online)return;
    editOnline(Field::None);
    auto& n=*online;
    if(validText(utf8(n.name),nameLimit))playerName=n.name;
    if(address(n.endpoint))lastAddress=n.endpoint;
    n.reset();
    if(toRoot)online.reset();
    page=Page::Menu;front=toRoot?FrontPanel::Root:FrontPanel::Online;menuCursor=6;
    selected.clear();sites.clear();siteReturn.reset();markers.clear();toast.clear();
    dialog(Overlay::None);resetInput();layout();
}

void App::onlinePacket(const Bytes& data){
    auto& n=*online;
    Reader r(data);
    auto type=r.header();
    switch(type){
    case Msg::Room:{
        RoomInfo info;info.wire(r);
        require(n.room.code.empty()||(n.room.code==info.code&&n.room.seat==info.seat));
        bool joined=n.room.code.empty();
        n.room=std::move(info);
        auto& other=n.room.players[1-n.room.seat];
        if(joined){
            n.phase=Phase::Lobby;n.code=wide(n.room.code);buttons.clear();
            playerName=n.name;if(!n.host)lastAddress=n.endpoint;
            sound(Cue::Ready,.65f);
        }
        if(!other.ready||!n.room.players[n.room.seat].ready)n.countdown=0;
        n.recovering=false;
        if(n.phase==Phase::Lobby)n.status(other.connected?L"双方准备后，倒计时 3 秒开战。":L"复制邀请发给另一位玩家。");
        break;
    }
    case Msg::Countdown:
        r(n.countdown);require(n.countdown>=1&&n.countdown<=3);sound(Cue::Select,.55f);break;
    case Msg::Start:{
        require(!n.room.code.empty());
        r(n.ack,n.resume);require(n.ack>=0&&n.ack<=10000000);
        n.reason=Finish::Decided;
        n.first=true;n.sequence=n.ack;n.pending.clear();n.replica={};n.countdown=n.waiting=0;
        n.chatOpen=false;editOnline(Field::None);
        break;
    }
    case Msg::Frame:{
        require(n.first||n.phase==Phase::Battle);
        int ack,count;r(ack,count);
        require(ack>=n.ack&&ack<=n.sequence&&count>=0&&count<=96);
        Group original;
        auto remap=[&](const Group& ids,Id last){
            if(ids.empty()||ids.back()==last||selected.empty())return;
            if(original.empty())original=selected;
            // Wall segments spawn consecutively, in order, in one action.
            // Use the original selection so one remap can't cascade into another.
            for(std::size_t i=0;i<original.size();++i){
                auto it=std::find(ids.begin(),ids.end(),original[i]);
                if(it!=ids.end())selected[i]=last?last-int(ids.end()-it)+1:0;
            }
        };
        for(int i=0;i<count;++i){
            int seq,id;r(seq,id);require(seq>n.ack&&seq<=ack&&id>=0&&id<=maxId);
            auto it=std::find_if(n.pending.begin(),n.pending.end(),[&](auto& p){return p.action.seq==seq;});
            if(it!=n.pending.end()){
                remap(it->predicted,id);
                if(!id){
                    auto op=it->action.op;
                    message(op==Verb::Place||op==Verb::Wall?L"部署位置已变化，按 Enter 重新选址":L"战况已变化，服务器未执行该指令",2);
                    sound(Cue::Reject,.6f);
                }
            }
        }
        n.ack=ack;
        while(!n.pending.empty()&&n.pending.front().action.seq<=ack)n.pending.pop_front();
        if(n.first){
            auto& players=n.room.players;
            auto fresh=n.room.rules.make(players[n.room.seat].faction,players[1-n.room.seat].faction);
            n.replica.read(r,*fresh);
            game=std::move(fresh);
            if(!n.resume||!n.inGame()){
                resetMatchScreen();
                for(auto& line:n.lines)line.at=wall-7;
                n.unread=0;n.scroll=0;
                if(auto* base=sim().homeSite(0))choose({base->id});
                home();sound(Cue::Ready);
                message(L"1 对 1  ·  "+std::wstring(east()?L"东侧出生":L"西侧出生")+L"    F 展开基地车    O 聊天",1);
            }else message(L"已恢复连接，继续指挥",1);
            n.phase=Phase::Battle;n.first=n.recovering=false;buttons.clear();
        }else{
            auto& g=sim();
            int merit=g.protocols[0].level(),income=g.sides[0].earned;
            Group buildingJobs;
            for(auto& b:g.entities)if(b.alive&&!b.side&&b.kind==K::Base)
                for(auto& job:b.queue)if(job.fraction<1)buildingJobs.push_back(job.receipt);
            n.replica.read(r,g);
            for(auto& b:g.entities)if(b.alive&&!b.side&&b.kind==K::Base){
                for(auto& job:b.queue)if(job.fraction>=1&&std::find(buildingJobs.begin(),buildingJobs.end(),job.receipt)!=buildingJobs.end()){
                    g.cue(Cue::Ready);
                    if(!pinned(job.receipt))g.notify(std::wstring(profile(job.kind).shortName)+L" 预制完成，按 Enter 选址",1);
                }
            }
            if(g.protocols[0].level()>merit){g.cue(Cue::Rank);g.notify(L"获得协议点，按 F9 升级",1);}
            if(g.sides[0].earned>income)g.cue(Cue::Credit,{},.5f);
            // Reapply only outstanding local intentions. Authoritative state
            // replaces guesses each tick, without replaying sounds or notices.
            if(!n.pending.empty()&&g.winner<0){
                auto messages=g.messages;
                auto sounds=g.sounds.size();
                for(auto& pending:n.pending){
                    auto result=pvp::apply(g,0,pending.action);
                    remap(pending.predicted,result.created.empty()?0:result.created.back());
                    pending.predicted=std::move(result.created);
                }
                g.messages=std::move(messages);g.sounds.resize(sounds);
            }
            bool contact=false;
            for(auto& e:g.entities)if(e.alive&&e.side&&!superweapon(e.kind)){contact=true;break;}
            if(g.contacts.front().when>=g.clock-timeStep*.5f)g.tension.impact(100,1,false,false);
            g.tension.tick(timeStep,contact,g.winner);
        }
        accum=0;
        break;
    }
    case Msg::Text:{
        int seat;std::string line;r(seat,line);
        require(seat>=0&&seat<2&&validText(line,chatLimit));
        if(!n.mute||seat==n.room.seat){
            n.lines.push_back({seat,wide(n.room.players[seat].name),wide(line),wall});
            while(n.lines.size()>48)n.lines.pop_front();
            if(seat==n.room.seat)n.scroll=0;
            else if(n.scroll>0)n.scroll=std::min(int(n.lines.size())-1,n.scroll+1);
            if(n.inGame()&&!n.chatOpen&&seat!=n.room.seat)n.unread=std::min(99,n.unread+1);
            if(seat!=n.room.seat)sound(Cue::Select,.53f);
        }
        break;
    }
    case Msg::Waiting:
        r(n.waiting);require(n.waiting>=0&&n.waiting<=30);
        std::erase_if(selected,[&](Id id){return n.temporary(id);});
        n.pending.clear();n.sequence=n.ack;
        if(n.waiting){cancelMode();resetInput();}
        else message(L"双方已连接，战斗继续",1);
        break;
    case Msg::Result:{
        int win;Finish reason;r(win,reason);require(win>=0&&win<=2&&reason<=Finish::Limit);
        // A resumed lobby can receive the previous result a second time.
        // Keep a dismissed debrief dismissed, even while preparing a rematch.
        if(n.phase==Phase::Lobby||n.phase==Phase::Done)break;
        require(n.phase==Phase::Battle);n.reason=reason;
        editOnline(Field::None);n.chatOpen=false;n.waiting=0;n.phase=Phase::Done;n.pending.clear();
        page=Page::Match;sim().winner=win;sim().tension.tick(timeStep,false,win);
        dialog(Overlay::End);sound(win==0?Cue::Rank:Cue::Siren,.8f);
        break;
    }
    case Msg::Pong:{
        U32 sent;r(sent);auto ms=U32(SDL_GetTicks())-sent;
        n.ping=int(std::min(ms,9999u));break;
    }
    case Msg::Error:{
        pvp::Error err;r(err);auto reason=explanation(err);
        if(n.recovering&&err==pvp::Error::Busy){
            n.socket.reset();n.retry=SDL_GetTicks()+900;
        }else if(err==pvp::Error::Rate&&!n.recovering&&!n.room.code.empty()){
            if(n.inGame())message(reason,2);else n.status(reason,true);
        }else{
            leaveOnline(false);n.status(reason,true);
        }
        break;
    }
    default:throw Invalid();
    }
    r.done();
}
void App::updateOnline(float dt){
    auto& n=*online;
    auto now=SDL_GetTicks();
    auto fail=[&](std::wstring why){leaveOnline(false);n.status(std::move(why),true);};
    if(n.phase==Phase::Hosting){
        auto state=n.host->status();
        if(state<0||now-n.since>6000){fail(L"开房失败，请检查 TCP 39711 端口是否已被占用。");return;}
        if(state>0){n.server=*address(L"127.0.0.1");n.join(true);}
    }
    if(n.socket){
        // Drain packets even if the transport closed immediately after a
        // result, e.g. when the LAN host exits from the victory screen.
        int error=n.socket->error();
        auto incoming=n.socket->drain();
        try{
            for(auto& msg:incoming){
                onlinePacket(msg);n.lastReceive=now;
                if(!n.socket)break;
            }
        }catch(const Invalid&){fail(L"服务器返回的战况无效，请检查服务器版本。");return;}
        if(!n.socket)return;
        if(error||now-n.lastReceive>10000){
            if(n.room.code.empty()){fail(connectionError(error));return;}
            n.socket.reset();
            if(n.phase==Phase::Battle&&sim().winner>=0){
                // A natural victory is also present in the last snapshot.
                // Preserve it if the host closed just before sending Result.
                onlinePacket(packet(Msg::Result,sim().winner,Finish::Decided));
            }
            if(n.phase==Phase::Done){n.recovering=false;return;}
            if(!n.recovering){
                std::erase_if(selected,[&](Id id){return n.temporary(id);});
                n.recovering=true;n.since=now;n.pending.clear();cancelMode();resetInput();
            }
            n.retry=now+750;
        }else if(!n.lastPing||now-n.lastPing>=2000){
            n.socket->send(packet(Msg::Ping,U32(now)));n.lastPing=now;
        }
    }
    if(n.recovering){
        if(now-n.since>30000){fail(L"重连超时，请检查网络后重新加入。");return;}
        if(!n.socket&&now>=n.retry){
            n.lastReceive=now;
            n.socket=std::make_unique<Socket>(n.server,packet(Msg::Resume,n.room.code,n.room.token));
        }
    }
    if(n.inGame()){
        accum=std::min(timeStep,accum+dt);
        if(focused)battleSounds();else sim().sounds.clear();
    }
}
}
