#include "config.h"
#include "session.h"
#include "display.h"
#include "registry_fps.h"
#include "log.h"
#include "settings.h"
#include <atomic>
#include <thread>
#include <vector>
#include <optional>
#include <cwchar>

#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace {
constexpr wchar_t windowClass[]=L"HoYoFPSUnlocker.8cebf48d.Tray.v1";
constexpr UINT trayMessage=WM_APP+1, requestMessage=WM_APP+2, configChanged=WM_APP+3;
constexpr UINT editConfig=103,exitTool=104,openGame=110;
const fs::path configPath=baseDir()/L"Config.json";
RunLog runLog;

void logGame(Game game,const char* message,unsigned long code=0) noexcept {
    try {
        auto line=winrt::to_string(key(game))+" "+message;
        runLog.write(line.c_str(),code);
    } catch (...) { runLog.write(message,code); }
}

int configureAllGames() {
    SetPriorityClass(GetCurrentProcess(),PROCESS_MODE_BACKGROUND_BEGIN);
    std::array<std::optional<Entry>,games.size()> entries;
    Config::update(configPath,[&](Config& config) {
        bool changed=false;
        for (auto game:Config::profileOrder) {
            try {
                auto entry=installedEntry(config,game,HKEY_CURRENT_USER);
                if (!entry) continue;
                if (config.get(game).path!=entry->path || !config.root.HasKey(key(game))) {
                    config.set(game,*entry);
                    changed=true;
                }
                entries[size_t(game)]=std::move(entry);
            } catch (...) {
                logGame(game,"自动配置未读取到有效配置");
            }
        }
        return changed;
    });
    if (std::ranges::none_of(entries,[](const auto& entry){ return entry.has_value(); })) {
        runLog.write("未检测到已安装的游戏");
        return 3;
    }
    PWSTR raw{};
    winrt::check_hresult(SHGetKnownFolderPath(FOLDERID_Desktop,0,nullptr,&raw));
    std::unique_ptr<wchar_t,decltype(&CoTaskMemFree)> desktop(raw,CoTaskMemFree);
    const auto tool=processPath(GetCurrentProcess());
    bool failed=false;
    for (auto game:Config::profileOrder) {
        const auto& entry=entries[size_t(game)];
        if (!entry) continue;
        try {
            shortcut(desktop.get(),tool,game,entry->path);
        } catch (const winrt::hresult_error& error) {
            logGame(game,"自动创建桌面快捷方式失败",error.code().value);
            failed=true;
        } catch (...) {
            logGame(game,"自动创建桌面快捷方式失败");
            failed=true;
        }
    }
    return failed ? 1 : 0;
}

