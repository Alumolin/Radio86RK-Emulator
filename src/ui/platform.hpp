#pragma once
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <dwmapi.h>
#include "formats/files.hpp"
#include "ids.h"
#include <optional>

namespace host {
using namespace rk;
inline HWND window=nullptr;
inline HINSTANCE instance=nullptr;
inline fs::path home;
inline bool english=false;
inline int modalDepth=0;
struct Modal {Modal(){++modalDepth;}~Modal(){--modalDepth;}};
inline const wchar_t* tr(const wchar_t* ru,const wchar_t* en) {return english?en:ru;}
inline std::wstring wide(std::string_view s) {
    if(s.empty()) return {};
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
    if(!n) throw std::runtime_error("Invalid UTF-8 text");
    std::wstring w(n,0);MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),w.data(),n);return w;
}
inline std::string utf8(std::wstring_view s) {
    if(s.empty()) return {};
    int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    std::string a(n,0);WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),a.data(),n,nullptr,nullptr);return a;
}
inline std::wstring controlText(HWND w,int id) {
    HWND edit=GetDlgItem(w,id);int n=GetWindowTextLengthW(edit);
    std::wstring s(n+1,0);GetWindowTextW(edit,s.data(),n+1);s.resize(n);return s;
}
inline void say(HWND owner,const std::wstring& text) {
    Modal hold;MessageBoxW(owner,text.c_str(),L"Radio86RK Emulator",MB_OK);
}
inline int ini(const wchar_t* key,int fallback,int low,int high) {
    int n=int(GetPrivateProfileIntW(L"Radio86RK",key,fallback,(home/L"settings.ini").c_str()));
    return std::clamp(n,low,high);
}
inline bool store(const wchar_t* key,int value) {
    return WritePrivateProfileStringW(L"Radio86RK",key,std::to_wstring(value).c_str(),(home/L"settings.ini").c_str())!=0;
}
inline void darkTitle(HWND w) {BOOL enabled=TRUE;DwmSetWindowAttribute(w,20,&enabled,sizeof(enabled));}
inline HBRUSH panelBrush() {static HBRUSH b=CreateSolidBrush(RGB(37,40,38));return b;}
inline HBRUSH editBrush() {static HBRUSH b=CreateSolidBrush(RGB(17,23,19));return b;}
inline INT_PTR colors(UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==WM_CTLCOLORDLG) return reinterpret_cast<INT_PTR>(panelBrush());
    if(msg==WM_CTLCOLOREDIT || msg==WM_CTLCOLORSTATIC) {
        wchar_t klass[32]{};GetClassNameW(HWND(lp),klass,32);
        bool edit=lstrcmpiW(klass,L"Edit")==0;
        HDC dc=HDC(wp);SetTextColor(dc,RGB(225,233,226));SetBkColor(dc,edit?RGB(17,23,19):RGB(37,40,38));
        return reinterpret_cast<INT_PTR>(edit?editBrush():panelBrush());
    }
    return FALSE;
}
inline fs::path choose(HWND owner,bool save,const wchar_t* filter,const wchar_t* ext,const wchar_t* title=nullptr) {
    wchar_t path[32768]{};
    OPENFILENAMEW d{};d.lStructSize=sizeof(d);d.hwndOwner=owner;d.lpstrFilter=filter;
    d.lpstrFile=path;d.nMaxFile=32768;d.lpstrTitle=title;d.lpstrDefExt=ext;
    d.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    Modal hold;
    bool ok=save?GetSaveFileNameW(&d):GetOpenFileNameW(&d);
    return ok?fs::path(path):fs::path{};
}
inline void writeFile(const fs::path& file,std::span<const byte> data) {
    fs::create_directories(file.parent_path());
    wchar_t temp[MAX_PATH]{};
    if(!GetTempFileNameW(file.parent_path().c_str(),L"R86",0,temp)) throw std::runtime_error("Cannot create a temporary file in this folder");
    try {
        std::ofstream out(temp,std::ios::binary|std::ios::trunc);
        out.write(reinterpret_cast<const char*>(data.data()),static_cast<std::streamsize>(data.size()));
        out.close();
        if(!out || !MoveFileExW(temp,file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Cannot save the file; check folder permissions");
    } catch(...) {DeleteFileW(temp);throw;}
}
struct Fields {
    std::wstring title,label1,label2,a,b;
};
inline INT_PTR CALLBACK inputProc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==WM_INITDIALOG) {
        auto* f=reinterpret_cast<Fields*>(lp);SetWindowLongPtrW(w,DWLP_USER,lp);darkTitle(w);
        SetWindowTextW(w,f->title.c_str());SetDlgItemTextW(w,I_LABEL1,f->label1.c_str());
        SetDlgItemTextW(w,I_LABEL2,f->label2.c_str());SetDlgItemTextW(w,I_EDIT1,f->a.c_str());
        SetDlgItemTextW(w,I_EDIT2,f->b.c_str());SetDlgItemTextW(w,IDCANCEL,tr(L"Отмена",L"Cancel"));
        if(f->label2.empty()) ShowWindow(GetDlgItem(w,I_EDIT2),SW_HIDE);
        return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(wp)==IDOK) {
        auto& f=*reinterpret_cast<Fields*>(GetWindowLongPtrW(w,DWLP_USER));
        f.a=controlText(w,I_EDIT1);f.b=controlText(w,I_EDIT2);EndDialog(w,IDOK);return TRUE;
    }
    if((msg==WM_COMMAND && LOWORD(wp)==IDCANCEL) || msg==WM_CLOSE) {EndDialog(w,IDCANCEL);return TRUE;}
    return colors(msg,wp,lp);
}
inline bool ask(HWND owner,Fields& f) {
    Modal hold;return DialogBoxParamW(instance,MAKEINTRESOURCEW(ID_INPUT),owner,inputProc,LPARAM(&f))==IDOK;
}
inline INT_PTR CALLBACK viewProc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==WM_INITDIALOG) {
        auto& text=*reinterpret_cast<const Fields*>(lp);darkTitle(w);SetWindowTextW(w,text.title.c_str());
        SetDlgItemTextW(w,I_TEXT,text.a.c_str());SendDlgItemMessageW(w,I_TEXT,EM_SETSEL,0,0);return TRUE;
    }
    if((msg==WM_COMMAND && (LOWORD(wp)==IDOK || LOWORD(wp)==IDCANCEL)) || msg==WM_CLOSE) {EndDialog(w,0);return TRUE;}
    return colors(msg,wp,lp);
}
inline void showText(HWND owner,std::wstring title,std::wstring value) {
    Fields f{title,L"",L"",std::move(value),L""};Modal hold;
    DialogBoxParamW(instance,MAKEINTRESOURCEW(ID_VIEW),owner,viewProc,LPARAM(&f));
}
}
