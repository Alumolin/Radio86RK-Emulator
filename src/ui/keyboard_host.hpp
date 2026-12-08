#pragma once
#include "render_window.hpp"
#include "input/router.hpp"
#include "input/reference.hpp"

namespace host::kb {
using namespace rk::keys;
enum Command {
    Show=4000,Top,Legends,Tips,After,Sticky,Guard,Ref,Edit,Diag,Hotkey,Restore,Auto,EndGame,
    Mode0=4030,Profile0=4100
};
inline Profiles profiles;
inline Router router;
inline HWND board=nullptr,reference=nullptr,editor=nullptr,diagnostic=nullptr;
inline bool visible=false,top=false,legends=true,tips=true,after=false,sticky=false,guard=true;
inline std::string gameFile;
inline unsigned revision=0,shortcutHeld=0;
inline std::array<ULONGLONG,67> released{};
struct Last {unsigned scan=0,vk=0;int key=-1;bool down=false,mouse=false;};
inline Last last,lastPhysical;
inline std::wstring configError;
inline bool rus(){return computer && computer->bus.rusLamp();}
inline bool layoutRus(){return computer && computer->keyboardLayoutRus();}
inline const Profile& profile(){return profiles.current();}
inline void clearInput(){shortcutHeld=0;if(computer)router.clear(computer->bus.keyboard);released={};}
inline void installed() {
    shortcutHeld=0;router.adopt(computer->bus.keyboard);profiles.temporary=-1;gameFile.clear();last={};lastPhysical={};released={};++revision;
}
inline void finishGame(){
    if(profiles.temporary>=0){clearInput();profiles.temporary=-1;++revision;}
    gameFile.clear();
}
inline void launchGame(const fs::path& file) {
    gameFile=utf8(file.filename().wstring());profiles.game(gameFile);++revision;
}
inline void afterRelease(const Keyboard& before) {
    if(!after || !computer)return;
    auto now=GetTickCount64();
    for(unsigned id=0;id<67;++id)if(before.pressed(id) && !computer->bus.keyboard.pressed(id))released[id]=now;
}
inline void note(int id,bool down,unsigned sc=0,unsigned vk=0,bool mouse=false){
    last={sc,vk,id,down,mouse};if(!mouse)lastPhysical=last;
    if(board)InvalidateRect(board,nullptr,FALSE);
}
inline void checkProfileText(const Profiles& p){for(auto& item:p.items){wide(item.name);wide(item.game);}}
inline void saveProfiles(const Profiles& p) {
    checkProfileText(p);
    auto s=p.save();Profiles::load(s);writeFile(home/L"keyboard.profiles",{reinterpret_cast<const byte*>(s.data()),s.size()});
}
inline void commit(Profiles p) {
    saveProfiles(p);clearInput();profiles=std::move(p);++revision;
}
inline void pref(const wchar_t* key,int v) {
    if(!store(key,v))throw std::runtime_error("Cannot write settings.ini");
}
inline unsigned scanCode(WPARAM vk,LPARAM lp) {
    if(vk==VK_PAUSE)return 0x145;
    if(vk==VK_NUMLOCK)return 0x45;
    unsigned sc=(unsigned(lp)>>16)&255;
    if(!sc)sc=MapVirtualKeyW(UINT(vk),MAPVK_VK_TO_VSC)&255;
    return sc|((lp&(1L<<24))?0x100u:0u);
}
inline unsigned vkScan(unsigned vk) {
    switch(vk){
    case VK_HOME:return 0x147;case VK_END:return 0x14f;case VK_INSERT:return 0x152;
    case VK_DELETE:return 0x153;case VK_LEFT:return 0x14b;case VK_UP:return 0x148;
    case VK_RIGHT:return 0x14d;case VK_DOWN:return 0x150;case VK_PRIOR:return 0x149;
    case VK_NEXT:return 0x151;case VK_PAUSE:return 0x145;case VK_NUMLOCK:return 0x45;
    }
    unsigned sc=MapVirtualKeyW(vk,MAPVK_VK_TO_VSC_EX);
    return (sc&255)|((sc&0xff00)?0x100:0);
}
inline void readPrefs() {
    visible=ini(L"KeyboardVisible",0,0,1);top=ini(L"KeyboardTop",0,0,1);
    legends=ini(L"KeyboardLegends",1,0,1);tips=ini(L"KeyboardTips",1,0,1);
    after=ini(L"KeyboardAfterglow",0,0,1);sticky=ini(L"KeyboardSticky",0,0,1);
    guard=ini(L"KeyboardGuardReset",1,0,1);
    if(fs::exists(home/L"keyboard.profiles")) {
        auto b=readFile(home/L"keyboard.profiles",4*1024*1024);
        auto loaded=Profiles::load({reinterpret_cast<const char*>(b.data()),b.size()});
        checkProfileText(loaded);profiles=std::move(loaded);return;
    }
    // 0.8 stored virtual-key numbers per RK switch. Preserve customised values
    // in a separate profile, including independent left/right modifier keys.
    auto p=preset(Mode::Custom,"Из версии 0.8");bool any=false;
    std::array<int,67> old{};
    for(int k=0;k<67;++k){old[k]=ini((L"Key"+std::to_wstring(k)).c_str(),0,0,255);any|=old[k]!=0;}
    if(!any)return;
    for(auto& l:p.layers) {
        for(int k=0;k<67;++k)if(old[k])l[k].clear();
        for(int k=0;k<67;++k)if(old[k]) {
            std::vector<unsigned> scans;
            if(old[k]==VK_SHIFT)scans={0x2a,0x36};else if(old[k]==VK_CONTROL)scans={0x1d,0x11d};
            else if(old[k]==VK_MENU)scans={0x38,0x138};else scans={vkScan(old[k])};
            for(auto sc:scans)if(sc && !reserved({sc})) {unbind(l,{sc});l[k].push_back({sc});}
        }
    }
    for(auto& l:p.layers)for(auto& v:l)for(auto c:v)if(c.same(profiles.toggle))
        profiles.toggle={0x46,modCtrl|modShift};
    profiles.add(std::move(p));saveProfiles(profiles);
}
inline Router::Event physical(unsigned vk,unsigned sc,bool down) {
    if(!computer || !sc)return {};
    auto before=computer->bus.keyboard;
    auto event=router.physical(computer->bus.keyboard,profile(),layoutRus(),sc,down);
    if(event.fresh){afterRelease(before);note(event.key,down,sc,vk);}
    return event;
}
inline void saveBounds(HWND w) {
    if(!w||IsIconic(w)||IsZoomed(w))return;
    RECT r{};if(GetWindowRect(w,&r)){
        store(L"KeyboardX",r.left);store(L"KeyboardY",r.top);
        store(L"KeyboardW",r.right-r.left);store(L"KeyboardH",r.bottom-r.top);
    }
}
inline RECT reachable(RECT r) {
    MONITORINFO m{sizeof(m)};GetMonitorInfoW(MonitorFromRect(&r,MONITOR_DEFAULTTONEAREST),&m);
    RECT a=m.rcWork;
    LONG w=std::min(r.right-r.left,a.right-a.left),h=std::min(r.bottom-r.top,a.bottom-a.top);
    LONG x=std::clamp(r.left,a.left,a.right-w),y=std::clamp(r.top,a.top,a.bottom-h);
    return {x,y,x+w,y+h};
}
inline void locate(HWND w,RECT r){
    r=reachable(r);SetWindowPos(w,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);
}
inline std::wstring stateLine() {
    auto rk=last.key>=0?name(last.key):L"—";
    auto status=(last.mouse?std::wstring(tr(L"Мышь",L"Mouse")):(last.scan?scanName(last.scan):L"—"))+
        L" → "+rk+L"  ·  "+(last.down?tr(L"нажата",L"down"):tr(L"отпущена",L"up"));
    if(last.mouse && lastPhysical.scan)
        status+=tr(L"   ·   Последняя клавиша ПК  ",L"   ·   Last PC key  ")+scanName(lastPhysical.scan);
    return status;
}
void handle(int id);
void rebuildMenus();
void refreshTools();
void showBoard(bool show);
void showTool(int which);
void beginBinding(int id,bool alternative=false,bool hot=false);
inline void report(HWND w,const std::exception& e){say(w,wide(e.what()));}
inline bool inputWindow(HWND w){return w && (w==window||w==board||w==diagnostic);}
inline void focusAway(HWND next){if(!inputWindow(next))clearInput();}
inline bool toggleMatches(unsigned scan,unsigned mods){return profiles.toggle.same({scan,mods});}
}
