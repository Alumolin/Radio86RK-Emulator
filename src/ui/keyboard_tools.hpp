#pragma once
#include "keyboard_board.hpp"
#include <numeric>

namespace host::kb {
enum ToolId { Find=5001,List,ProfilesBox,Primary,Alternate,Remove,ResetOne,CopyTable,ExportTable,ProfilesMenu,
              NewProfile,CloneProfile,RenameProfile,DeleteProfile,ImportProfile,ExportProfile,Associate,Factory,CancelCapture };
struct TableWindow {
    bool edit=false,busy=false,ascending=true,lastRus=false;
    int sort=-1,selection=53;
    unsigned version=~0u;
    HWND w=nullptr,list=nullptr,filter=nullptr,combo=nullptr,status=nullptr;
    std::vector<int> ids;
};
inline TableWindow helpTable{},editTable{true};
struct Capture {bool enabled=false,alt=false,hot=false;int key=0;unsigned mods=0,pending=0;};
inline Capture capture;
inline HFONT deskFont=nullptr;
inline std::wstring modeName(Mode m) {
    switch(m){case Mode::Original:return tr(L"Оригинальная РК",L"Original RK");case Mode::Modern:return L"QWERTY / ЙЦУКЕН";
        case Mode::Phonetic:return tr(L"Фонетическая",L"Phonetic");default:return tr(L"Пользовательская",L"Custom");}
}
inline HWND control(HWND w,const wchar_t* cls,const wchar_t* title,int id,DWORD style,DWORD ex=0) {
    HWND child=CreateWindowExW(ex,cls,title,WS_CHILD|WS_VISIBLE|style,0,0,0,0,w,HMENU(INT_PTR(id)),instance,nullptr);
    if(!child)throw std::runtime_error("Cannot create keyboard control");
    SendMessageW(child,WM_SETFONT,WPARAM(deskFont),TRUE);return child;
}
inline void refreshTable(TableWindow& d) {
    if(!d.w || !d.list || d.busy)return;
    d.busy=true;d.lastRus=layoutRus();d.version=revision;
    auto query=fold(controlText(d.w,Find));d.ids.clear();
    std::array<Entry,count> data;
    for(int i=0;i<count;++i){
        data[i]=entry(profile(),d.lastRus,i,english);bool match=query.empty();
        for(auto& s:data[i])match|=fold(s).find(query)!=std::wstring::npos;
        if(match)d.ids.push_back(i);
    }
    if(d.sort>=0)std::stable_sort(d.ids.begin(),d.ids.end(),[&](int a,int b){
        auto& x=data[a][d.sort];auto& y=data[b][d.sort];return d.ascending?x<y:x>y;
    });
    SendMessageW(d.list,WM_SETREDRAW,FALSE,0);ListView_DeleteAllItems(d.list);
    if(d.edit){SendMessageW(d.combo,CB_RESETCONTENT,0,0);
        for(auto& p:profiles.items)SendMessageW(d.combo,CB_ADDSTRING,0,LPARAM(wide(p.name).c_str()));
        SendMessageW(d.combo,CB_SETCURSEL,profiles.active(),0);}
    for(size_t n=0;n<d.ids.size();++n){
        int id=d.ids[n];auto& row=data[id];
        LVITEMW v{};v.mask=LVIF_TEXT|LVIF_PARAM;v.iItem=int(n);v.pszText=row[0].data();v.lParam=id;
        ListView_InsertItem(d.list,&v);
        for(int c=1;c<5;++c)ListView_SetItemText(d.list,int(n),c,row[c].data());
        if(id==d.selection)ListView_SetItemState(d.list,int(n),LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
    }
    SendMessageW(d.list,WM_SETREDRAW,TRUE,0);InvalidateRect(d.list,nullptr,TRUE);
    auto status=wide(profile().name)+L"   ·   "+modeName(profile().mode)+(d.lastRus?L"   ·   РУС":L"   ·   LAT");
    if(d.edit && capture.enabled)status=tr(L"Нажмите новую клавишу или комбинацию на ПК. Esc — отмена.",L"Press a PC key or chord. Esc cancels.");
    SetWindowTextW(d.status,status.c_str());d.busy=false;
}
inline void refreshTools() {
    refreshTable(helpTable);refreshTable(editTable);
    if(board){prepareHints(board,false);InvalidateRect(board,nullptr,FALSE);}
    if(diagnostic)InvalidateRect(diagnostic,nullptr,FALSE);
}
inline void changed(Profiles p){commit(std::move(p));refreshTools();rebuildMenus();}
inline void cancelCapture(){if(!capture.enabled)return;capture={};refreshTable(editTable);}
inline void beginBinding(int id,bool alternate,bool hot) {
    clearInput();showTool(Edit);editTable.selection=id;
    capture={true,alternate,hot,id,0,0};
    SetWindowTextW(editTable.filter,L"");refreshTable(editTable);
    auto it=std::find(editTable.ids.begin(),editTable.ids.end(),id);
    if(it!=editTable.ids.end())ListView_EnsureVisible(editTable.list,int(it-editTable.ids.begin()),FALSE);
    SetFocus(editTable.w);
}
inline bool yes(HWND w,const std::wstring& text){
    return MessageBoxW(w,text.c_str(),L"Radio86RK",MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)==IDYES;
}
inline std::vector<int> editLayers(const Profile& p){return p.mode==Mode::Modern?std::vector<int>{int(layoutRus())}:std::vector<int>{0,1};}
inline void bindCaptured(rk::keys::Chord c){
    auto request=capture;cancelCapture();Profiles next=profiles;
    if(reserved(c) && !(request.key==reset && !request.hot && c.same({0x58})))
        throw std::runtime_error(utf8(tr(L"Эта клавиша зарезервирована Windows или эмулятором.",L"Reserved application or system shortcut")));
    if(request.hot) {
        if(modifier(c.scan) || (!c.mods && c.scan>=0x3b && c.scan<=0x3f))throw std::runtime_error(utf8(tr(L"Выберите свободную клавишу или сочетание для показа окна.",L"Choose a free shortcut")));
        for(auto& p:next.items)for(auto& layer:p.layers)for(auto& v:layer)for(auto k:v)
            if(c.same(k))throw std::runtime_error(utf8(tr(L"Это сочетание уже используется в одном из профилей.",L"This shortcut is already assigned in a profile")));
        next.toggle=c;changed(std::move(next));return;
    }
    if(c.same(next.toggle))throw std::runtime_error(utf8(tr(L"Это сочетание уже открывает виртуальную клавиатуру.",L"Shortcut opens the virtual keyboard")));
    auto& p=next.items[next.active()];auto layers=editLayers(p);std::wstring conflicts;
    std::array<bool,count> seen{};
    for(int a:layers)for(int i=0;i<count;++i)if(i!=request.key && !seen[i])
        for(auto k:p.layers[a][i])if(k.same(c)){seen[i]=true;conflicts+=L" "+name(i);break;}
    if(!conflicts.empty() && !yes(editor,chordName(c)+L" →"+conflicts+L"\n"+tr(L"Перенести назначение?",L"Move this binding?")))return;
    for(int a:layers){
        auto& layer=p.layers[a];auto& v=layer[request.key];
        auto duplicate=std::find_if(v.begin(),v.end(),[&](rk::keys::Chord k){return k.same(c);});
        if(duplicate!=v.end() && (request.alt || duplicate==v.begin()))continue;
        if(request.alt && v.size()>=maxBindings)throw std::runtime_error(utf8(tr(L"Для этой клавиши достигнут предел альтернативных назначений.",L"Too many alternative bindings")));
        if(!request.alt && !v.empty() && !(request.key==reset && v.front().same({0x58})))v.erase(v.begin());
        unbind(layer,c);if(request.alt)v.push_back(c);else v.insert(v.begin(),c);
    }
    changed(std::move(next));
}
// Capturing is local to the focused settings window, before child controls consume a key.
inline bool captureMessage(const MSG& m) {
    if(!capture.enabled || !editor || !(m.hwnd==editor || IsChild(editor,m.hwnd)))return false;
    bool down=m.message==WM_KEYDOWN||m.message==WM_SYSKEYDOWN;
    if(!down && m.message!=WM_KEYUP && m.message!=WM_SYSKEYUP)return false;
    if(down && (m.lParam&(1L<<30)))return true;
    auto sc=scanCode(m.wParam,m.lParam);
    if(m.wParam==VK_ESCAPE && down){cancelCapture();return true;}
    unsigned mod=modifier(sc);
    if(mod){
        if(down){capture.mods|=mod;capture.pending=sc;}
        else if(capture.pending==sc){rk::keys::Chord chord{sc,capture.mods&~mod};bindCaptured(chord);}
        else capture.mods&=~mod;
    }else if(down)bindCaptured({sc,capture.mods});
    return true;
}
inline void clipboard(HWND w,const std::wstring& s){
    HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE,(s.size()+1)*sizeof(wchar_t));if(!h)throw std::bad_alloc();
    auto mem=GlobalLock(h);if(!mem){GlobalFree(h);throw std::bad_alloc();}
    std::memcpy(mem,s.c_str(),(s.size()+1)*sizeof(wchar_t));GlobalUnlock(h);
    if(!OpenClipboard(w)){GlobalFree(h);throw std::runtime_error("Clipboard is busy");}
    EmptyClipboard();bool ok=SetClipboardData(CF_UNICODETEXT,h)!=nullptr;CloseClipboard();
    if(!ok){GlobalFree(h);throw std::runtime_error("Cannot copy to clipboard");}
}
inline void saveString(const fs::path& file,const std::string& s){
    writeFile(file,{reinterpret_cast<const byte*>(s.data()),s.size()});
}
inline std::optional<std::string> promptName(HWND w,const wchar_t* title,std::string current) {
    Fields f{title,tr(L"Название",L"Name"),L"",wide(current),L""};
    if(!ask(w,f))return {};auto s=utf8(f.a);if(!validName(s))throw std::runtime_error("Invalid name");return s;
}
inline void profileMenu(HWND w) {
    HMENU m=CreatePopupMenu();
    for(auto [id,t]:std::initializer_list<std::pair<int,const wchar_t*>>{
        {NewProfile,tr(L"Создать…",L"New…")},{CloneProfile,tr(L"Копировать профиль…",L"Duplicate…")},
        {RenameProfile,tr(L"Переименовать…",L"Rename…")},{DeleteProfile,tr(L"Удалить…",L"Delete…")},
        {ImportProfile,tr(L"Импорт .rkp…",L"Import .rkp…")},{ExportProfile,tr(L"Экспорт .rkp…",L"Export .rkp…")},
        {Associate,tr(L"Связать с игрой…",L"Associate with game…")},{Auto,tr(L"Автовыбор для игр",L"Select game profiles automatically")},
        {EndGame,tr(L"Вернуться к ручному профилю",L"Return to manual profile")},{Factory,tr(L"Восстановить стандартные профили…",L"Restore standard profiles…")}})
        AppendMenuW(m,MF_STRING|(id==Auto&&profiles.automatic?MF_CHECKED:0),id,t);
    RECT r{};GetWindowRect(GetDlgItem(w,ProfilesMenu),&r);
    int result=TrackPopupMenu(m,TPM_RETURNCMD|TPM_LEFTALIGN,r.left,r.bottom,0,w,nullptr);DestroyMenu(m);
    if(result)PostMessageW(w,WM_COMMAND,result,0);
}
inline Profile baseFor(const Profile& p){
    auto built=klad();return p.name==built.name?built:preset(p.mode,p.name);
}
inline void toolAction(TableWindow& d,int id,int notification) {
    if(d.busy)return;
    if(id==Find && notification==EN_CHANGE){refreshTable(d);return;}
    if(id==List)return;
    if(id==ProfilesBox && notification!=CBN_SELCHANGE)return;
    if(id==CopyTable || id==ExportTable){
        auto md=markdown(profile(),layoutRus(),d.ids,english);
        if(id==CopyTable)clipboard(d.w,md);
        else {auto file=choose(d.w,true,L"Markdown\0*.md\0",L"md");if(!file.empty())saveString(file,utf8(md));}return;
    }
    if(id==Primary || id==Alternate){beginBinding(d.selection,id==Alternate);return;}
    if(id==CancelCapture){cancelCapture();return;}
    if(id==ProfilesMenu){profileMenu(d.w);return;}
    if(id==Auto || id==EndGame || id==Restore || id==Hotkey){handle(id);return;}
    Profiles next=profiles;size_t index=next.active();auto& p=next.items[index];
    if(id==ProfilesBox){auto i=SendMessageW(d.combo,CB_GETCURSEL,0,0);if(i==CB_ERR)return;next.manual(size_t(i));}
    else if(id==ResetOne){
        auto defaults=baseFor(p);
        for(int a:editLayers(p)){auto& layer=p.layers[a];auto original=defaults.layers[a][d.selection];
            for(auto c:original){if(c.same(next.toggle))throw std::runtime_error("Binding conflicts with keyboard shortcut");unbind(layer,c);}
            layer[d.selection]=std::move(original);}
    } else if(id==Remove){
        auto values=bindings(p,layoutRus(),d.selection);
        Fields f{tr(L"Снять назначение",L"Remove binding"),tr(L"Номер (0 — все): ",L"Number (0 for all): ")+values,L"",L"1",L""};
        if(!ask(d.w,f))return;std::string digits=utf8(f.a);
        if(digits.empty()||digits.find_first_not_of("0123456789")!=std::string::npos)throw std::runtime_error("Invalid index");
        auto i=std::stoul(digits);if(i>p.layers[layoutRus()][d.selection].size())throw std::runtime_error("Index outside binding list");
        for(int a:editLayers(p)){auto& v=p.layers[a][d.selection];if(!i)std::erase_if(v,[&](auto k){return d.selection!=reset || !k.same({0x58});});
            else if(i<=v.size() && !(d.selection==reset && v[i-1].same({0x58})))v.erase(v.begin()+i-1);}
    } else if(id==NewProfile || id==CloneProfile){
        auto name=promptName(d.w,tr(L"Новый профиль",L"New profile"),id==CloneProfile?p.name+" (2)":"");if(!name)return;
        auto created=id==NewProfile?preset(Mode::Custom,*name):p;created.name=*name;created.game.clear();next.add(std::move(created));
    } else if(id==RenameProfile){
        auto n=promptName(d.w,tr(L"Название профиля",L"Profile name"),p.name);if(!n)return;
        if(next.named(*n,int(index)))throw std::runtime_error(utf8(tr(L"Профиль с таким именем уже существует.",L"Duplicate name")));p.name=*n;
    } else if(id==DeleteProfile){
        if(next.items.size()==1)throw std::runtime_error("Keep at least one profile");
        if(!yes(d.w,tr(L"Удалить профиль «",L"Delete profile “")+wide(p.name)+tr(L"»?",L"”?")))return;
        next.items.erase(next.items.begin()+index);next.manual(0);
    } else if(id==Associate){
        Fields f{tr(L"Связь профиля с игрой",L"Associate game"),tr(L"Имя файла игры, пусто — снять связь",L"Game filename, empty to remove"),L"",wide(p.game.empty()?gameFile:p.game),L""};
        if(!ask(d.w,f))return;auto s=utf8(f.a);
        if(!s.empty()&&(!validName(s)||fs::path(f.a).filename()!=fs::path(f.a)))throw std::runtime_error("Use a game filename");
        for(size_t i=0;i<next.items.size();++i)if(i!=index && !s.empty() && fold(wide(next.items[i].game))==fold(f.a))
            throw std::runtime_error(utf8(tr(L"Имя этой игры уже указано в другом профиле.",L"Another profile is linked to this game")));
        p.game=s;
    } else if(id==ExportProfile){
        auto f=choose(d.w,true,L"Radio86RK keyboard profile\0*.rkp\0",L"rkp");if(f.empty())return;
        std::ostringstream o;o<<"RK86PROFILE 1\n";Profiles::write(o,p);saveString(f,o.str());return;
    } else if(id==ImportProfile){
        auto f=choose(d.w,false,L"Radio86RK keyboard profile\0*.rkp\0",L"rkp");if(f.empty())return;
        auto bytes=readFile(f,256*1024);std::istringstream in(std::string(bytes.begin(),bytes.end()));std::string h;std::getline(in,h);
        if(!h.empty() && h.back()=='\r')h.pop_back();if(h!="RK86PROFILE 1")throw std::runtime_error("Invalid profile file");
        auto got=Profiles::read(in);in>>std::ws;if(!in.eof())throw std::runtime_error("Unexpected data after profile");
        for(auto& layer:got.layers)for(auto& v:layer)for(auto c:v)if(c.same(next.toggle))throw std::runtime_error("Profile uses the window shortcut");
        if(next.named(got.name)){auto n=promptName(d.w,tr(L"Название импортируемого профиля",L"Imported profile name"),got.name+" (2)");if(!n)return;got.name=*n;}
        if(!got.game.empty())for(auto& existing:next.items)if(fold(wide(existing.game))==fold(wide(got.game))){got.game.clear();break;}
        next.add(std::move(got));
    } else if(id==Factory){
        if(!yes(d.w,tr(L"Восстановить стандартные профили с исходными названиями?",L"Restore profiles with their original names?")))return;
        Profiles defaults;for(auto built:defaults.items){
            auto it=std::find_if(next.items.begin(),next.items.end(),[&](auto& old){return old.name==built.name;});
            if(it!=next.items.end())*it=std::move(built);else if(next.items.size()<maxProfiles)next.items.push_back(std::move(built));
        }
        next.toggle=defaults.toggle;
    }else return;
    changed(std::move(next));
}
inline void layoutTable(TableWindow& d){
    RECT r{};GetClientRect(d.w,&r);int x=px(d.w,8),h=px(d.w,28),gap=px(d.w,5),w=int(r.right)-2*x;
    auto move=[&](int id,int a,int b,int c,int e){MoveWindow(GetDlgItem(d.w,id),a,b,std::max(0,c),std::max(0,e),TRUE);};
    int y=x;
    if(d.edit){move(ProfilesBox,x,y,w-px(d.w,158),px(d.w,320));move(ProfilesMenu,x+w-px(d.w,152),y,px(d.w,152),h);y+=h+gap;}
    move(Find,x,y,w,h);y+=h+gap;
    int foot=int(r.bottom)-x-h;
    int statusY=foot-h-gap;
    move(List,x,y,w,statusY-y-gap);move(5500,x,statusY,w,h);
    std::vector<int> buttons=d.edit?std::vector<int>{Primary,Alternate,Remove,ResetOne,Restore,CancelCapture}:
        std::vector<int>{CopyTable,ExportTable};
    int bw=(w+gap)/int(buttons.size());
    for(size_t i=0;i<buttons.size();++i)move(buttons[i],x+int(i)*bw,foot,bw-gap,h);
    int widths[]={13,23,15,17,32};for(int i=0;i<5;++i)ListView_SetColumnWidth(d.list,i,(w-22)*widths[i]/100);
}
inline LRESULT CALLBACK toolProc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    auto d=reinterpret_cast<TableWindow*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if(msg==WM_NCCREATE){d=static_cast<TableWindow*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);SetWindowLongPtrW(w,GWLP_USERDATA,LONG_PTR(d));d->w=w;}
    if(!d)return DefWindowProcW(w,msg,wp,lp);
    try{
        switch(msg){
        case WM_CREATE:{
            if(!deskFont)deskFont=font(px(w,14));
            if(d->edit){
                d->combo=control(w,L"COMBOBOX",L"",ProfilesBox,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);
                control(w,L"BUTTON",tr(L"Профили…",L"Profiles…"),ProfilesMenu,WS_TABSTOP);}
            d->filter=control(w,L"EDIT",L"",Find,WS_TABSTOP|ES_AUTOHSCROLL,WS_EX_CLIENTEDGE);
            SendMessageW(d->filter,EM_SETCUEBANNER,TRUE,LPARAM(tr(L"Поиск по клавише РК, символу или клавише ПК",L"Search RK key, symbol or PC key")));
            d->list=control(w,WC_LISTVIEWW,L"",List,LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|WS_TABSTOP,WS_EX_CLIENTEDGE);
            ListView_SetExtendedListViewStyle(d->list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
            ListView_SetBkColor(d->list,RGB(27,32,32));ListView_SetTextBkColor(d->list,RGB(27,32,32));ListView_SetTextColor(d->list,RGB(229,236,230));
            const wchar_t* cols[]={tr(L"Клавиша РК",L"RK key"),tr(L"Назначение",L"Function"),tr(L"Клавиша ПК",L"PC key"),tr(L"Альтернативы",L"Alternatives"),tr(L"Примечание",L"Notes")};
            for(int i=0;i<5;++i){LVCOLUMNW c{};c.mask=LVCF_TEXT|LVCF_WIDTH;c.pszText=const_cast<wchar_t*>(cols[i]);c.cx=115;ListView_InsertColumn(d->list,i,&c);}
            d->status=control(w,L"STATIC",L"",5500,SS_CENTERIMAGE);
            if(d->edit){
                for(auto [id,s]:std::initializer_list<std::pair<int,const wchar_t*>>{
                    {Primary,tr(L"Переназначить",L"Remap")},{Alternate,tr(L"Альтернатива",L"Add alternative")},{Remove,tr(L"Снять…",L"Remove…")},
                    {ResetOne,tr(L"Вернуть клавишу",L"Restore key")},{Restore,tr(L"Вернуть раскладку",L"Restore layout")},{CancelCapture,tr(L"Отмена ввода",L"Cancel capture")}})
                    control(w,L"BUTTON",s,id,WS_TABSTOP);
            }else{control(w,L"BUTTON",tr(L"Копировать таблицу",L"Copy table"),CopyTable,WS_TABSTOP);control(w,L"BUTTON",tr(L"Экспорт в Markdown…",L"Export Markdown…"),ExportTable,WS_TABSTOP);}
            refreshTable(*d);SetTimer(w,1,200,nullptr);return 0;}
        case WM_COMMAND:toolAction(*d,LOWORD(wp),HIWORD(wp));return 0;
        case WM_NOTIFY:{auto h=reinterpret_cast<NMHDR*>(lp);
            if(h->idFrom==List && !d->busy){
                auto n=reinterpret_cast<NMLISTVIEW*>(lp);
                if(h->code==LVN_ITEMCHANGED && n->iItem>=0 && size_t(n->iItem)<d->ids.size() && (n->uNewState&LVIS_SELECTED))d->selection=d->ids[n->iItem];
                if(h->code==LVN_COLUMNCLICK){d->ascending=d->sort==n->iSubItem?!d->ascending:true;d->sort=n->iSubItem;refreshTable(*d);}
                if(h->code==NM_DBLCLK && d->edit)beginBinding(d->selection);
            }return 0;}
        case WM_ACTIVATE:if(LOWORD(wp)==WA_INACTIVE && d->edit)cancelCapture();break;
        case WM_TIMER:if(d->version!=revision || d->lastRus!=layoutRus())refreshTable(*d);return 0;
        case WM_SIZE:if(d->list)layoutTable(*d);return 0;
        case WM_GETMINMAXINFO:reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize={px(w,710),px(w,340)};return 0;
        case WM_DPICHANGED:locate(w,*reinterpret_cast<RECT*>(lp));return 0;
        case WM_CLOSE:DestroyWindow(w);return 0;
        case WM_DESTROY:KillTimer(w,1);if(d->edit){capture={};editor=nullptr;}else reference=nullptr;d->w=d->list=nullptr;return 0;
        case WM_ERASEBKGND:{RECT r{};GetClientRect(w,&r);FillRect(HDC(wp),&r,panelBrush());return 1;}
        case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:return colors(msg,wp,lp);
        }
    }catch(const std::exception& e){report(w,e);return 0;}
    return DefWindowProcW(w,msg,wp,lp);
}
inline LRESULT CALLBACK diagProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:SetTimer(w,1,75,nullptr);return 0;
    case WM_KEYDOWN:case WM_KEYUP:case WM_SYSKEYDOWN:case WM_SYSKEYUP:
        if(dispatchInput(w,msg,wp,lp))return 0;break;
    case WM_KILLFOCUS:focusAway(HWND(wp));return 0;
    case WM_ACTIVATEAPP:if(!wp)clearInput();return 0;
    case WM_TIMER:InvalidateRect(w,nullptr,FALSE);return 0;
    case WM_PAINT:paintKeys(w,true);return 0;
    case WM_ERASEBKGND:return 1;
    case WM_CLOSE:DestroyWindow(w);return 0;
    case WM_DESTROY:KillTimer(w,1);diagnostic=nullptr;return 0;
    case WM_DPICHANGED:locate(w,*reinterpret_cast<RECT*>(lp));return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
inline void showTool(int which){
    HWND& target=which==Diag?diagnostic:which==Edit?editor:reference;
    if(!target){
        bool diag=which==Diag;
        const wchar_t* cls=diag?L"Radio86RK.KeysDiag":L"Radio86RK.KeysTable";registerClass(cls,diag?diagProc:toolProc);
        const wchar_t* title=diag?tr(L"Диагностика клавиатуры",L"Keyboard diagnostics"):
            which==Edit?tr(L"Настройка клавиатуры и управления",L"Keyboard and control settings"):tr(L"Справка по клавиатуре Радио-86РК",L"Radio-86RK keyboard reference");
        target=CreateWindowExW(WS_EX_APPWINDOW,cls,title,WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,
            px(window,diag?630:970),px(window,diag?490:570),nullptr,nullptr,instance,diag?nullptr:(which==Edit?&editTable:&helpTable));
        if(!target)throw std::runtime_error("Cannot create keyboard tool window");darkTitle(target);
    }
    ShowWindow(target,IsIconic(target)?SW_RESTORE:SW_SHOW);SetForegroundWindow(target);
}
}
