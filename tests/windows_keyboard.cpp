#include "ui/keyboard_menu.hpp"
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
void run() {
    instance=GetModuleHandleW(nullptr);
    INITCOMMONCONTROLSEX init{sizeof(init),ICC_WIN95_CLASSES};InitCommonControlsEx(&init);
    kb::registerClass(L"Radio86RK.KbdTest",wndProc);
    window=CreateWindowW(L"Radio86RK.KbdTest",L"Radio86RK keyboard test",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,870,540,nullptr,nullptr,instance,nullptr);
    require(window,"main test window");ShowWindow(window,SW_SHOW);
    install(std::make_unique<Machine>(Firmware{}));debug.paused=true;
    kb::showBoard(true);HWND board=kb::board;
    require(board && IsWindowVisible(board) && GetMenu(board),"modeless keyboard");
    const auto& caps=rk::keys::caps();auto it=std::find_if(caps.begin(),caps.end(),[](auto cap){return cap.key==53;});
    int index=int(it-caps.begin());RECT key=kb::capRect(board,*it);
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
    wchar_t dir[MAX_PATH]{},file[MAX_PATH]{};
    if(!GetTempPathW(MAX_PATH,dir) || !GetTempFileNameW(dir,L"RK9",0,file))return 1;
    if(!DeleteFileW(file) || !CreateDirectoryW(file,nullptr))return 1;
    home=file;
    int result=0;
    try{run();std::cout<<"Win32 keyboard windows PASS\n";}
    catch(const std::exception& e){std::cerr<<e.what()<<"\n";result=1;}
    if(window)DestroyWindow(window);
    std::error_code ec;fs::remove_all(home,ec);return result;
}
