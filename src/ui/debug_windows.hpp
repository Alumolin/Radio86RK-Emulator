#pragma once
#include "render_window.hpp"
#include "debugger/assembler.hpp"
#include <sstream>
#include <iomanip>
namespace host {
inline word memoryView=0;
inline HFONT codeFont=nullptr;
inline void updateDebug() {
    if(!debugWindow || !computer) return;
    auto &m=*computer;auto &c=m.cpu;auto &b=m.bus;auto &v=b.crt;
    std::ostringstream t;
    t<<(debug.paused?"PAUSE":c.halted?"HALT":"RUN")<<"    PC "<<hex(c.pc)<<"    SP "<<hex(c.sp)
     <<"    Instructions "<<m.instructions<<"    CPU T "<<m.cpuTicks<<"    DMA T "<<m.dmaTicks<<"\r\n";
    t<<"A "<<hex(c.r[7],2)<<"  F "<<hex(c.f,2)<<"  BC "<<hex(c.pair(0))<<"  DE "<<hex(c.pair(1))<<"  HL "<<hex(c.pair(2));
    t<<"     S "<<bool(c.f&128)<<"  Z "<<bool(c.f&64)<<"  AC "<<bool(c.f&16)<<"  P "<<bool(c.f&4)<<"  CY "<<bool(c.f&1)
     <<"  INTE "<<c.interrupts<<"\r\n\r\n";
    word pc=c.pc;
    for(int k=0;k<6;++k) {
        auto d=at(b,pc);t<<(k?"   ":">  ")<<hex(pc)<<"   ";
        for(int i=0;i<3;++i)t<<(i<d.bytes?hex(b.peek(word(pc+i)),2):"  ")<<" ";
        t<<"  "<<d.text<<"\r\n";pc=word(pc+d.bytes);
    }
    t<<"\r\nRAM / BUS\r\n";
    for(int row=0;row<4;++row) {
        word a=word(memoryView+row*16);std::string ascii;
        t<<hex(a)<<"  ";
        for(int j=0;j<16;++j){auto x=b.peek(word(a+j));t<<hex(x,2)<<" ";ascii+=char(x>=32 && x<127?x:'.');}
        t<<" |"<<ascii<<"|\r\n";
    }
    t<<"\r\nStack [SP] ";for(int i=0;i<6;++i) {word a=word(c.sp+2*i);t<<hex(b.peek(a)+256*b.peek(word(a+1)))<<" ";}
    t<<"\r\n8255  CTRL="<<hex(b.ppi.control,2)<<"  A="<<hex(b.port(0),2)<<"  B="<<hex(b.port(1),2)<<"  C="<<hex(b.port(2),2)
     <<"\r\n8257  MODE="<<hex(b.dma.mode,2)<<"  CH2="<<hex(b.dma.channels[2].address)<<"/"<<hex(b.dma.channels[2].count)
     <<"  CH3="<<hex(b.dma.channels[3].address)<<"/"<<hex(b.dma.channels[3].count);
    t<<"\r\n8275  ST="<<hex(v.status,2)<<"  CMD="<<int(v.command)<<"  ";
    for(auto n:v.drawing.cfg)t<<hex(n,2)<<" ";
    t<<"  XY="<<int(v.drawing.cx)<<","<<int(v.drawing.cy)<<"  FRAME="<<v.front.number;
    t<<"\r\nBreakpoints ";for(auto a:debug.points)t<<hex(a)<<" ";
    if(b.watch.enabled) t<<"  Watch "<<hex(b.watch.first)<<".."<<hex(b.watch.last)<<(b.watch.hit?"  hit at "+hex(b.watch.where):"");
    auto value=wide(t.str());auto ctrl=GetDlgItem(debugWindow,I_TEXT);
    int first=int(SendMessageW(ctrl,EM_GETFIRSTVISIBLELINE,0,0));SetWindowTextW(ctrl,value.c_str());
    SendMessageW(ctrl,EM_SETSEL,0,0);SendMessageW(ctrl,EM_LINESCROLL,0,first);
    SetDlgItemTextW(debugWindow,I_RUN,debug.paused?tr(L"Пуск",L"Run"):tr(L"Пауза",L"Pause"));
}
inline unsigned inputHex(const std::wstring& s,unsigned maximum=65535) {return fromHex(utf8(s),maximum);}
inline void debugAction(HWND w,int id) {
    if(!computer) return;
    auto &m=*computer;
    switch(id) {
    case I_STEP:debug.step(m);break;
    case I_OVER:debug.over(m);break;
    case I_RUN:if(debug.paused) debug.resume(m);else debug.paused=true;break;
    case I_GOTO:{
        Fields f{tr(L"Просмотр памяти",L"Memory view"),tr(L"Начальный адрес (HEX)",L"First address (hex)"),L"",wide(hex(memoryView)),L""};
        if(ask(w,f)) memoryView=word(inputHex(f.a));
        break;
    }
    case I_REG:{
        debug.paused=true;
        Fields f{tr(L"Изменить регистр",L"Edit register"),L"A, F, B, C, D, E, H, L, AF, BC, DE, HL, SP, PC",
            tr(L"Значение (HEX)",L"Value (hex)"),L"PC",wide(hex(m.cpu.pc))};
        if(!ask(w,f)) break;
        auto name=assembly::upper(utf8(f.a));auto v=inputHex(f.b,name.size()==1?255:65535);
        auto& c=m.cpu;auto idx=std::string("BCDEHL").find(name);
        if(name=="PC") c.pc=word(v);
        else if(name=="SP") c.sp=word(v);
        else if(name=="A") c.r[7]=byte(v);
        else if(name=="F") c.f=byte((v&0xd5)|2);
        else if(name=="AF") {c.r[7]=byte(v>>8);c.f=byte((v&0xd5)|2);}
        else if(name=="BC" || name=="DE" || name=="HL") c.pair(name=="BC"?0:name=="DE"?1:2,word(v));
        else if(name.size()==1 && idx!=std::string::npos) c.r[idx]=byte(v);
        else throw std::runtime_error("Unknown register");
        break;
    }
    case I_MEM:{
        debug.paused=true;
        Fields f{tr(L"Изменить ОЗУ",L"Edit RAM"),tr(L"Первый адрес (HEX)",L"First address (hex)"),
            tr(L"Байты в HEX через пробел",L"Hex bytes, separated by spaces"),wide(hex(memoryView)),L""};
        if(!ask(w,f))break;
        auto a=inputHex(f.a);Bytes bytes;std::istringstream input(utf8(f.b));
        for(std::string token;input>>token;) bytes.push_back(byte(fromHex(token,255)));
        m.load(word(a),bytes);memoryView=word(a);break;
    }
    case I_BREAK:{
        Fields f{tr(L"Точка останова",L"Breakpoint"),tr(L"Адрес HEX. Повторный ввод удаляет точку",L"Hex address. Enter again to remove"),L"",wide(hex(m.cpu.pc)),L""};
        if(ask(w,f)) {word a=word(inputHex(f.a));if(!debug.points.erase(a)) debug.points.insert(a);}break;
    }
    case I_WATCH:{
        Fields f{tr(L"Наблюдение за шиной CPU",L"CPU bus watchpoint"),tr(L"Начало HEX. Пусто — отключить",L"From (hex), empty to disable"),
            tr(L"Конец HEX (чтение и запись)",L"Through (hex), reads and writes"),wide(hex(memoryView)),wide(hex(memoryView))};
        if(ask(w,f)) {
            if(f.a.empty()) m.bus.watch={};
            else {auto a=inputHex(f.a),b=inputHex(f.b);if(b<a)throw std::runtime_error("Reversed range");
                m.bus.watch={true,true,true,false,word(a),word(b),0};}
        }break;
    }
    }
    updateDebug();redraw();syncClock();
}
inline INT_PTR CALLBACK debugProc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==WM_INITDIALOG) {
        debugWindow=w;darkTitle(w);SetWindowTextW(w,tr(L"Отладчик КР580ВМ80А",L"8080 debugger"));
        for(auto [id,text]:std::initializer_list<std::pair<int,const wchar_t*>>{{I_STEP,tr(L"Шаг",L"Step")},{I_OVER,tr(L"Шаг через",L"Step over")},
          {I_REG,tr(L"Регистр…",L"Register…")},{I_MEM,tr(L"Изменить ОЗУ…",L"Edit RAM…")},{I_GOTO,tr(L"К адресу…",L"Go to address…")},
          {I_BREAK,tr(L"Точка останова…",L"Breakpoint…")},{I_WATCH,tr(L"Наблюдать диапазон…",L"Watch range…")},{IDCANCEL,tr(L"Закрыть",L"Close")}}) SetDlgItemTextW(w,id,text);
        SendDlgItemMessageW(w,I_TEXT,WM_SETFONT,WPARAM(codeFont),TRUE);updateDebug();return TRUE;
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)) {DestroyWindow(w);return TRUE;}
    if(msg==WM_DESTROY) {debugWindow=nullptr;return TRUE;}
    if(msg==WM_COMMAND && HIWORD(wp)==BN_CLICKED) {
        try {debugAction(w,LOWORD(wp));}catch(const std::exception& e){say(w,wide(e.what()));}
        return TRUE;
    }
    return colors(msg,wp,lp);
}
inline std::wstring sourceText=L"        ORG 1000H\r\n        MVI C,41H\r\n        CALL 0F809H\r\n        JMP 0F86CH\r\n        END\r\n";
inline void editorAction(HWND w,int id) {
    if(id==I_OPEN) {
        auto path=choose(w,false,L"Assembler UTF-8\0*.asm;*.txt\0*.*\0*.*\0",L"asm");if(path.empty())return;
        auto bytes=readFile(path,1000000);
        std::string s(bytes.begin(),bytes.end());if(s.starts_with("\xef\xbb\xbf"))s.erase(0,3);
        std::string crlf;for(char c:s) {if(c=='\r')continue;if(c=='\n')crlf+='\r';crlf+=c;}
        SetDlgItemTextW(w,I_SOURCE,wide(crlf).c_str());return;
    }
    sourceText=controlText(w,I_SOURCE);auto text=utf8(sourceText);
    if(id==I_SAVE) {
        auto path=choose(w,true,L"Assembler UTF-8\0*.asm\0",L"asm");
        if(!path.empty()) writeFile(path,{reinterpret_cast<const byte*>(text.data()),text.size()});return;
    }
    auto p=assembly::assemble(text);
    auto result=tr(L"Собрано",L"Assembled")+std::wstring(L"  ")+std::to_wstring(p.block.data.size())+
        L" B   ·   "+wide(hex(p.block.start))+L"h   ·   PC "+wide(hex(p.entry));
    if(id==I_LOAD) {
        if(!computer) throw std::runtime_error("Import machine ROMs first");
        if(!computer->bus.memory.writable(p.entry)) throw std::runtime_error("Entry outside RAM");
        computer->load(p.block.start,p.block.data);debug.paused=true;computer->cpu.pc=p.entry;computer->cpu.halted=false;
        memoryView=p.block.start;result+=tr(L"   ·   Пауза, F7 — шаг",L"   ·   Paused, F7 steps");updateDebug();redraw();
    }
    if(id==I_BINARY) {
        auto path=choose(w,true,L"RK cassette block\0*.rk\0Raw binary\0*.bin\0",L"rk");
        if(path.empty())return;
        if(ext(path)==L".bin") writeFile(path,p.block.data);else writeFile(path,p.block.stream());
    }
    SetDlgItemTextW(w,I_RESULT,result.c_str());
}
inline INT_PTR CALLBACK editorProc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==WM_INITDIALOG) {
        asmWindow=w;darkTitle(w);SetWindowTextW(w,tr(L"Ассемблер Intel 8080",L"Intel 8080 assembler"));
        for(auto [id,t]:std::initializer_list<std::pair<int,const wchar_t*>>{{I_OPEN,tr(L"Открыть…",L"Open…")},{I_SAVE,tr(L"Сохранить…",L"Save…")},
           {I_BUILD,tr(L"Собрать",L"Assemble")},{I_LOAD,tr(L"Загрузить в ОЗУ",L"Load to RAM")},{I_BINARY,tr(L"Сохранить RK / BIN…",L"Save RK / BIN…")},
           {IDCANCEL,tr(L"Закрыть",L"Close")}}) SetDlgItemTextW(w,id,t);
        SendDlgItemMessageW(w,I_SOURCE,EM_SETLIMITTEXT,1000000,0);
        SendDlgItemMessageW(w,I_SOURCE,WM_SETFONT,WPARAM(codeFont),TRUE);
        SetDlgItemTextW(w,I_SOURCE,sourceText.c_str());return TRUE;
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)) {
        sourceText=controlText(w,I_SOURCE);DestroyWindow(w);return TRUE;
    }
    if(msg==WM_DESTROY){asmWindow=nullptr;return TRUE;}
    if(msg==WM_COMMAND && HIWORD(wp)==BN_CLICKED && LOWORD(wp)>=I_BUILD && LOWORD(wp)<=I_SAVE) {
        try{editorAction(w,LOWORD(wp));}catch(const std::exception& e){SetDlgItemTextW(w,I_RESULT,wide(e.what()).c_str());}return TRUE;
    }
    return colors(msg,wp,lp);
}
inline void showDebug() {
    if(!computer) throw std::runtime_error("Import machine ROMs first");
    debug.paused=true;
    if(!debugWindow) CreateDialogParamW(instance,MAKEINTRESOURCEW(ID_DEBUG),window,debugProc,0);
    if(!debugWindow) throw std::runtime_error("Could not create debugger window");
    ShowWindow(debugWindow,SW_SHOWNORMAL);SetForegroundWindow(debugWindow);updateDebug();redraw();
}
}
