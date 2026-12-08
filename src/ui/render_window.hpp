#pragma once
#include "session.hpp"
#include <cstring>
namespace host {
struct ClientBuffer {
    HDC dc=nullptr;HBITMAP bitmap=nullptr;HGDIOBJ previous=nullptr;
    int w=0,h=0;
    bool resize(HDC target,int width,int height) {
        if(!dc) dc=CreateCompatibleDC(target);
        if(!dc) return false;
        if(width==w && height==h && bitmap) return true;
        HBITMAP fresh=CreateCompatibleBitmap(target,width,height);
        if(!fresh) return false;
        auto old=SelectObject(dc,fresh);
        if(bitmap) DeleteObject(bitmap);else previous=old;
        bitmap=fresh;w=width;h=height;return true;
    }
    ~ClientBuffer() {if(dc){SelectObject(dc,previous);DeleteObject(bitmap);DeleteDC(dc);}}
};
inline ClientBuffer back;
inline std::optional<Frame> lastFrame;
inline Raster bitmap;
inline void dirtyDisplay(){lastFrame.reset();redraw();}
inline void fill(HDC dc,RECT r,COLORREF color) {
    SetDCBrushColor(dc,color);FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
inline void label(HDC dc,RECT r,const std::wstring& value,COLORREF color,UINT align=DT_LEFT) {
    SetTextColor(dc,color);SetBkMode(dc,TRANSPARENT);
    DrawTextW(dc,value.c_str(),-1,&r,align|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
}
inline HFONT font(int pixels,const wchar_t* face=L"Segoe UI") {
    return CreateFontW(-pixels,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
}
inline int dpi(int px) {return MulDiv(px,window?GetDpiForWindow(window):96,96);}
inline bool different(const Frame& f,const Frame& old) {
    return f.enabled!=old.enabled || f.cfg!=old.cfg || f.cx!=old.cx || f.cy!=old.cy ||
        ((f.number^old.number)&48) || std::memcmp(f.cells.data(),old.cells.data(),sizeof(f.cells))!=0;
}
inline void paint(HWND w) {
    PAINTSTRUCT ps{};HDC target=BeginPaint(w,&ps);RECT r{};GetClientRect(w,&r);
    if(r.right<=0 || r.bottom<=0 || !back.resize(target,r.right,r.bottom)){EndPaint(w,&ps);return;}
    HDC dc=back.dc;int margin=dpi(14),statusHeight=dpi(35);
    fill(dc,r,RGB(21,25,23));
    HFONT ui=font(dpi(14));auto oldFont=SelectObject(dc,ui);
    RECT box{margin,margin,std::max<LONG>(margin+1,r.right-margin),std::max<LONG>(margin+1,r.bottom-statusHeight-margin)};
    auto oldPen=SelectObject(dc,GetStockObject(DC_PEN));auto oldBrush=SelectObject(dc,GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc,RGB(2,10,4));SetDCPenColor(dc,RGB(57,74,61));
    RoundRect(dc,box.left,box.top,box.right,box.bottom,dpi(13),dpi(13));
    if(computer) {
        auto& frame=computer->bus.crt.front;
        if(!lastFrame || different(frame,*lastFrame)) {
            bitmap=render(frame,computer->bus.firmware.glyph,display);lastFrame=frame;
        }
        int sw=frame.cols()*6,sh=frame.rows()*frame.lines();
        int aw=std::max(1,int(box.right-box.left)-4),ah=std::max(1,int(box.bottom-box.top)-4);
        double scale=std::min(double(aw)/sw,double(ah)/sh);
        if(display.scale>0) scale=std::min(scale,double(display.scale)*dpi(100)/100.);
        else if(display.palette==Palette::Digital && scale>=1) scale=int(scale);
        int dw=std::max(1,int(sw*scale)),dh=std::max(1,int(sh*scale));
        int x=box.left+(aw-dw)/2+2,y=box.top+(ah-dh)/2+2;
        BITMAPINFO info{};auto &h=info.bmiHeader;h.biSize=sizeof(h);h.biWidth=bitmap.w;
        h.biHeight=-bitmap.h;h.biPlanes=1;h.biBitCount=32;h.biCompression=BI_RGB;
        auto clip=CreateRoundRectRgn(box.left+1,box.top+1,box.right-1,box.bottom-1,dpi(12),dpi(12));
        SelectClipRgn(dc,clip);DeleteObject(clip);SetStretchBltMode(dc,COLORONCOLOR);
        StretchDIBits(dc,x,y,dw,dh,0,0,bitmap.w,bitmap.h,bitmap.rgb.data(),&info,DIB_RGB_COLORS,SRCCOPY);
        SelectClipRgn(dc,nullptr);
    } else {
        RECT prompt=box;prompt.bottom-=dpi(26);
        label(dc,prompt,tr(L"Для включения нужен МОНИТОР и знакогенератор",L"Monitor and character ROMs required"),RGB(178,217,184),DT_CENTER);
        prompt.top+=dpi(54);
        label(dc,prompt,tr(L"Файл → Импорт ПЗУ или прежнего EXE…",L"File → Import ROMs or previous EXE…"),RGB(181,183,182),DT_CENTER);
    }
    RECT status{0,r.bottom-statusHeight,r.right,r.bottom};
    fill(dc,status,RGB(37,37,37));
    auto part=[&](std::wstring s,int width,COLORREF color=RGB(204,204,204)) {
        RECT cell{status.left+dpi(12),status.top,status.left+dpi(width),status.bottom};
        label(dc,cell,s,color);status.left+=dpi(width);
        fill(dc,{status.left,status.top+dpi(9),status.left+1,status.bottom-dpi(9)},RGB(65,69,65));
    };
    part(L"КР580ВМ80А",105);
    const wchar_t* speeds[]={L"0,44 MHz",L"1,78 MHz",L"3,56 MHz",L"7,11 MHz",L"MAX"};
    part(speeds[speed],100);part(L"RAM: "+std::to_wstring(ramKB)+L" KB",110);
    bool rus=computer && computer->bus.rusLamp();
    part(rus?L"РУС":L"LAT",52);
    auto state=!computer?L"OFF":debug.paused?L"PAUSE":computer->cpu.halted?L"HALT":L"RUN";
    part(std::wstring(state)+L"  ●",86,computer && !debug.paused && !computer->cpu.halted?RGB(138,244,156):RGB(224,195,116));
    if(computer) {
        auto& deck=computer->bus.deck;
        if(deck.mode==Cassette::Record) part(L"● REC",92,RGB(239,146,130));
        else if(!deck.medium.empty()) part(deck.mode==Cassette::Play?L"▶ PLAY":L"■ STOP",88);
    }
    SelectObject(dc,oldPen);SelectObject(dc,oldBrush);SelectObject(dc,oldFont);DeleteObject(ui);
    // This is the only on-screen drawing operation. Erase, border, pixels and labels
    // are composed off screen, including when the client is resized or exposed.
    BitBlt(target,ps.rcPaint.left,ps.rcPaint.top,ps.rcPaint.right-ps.rcPaint.left,ps.rcPaint.bottom-ps.rcPaint.top,
        dc,ps.rcPaint.left,ps.rcPaint.top,SRCCOPY);
    EndPaint(w,&ps);
}
inline void updateControls(HWND w) {
    auto pos=[&](int id) {return int(SendDlgItemMessageW(w,id,TBM_GETPOS,0,0));};
    display.palette=Palette(SendDlgItemMessageW(w,I_PALETTE,CB_GETCURSEL,0,0));
    display.scale=int(SendDlgItemMessageW(w,I_SCALE,CB_GETCURSEL,0,0));display.scanlines=IsDlgButtonChecked(w,I_SCAN)==BST_CHECKED;
    display.glow=pos(I_GLOW);display.brightness=pos(I_BRIGHT);display.contrast=pos(I_CONTRAST);
    auto percent=[&](int id,const wchar_t* title,int x) {SetDlgItemTextW(w,id,(std::wstring(title)+L"  "+std::to_wstring(x)+L"%").c_str());};
    percent(I_GLOWLABEL,tr(L"Свечение",L"Glow"),display.glow);
    percent(I_BRIGHTLABEL,tr(L"Яркость",L"Brightness"),display.brightness);
    percent(I_CONTRASTLABEL,tr(L"Контраст",L"Contrast"),display.contrast);
    bool available=display.palette!=Palette::Digital;
    EnableWindow(GetDlgItem(w,I_GLOW),available);EnableWindow(GetDlgItem(w,I_SCAN),available);
    dirtyDisplay();UpdateWindow(window);
}
inline INT_PTR CALLBACK displayProc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==WM_INITDIALOG) {
        darkTitle(w);SetWindowTextW(w,tr(L"Настройки экрана",L"Display settings"));
        SetDlgItemTextW(w,I_LABEL1,tr(L"Тип монитора",L"Monitor"));
        SetDlgItemTextW(w,I_SCALELABEL,tr(L"Масштаб",L"Scale"));
        SetDlgItemTextW(w,I_SCAN,tr(L"Строки развёртки",L"Scanlines"));SetDlgItemTextW(w,IDCANCEL,tr(L"Отмена",L"Cancel"));
        for(auto item:{tr(L"Зелёный",L"Green"),tr(L"Янтарный",L"Amber"),tr(L"Чёрно-белый",L"Monochrome"),tr(L"Цифровой",L"Digital")})
            SendDlgItemMessageW(w,I_PALETTE,CB_ADDSTRING,0,LPARAM(item));
        for(auto item:{tr(L"По размеру окна",L"Fit window"),L"1×",L"2×",L"3×"})
            SendDlgItemMessageW(w,I_SCALE,CB_ADDSTRING,0,LPARAM(item));
        SendDlgItemMessageW(w,I_PALETTE,CB_SETCURSEL,int(display.palette),0);
        SendDlgItemMessageW(w,I_SCALE,CB_SETCURSEL,display.scale,0);
        CheckDlgButton(w,I_SCAN,display.scanlines?BST_CHECKED:BST_UNCHECKED);
        for(auto [id,value]:{std::pair{I_GLOW,display.glow},{I_BRIGHT,display.brightness},{I_CONTRAST,display.contrast}}) {
            SendDlgItemMessageW(w,id,TBM_SETRANGE,TRUE,MAKELPARAM(id==I_GLOW?0:25,id==I_GLOW?100:150));
            SendDlgItemMessageW(w,id,TBM_SETPOS,TRUE,value);
        }
        updateControls(w);return TRUE;
    }
    if(msg==WM_COMMAND && (LOWORD(wp)==IDOK || LOWORD(wp)==IDCANCEL)) {EndDialog(w,LOWORD(wp));return TRUE;}
    if(msg==WM_CLOSE) {EndDialog(w,IDCANCEL);return TRUE;}
    if(msg==WM_HSCROLL || (msg==WM_COMMAND && (HIWORD(wp)==CBN_SELCHANGE || LOWORD(wp)==I_SCAN))) {
        updateControls(w);return TRUE;
    }
    return colors(msg,wp,lp);
}
}
