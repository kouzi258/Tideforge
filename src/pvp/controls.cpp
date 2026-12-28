#include "app.hpp"
#include <cwctype>

namespace forge {
using namespace pvp;
namespace {
void eraseLast(std::wstring& text){
    if(text.empty())return;
    auto trailing=text.back();text.pop_back();
    if(trailing>=0xdc00&&trailing<=0xdfff&&!text.empty()&&text.back()>=0xd800&&text.back()<=0xdbff)text.pop_back();
}
std::wstring codeFrom(std::wstring_view raw){
    std::wstring code;
    for(auto c:raw){
        if(c>=L'a'&&c<=L'z')c-=32;
        if(c<128&&alphabet.find(char(c))!=alphabet.npos)code+=c;
    }
    return code;
}
constexpr const wchar_t* phrases[]={L"你好，准备好了！",L"打得漂亮！",L"再来一局？"};
}
std::wstring& Online::input(){
    if(field==Field::Name)return name;
    if(field==Field::Endpoint)return endpoint;
    if(field==Field::Code)return code;
    return draft;
}
void App::editOnline(Field field){
    auto& n=*online;
    n.field=field;n.composition.clear();n.editing=field!=Field::Chat&&field!=Field::None&&!n.input().empty();
    std::fill_n(arrows,4,false);
    if(!window)return;
    if(field==Field::None){SDL_StopTextInput(window);return;}
    SDL_StartTextInput(window);
}
void App::onlineText(std::string_view input,bool paste){
    auto& n=*online;
    if(n.field==Field::None||input.size()>8192)return;
    auto add=wide(input);
    std::erase_if(add,[](wchar_t c){return c<32||c==127;});
    if(add.empty())return;
    n.composition.clear();
    if(paste&&n.phase==Phase::Setup){
        auto split=add.rfind(L'#');
        if(split!=add.npos){
            auto server=add.substr(0,split);
            auto room=codeFrom(add.substr(split+1));
            if(!address(server)||!validCode(utf8(room))){n.status(L"邀请内容无效，请复制完整地址和六位房间码。",true);return;}
            n.endpoint=std::move(server);n.code=std::move(room);
            n.status(L"邀请已填入，选择阵营后点击加入房间。");editOnline(Field::None);return;
        }
    }
    if(n.field==Field::Code)add=codeFrom(add);
    if(add.empty())return;
    auto& dest=n.input();
    if(n.editing){dest.clear();n.editing=false;}
    int limit=n.field==Field::Code?6:n.field==Field::Endpoint?240:n.field==Field::Name?nameLimit:chatLimit;
    int used=0;
    for(auto ch:dest)if(ch<0xdc00||ch>0xdfff)++used;
    for(auto ch:add){
        if((ch<0xdc00||ch>0xdfff)&&++used>limit)break;
        if(n.field==Field::Endpoint&&(ch==L' '||ch==0x3000))continue;
        dest+=ch;
    }
}
bool App::onlineKey(SDL_Keycode k,bool down,bool repeat){
    auto& n=*online;
    bool enter=k==SDLK_RETURN||k==SDLK_KP_ENTER;
    auto action=[&](Op op,int i=0){if(down&&!repeat)onlineAction(op,i);};
    if(k==SDLK_F1&&n.phase==Phase::Setup){
        if(down&&!repeat)openManual();
        return true;
    }
    if(n.field!=Field::None){
        if(!down)return true;
        if(ctrl&&k==SDLK_A){n.editing=true;return true;}
        if(ctrl&&k==SDLK_V){action(Op::NetPaste);return true;}
        if(ctrl&&k==SDLK_C){SDL_SetClipboardText(utf8(n.input()).c_str());return true;}
        if(k==SDLK_ESCAPE){
            if(n.chatOpen)action(Op::NetChat);else editOnline(Field::None);
            return true;
        }
        if(!n.composition.empty())return true;
        if(k==SDLK_BACKSPACE||k==SDLK_DELETE){
            if(n.editing||ctrl)n.input().clear();else eraseLast(n.input());
            n.editing=false;return true;
        }
        if(n.field==Field::Chat){
            if(enter)action(Op::NetSend);
        }else if(k==SDLK_TAB){
            int i=int(n.field)-int(Field::Name);
            editOnline(Field(int(Field::Name)+(i+(shift?2:1))%3));
        }else if(enter){
            if(n.field==Field::Name)editOnline(Field::Endpoint);
            else if(n.field==Field::Code)action(Op::NetJoin);
            else editOnline(Field::Code);
        }
        return true;
    }
    if(n.phase==Phase::Done){
        if(k==SDLK_ESCAPE)action(Op::NetLeave);
        if(enter)action(Op::NetLobby);
        return true;
    }
    if(page==Page::Menu){
        if(k==SDLK_F11||(alt&&enter))return false;
        if(k==SDLK_ESCAPE)action(Op::NetLeave);
        if(n.phase==Phase::Setup){
            if(k==SDLK_TAB)action(Op::NetField,int(Field::Name));
            if(ctrl&&k==SDLK_V)action(Op::NetPaste);
            if(enter&&n.code.size()==6)action(Op::NetJoin);
        }
        if(n.phase==Phase::Lobby){
            if(k==SDLK_O||enter)action(Op::NetField,int(Field::Chat));
            if(k==SDLK_SPACE)action(Op::NetReady);
            if(ctrl&&k==SDLK_C)action(Op::NetCopy);
        }
        return true;
    }
    if(page!=Page::Match)return false;
    if(overlay==Overlay::Return&&enter){action(Op::NetConfirm);return true;}
    if(!popup()&&(k==SDLK_O||k==SDLK_SLASH)){
        action(Op::NetChat);return true;
    }
    if(n.blocked()&&!popup()&&k!=SDLK_ESCAPE&&k!=SDLK_SPACE)return true;
    return false;
}
void App::onlineAction(Op op,int index){
    auto& n=*online;
    auto send=[&](Bytes data){return n.socket&&n.socket->send(std::move(data));};
    auto tell=[&](std::wstring line,bool bad=false){
        if(n.inGame())message(line,bad?2:1);
        n.status(std::move(line),bad);
    };
    if(op!=Op::NetField&&op!=Op::NetPaste)sound(Cue::Select,.68f);
    switch(op){
    case Op::NetField:
        if(index>=0&&index<=int(Field::Chat))editOnline(Field(index));
        break;
    case Op::NetPaste:{
        if(index==1&&n.phase==Phase::Setup)editOnline(Field::Endpoint);
        else if(n.field==Field::None)editOnline(n.phase==Phase::Setup?Field::Endpoint:Field::Chat);
        if(auto* data=SDL_GetClipboardText()){onlineText(data,true);SDL_free(data);}
        break;
    }
    case Op::NetFaction:n.choice=index?Faction::Gale:Faction::Seawall;editOnline(Field::None);break;
    case Op::NetMap:n.options.large=index!=0;editOnline(Field::None);break;
    case Op::NetCash:{
        editOnline(Field::None);
        constexpr int presets[]={4000,8000,15000,30000,50000};
        auto it=std::upper_bound(std::begin(presets),std::end(presets),n.options.cash);
        n.options.cash=it==std::end(presets)?presets[0]:*it;
        break;
    }
    case Op::NetHost:case Op::NetCreate:case Op::NetJoin:{
        if(n.phase!=Phase::Setup)break;
        if(!validText(utf8(n.name),nameLimit)){tell(L"请填写 1 至 12 个字符的昵称。",true);editOnline(Field::Name);break;}
        editOnline(Field::None);
        if(op==Op::NetHost){
            n.host=std::make_unique<LanHost>();
            if(!n.host->start()){
                n.host.reset();tell(L"无法启动局域网服务，请确认游戏目录中有 TideforgeServer.exe。",true);
                break;
            }
            n.phase=Phase::Hosting;n.since=SDL_GetTicks();n.status(L"正在开启局域网房间…");
            n.ips=localAddresses();
        }else{
            auto parsed=address(n.endpoint);
            if(!parsed){tell(L"请填写服务器地址，或粘贴房主发来的完整邀请。",true);editOnline(Field::Endpoint);break;}
            if(op==Op::NetJoin&&!validCode(utf8(n.code))){
                tell(L"请填写房主提供的六位房间码。",true);editOnline(Field::Code);break;
            }
            n.server=*parsed;n.join(op==Op::NetCreate);
        }
        buttons.clear();break;
    }
    case Op::NetNextIP:
        if(!n.ips.empty()){n.ip=(n.ip+1)%int(n.ips.size());n.status(L"请选择和对方处在同一局域网的地址。");}
        break;
    case Op::NetCopy:
        if(SDL_SetClipboardText(utf8(n.invitation()).c_str()))tell(L"邀请已复制，对方在联机页按 Ctrl + V 即可填入。");
        else tell(L"剪贴板不可用，请手动分享服务器地址和房间码。",true);
        break;
    case Op::NetReady:
        if(!n.recovering&&n.phase==Phase::Lobby){
            editOnline(Field::None);
            send(packet(Msg::Ready,!n.room.players[n.room.seat].ready));
        }
        break;
    case Op::NetLeave:leaveOnline(n.phase==Phase::Setup);break;
    case Op::NetLobby:
        if(n.phase==Phase::Done){
            if(n.recovering||!n.socket){leaveOnline(false);break;}
            n.phase=Phase::Lobby;n.first=false;n.replica={};
            page=Page::Menu;front=FrontPanel::Online;selected.clear();sites.clear();
            resetInput();dialog(Overlay::None);layout();
            n.status(L"已回到房间，双方再次准备即可再战。");
        }
        break;
    case Op::NetChat:
        n.chatOpen=!n.chatOpen;
        if(n.chatOpen){
            resetInput();n.unread=0;editOnline(Field::Chat);
        }else editOnline(Field::None);
        break;
    case Op::NetMute:
        n.mute=!n.mute;n.unread=0;tell(n.mute?L"已屏蔽对方的聊天消息":L"已恢复接收对方消息");break;
    case Op::NetSend:case Op::NetQuick:{
        if(n.blocked()){tell(L"正在等待连接恢复。",true);break;}
        auto now=SDL_GetTicks();
        if(now<n.nextChat){tell(L"发送太快了，请稍等再发。",true);break;}
        auto line=utf8(op==Op::NetQuick&&index>=0&&index<3?std::wstring(phrases[index]):n.draft);
        if(!validText(line,chatLimit)){tell(L"请输入有效消息，最多 120 个字符。",true);break;}
        if(!send(packet(Msg::Say,line))){tell(L"消息未发出，连接正在恢复。",true);break;}
        n.nextChat=now+650;
        if(op==Op::NetSend)n.draft.clear();
        n.editing=false;
        if(n.chatOpen){n.chatOpen=false;editOnline(Field::None);}
        break;
    }
    case Op::NetYield:dialog(Overlay::Return);break;
    case Op::NetConfirm:
        if(n.phase==Phase::Battle&&overlay==Overlay::Return){
            if(!send(packet(Msg::Surrender))||n.recovering)leaveOnline(false);
            else dialog(Overlay::None);
        }
        break;
    default:break;
    }
}
}
