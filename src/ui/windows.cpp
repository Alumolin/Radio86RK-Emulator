#include "debug_windows.hpp"
#include "audio.hpp"
#include "keyboard_menu.hpp"
#include "formats/state.hpp"
#include "formats/wave.hpp"
#include <shellapi.h>

namespace host {
enum Action {
    Open=10,Raw,Import,TapeMount,TapePlay,TapeStop,TapeRewind,TapeRecord,TapeSave,
    SaveRam,SaveState,LoadState,Quit,Power,Reset,Pause,Resume,Small,Large,
    Slow,Normal,Double,Quad,Max,Refresh,Debug,Step,Over,Assembler,
    Settings,Full,Sound,MonitorTape,Language,ResetSettings,Keymap,Help,MonitorHelp,CpuHelp,Map,About,FirstRun,
    GameBase=500
};
Speaker speaker;
WINDOWPLACEMENT previousPlacement{sizeof(WINDOWPLACEMENT)};
DWORD oldStyle=WS_OVERLAPPEDWINDOW;
void resetFromKeyboard(){PostMessageW(window,WM_COMMAND,Reset,0);}
bool dispatchInput(HWND source,UINT msg,WPARAM wp,LPARAM lp) {
    if(!kb::inputWindow(source) || modalDepth)return false;
    bool down=msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN;
    bool repeat=lp&(1L<<30);
    unsigned scan=kb::scanCode(wp,lp);
    unsigned mods=(GetKeyState(VK_SHIFT)<0?1:0)|(GetKeyState(VK_CONTROL)<0?2:0)|(GetKeyState(VK_MENU)<0?4:0);
    if(kb::shortcutHeld && scan==kb::shortcutHeld){
        if(!down)kb::shortcutHeld=0;
        return true;
    }
    if(down && !repeat && kb::toggleMatches(scan,mods)){
        kb::shortcutHeld=scan;PostMessageW(window,WM_COMMAND,kb::Show,0);return true;
    }
    if(wp==VK_LWIN || wp==VK_RWIN || GetKeyState(VK_LWIN)<0 || GetKeyState(VK_RWIN)<0)return false;
    // Leave operating system combinations with the window manager.
    if((mods&4) && (wp==VK_F4 || wp==VK_SPACE || wp==VK_TAB || wp==VK_ESCAPE))return false;
    int id=wp==VK_F6?TapePlay:wp==VK_F7?Step:wp==VK_F8?Over:wp==VK_F9?Open:
        wp==VK_F10?Debug:wp==VK_F11?Full:wp==VK_F12?Reset:wp==VK_PAUSE?(debug.paused?Resume:Pause):0;
    if(id){if(down && !repeat)PostMessageW(window,WM_COMMAND,id,0);return true;}
    advance();auto input=kb::physical(unsigned(wp),scan,down);
    if(input.fresh && input.key==rk::keys::reset && down && !repeat)resetFromKeyboard();
    if(msg==WM_SYSKEYDOWN || msg==WM_SYSKEYUP)return input.key>=0;
    return true;
}
void advance() {
    auto now=Clock::now();
    if(!computer || debug.paused || modalDepth || (IsIconic(window) && (!kb::visible || !kb::board || IsIconic(kb::board)) && (!kb::diagnostic || IsIconic(kb::diagnostic)))) {syncClock();return;}
    int mult[]={1,4,8,16};
    bool unlimited=speed==4;
    if(!unlimited) timeCredit+=std::min(0.10,std::chrono::duration<double>(now-lastTick).count())*clockHz*mult[speed]/4.;
    lastTick=now;
    const auto deadline=now+std::chrono::milliseconds(10);
    do {
        for(unsigned group=0;group<256 && (unlimited || timeCredit>0);++group) {
            if(kb::profiles.temporary>=0 && computer->knownGetc && computer->cpu.pc==0xf86c){kb::finishGame();PostMessageW(window,WM_APP+9,0,0);}
            int cycles=debug.next(*computer);
            if(!cycles) {timeCredit=0;updateDebug();redraw();return;}
            if(!unlimited) timeCredit-=cycles;
            if(sound && speed==1) speaker.advance(cycles,computer->cpu.interrupts,tapeAudio && (computer->bus.ppi.pins(2,0)&1));
        }
    } while((unlimited || timeCredit>0) && Clock::now()<deadline);
}
void menuItem(HMENU menu,int id,const wchar_t* name,bool selected=false,bool enabled=true) {
    AppendMenuW(menu,MF_STRING|(selected?MF_CHECKED:0)|(enabled?0:MF_GRAYED),id,name);
}
void separator(HMENU menu){AppendMenuW(menu,MF_SEPARATOR,0,nullptr);}
void buildMenu() {
    HMENU bar=CreateMenu();
    auto section=[&](const wchar_t* name,HMENU popup=nullptr) {
        if(!popup)popup=CreatePopupMenu();AppendMenuW(bar,MF_POPUP|MF_OWNERDRAW,UINT_PTR(popup),name);return popup;
    };
    HMENU file=section(tr(L"Файл",L"File")),pc=section(tr(L"Компьютер",L"Computer")),games=section(tr(L"Игры",L"Games"));
    section(tr(L"Клавиатура",L"Keyboard"),kb::keyboardMenu());
    HMENU dbg=section(tr(L"Отладчик",L"Debugger"));
    HMENU cfg=section(tr(L"Настройки",L"Settings")),help=section(tr(L"Справка",L"Help"));
    auto add=[](HMENU m,int id,const wchar_t* ru,const wchar_t* en){menuItem(m,id,tr(ru,en));};
    add(file,Open,L"Открыть программу…\tF9",L"Open program…\tF9");add(file,Raw,L"Загрузить бинарный файл…",L"Load raw binary…");
    add(file,Import,L"Импорт ПЗУ или прежнего EXE…",L"Import ROMs or previous EXE…");separator(file);
    HMENU tape=CreatePopupMenu();AppendMenuW(file,MF_POPUP,UINT_PTR(tape),tr(L"Магнитофон",L"Cassette"));
    add(tape,TapeMount,L"Подключить ленту RK / WAV…",L"Mount RK / WAV…");add(tape,TapePlay,L"Воспроизведение\tF6",L"Play\tF6");
    add(tape,TapeStop,L"Стоп",L"Stop");add(tape,TapeRewind,L"Перемотать",L"Rewind");add(tape,TapeRecord,L"Новая запись",L"New recording");
    add(tape,TapeSave,L"Сохранить запись RK / WAV…",L"Save recording as RK / WAV…");
    add(file,SaveRam,L"Сохранить область ОЗУ…",L"Export RAM range…");add(file,SaveState,L"Сохранить состояние…",L"Save machine state…");
    add(file,LoadState,L"Восстановить состояние…",L"Restore machine state…");separator(file);add(file,Quit,L"Выход",L"Exit");
    add(pc,Power,L"Включить заново (очистить ОЗУ)",L"Power cycle (clear RAM)");add(pc,Reset,L"Аппаратный сброс\tF12",L"Reset hardware\tF12");
    add(pc,Pause,L"Пауза\tPause",L"Pause\tPause");add(pc,Resume,L"Продолжить",L"Resume");
    HMENU ram=CreatePopupMenu(),rate=CreatePopupMenu();
    AppendMenuW(pc,MF_POPUP,UINT_PTR(ram),tr(L"Оперативная память",L"RAM"));menuItem(ram,Small,L"16 KB",ramKB==16);menuItem(ram,Large,L"32 KB",ramKB==32);
    AppendMenuW(pc,MF_POPUP,UINT_PTR(rate),tr(L"Скорость",L"Speed"));
    constexpr const wchar_t* speeds[]={L"¼×",L"1×  ·  1,78 MHz",L"2×",L"4×",L"MAX"};
    for(int i=0;i<5;i++)menuItem(rate,Slow+i,speeds[i],speed==i);
    for(size_t i=0;i<catalog.size();++i) {
        auto label=catalog[i].title;
        if(!fs::exists(home/L"games"/catalog[i].path))label+=tr(L"   ·   импорт…",L"   ·   import…");
        menuItem(games,GameBase+int(i),label.c_str());
    }
    separator(games);add(games,Open,L"Открыть из файла…",L"Open from file…");add(games,Refresh,L"Обновить каталог",L"Rescan local folder");
    add(dbg,Debug,L"Регистры, память и дизассемблер…\tF10",L"Registers, memory and disassembly…\tF10");
    add(dbg,Step,L"Одна инструкция\tF7",L"Step into\tF7");add(dbg,Over,L"Шаг через вызов\tF8",L"Step over\tF8");
    add(dbg,Assembler,L"Ассемблер 8080…",L"8080 assembler…");
    add(cfg,Settings,L"Экран и эффекты ЭЛТ…",L"Display and CRT effects…");
    menuItem(cfg,Full,tr(L"Полный экран\tF11",L"Fullscreen\tF11"),fullscreen);
    menuItem(cfg,Sound,tr(L"Звук",L"Sound"),sound);
    menuItem(cfg,MonitorTape,tr(L"Прослушивать выход магнитофона",L"Monitor cassette output"),tapeAudio);
    add(cfg,Keymap,L"Назначение клавиш…",L"Keyboard mapping…");
    menuItem(cfg,Language,english?L"Язык: Русский":L"Language: English");
    add(cfg,ResetSettings,L"Настройки по умолчанию",L"Restore defaults");
    add(help,Help,L"Руководство",L"User guide");add(help,MonitorHelp,L"Команды МОНИТОРа",L"Monitor commands");
    add(help,CpuHelp,L"Команды КР580ВМ80А",L"8080 instruction table");add(help,Map,L"Карта памяти",L"Memory map");add(help,About,L"О программе и источники",L"About and sources");
    MENUINFO info{sizeof(info)};info.fMask=MIM_BACKGROUND;static HBRUSH bg=CreateSolidBrush(RGB(53,53,53));info.hbrBack=bg;SetMenuInfo(bar,&info);
    auto old=GetMenu(window);SetMenu(window,bar);DrawMenuBar(window);if(old)DestroyMenu(old);
    SetWindowTextW(window,title().c_str());
}
void fullScreen() {
    if(!fullscreen) {
        oldStyle=DWORD(GetWindowLongPtrW(window,GWL_STYLE));GetWindowPlacement(window,&previousPlacement);
        MONITORINFO info{sizeof(info)};GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&info);
        auto r=info.rcMonitor;SetWindowLongPtrW(window,GWL_STYLE,WS_POPUP|WS_VISIBLE);
        SetWindowPos(window,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_FRAMECHANGED);
    } else {
        SetWindowLongPtrW(window,GWL_STYLE,oldStyle);SetWindowPlacement(window,&previousPlacement);
        SetWindowPos(window,nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER);
    }
    fullscreen=!fullscreen;
}
constexpr auto blocks=L"Radio-86RK (*.rk, *.rkr, *.gam)\0*.rk;*.rkr;*.gam\0*.*\0*.*\0";
void openGame(std::optional<size_t> which) {
    if(!computer) throw std::runtime_error("Import monitor and font first (File menu)");
    fs::path path;
    bool importing=false;
    if(which) {path=home/L"games"/catalog.at(*which).path;importing=!fs::exists(path);}
    if(!which || importing) {
        std::wstring title=which?tr(L"Выберите образ",L"Select image")+std::wstring(L" — ")+catalog[*which].path.wstring():L"";
        path=choose(window,false,blocks,nullptr,title.empty()?nullptr:title.c_str());
    }
    if(path.empty())return;
    auto raw=readFile(path,131072);auto image=Tape::parse(raw);
    if(importing) {
        constexpr uint32_t expected[]={0xcc316b0e,0xa275e2c9,0xba2382a7,0x23e0e074,0xb3e04a0,0xd52f3da7};
        if(*which<6 && crc32(raw)!=expected[*which])
            throw std::runtime_error("Different catalog image. Use File > Open program for other revisions.");
        writeFile(home/L"games"/catalog[*which].path,raw);
    }
    program(image,image.start);kb::launchGame(path);
}
void action(int id) {
    if(id>=kb::Show){kb::handle(id);return;}
    Modal hold;
    if(id>=GameBase && size_t(id-GameBase)<catalog.size()) {openGame(id-GameBase);kb::refreshTools();kb::rebuildMenus();return;}
    auto m=computer.get();
    if(!m && ((id>=Raw && id<=SaveState && id!=Import) || id==Reset || id==Debug || id==Step || id==Over)) {
        importROM(window);buildMenu();return;
    }
    switch(id) {
    case FirstRun:if(!computer) importROM(window);break;
    case Import:importROM(window);break;
    case Open:openGame({});break;
    case Raw:{
        auto path=choose(window,false,L"Raw binary\0*.bin;*.rom\0*.*\0*.*\0",L"bin");if(path.empty())break;
        Fields f{tr(L"Адреса бинарного файла",L"Raw binary addresses"),tr(L"Загрузить в ОЗУ по адресу (HEX)",L"Load address (hex)"),
            tr(L"Точка входа HEX; пусто — загрузить и остановить",L"Entry point (hex); empty to load and pause"),L"1000",L"1000"};
        if(ask(window,f)) {
            auto start=word(inputHex(f.a));auto entry=f.b.empty()?start:word(inputHex(f.b));
            if(!m->bus.memory.writable(entry)) throw std::runtime_error("Entry outside RAM");
            m->load(start,readFile(path,32768));memoryView=start;
            if(f.b.empty()) debug.paused=true;
            else {m->cpu.pc=entry;m->cpu.halted=false;debug.resume(*m);}
        }
        break;
    }
    case TapeMount:{
        auto path=choose(window,false,L"Cassette RK / WAV\0*.rk;*.rkr;*.gam;*.wav\0*.*\0*.*\0",nullptr);
        if(path.empty())break;auto data=readFile(path,128*1024*1024);
        if(data.size()>=12 && std::equal(data.begin(),data.begin()+4,"RIFF")) m->bus.deck.mount(wavePcm(data));
        else m->bus.deck.mountBlock(Tape::parse(data));
        say(window,tr(L"Лента на паузе. Введите I в МОНИТОРе, нажмите Enter, затем F6.",L"Tape stopped. Enter I in the Monitor, press Enter, then F6."));break;
    }
    case TapePlay:if(m->bus.deck.position>=m->bus.deck.medium.size()) throw std::runtime_error("Mount or rewind the tape first");
        m->bus.deck.play();break;
    case TapeStop:m->bus.deck.mode=Cassette::Stop;break;
    case TapeRewind:m->bus.deck.rewind();break;
    case TapeRecord:m->bus.deck.record();break;
    case TapeSave:{
        auto& deck=m->bus.deck;deck.mode=Cassette::Stop;
        auto p=choose(window,true,L"RK cassette file\0*.rk\0PCM Wave\0*.wav\0",L"rk");if(p.empty())break;
        if(ext(p)==L".wav")writeFile(p,pcmWave(deck.recorded));
        else writeFile(p,decodeRecording(deck.recorded).stream());break;
    }
    case SaveRam:{
        Fields f{tr(L"Сохранить ОЗУ",L"Export RAM"),tr(L"Первый адрес (HEX)",L"First address (hex)"),
          tr(L"Последний адрес включительно (HEX)",L"Last address inclusive (hex)"),L"1000",L"10FF"};
        if(!ask(window,f))break;unsigned a=inputHex(f.a),b=inputHex(f.b);
        if(a>b || !m->bus.memory.writable(b)) throw std::runtime_error("Range outside RAM");
        auto p=choose(window,true,L"Raw binary\0*.bin\0",L"bin");
        if(!p.empty())writeFile(p,std::span<const byte>(m->bus.memory.ram).subspan(a,b-a+1));break;
    }
    case SaveState:{auto p=choose(window,true,L"Radio86RK state\0*.rks\0",L"rks");if(!p.empty()) writeFile(p,state::save(*m));break;}
    case LoadState:{
        auto p=choose(window,false,L"Radio86RK state\0*.rks\0",L"rks");if(p.empty())break;
        auto data=readFile(p,state::maxBytes);auto rom=loadFirmware(home/L"rom",state::ramSize(data));
        install(state::restore(data,rom));break;
    }
    case Quit:PostMessageW(window,WM_CLOSE,0,0);return;
    case Power:case Small:case Large:power(id==Small?16:id==Large?32:ramKB);break;
    case Reset:kb::finishGame();kb::clearInput();m->reset();m->boot();debug.resume(*m);dirtyDisplay();break;
    case Pause:if(m)debug.paused=true;break;
    case Resume:if(m)debug.resume(*m);break;
    case Slow:case Normal:case Double:case Quad:case Max:speed=id-Slow;break;
    case Refresh:scanCatalog();break;
    case Debug:showDebug();break;
    case Step:case Over:if(!debugWindow)showDebug();debugAction(debugWindow,id==Step?I_STEP:I_OVER);break;
    case Assembler:
        if(!asmWindow)CreateDialogParamW(instance,MAKEINTRESOURCEW(ID_ASM),window,editorProc,0);
        if(!asmWindow)throw std::runtime_error("Could not open assembler");
        ShowWindow(asmWindow,SW_SHOWNORMAL);SetForegroundWindow(asmWindow);break;
    case Settings:{
        auto old=display;
        if(DialogBoxParamW(instance,MAKEINTRESOURCEW(ID_DISPLAY),window,displayProc,0)!=IDOK)display=old;
        dirtyDisplay();break;
    }
    case Full:fullScreen();break;
    case Sound:sound=!sound;break;
    case MonitorTape:tapeAudio=!tapeAudio;break;
    case Language:english=!english;scanCatalog();kb::boardMenu();++kb::revision;break;
    case Keymap:kb::showTool(kb::Edit);break;
    case ResetSettings:
        display=Display{};speed=1;sound=true;tapeAudio=false;english=false;
        scanCatalog();dirtyDisplay();break;
    case Help:showText(window,tr(L"Руководство",L"User guide"),tr(
        L"Импорт\r\nФайл → Импорт ПЗУ принимает прежний Radio86RK.exe или образы МОНИТОРа и знакогенератора. Скрипт Prepare-Media.cmd из архива также устанавливает каталог игр.\r\n\r\nF9 — открыть программу. F12 — сброс. Scroll Lock — виртуальная клавиатура. Caps Lock — РУС/ЛАТ. Pause — пауза. F10 — отладчик. F7/F8 — шаг и шаг через вызов. F11 — полный экран.\r\n\r\nМагнитофон\r\nПодключите RK или WAV, введите I и нажмите Enter, затем F6. Для записи включите «Новая запись», выполните Oначало,конец, дождитесь приглашения и сохраните запись.\r\n\r\nПодробное руководство — README_RU.md.",
        L"Import the previous EXE or monitor and character ROMs from File. Prepare-Media.cmd in the ZIP can install the external game catalog.\r\n\r\nF9 open, F12 reset, Scroll Lock virtual keyboard, Caps Lock RUS/LAT, Pause, F10 debugger, F7/F8 step into/over, F11 fullscreen.\r\n\r\nCassette: mount RK/WAV, type I and Enter, then F6. For output start a new recording before entering Ostart,end. Save after the prompt returns. See README.md."));break;
    case MonitorHelp:showText(window,L"MONITOR",tr(L"D1000,100F — просмотр ОЗУ\r\nM1000 — изменение по байтам; Enter — дальше, точка — выход\r\nG1000 — запуск\r\nF1000,10FF,00 — заполнение\r\nT1000,100F,2000 — копирование\r\nI — чтение ленты\r\nO1000,1007 — запись\r\nX — регистры",
            L"D1000,100F dump\r\nM1000 modify bytes (Enter advances, period exits)\r\nG1000 execute\r\nF1000,10FF,00 fill\r\nT1000,100F,2000 copy\r\nI read tape\r\nO1000,1007 write tape\r\nX registers"));break;
    case CpuHelp:{std::string text;for(int i=0;i<256;++i)text+=hex(i,2)+"   "+decode(byte(i),0x34,0x12).text+"\r\n";
        showText(window,L"Intel 8080 / КР580ВМ80А",wide(text));break;}
    case Map:showText(window,tr(L"Карта памяти",L"Memory map"),L"0000–3FFF   RAM 16 KB\r\n4000–7FFF   RAM +16 KB (32 KB)\r\n8000–9FFF   8255: keyboard / cassette\r\nA000–BFFF   8255: expansion\r\nC000–DFFF   8275 CRT controller\r\nE000–FFFF   DMA registers (write)\r\nF800–FFFF   MONITOR ROM (read), mirror F000–F7FF");break;
    case About:showText(window,L"Radio86RK Emulator 0.9.0",tr(L"Самодельный компьютер «Радио-86РК», журнал «Радио», 1986. Модели КР580ВМ80А, ВВ55, ВТ57 и ВГ75 выполнены на C++20.\r\n\r\n«Диверсант» — Юрий Михайловский, Харьков, 1989.\r\n\r\nАрхивы и документация: rk86.ru/catalog, rk86.ru/monitor, проект Сергея Киселёва skiselev/radio-86rk, Emu80, руководства Intel. Полные ссылки в THIRD_PARTY_NOTICES.md.",
          L"Radio-86RK, Radio magazine, 1986. Independent C++20 models of the 8080, 8255, 8257 and 8275.\r\n\r\nDiversant: Yuri Mikhailovsky, Kharkiv, 1989.\r\n\r\nReferences: rk86.ru/catalog, rk86.ru/monitor, skiselev/radio-86rk, Emu80 and Intel manuals. See THIRD_PARTY_NOTICES.md."));break;
    }
    if(id==Import || id==FirstRun || id==Small || id==Large || (id>=Slow && id<=Max) ||
       id==Settings || id==Sound || id==MonitorTape || id==Language || id==ResetSettings) persist();
    syncClock();updateDebug();kb::refreshTools();kb::rebuildMenus();redraw();
}
LRESULT CALLBACK wndProc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg) {
    case WM_COMMAND:
        try {action(LOWORD(wp));}catch(const std::exception& e){say(w,wide(e.what()));syncClock();}
        return 0;
    case WM_APP+9:kb::refreshTools();kb::rebuildMenus();return 0;
    case WM_MEASUREITEM:{
        auto m=reinterpret_cast<MEASUREITEMSTRUCT*>(lp);if(m->CtlType!=ODT_MENU)break;
        auto text=reinterpret_cast<const wchar_t*>(m->itemData);if(!text)break;
        HDC dc=GetDC(w);HFONT f=font(dpi(14));auto old=SelectObject(dc,f);SIZE size{};
        GetTextExtentPoint32W(dc,text,lstrlenW(text),&size);SelectObject(dc,old);DeleteObject(f);ReleaseDC(w,dc);
        m->itemWidth=size.cx+dpi(14);m->itemHeight=dpi(27);return TRUE;
    }
    case WM_DRAWITEM:{
        auto d=reinterpret_cast<DRAWITEMSTRUCT*>(lp);if(d->CtlType!=ODT_MENU || !d->itemData)break;
        fill(d->hDC,d->rcItem,(d->itemState&(ODS_SELECTED|ODS_HOTLIGHT))?RGB(67,75,69):RGB(53,53,53));
        HFONT f=font(dpi(14));auto old=SelectObject(d->hDC,f);
        label(d->hDC,d->rcItem,reinterpret_cast<const wchar_t*>(d->itemData),RGB(238,238,238),DT_CENTER);
        SelectObject(d->hDC,old);DeleteObject(f);return TRUE;
    }
    case WM_ENTERSIZEMOVE:case WM_ENTERMENULOOP:kb::clearInput();++modalDepth;return 0;
    case WM_EXITSIZEMOVE:case WM_EXITMENULOOP:if(modalDepth>0)--modalDepth;syncClock();return 0;
    case WM_DPICHANGED:{auto r=reinterpret_cast<RECT*>(lp);
        SetWindowPos(w,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);redraw();return 0;}
    case WM_ACTIVATEAPP:if(!wp)kb::clearInput();return 0;
    case WM_KILLFOCUS:kb::focusAway(HWND(wp));return 0;
    case WM_KEYDOWN:case WM_KEYUP:case WM_SYSKEYDOWN:case WM_SYSKEYUP:
        if(dispatchInput(w,msg,wp,lp))return 0;
        break;
    case WM_TIMER:{
        auto previous=computer?computer->bus.crt.front.number:0;advance();
        static auto lastInspect=Clock::now();
        if(Clock::now()-lastInspect>std::chrono::milliseconds(200)) {
            if(debugWindow && !debug.paused)updateDebug();lastInspect=Clock::now();redraw();
        } else if(computer && previous!=computer->bus.crt.front.number)redraw();
        return 0;
    }
    case WM_PAINT:paint(w);return 0;case WM_ERASEBKGND:return 1;
    case WM_GETMINMAXINFO:{
        auto mm=reinterpret_cast<MINMAXINFO*>(lp);mm->ptMinTrackSize.x=dpi(520);mm->ptMinTrackSize.y=dpi(350);return 0;
    }
    case WM_DESTROY:kb::closeWindows();KillTimer(w,1);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
}
int WINAPI WinMain(HINSTANCE h,HINSTANCE,LPSTR,int show) {
    using namespace host;
    instance=h;wchar_t path[32768]{};
    if(!GetModuleFileNameW(nullptr,path,32768))return 1;
    home=fs::path(path).parent_path();
    INITCOMMONCONTROLSEX init{sizeof(init),ICC_BAR_CLASSES|ICC_STANDARD_CLASSES|ICC_LISTVIEW_CLASSES|ICC_WIN95_CLASSES};InitCommonControlsEx(&init);
    readSettings();try{kb::readPrefs();}catch(const std::exception& e){kb::configError=wide(e.what());}scanCatalog();
    try{power(ramKB);}catch(const std::exception&){computer.reset();}
    WNDCLASSW cls{};cls.hInstance=h;cls.lpfnWndProc=wndProc;cls.lpszClassName=L"Radio86RK.Workbench";
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);if(!RegisterClassW(&cls))return 1;
    window=CreateWindowW(cls.lpszClassName,title().c_str(),WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1032,750,
        nullptr,nullptr,h,nullptr);
    if(!window)return 1;
    darkTitle(window);codeFont=font(dpi(14),L"Consolas");buildMenu();
    speaker.open();ShowWindow(window,show);UpdateWindow(window);syncClock();SetTimer(window,1,16,nullptr);
    if(!kb::configError.empty())say(window,kb::configError);
    if(kb::visible){try{kb::showBoard(true);}catch(const std::exception& e){kb::report(window,e);}}
    MSG msg{};
    while(GetMessageW(&msg,nullptr,0,0)>0) {
        try{if(kb::captureMessage(msg))continue;}catch(const std::exception& e){kb::report(kb::editor,e);continue;}
        auto dialogKey=[&](HWND d){return d && (msg.hwnd==d || IsChild(d,msg.hwnd)) && IsDialogMessageW(d,&msg);};
        if(dialogKey(kb::editor) || dialogKey(kb::reference))continue;
        if(dialogKey(debugWindow) || dialogKey(asmWindow))continue;
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    DeleteObject(codeFont);return int(msg.wParam);
}
