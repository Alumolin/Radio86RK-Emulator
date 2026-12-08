#pragma once
#include "keyboard_tools.hpp"
namespace host {void buildMenu();void resetFromKeyboard();}
namespace host::kb {
inline HMENU keyboardMenu(){
    HMENU menu=CreatePopupMenu();
    auto item=[&](HMENU m,int id,const std::wstring& s,bool on=false){AppendMenuW(m,MF_STRING|(on?MF_CHECKED:0),id,s.c_str());};
    item(menu,Show,std::wstring(tr(L"Виртуальная клавиатура",L"Virtual keyboard"))+L"\t"+chordName(profiles.toggle),visible);
    item(menu,Top,tr(L"Поверх остальных окон",L"Always on top"),top);
    item(menu,Legends,tr(L"Обозначения клавиш ПК",L"Show PC bindings"),legends);
    item(menu,Tips,tr(L"Всплывающие подсказки",L"Tooltips"),tips);
    item(menu,After,tr(L"Послесвечение при отпускании",L"Highlight released keys briefly"),after);
    item(menu,Sticky,tr(L"Фиксировать СС и УС на один ввод мышью",L"Latch mouse modifiers for one key"),sticky);
    item(menu,Guard,tr(L"Подтверждать сброс с виртуальной клавиатуры",L"Confirm on-screen reset"),guard);
    HMENU modes=CreatePopupMenu(),ps=CreatePopupMenu();
    AppendMenuW(menu,MF_POPUP,UINT_PTR(modes),tr(L"Режим раскладки",L"Layout mode"));
    for(int i=0;i<4;++i)item(modes,Mode0+i,modeName(Mode(i)),profile().mode==Mode(i));
    AppendMenuW(menu,MF_POPUP,UINT_PTR(ps),tr(L"Профили управления",L"Control profiles"));
    for(size_t i=0;i<profiles.items.size();++i)item(ps,Profile0+int(i),wide(profiles.items[i].name),profiles.active()==i);
    AppendMenuW(ps,MF_SEPARATOR,0,nullptr);item(ps,Edit,tr(L"Управление профилями…",L"Manage profiles…"));
    item(ps,Auto,tr(L"Автовыбор для игр",L"Automatic game profiles"),profiles.automatic);
    item(ps,EndGame,tr(L"Вернуться к ручному профилю",L"Return to manual profile"));
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    item(menu,Edit,tr(L"Переназначить клавиши…",L"Remap keys…"));
    item(menu,Hotkey,tr(L"Клавиша показа окна…",L"Window shortcut…"));
    item(menu,Ref,tr(L"Справка по клавишам…",L"Key reference…"));
    item(menu,Diag,tr(L"Диагностика клавиатуры…",L"Keyboard diagnostics…"));
    item(menu,Restore,tr(L"Восстановить текущую раскладку…",L"Restore current layout…"));
    return menu;
}
inline void boardMenu(){
    if(!board)return;HMENU bar=CreateMenu();AppendMenuW(bar,MF_POPUP,UINT_PTR(keyboardMenu()),tr(L"Клавиатура",L"Keyboard"));
    auto old=GetMenu(board);SetMenu(board,bar);DrawMenuBar(board);if(old)DestroyMenu(old);
}
inline void rebuildMenus(){if(window)buildMenu();boardMenu();}
inline void handle(int id){
    if(id>=Profile0 && size_t(id-Profile0)<profiles.items.size()){
        auto next=profiles;next.manual(id-Profile0);changed(std::move(next));return;
    }
    if(id>=Mode0 && id<Mode0+4){
        auto next=profiles;Mode mode=Mode(id-Mode0);
        auto it=std::find_if(next.items.begin(),next.items.end(),[&](auto& p){return p.mode==mode;});
        if(it!=next.items.end())next.manual(it-next.items.begin());
        else {std::string n=utf8(modeName(mode));while(next.named(n))n+="*";next.add(preset(mode,n));}
        changed(std::move(next));return;
    }
    switch(id){
    case Show:showBoard(!visible || (board && IsIconic(board)));break;
    case Top:pref(L"KeyboardTop",!top);top=!top;if(board)SetWindowPos(board,top?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);break;
    case Legends:pref(L"KeyboardLegends",!legends);legends=!legends;break;
    case Tips:pref(L"KeyboardTips",!tips);tips=!tips;break;
    case After:pref(L"KeyboardAfterglow",!after);after=!after;released={};break;
    case Sticky:pref(L"KeyboardSticky",!sticky);sticky=!sticky;if(!sticky && computer)router.unlatch(computer->bus.keyboard);break;
    case Guard:pref(L"KeyboardGuardReset",!guard);guard=!guard;break;
    case Ref:case Edit:case Diag:showTool(id);return;
    case Hotkey:beginBinding(editTable.selection,false,true);return;
    case EndGame:finishGame();break;
    case Auto:{auto next=profiles;next.automatic=!next.automatic;next.game(gameFile);changed(std::move(next));return;}
    case Restore:{
        if(!yes(editor?editor:window,tr(L"Восстановить все назначения текущего профиля?",L"Restore all bindings of the active profile?")))return;
        auto next=profiles;auto& p=next.items[next.active()];p.layers=baseFor(p).layers;changed(std::move(next));return;
    }
    default:return;
    }
    ++revision;refreshTools();rebuildMenus();
}
inline void closeWindows(){
    saveBounds(board);
    for(HWND w:{editor,reference,diagnostic,board})if(w && IsWindow(w))DestroyWindow(w);
    if(deskFont){DeleteObject(deskFont);deskFont=nullptr;}
}
}
