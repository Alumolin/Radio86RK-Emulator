#include "ui/keyboard_menu.hpp"
#include <shellapi.h>
#include <iostream>

namespace host {LRESULT CALLBACK wndProc(HWND,UINT,WPARAM,LPARAM);}
namespace {
using namespace host;
void require(bool condition,const char* reason){if(!condition)throw std::runtime_error(reason);}
LPARAM keyBits(unsigned sc,bool up=false) {
    return LPARAM(1u|((sc&255)<<16)|((sc&256)?1u<<24:0)|(up?0xc0000000u:0));
}
void sendKey(HWND hwnd,unsigned vk,unsigned scan,bool down) {
    SendMessageW(hwnd,down?WM_KEYDOWN:WM_KEYUP,vk,keyBits(scan,!down));
}
std::wstring tip(HWND w,int index) {
    NMTTDISPINFOW t{};t.hdr.hwndFrom=kb::hint;t.hdr.idFrom=index+1;t.hdr.code=TTN_GETDISPINFOW;
    SendMessageW(w,WM_NOTIFY,0,LPARAM(&t));return t.lpszText?t.lpszText:L"";
}
void resizeBoard(HWND board,int index) {
    const auto& cap=rk::keys::caps()[index];
    for(SIZE size: {SIZE{948,418}, SIZE{710,418}, SIZE{948,418}, SIZE{948,308}, SIZE{948,418}}) {
        SendMessageW(board,WM_ENTERSIZEMOVE,0,0);
        require(SetWindowPos(board,HWND_TOP,10,10,size.cx,size.cy,SWP_NOACTIVATE),"resize keyboard");
        SendMessageW(board,WM_EXITSIZEMOVE,0,0);
        RECT client{};GetClientRect(board,&client);
        require(kb::boardBuffer.w==client.right && kb::boardBuffer.h==client.bottom,
                "last resize frame was not painted on mouse release");
        RECT key=kb::capRect(board,cap);
        POINT center{(key.left+key.right)/2,(key.top+key.bottom)/2};
        require(kb::hit(board,center)==index,"key hit target after resize");
        TOOLINFOW tool{sizeof(tool)};tool.hwnd=board;tool.uId=index+1;
        require(SendMessageW(kb::hint,TTM_GETTOOLINFOW,0,LPARAM(&tool)) && EqualRect(&tool.rect,&key),
                "tooltip bounds after resize");
        HDC visible=GetDC(board);
        COLORREF color=GetPixel(visible,key.left+6,key.top+5);
        ReleaseDC(board,visible);
        require(color==RGB(43,48,51),"visible keycap did not move on resize");
    }
}
void checkAlphabet(HWND board,const fs::path& media) {
    for(int kib: {16,32}) {
        auto machine=std::make_unique<Machine>(loadFirmware(media/"rom",kib),kib);
        machine->boot();install(std::move(machine));debug.paused=true;
        auto sample=[&](bool russian,word pc){
            for(int i=0;i<20000 && computer->cpu.pc!=pc;++i)computer->step();
            require(computer->cpu.pc==pc,"Monitor did not reach requested scan phase");
            require(computer->bus.rusLamp()==(russian && pc==0xfe8e),"unexpected PC3 signal");
            RedrawWindow(board,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
            RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
            COLORREF led=GetPixel(kb::boardBuffer.dc,kb::px(board,128),kb::px(board,23));
            require(led==(russian?RGB(105,238,142):RGB(59,70,64)),"keyboard LED follows a scan pulse");
            std::vector<COLORREF> label;
            for(int y=back.h-dpi(32);y<back.h-dpi(3);++y)
                for(int x=dpi(315)+dpi(12);x<dpi(367);++x)label.push_back(GetPixel(back.dc,x,y));
            return label;
        };
        auto toggle=[&](){
            sendKey(board,VK_CAPITAL,0x3a,true);computer->run(100000);
            sendKey(board,VK_CAPITAL,0x3a,false);computer->run(100000);
        };
        auto latin=sample(false,0xfe84);
        require(sample(false,0xfe8e)==latin,"LAT status changed within a scan");
        toggle();
        auto russian=sample(true,0xfe8e);
        require(russian!=latin,"status bar did not switch alphabet");
        require(sample(true,0xfe84)==russian,"RUS status changed within a scan");
        toggle();
        require(sample(false,0xfe8e)==latin,"second Caps Lock did not restore LAT");
    }
}
void run(const fs::path& media) {
    instance=GetModuleHandleW(nullptr);
    INITCOMMONCONTROLSEX init{sizeof(init),ICC_WIN95_CLASSES};InitCommonControlsEx(&init);
    kb::registerClass(L"Radio86RK.KbdTest",wndProc);
    window=CreateWindowW(L"Radio86RK.KbdTest",L"Radio86RK keyboard test",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,870,540,nullptr,nullptr,instance,nullptr);
    require(window,"main test window");ShowWindow(window,SW_SHOW);
    install(std::make_unique<Machine>(Firmware{}));debug.paused=true;
    kb::showBoard(true);HWND board=kb::board;
    require(board && IsWindowVisible(board) && GetMenu(board),"modeless keyboard");
    if(!media.empty()){checkAlphabet(board,media);return;}
    const auto& caps=rk::keys::caps();auto it=std::find_if(caps.begin(),caps.end(),[](auto cap){return cap.key==53;});
    int index=int(it-caps.begin());resizeBoard(board,index);
    RECT key=kb::capRect(board,*it);
    auto pt=MAKELPARAM((key.left+key.right)/2,(key.top+key.bottom)/2);
    auto& k=computer->bus.keyboard;
    require(kb::hit(board,{short(LOWORD(pt)),short(HIWORD(pt))})==index,"onscreen hit test");
    require(tip(board,index).find(L"ПК: E")!=std::wstring::npos,"original tooltip");
    SendMessageW(board,WM_LBUTTONDOWN,MK_LBUTTON,pt);
    require(k.pressed(53) && GetCapture()==board,"mouse down routes to machine");
    RedrawWindow(board,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
    require(kb::boardBuffer.dc && GetPixel(kb::boardBuffer.dc,key.left+6,key.top+5)==RGB(49,118,75),"pressed key pixel in actual Win32 renderer");
    sendKey(board,'E',0x12,true);SendMessageW(board,WM_LBUTTONUP,0,pt);
    require(k.pressed(53),"shared physical/mouse ownership through window messages");
    sendKey(board,'E',0x12,false);require(!k.pressed(53),"physical release");
    // A change of VK with an unchanged hardware position must hit the same switch.
    sendKey(board,'X',0x12,true);require(k.pressed(53),"binding is independent of VK");
    SendMessageW(board,WM_KILLFOCUS,WPARAM(window),0);require(k.pressed(53),"main/keyboard focus transition");
    SendMessageW(board,WM_ACTIVATEAPP,FALSE,0);require(!k.pressed(53),"deactivation releases keys");
    require(kb::lastPhysical.scan==0x12 && kb::lastPhysical.vk=='X',"physical event diagnostic");

    kb::handle(kb::Ref);kb::handle(kb::Edit);
    require(kb::reference && kb::editor && ListView_GetItemCount(kb::helpTable.list)==68,"modeless help and settings");
    kb::beginBinding(53,true);MSG captured{};captured.hwnd=kb::editor;captured.message=WM_KEYDOWN;
    captured.wParam=VK_DELETE;captured.lParam=keyBits(0x153);
    require(kb::captureMessage(captured) && !kb::capture.enabled,"actual remap handler");
    require(tip(board,index).find(L"Delete")!=std::wstring::npos && !k.pressed(53),"updated tooltip and no input leaked to guest");
    SetWindowTextW(kb::helpTable.filter,L"Delete");
    require(std::find(kb::helpTable.ids.begin(),kb::helpTable.ids.end(),53)!=kb::helpTable.ids.end(),"updated searchable reference");
    kb::readPrefs();require(rk::keys::bindings(kb::profile(),false,53).find(L"Delete")!=std::wstring::npos,"settings survive reload");
    kb::beginBinding(53);captured.wParam=VK_ESCAPE;captured.lParam=keyBits(1);
    require(kb::captureMessage(captured) && !kb::capture.enabled,"Escape cancels remap");
    SetFocus(board);sendKey(board,VK_DELETE,0x153,true);require(k.pressed(53),"new binding in real keyboard window");
    sendKey(board,VK_DELETE,0x153,false);
    kb::handle(kb::Diag);require(kb::diagnostic,"diagnostic window");sendKey(kb::diagnostic,'E',0x12,true);
    require(k.pressed(53),"inspector receives foreground input");
    sendKey(kb::diagnostic,'E',0x12,false);
    ShowWindow(board,SW_MINIMIZE);require(IsIconic(board),"minimizing keyboard");
    kb::showBoard(true);require(!IsIconic(board),"restoring keyboard");
    kb::locate(board,{70000,70000,70900,70400});RECT bounds{};GetWindowRect(board,&bounds);
    require(MonitorFromRect(&bounds,MONITOR_DEFAULTTONULL)!=nullptr,"off-screen position recovery");
    SendMessageW(board,WM_CLOSE,0,0);require(!IsWindowVisible(board) && IsWindow(window),"closing keyboard preserves emulator");
    SetFocus(window);sendKey(window,'E',0x12,true);require(k.pressed(53),"physical keyboard works with board hidden");
    sendKey(window,'E',0x12,false);kb::handle(kb::Show);require(IsWindowVisible(board),"menu reopens board");
}
}
int main() {
    using namespace host;
    int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!argv)return 1;
    fs::path media=argc>1?fs::path(argv[1]):fs::path{};
    LocalFree(argv);
    if(!media.empty() && (!fs::exists(media/"rom/mon16.bin") || !fs::exists(media/"rom/mon32.bin") ||
                         !fs::exists(media/"rom/font.bin"))){std::cout<<"External media not installed\n";return 77;}
    wchar_t dir[MAX_PATH]{},file[MAX_PATH]{};
    if(!GetTempPathW(MAX_PATH,dir) || !GetTempFileNameW(dir,L"RK9",0,file))return 1;
    if(!DeleteFileW(file) || !CreateDirectoryW(file,nullptr))return 1;
    home=file;
    int result=0;
    try{run(media);std::cout<<"Win32 keyboard windows PASS\n";}
    catch(const std::exception& e){std::cerr<<e.what()<<"\n";result=1;}
    if(window)DestroyWindow(window);
    std::error_code ec;fs::remove_all(home,ec);return result;
}
