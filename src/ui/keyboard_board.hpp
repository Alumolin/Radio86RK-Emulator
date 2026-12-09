#pragma once
#include "keyboard_host.hpp"

namespace host {void advance();void resetFromKeyboard();bool dispatchInput(HWND,UINT,WPARAM,LPARAM);}
namespace host::kb {
inline constexpr wchar_t boardClass[]=L"Radio86RK.Keyboard";
inline ClientBuffer boardBuffer,diagBuffer;
inline HWND hint=nullptr;
inline std::wstring hintText;
inline int pointerIndex=-1;
inline UINT dpiFor(HWND w){return w?GetDpiForWindow(w):96;}
inline int px(HWND w,int n){return MulDiv(n,int(dpiFor(w)),96);}
inline RECT capRect(HWND w,const Cap& cap) {
    RECT r{};GetClientRect(w,&r);
    int margin=px(w,13),topLine=px(w,48),bottom=px(w,34);
    double u=std::min((r.right-2.*margin)/36.,(r.bottom-topLine-bottom)/10.);
    u=std::max(1.,u);int x=int((r.right-36*u)/2),gap=std::max(1,int(u/14));
    return {LONG(x+u*cap.x)+gap,LONG(topLine+2*u*cap.y)+gap,
            LONG(x+u*(cap.x+cap.w))-gap,LONG(topLine+2*u*(cap.y+1))-gap};
}
inline RECT resetRect(HWND w){RECT r{};GetClientRect(w,&r);return {r.right-px(w,106),px(w,8),r.right-px(w,15),px(w,37)};}
inline int hit(HWND w,POINT pt) {
    if(auto r=resetRect(w);PtInRect(&r,pt))return int(caps().size());
    for(int i=0;i<int(caps().size());++i){auto r=capRect(w,caps()[i]);if(PtInRect(&r,pt))return i;}
    return -1;
}
inline int capId(int index){return index==int(caps().size())?reset:caps()[index].key;}
inline void prepareHints(HWND w,bool create){
    if(!hint)return;
    for(unsigned i=0;i<=caps().size();++i) {
        TOOLINFOW t{sizeof(t)};t.uFlags=TTF_SUBCLASS;t.hwnd=w;t.uId=i+1;
        t.rect=i==caps().size()?resetRect(w):capRect(w,caps()[i]);t.lpszText=LPSTR_TEXTCALLBACKW;
        SendMessageW(hint,create?TTM_ADDTOOLW:TTM_NEWTOOLRECTW,0,LPARAM(&t));
    }
    SendMessageW(hint,TTM_ACTIVATE,tips,0);
}
inline void centered(HDC dc,RECT r,const std::wstring& text,COLORREF c,HFONT font) {
    auto old=SelectObject(dc,font);label(dc,r,text,c,DT_CENTER);SelectObject(dc,old);
}
inline void boardDraw(HWND w,HDC dc,RECT r) {
    fill(dc,r,RGB(28,32,33));
    HFONT ui=font(px(w,14)),activity=font(px(w,15));
    auto orig=SelectObject(dc,ui);const bool russian=layoutRus();
    auto led=[&](int x,bool on,const wchar_t* caption){
        RECT box{px(w,x),px(w,17),px(w,x+12),px(w,29)};
        HBRUSH b=CreateSolidBrush(on?RGB(105,238,142):RGB(59,70,64));auto prior=SelectObject(dc,b);
        Ellipse(dc,box.left,box.top,box.right,box.bottom);SelectObject(dc,prior);DeleteObject(b);
        box.left+=px(w,17);box.right=box.left+px(w,78);box.top=px(w,6);box.bottom=px(w,41);
        label(dc,box,caption,RGB(216,225,219));
    };
    led(16,bool(computer),tr(L"ПИТАНИЕ",L"POWER"));led(122,russian,russian?L"РУС":L"LAT");
    RECT profileRect{px(w,204),px(w,5),r.right-px(w,125),px(w,41)};
    label(dc,profileRect,wide(profile().name),RGB(146,209,166));
    auto first=capRect(w,caps().front());int h=first.bottom-first.top;
    HFONT big=font(std::clamp(h*34/100,px(w,11),px(w,28)));
    HFONT bindingFont=font(std::clamp(h*22/100,px(w,9),px(w,16)));
    auto oldBrush=SelectObject(dc,GetStockObject(DC_BRUSH)),oldPen=SelectObject(dc,GetStockObject(DC_PEN));
    for(int i=0;i<=int(caps().size());++i){
        int id=capId(i);RECT key=id==reset?resetRect(w):capRect(w,caps()[i]);
        bool on=id<67 && computer && computer->bus.keyboard.pressed(id);
        bool fading=!on && id<67 && after && released[id] && GetTickCount64()-released[id]<220;
        bool special=id<16 || id>=64;
        SetDCBrushColor(dc,on?RGB(49,118,75):fading?RGB(52,69,57):special?RGB(52,61,63):RGB(43,48,51));
        SetDCPenColor(dc,on?RGB(147,248,165):fading?RGB(99,157,107):RGB(80,89,91));
        RoundRect(dc,key.left,key.top,key.right,key.bottom,px(w,7),px(w,7));
        auto text=id==63?L"␣":name(id);RECT main=key;std::wstring pc;
        if(legends && id!=reset){
            pc=bindings(profile(),russian,id,0,1);if(pc.empty())pc=L"—";main.bottom-=h*35/100;
        }
        centered(dc,main,text,on?RGB(243,255,244):RGB(230,235,231),id==reset?ui:big);
        if(!pc.empty()){key.top=main.bottom-px(w,1);centered(dc,key,pc,on?RGB(205,247,207):RGB(181,189,190),bindingFont);}
    }
    RECT bottom{px(w,15),r.bottom-px(w,32),r.right-px(w,12),r.bottom-px(w,4)};
    SelectObject(dc,activity);label(dc,bottom,stateLine(),RGB(192,205,199));
    SelectObject(dc,oldBrush);SelectObject(dc,oldPen);SelectObject(dc,orig);
    for(auto f:{ui,activity,big,bindingFont})DeleteObject(f);
}
inline void diagDraw(HWND w,HDC dc,RECT r) {
    fill(dc,r,RGB(29,33,34));HFONT ui=font(px(w,15),L"Consolas");auto old=SelectObject(dc,ui);
    int y=px(w,10),line=px(w,24),left=px(w,14);
    auto row=[&](std::wstring s){label(dc,{left,y,r.right-left,y+line},s,RGB(222,231,225));y+=line;};
    row(stateLine()+L"    "+wide(profile().name));
    row(L"ПК Scan "+hexCode(lastPhysical.scan,3)+L"   VK "+hexCode(lastPhysical.vk)+
        (last.key>=0?L"   RK "+hexCode(last.key)+L"   "+wire(last.key):L""));
    if(computer) {
        auto& b=computer->bus;
        row(L"PA "+hexCode(b.port(0))+L"   PB "+hexCode(b.port(1))+L"   PC "+hexCode(b.port(2))+
            L"   ВВ55 "+hexCode(b.ppi.control)+L"   PC3="+std::to_wstring(b.rusLamp())+
            (layoutRus()?L"   РУС":L"   LAT"));
        if(last.key>=0 && last.key<67)row(name(last.key)+(b.keyboard.pressed(last.key)?tr(L" · контакт замкнут",L" · contact closed"):tr(L" · контакт разомкнут",L" · contact open")));
        row(L"СС "+std::to_wstring(b.keyboard.pressed(shift))+L"   УС "+std::to_wstring(b.keyboard.pressed(control))+
            L"   РУС/ЛАТ "+std::to_wstring(b.keyboard.pressed(alphabet))+tr(L"   Последний GETC ",L"   Last GETC ")+
            (computer->lastMonitorKey<0?std::wstring(L"—"):hexCode(computer->lastMonitorKey)));
        int cell=std::max(1,std::min({int((r.bottom-y-px(w,8))/9),int((r.right-left)/10),px(w,35)}));
        for(int i=0;i<8;++i){
            int x=left+(i+1)*cell;centered(dc,{x,y,x+cell,y+cell},std::to_wstring(i),RGB(167,197,180),ui);
        }
        for(int a=0;a<8;++a) {
            int topY=y+(a+1)*cell;label(dc,{left,topY,left+cell,topY+cell},std::to_wstring(a),RGB(167,197,180));
            for(int c=0;c<8;++c){
                int x=left+(c+1)*cell;bool on=b.keyboard.pressed(a*8+c);
                fill(dc,{x+2,topY+2,x+cell-2,topY+cell-2},on?RGB(90,208,122):RGB(57,66,65));
            }
        }
        int x=left+cell*9+px(w,9);
        if(x+px(w,80)<r.right)label(dc,{x,y,x+px(w,230),y+line},L"↓ PA     → PB",RGB(188,205,193));
    }
    SelectObject(dc,old);DeleteObject(ui);
}
inline void paintKeys(HWND w,bool diag) {
    PAINTSTRUCT ps{};HDC target=BeginPaint(w,&ps);RECT r{};GetClientRect(w,&r);
    auto& back=diag?diagBuffer:boardBuffer;
    if(r.right && r.bottom && back.resize(target,r.right,r.bottom)){
        if(diag)diagDraw(w,back.dc,r);else boardDraw(w,back.dc,r);
        BitBlt(target,0,0,r.right,r.bottom,back.dc,0,0,SRCCOPY);
    }
    EndPaint(w,&ps);
}
inline void releasePointer(bool cancel) {
    if(pointerIndex<0)return;
    int id=capId(pointerIndex);pointerIndex=-1;
    if(computer){auto before=computer->bus.keyboard;if(cancel)router.cancelPointer(computer->bus.keyboard);else router.pointer(computer->bus.keyboard,id,false);afterRelease(before);}
    note(id,false,0,0,true);
}
inline LRESULT CALLBACK boardProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
  try {
    switch(msg){
    case WM_CREATE:
        hint=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,
            CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,w,nullptr,instance,nullptr);
        if(hint){SendMessageW(hint,TTM_SETMAXTIPWIDTH,0,px(w,420));prepareHints(w,true);}
        SetTimer(w,1,45,nullptr);return 0;
    case WM_PAINT:paintKeys(w,false);return 0;
    case WM_ERASEBKGND:return 1;
    case WM_NOTIFY:{
        auto hdr=reinterpret_cast<NMHDR*>(lp);
        if(hdr->code==TTN_GETDISPINFOW && hdr->idFrom && hdr->idFrom<=caps().size()+1){
            hintText=tooltip(profile(),layoutRus(),capId(int(hdr->idFrom)-1),english);
            reinterpret_cast<NMTTDISPINFOW*>(lp)->lpszText=hintText.data();return 0;
        }break;}
    case WM_TIMER:{
        // Observe the hardware matrix even when a program scans it without the Monitor.
        static std::array<byte,8> rows{};static int modifiers=-1;static bool oldRussian=false;static unsigned rev=~0u;
        const bool russian=layoutRus();
        bool changed=rev!=revision || oldRussian!=russian;rev=revision;oldRussian=russian;
        if(computer){auto& k=computer->bus.keyboard;changed|=rows!=k.rows||modifiers!=k.modifiers;rows=k.rows;modifiers=k.modifiers;}
        if(after)for(auto& stamp:released)if(stamp && GetTickCount64()-stamp>=220){stamp=0;changed=true;}
        if(changed)InvalidateRect(w,nullptr,FALSE);return 0;}
    case WM_SIZE:
        if(wp==SIZE_MINIMIZED){releasePointer(true);if(computer)router.unlatch(computer->bus.keyboard);}
        else {prepareHints(w,false);InvalidateRect(w,nullptr,FALSE);}
        return 0;
    case WM_EXITSIZEMOVE:
        saveBounds(w);UpdateWindow(w);return 0;
    case WM_DPICHANGED:locate(w,*reinterpret_cast<RECT*>(lp));return 0;
    case WM_DISPLAYCHANGE:{RECT r{};GetWindowRect(w,&r);if(!IsIconic(w))locate(w,r);return 0;}
    case WM_GETMINMAXINFO:{auto m=reinterpret_cast<MINMAXINFO*>(lp);m->ptMinTrackSize={px(w,680),px(w,302)};return 0;}
    case WM_LBUTTONDOWN:{
        POINT pt{short(LOWORD(lp)),short(HIWORD(lp))};int idx=hit(w,pt);if(idx<0||!computer)return 0;
        SetFocus(w);int id=capId(idx);
        if(id==reset){if(!guard || MessageBoxW(w,tr(L"Выполнить аппаратный сброс?",L"Reset the computer?"),L"Radio86RK",MB_YESNO|MB_DEFBUTTON2)==IDYES)resetFromKeyboard();return 0;}
        advance();pointerIndex=idx;SetCapture(w);auto before=computer->bus.keyboard;router.pointer(computer->bus.keyboard,id,true,sticky);afterRelease(before);note(id,true,0,0,true);return 0;}
    case WM_LBUTTONUP:if(pointerIndex>=0){advance();releasePointer(false);if(GetCapture()==w)ReleaseCapture();}return 0;
    case WM_CANCELMODE:case WM_CAPTURECHANGED:releasePointer(true);return 0;
    case WM_ENTERMENULOOP:clearInput();releasePointer(true);return 0;
    case WM_CONTEXTMENU:{
        POINT pt{short(LOWORD(lp)),short(HIWORD(lp))};ScreenToClient(w,&pt);int idx=hit(w,pt);
        if(idx>=0){HMENU pop=CreatePopupMenu();AppendMenuW(pop,MF_STRING,1,tr(L"Переназначить клавишу…",L"Remap key…"));
            ClientToScreen(w,&pt);int cmd=TrackPopupMenu(pop,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,w,nullptr);DestroyMenu(pop);
            if(cmd)beginBinding(capId(idx));}return 0;}
    case WM_COMMAND:handle(LOWORD(wp));return 0;
    case WM_KEYDOWN:case WM_KEYUP:case WM_SYSKEYDOWN:case WM_SYSKEYUP:
        if(dispatchInput(w,msg,wp,lp))return 0;break;
    case WM_ACTIVATEAPP:if(!wp){clearInput();releasePointer(true);}return 0;
    case WM_KILLFOCUS:focusAway(HWND(wp));return 0;
    case WM_CLOSE:showBoard(false);rebuildMenus();return 0;
    case WM_DESTROY:KillTimer(w,1);if(hint)DestroyWindow(hint);hint=nullptr;board=nullptr;return 0;
    }
  }catch(const std::exception& e){report(w,e);return 0;}
  return DefWindowProcW(w,msg,wp,lp);
}
inline void registerClass(const wchar_t* name,WNDPROC proc) {
    WNDCLASSW c{};c.hInstance=instance;c.lpfnWndProc=proc;c.lpszClassName=name;c.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassW(&c) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)throw std::runtime_error("Cannot register keyboard window");
}
inline void showBoard(bool show){
    if(show && !board){
        registerClass(boardClass,boardProc);
        RECT main{};GetWindowRect(window,&main);
        int x=ini(L"KeyboardX",main.left,-60000,60000),y=ini(L"KeyboardY",main.bottom,-60000,60000);
        RECT r=reachable({x,y,x+ini(L"KeyboardW",1010,500,10000),y+ini(L"KeyboardH",421,220,10000)});
        board=CreateWindowExW(WS_EX_APPWINDOW|(top?WS_EX_TOPMOST:0),boardClass,
            tr(L"Radio86RK — Виртуальная клавиатура",L"Radio86RK — Virtual keyboard"),WS_OVERLAPPEDWINDOW,
            r.left,r.top,r.right-r.left,r.bottom-r.top,nullptr,nullptr,instance,nullptr);
        if(!board)throw std::runtime_error("Cannot create keyboard window");
        darkTitle(board);rebuildMenus();
    }
    bool returnFocus=!show && board && GetForegroundWindow()==board;
    if(!show && board){saveBounds(board);releasePointer(true);if(computer)router.cancelPointer(computer->bus.keyboard);}
    visible=show;pref(L"KeyboardVisible",show);
    if(board){ShowWindow(board,show?(IsIconic(board)?SW_RESTORE:SW_SHOWNORMAL):SW_HIDE);if(show)SetForegroundWindow(board);else if(returnFocus && !IsIconic(window))SetForegroundWindow(window);}
}
}
