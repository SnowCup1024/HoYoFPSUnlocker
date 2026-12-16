#include "tray.h"
#include "notifications.h"
#include "bettergi.h"
#include "session.h"
#include "../core/shortcuts.h"
#include "../fps/display.h"
#include "../ui/settings.h"
#include <atomic>
#include <thread>
#include <vector>
#include <optional>
#include <cwchar>

namespace {
constexpr wchar_t windowClass[]=L"HoYoFPSUnlocker.8cebf48d.Tray.v1";
const fs::path configPath=baseDir()/L"Config.json";
RunLog runLog;

void logGame(Game game,const char* message,unsigned long code=0) noexcept {
    try {
        auto line=winrt::to_string(key(game))+" "+message;
        runLog.write(line.c_str(),code);
    } catch (...) { runLog.write(message,code); }
}

int configureAllGames() {
    std::array<std::optional<Entry>,games.size()> entries;
    Config::update(configPath,[&](Config& config) {
        bool changed=false;
        for (auto game:Config::profileOrder) {
            if (isRegistryGame(game)) continue;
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
        runLog.write("未检测到已安装的原神或星布谷地");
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
    Entry initial;
    CaptureCheck capture;
    bool skipped=false,shown=false;
    ULONGLONG settingsNotice=0;
    ULONGLONG timeout=GetTickCount64()+180000;
    Shared* state() const { return static_cast<Shared*>(view.get()); }
    ~Session() {
        if (state()) InterlockedExchange(&state()->active,0);
        if (adapter.joinable()) adapter.join();
    }
};
struct App {
    HWND window{};
    SettingsWindow settings{runLog,configureAllGames};
    NOTIFYICONDATAW tray{};
    UINT taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    std::array<std::unique_ptr<Session>,games.size()> sessions;
    std::array<bool,games.size()> starting{};
    TrayModel model;
    fs::file_time_type configTime{};
    bool monitor=false;
    const wchar_t* label(const wchar_t* zh,const wchar_t* en) const { return model.label(zh,en); }
    void updateTip(bool publish=true) {
        std::wstring tip=unlockerAppId;
        for (auto g:{Game::Genshin,Game::GenshinGlobal}) {
            auto& session=sessions[size_t(g)];
            if (session && session->capture.warned)
                tip+=L"\n"+std::wstring(clientTitle(g))+label(L"：检测到 BetterGI，本次帧率不变。",
                    L": BetterGI detected. FPS unchanged.");
        }
        if (tip==tray.szTip) return;
        wcsncpy_s(tray.szTip,tip.c_str(),_TRUNCATE);
        if (publish) {
            auto update=tray;
            update.uFlags=NIF_TIP;
            Shell_NotifyIconW(NIM_MODIFY,&update);
        }
    }
    void addTray() {
        tray.cbSize=sizeof(tray); tray.hWnd=window; tray.uID=1;
        tray.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;
        tray.uCallbackMessage=trayMessage;
        tray.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(103));
        updateTip(false);
        Shell_NotifyIconW(NIM_ADD,&tray);
    }
    void notify(const std::wstring& message) {
        auto info=makeNotification(tray,message);
        runLog.recordNotification(info.szInfoTitle,message);
        if (Shell_NotifyIconW(NIM_MODIFY,&info)) runLog.write("Windows 通知已提交");
        else runLog.write("Windows 通知提交失败");
    }
    void edit() {
        runLog.write("打开设置窗口");
        monitor=true;
        reload();
        settings.show(window,configPath,openGame,configChanged);
    }
    void startAdapter(Game g,Session* s,int fps) {
        DWORD pid=GetProcessId(s->process.get());
        logGame(g,"会话开始，游戏进程 ID",pid);
        s->mapping.reset(CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Shared),mapName(pid).c_str()));
        if (!s->mapping || GetLastError()==ERROR_ALREADY_EXISTS) throw std::runtime_error("mapping");
        s->view.reset(MapViewOfFile(s->mapping.get(),FILE_MAP_READ|FILE_MAP_WRITE,0,0,sizeof(Shared)));
        if (!s->view) throw std::runtime_error("view");
        auto state=s->state();
        DWORD parent=GetCurrentProcessId();
        state->owner=parent;
        state->fps=fps;
        logGame(g,"目标帧率",fps);
        state->ready=0;
        InterlockedExchange(&state->active,1);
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
    }
    void tickGame(Game g,Session& session) {
        if (session.settingsNotice && GetTickCount64()>=session.settingsNotice) {
            session.settingsNotice=0;
            nextLaunch(g);
        }
        if (session.skipped || session.reported || session.result.load()) return;
        const bool check=info(g).series==Series::Genshin && session.initial.betterGI;
        if (auto state=session.state()) {
            if (state->ready==1 && session.capture.compatible && !session.shown) {
                settings.setCompatibilityActive(g,true);
                session.shown=true;
            }
            if (check && state->ready==1 && state->fps>60 && !session.capture.warned &&
                session.capture.warnOnce(state->fps,betterGiMask(gameWindow(GetProcessId(session.process.get()))))) {
                updateTip();
                notify(regionTitle(g,model.lang)+label(
                    L"：检测到 BetterGI 截图器，本次帧率不变。下次启动游戏时检测到截图器将使用 60 FPS。",
                    L": BetterGI capture detected. FPS is unchanged. Restart with capture active to use 60 FPS."));
            }
            return;
        }
        const auto now=GetTickCount64();
        auto hwnd=gameWindow(GetProcessId(session.process.get()));
        if (!hwnd) {
            if (now>=session.timeout) session.result.store(5);
            return;
        }
        if (check && !session.capture.ready(now,betterGiRunning(),betterGiMask(hwnd))) return;
        const int configured=session.capture.compatible ? 60 : session.initial.fps;
        const int hz=configured ? 0 : monitorHz(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST));
        try { startAdapter(g,&session,launchFps(configured,hz)); }
        catch (...) { session.result.store(4); }
    }
    void nextLaunch(Game g) {
        notify(regionTitle(g,model.lang)+label(L"正在运行，设置将在下次启动游戏时生效。",
            L" is running. Settings will take effect on the next game launch."));
    }
    static bool recentLaunch(FILETIME created) {
        FILETIME now{};
        GetSystemTimeAsFileTime(&now);
        auto ticks=[](FILETIME t){ return (ULONGLONG(t.dwHighDateTime)<<32)|t.dwLowDateTime; };
        return ticks(now)-ticks(created)<=100000000ULL;
    }
    void request(Game g,bool launch=true) {
        int i=int(g);
        if (isRegistryGame(g)) return;
        if (starting[i]) return;
        logGame(g,"收到启动或接管请求");
        starting[i]=true;
        struct Reset { bool& flag; ~Reset(){flag=false;} } reset{starting[i]};
        Entry entry;
        try { entry=Config::load(configPath).get(g); }
        catch (...) {
            if (launch) notify(regionTitle(g,model.lang)+label(L"的配置无效。请打开设置检查。",L": invalid configuration. Open Settings to check."));
            return;
        }
        if (!supportedInstallation(g,entry.path)) {
            logGame(g,"安装路径未通过验证");
            if (launch) notify(regionTitle(g,model.lang)+label(L"尚未配置。请打开设置选择游戏路径。",L": not configured. Open Settings to choose the game executable."));
            return;
        }
        auto& session=sessions[i];
        if (session && alive(session->process.get())) {
            if (launch) nextLaunch(g);
            return;
        }
        if (session) settings.setCompatibilityActive(g,false);
        session.reset();
        updateTip();
        auto process=findRunning(g,entry.path);
        const bool launchedHere=!process && launch;
        if (launchedHere) {
            logGame(g,"正在启动游戏");
            process=execute(entry.path);
        }
        if (!process) return;
        if (!same(processPath(process.get()).wstring(),entry.path.wstring())) {
            notify(regionTitle(g,model.lang)+label(L"的进程路径无法验证，已停止调整帧率。",
                L": process path could not be verified. Frame rate adjustment was stopped."));
            return;
        }
        // Never attach to a game that was already running when this tool started,
        // or one discovered late after a rescan or a path change.
        FILETIME created{},self{},exitTime{},kernel{},user{};
        const bool recent=launchedHere || (GetProcessTimes(process.get(),&created,&exitTime,&kernel,&user) &&
            GetProcessTimes(GetCurrentProcess(),&self,&exitTime,&kernel,&user) &&
            CompareFileTime(&created,&self)>=0 && recentLaunch(created));
        session=std::make_unique<Session>();
        session->process=std::move(process);
        session->initial=entry;
        session->skipped=!recent;
        if (!recent) nextLaunch(g);
        else tickGame(g,*session);
    }
    void refreshWatch() {
        auto previous=model;
        if (!model.load(configPath,HKEY_CURRENT_USER)) return;
        if (previous.lang!=model.lang) updateTip();
        for (auto game:games) {
            const auto& entry=model.entries[size_t(game)];
            auto& session=sessions[size_t(game)];
            const auto& old=previous.entries[size_t(game)];
            if (session && alive(session->process.get()) && !entry.path.empty() &&
                (entry.fps!=old.fps || entry.betterGI!=old.betterGI || entry.path!=old.path))
                session->settingsNotice=GetTickCount64()+650;
        }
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
                settings.setCompatibilityActive(g,false);
                session.reset(); ended=true;
                updateTip();
            }
            if (session) tickGame(g,*session);
            if (session && session->result.load() && !session->reported) {
                const int error=session->result.load();
                const wchar_t* why=label(L"无法调整帧率，请检查游戏版本和运行日志。",L"Could not adjust FPS. Check the game version and run log.");
                if (error==2) why=label(L"无法访问游戏进程。",L"Could not access the game process.");
                if (error==3) why=label(L"当前游戏版本的帧率位置未匹配。",L"The FPS setting could not be found in this game version.");
                if (error==5) why=label(L"等待游戏窗口超时。",L"Timed out waiting for the game window.");
                if (error==6) why=label(L"游戏 DLL 缺失或加载失败。",L"The FPS component is missing or could not load.");
                if (error==7) why=label(L"帧率调整的提权请求已取消。",L"The elevation request was canceled.");
                notify(regionTitle(g,model.lang)+L"\n"+why);
                session->reported=true;
            }
            if (monitor && !session && !model.entries[i].path.empty() && findRunning(g,model.entries[i].path)) request(g,false);
        }
        if (ended && !monitor && std::ranges::none_of(sessions,[](const auto& s){ return bool(s); }))
            DestroyWindow(window);
    }
    void menu() {
        HMENU menu=model.makeMenu();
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
            else if (lp==NIN_BALLOONSHOW) runLog.write("收到 Windows 通知显示回调");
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
        if (args.size()==1 && same(args.front(),L"-test.debug")) {
            SettingsWindow preview(runLog);
            preview.showPreview();
            MSG msg{};
            while (GetMessageW(&msg,nullptr,0,0)>0) {
                if (preview.handle(msg)) continue;
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            return 0;
        }
        runLog.open(baseDir()/L"log");
        SetUnhandledExceptionFilter(recordUnhandledException);
        runLog.write("程序启动，进程 ID",GetCurrentProcessId());
        if (args.size()==1 && same(args.front(),L"--configure-all")) {
            SetPriorityClass(GetCurrentProcess(),PROCESS_MODE_BACKGROUND_BEGIN);
            return configureAllGames();
        }
        const auto appIdResult=SetCurrentProcessExplicitAppUserModelID(unlockerAppId);
        if (FAILED(appIdResult)) runLog.write("无法设置进程任务栏标识",appIdResult);
        UINT command=0;
        if (!args.empty()) {
            if (args.size()!=1) return 1;
            auto game=std::ranges::find_if(games,[&](Game g){ return same(args[0],std::wstring(L"-")+key(g)); });
            if (game==games.end() || isRegistryGame(*game)) return 1;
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
        try {
            if (!registerSender(HKEY_CURRENT_USER,baseDir()/L"log"/L"notification.png"))
                runLog.write("通知名称或图标注册失败");
        } catch (...) { runLog.write("通知发送方注册失败"); }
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