LONG WINAPI recordUnhandledException(EXCEPTION_POINTERS* exception) {
    runLog.write("未处理的异常",exception->ExceptionRecord->ExceptionCode);
    return EXCEPTION_CONTINUE_SEARCH;
}
struct Session {
    Handle process,mapping;
    View view;
    std::thread adapter;
    std::atomic_int result{0};
    bool reported=false;
    int configuredFps{};
    DisplayTarget display;
    Shared* state() const { return static_cast<Shared*>(view.get()); }
    void applyTarget(Game game,int configured) {
        configuredFps=configured;
        if (!state()) return;
        HMONITOR monitor{};
        if (!configured) {
            auto window=gameWindow(GetProcessId(process.get()));
            monitor=window ? MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST) : display.lastMonitor;
            if (!monitor) monitor=MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY);
        }
        auto fps=display.resolve(game,configured,monitor,GetTickCount64());
        if (state()->fps!=fps) {
            InterlockedExchange(&state()->fps,fps);
            logGame(game,"目标帧率",fps);
        }
    }
    ~Session() {
        if (state()) InterlockedExchange(&state()->active,0);
        if (adapter.joinable()) adapter.join();
    }
};
struct App {
    HWND window{};
    SettingsWindow settings{runLog};
    NOTIFYICONDATAW tray{};
    UINT taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    std::array<std::unique_ptr<Session>,games.size()> sessions;
    std::array<bool,games.size()> starting{};
    std::array<fs::path,games.size()> watched;
    fs::file_time_type configTime{};
    bool monitor=false;
    Language lang=Language::Chinese;
    const wchar_t* label(const wchar_t* zh,const wchar_t* en) const { return tr(lang,zh,en); }
    void addTray() {
        tray.cbSize=sizeof(tray); tray.hWnd=window; tray.uID=1;
        tray.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;
        tray.uCallbackMessage=trayMessage;
        tray.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(103));
        wcscpy_s(tray.szTip,L"HoYoFPSUnlocker");
        Shell_NotifyIconW(NIM_ADD,&tray);
    }
    void notify(const std::wstring& message) {
        auto info=tray; info.uFlags=NIF_INFO; info.dwInfoFlags=NIIF_INFO|NIIF_NOSOUND;
        wcscpy_s(info.szInfoTitle,L"HoYoFPSUnlocker");
        wcsncpy_s(info.szInfo,message.c_str(),_TRUNCATE);
        runLog.recordNotification(info.szInfoTitle,message);
        Shell_NotifyIconW(NIM_MODIFY,&info);
    }
    void edit() {
        runLog.write("打开设置窗口");
        monitor=true;
        reload();
        settings.show(window,configPath,openGame,configChanged);
    }
    void begin(Game g,Entry entry,Handle process) {
        const int i=int(g);
        auto session=std::make_unique<Session>();
        session->process=std::move(process);
        DWORD pid=GetProcessId(session->process.get());
        logGame(g,"会话开始，游戏进程 ID",pid);
        if (isRegistryGame(g)) {
            sessions[i]=std::move(session);
            return;
        }
        session->mapping.reset(CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Shared),mapName(pid).c_str()));
        if (!session->mapping) throw std::runtime_error("mapping");
        session->view.reset(MapViewOfFile(session->mapping.get(),FILE_MAP_READ|FILE_MAP_WRITE,0,0,sizeof(Shared)));
        if (!session->view) throw std::runtime_error("view");
        auto s=session.get();
        auto state=s->state();
        DWORD parent=GetCurrentProcessId();
        state->owner=parent; s->applyTarget(g,entry.fps); state->ready=0; InterlockedExchange(&state->active,1);
        bool needsAdmin=elevated(s->process.get()) && !elevated(GetCurrentProcess());
        s->adapter=std::thread([s,g,pid,parent,needsAdmin] {
            int result=4;
            try {
                if (needsAdmin) {
                    runLog.write("正在请求管理员权限",pid);
                    auto args=std::wstring(L"--session ")+key(g)+L" "+std::to_wstring(pid)+L" "+std::to_wstring(parent);
                    auto helper=execute(processPath(GetCurrentProcess()),args,L"runas");
                    DWORD code{};
                    if (helper && WaitForSingleObject(helper.get(),INFINITE)==WAIT_OBJECT_0 && GetExitCodeProcess(helper.get(),&code)) result=int(code);
                } else result=runAdapter(g,pid,parent);
            } catch (const std::system_error& e) { result=e.code().value()==ERROR_CANCELLED?7:2; }
            catch (...) {}
            logGame(g,"帧率组件返回",static_cast<unsigned long>(result));
            s->result.store(result);
        });
        sessions[i]=std::move(session);
    }
    void request(Game g,bool launch=true) {
        int i=int(g);
        const auto registryBased=isRegistryGame(g);
        if (registryBased && !launch) return;
        if (starting[i]) return;
        logGame(g,"收到启动或接管请求");
        starting[i]=true;
        struct Reset { bool& flag; ~Reset(){flag=false;} } reset{starting[i]};
        Entry entry;
        try { entry=Config::load(configPath).get(g); }
        catch (...) {
            if (launch) notify(regionTitle(g,lang)+label(L"的配置无效。请打开设置检查。",L": invalid configuration. Open Settings to check."));
            return;
        }
        if (!supportedInstallation(g,entry.path)) {
            logGame(g,"安装路径未通过验证");
            if (launch) notify(regionTitle(g,lang)+label(L"尚未配置。请打开设置选择游戏路径。",L": not configured. Open Settings to choose the game executable."));
            return;
        }
        auto& session=sessions[i];
        if (session && alive(session->process.get())) {
            if (registryBased) notify(regionTitle(g,lang)+label(L"正在运行。重启游戏后可应用新的帧率。",L" is running. Restart it to apply a new frame rate."));
            else session->applyTarget(g,entry.fps);
            return;
        }
        session.reset();
        auto process=findRunning(g,entry.path);
        if (registryBased) {
            if (process) {
                notify(regionTitle(g,lang)+label(L"正在运行。请先退出游戏，再从本工具启动。",L" is running. Close it and launch it from this app."));
                return;
            }
            DisplayTarget display;
            const auto fps=display.resolve(g,entry.fps,MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY),GetTickCount64());
            const auto title=regionTitle(g,lang);
            const auto message=title+L"\n\n"
                +label(L"将写入当前用户的游戏注册表，目标帧率为 ",L"Write to the current user's game registry settings. Target frame rate: ")
                +std::to_wstring(fps)+L" FPS"
                +label(L"\n\n是：应用并启动游戏。\n否：按游戏现有设置启动。\n取消：返回。",
                       L"\n\nYes: Apply and launch the game.\nNo: Launch with current game settings.\nCancel: Go back.");
            const auto dialog=settings.window();
            const auto answer=MessageBoxW(IsWindowVisible(dialog)?dialog:window,message.c_str(),
                label(L"确认修改注册表",L"Confirm registry change"),
                MB_YESNOCANCEL|MB_ICONWARNING|MB_DEFBUTTON3|MB_SETFOREGROUND);
            if ((answer!=IDYES && answer!=IDNO) || !IsWindow(window)) return;
            if (findRunning(g,entry.path)) {
                notify(title+label(L"正在运行。请先退出游戏，再从本工具启动。",L" is running. Close it and launch it from this app."));
                return;
            }
            if (answer==IDYES) {
                const auto outcome=setRegistryFps(g,fps);
                if (outcome==GraphicsResult::Applied) logGame(g,"已写入画质设置帧率",fps);
                else {
                    logGame(g,"画质设置不可用",static_cast<unsigned long>(outcome));
                    if (outcome==GraphicsResult::MissingSettings)
                        notify(title+label(L"尚未生成画质设置。请在游戏内保存一次画质设置，退出后再从本工具启动。",
                            L": graphics settings are missing. Save graphics settings in the game, exit, then launch again from this app."));
                    else notify(title+label(L"的画质设置格式无法识别，本次沿用游戏的帧率设置。",
                        L": graphics settings format is unrecognized. The game will use its current frame rate settings."));
                }
            }
        }
        if (!process && launch) {
            logGame(g,"正在启动游戏");
            process=execute(entry.path);
        }
        if (!process) return;
        if (!same(processPath(process.get()).wstring(),entry.path.wstring())) {
            notify(regionTitle(g,lang)+label(L"的进程路径无法验证，已停止调整帧率。",
                L": process path could not be verified. Frame rate adjustment was stopped."));
            return;
        }
        begin(g,entry,std::move(process));
    }
    bool refreshWatch(const fs::path& file=configPath,HKEY installs=HKEY_CURRENT_USER) {
        watched={};
        try {
            auto cfg=Config::load(file);
            lang=cfg.language();
            for (auto g:games) {
                try {
                    auto entry=cfg.get(g);
                    if (supportedInstallation(g,entry.path,installs)) {
                        watched[int(g)]=entry.path;
                        if (sessions[int(g)]) sessions[int(g)]->applyTarget(g,entry.fps);
                    }
                } catch (...) { continue; }
            }
        } catch (...) { return false; }
        return std::ranges::any_of(watched,[](const auto& path){ return !path.empty(); });
    }
    void reload() {
        std::error_code error;
        configTime=fs::last_write_time(configPath,error);
        refreshWatch();
    }
    void poll() {
        bool ended=false;
        std::error_code ec;
        auto changed=fs::last_write_time(configPath,ec);
        if (!ec && changed!=configTime) { configTime=changed; refreshWatch(); }
        for (auto g:games) {
            int i=int(g);
            auto& session=sessions[i];
            if (session && !alive(session->process.get())) {
                DWORD code{};
                if (GetExitCodeProcess(session->process.get(),&code))
                    logGame(g,"游戏进程退出码",code);
                else runLog.write("无法读取游戏退出码",GetLastError());
                session.reset(); ended=true;
            }
            if (session && session->state() && !session->configuredFps && !session->reported) session->applyTarget(g,0);
            if (session && session->result.load() && !session->reported) {
                const int error=session->result.load();
                const wchar_t* why=label(L"无法调整帧率，请检查游戏版本和运行日志。",L"Could not adjust FPS. Check the game version and run log.");
                if (error==2) why=label(L"无法访问游戏进程。",L"Could not access the game process.");
                if (error==3) why=label(L"当前游戏版本的帧率位置未匹配。",L"The FPS setting could not be found in this game version.");
                if (error==5) why=label(L"等待游戏窗口超时。",L"Timed out waiting for the game window.");
                if (error==6) why=label(L"游戏 DLL 缺失或加载失败。",L"The FPS component is missing or could not load.");
                if (error==7) why=label(L"帧率调整的提权请求已取消。",L"The elevation request was canceled.");
                notify(regionTitle(g,lang)+L"\n"+why);
                session->reported=true;
            }
            if (monitor && !session && !isRegistryGame(g) && !watched[i].empty() && findRunning(g,watched[i])) request(g,false);
        }
        if (ended && !monitor && std::ranges::none_of(sessions,[](const auto& s){ return bool(s); }))
            DestroyWindow(window);
    }
    HMENU makeMenu() const {
        HMENU menu=CreatePopupMenu();
        if (!menu) return nullptr;
        for (auto game:games) {
            if (watched[size_t(game)].empty()) continue;
            std::wstring name=label(L"打开",L"Launch ");
            name+=clientTitle(game);
            AppendMenuW(menu,MF_STRING,openGame+static_cast<UINT>(game),name.c_str());
        }
        AppendMenuW(menu,MF_STRING,editConfig,label(L"设置",L"Settings"));
        AppendMenuW(menu,MF_STRING,exitTool,label(L"退出",L"Exit"));
        return menu;
    }
    void menu() {
        HMENU menu=makeMenu();
        if (!menu) return;
        POINT cursor{}; GetCursorPos(&cursor); SetForegroundWindow(window);
        auto cmd=TrackPopupMenuEx(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,cursor.x,cursor.y,window,nullptr);
        DestroyMenu(menu); PostMessageW(window,WM_NULL,0,0);
        if (cmd) PostMessageW(window,WM_COMMAND,cmd,0);
    }
    LRESULT dispatch(UINT msg,WPARAM wp,LPARAM lp) {
        if (msg==taskbarCreated) { addTray(); return 0; }
        switch (msg) {
        case trayMessage:
            if (lp==WM_RBUTTONUP) menu();
            return 0;
        case requestMessage:
            if (wp==0) monitor=true;
            else if (wp>=openGame && wp<openGame+games.size())
                PostMessageW(window,WM_COMMAND,wp,0);
            return 1;
        case configChanged: reload(); return 0;
        case WM_COMMAND:
            if (auto command=LOWORD(wp); command>=openGame && command<openGame+games.size())
                request(games[command-openGame]);
            else if (command==editConfig) edit();
            else if (command==exitTool) DestroyWindow(window);
            return 0;
        case WM_TIMER: poll(); return 0;
        case WM_DESTROY: runLog.write("托盘正在关闭"); Shell_NotifyIconW(NIM_DELETE,&tray); PostQuitMessage(0); return 0;
        }
        return DefWindowProcW(window,msg,wp,lp);
    }
    static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
        auto self=reinterpret_cast<App*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if (msg==WM_NCCREATE) {
            self=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            self->window=h; SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
        }
        if (!self) return DefWindowProcW(h,msg,wp,lp);
        try { return self->dispatch(msg,wp,lp); }
        catch (const std::system_error& e) {
            runLog.write(e.what(),static_cast<unsigned long>(e.code().value()));
        } catch (const winrt::hresult_error& e) {
            runLog.write("托盘操作失败，Windows 错误码",static_cast<unsigned long>(e.code().value));
        } catch (const std::exception& e) {
            runLog.write(e.what());
        } catch (...) {
            runLog.write("托盘发生未知错误");
        }
        self->notify(self->label(L"操作失败，请检查游戏路径、文件权限和配置。",
            L"Operation failed. Check the game path, file permissions and settings."));
        return 0;
    }
    void init() {
        WNDCLASSW wc{}; wc.hInstance=GetModuleHandleW(nullptr); wc.lpfnWndProc=proc; wc.lpszClassName=windowClass;
        RegisterClassW(&wc);
        if (!CreateWindowExW(WS_EX_TOOLWINDOW,wc.lpszClassName,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,wc.hInstance,this))
            throw std::runtime_error("window");
        ChangeWindowMessageFilterEx(window,requestMessage,MSGFLT_ALLOW,nullptr);
        addTray(); SetTimer(window,1,1000,nullptr);
    }
};
int runApplication() {
    try {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        int count{};
        auto raw=CommandLineToArgvW(GetCommandLineW(),&count);
        if (!raw) return 1;
        std::vector<std::wstring> args(raw+1,raw+count); LocalFree(raw);
        if (args.size()==4 && args[0]==L"--session") {
            for (auto g:games)
                if (!isRegistryGame(g) && args[1]==key(g))
                    return runAdapter(g,std::stoul(args[2]),std::stoul(args[3]));
            return 1;
        }
        runLog.open(baseDir()/L"log");
        SetUnhandledExceptionFilter(recordUnhandledException);
        runLog.write("程序启动，进程 ID",GetCurrentProcessId());
        if (args.size()==1 && same(args.front(),L"--configure-all")) return configureAllGames();
        UINT command=0;
        if (!args.empty()) {
            if (args.size()!=1) return 1;
            auto game=std::ranges::find_if(games,[&](Game g){ return same(args[0],std::wstring(L"-")+key(g)); });
            if (game==games.end()) return 1;
            command=openGame+static_cast<UINT>(*game);
        }
        Handle singleton(CreateMutexW(nullptr,TRUE,L"Local\\HoYoFPSUnlocker.8cebf48d.Owner.v1"));
        if (!singleton || GetLastError()==ERROR_ALREADY_EXISTS) {
            bool acquired=false;
            for (int i=0;i<100;++i) {
                auto other=FindWindowW(windowClass,nullptr);
                if (other && PostMessageW(other,requestMessage,command,0)) return 0;
                if (singleton) {
                    auto wait=WaitForSingleObject(singleton.get(),50);
                    if (wait==WAIT_OBJECT_0 || wait==WAIT_ABANDONED) { acquired=true; break; }
                }
                if (!singleton) Sleep(50);
            }
            if (!acquired) return 2;
        }
        App app; app.init();
        app.monitor=command==0;
        if (!fs::exists(configPath)) Config::update(configPath,[](Config&){ return false; });
        app.reload();
        if (command) PostMessageW(app.window,WM_COMMAND,command,0);
        MSG msg{};
        while (GetMessageW(&msg,nullptr,0,0)>0) {
            if (app.settings.handle(msg)) continue;
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
        return 0;
    } catch (const winrt::hresult_error& e) {
        runLog.write("程序启动失败，Windows 错误码",static_cast<unsigned long>(e.code().value));
    } catch (const std::system_error& e) {
        runLog.write(e.what(),static_cast<unsigned long>(e.code().value()));
    } catch (const std::exception& e) {
        runLog.write(e.what());
    } catch (...) {
        runLog.write("程序启动时发生未知错误");
    }
    return 1;
}
}

int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const int result=runApplication();
    runLog.write("程序退出，退出码",static_cast<unsigned long>(result));
    return result;
}
