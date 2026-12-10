#include "config.h"
#include "session.h"
#include "display.h"
#include "log.h"
#include <atomic>
#include <thread>
#include <vector>
#include <optional>
#include <cwchar>

namespace {
constexpr wchar_t windowClass[]=L"HoYoFPSUnlocker.8cebf48d.Tray.v1";
constexpr UINT trayMessage=WM_APP+1, requestMessage=WM_APP+2;
constexpr UINT openGenshin=101,openPetit=102,editConfig=103,exitTool=104;
const fs::path configPath=baseDir()/L"Config.json";
RunLog runLog;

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
        HMONITOR monitor{};
        if (!configured) {
            auto window=gameWindow(GetProcessId(process.get()));
            monitor=window ? MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST) : display.lastMonitor;
            if (!monitor) monitor=MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY);
        }
        auto fps=display.resolve(game,configured,monitor,GetTickCount64());
        if (state()->fps!=fps) {
            InterlockedExchange(&state()->fps,fps);
            runLog.write(game==Game::Genshin?"原神目标帧率":"星布谷地目标帧率",fps);
        }
    }
    ~Session() {
        if (state()) InterlockedExchange(&state()->active,0);
        if (adapter.joinable()) adapter.join();
    }
};
struct App {
    HWND window{};
    NOTIFYICONDATAW tray{};
    UINT taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    std::array<std::unique_ptr<Session>,2> sessions;
    std::array<bool,2> starting{};
    std::array<fs::path,2> watched;
    fs::file_time_type configTime{};
    bool monitor=false;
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
        runLog.write("打开配置");
        if (!fs::exists(configPath)) Config::blank().save(configPath);
        if (reinterpret_cast<INT_PTR>(ShellExecuteW(window,L"open",configPath.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
            notify(L"无法打开 Config.json，请在程序目录中手动打开。");
    }
    void begin(Game g,Entry entry,Handle process) {
        const int i=int(g);
        auto session=std::make_unique<Session>();
        session->process=std::move(process);
        DWORD pid=GetProcessId(session->process.get());
        runLog.write(g==Game::Genshin?"原神会话开始，游戏进程 ID":"星布谷地会话开始，游戏进程 ID",pid);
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
            runLog.write(g==Game::Genshin?"原神帧率组件返回":"星布谷地帧率组件返回",
                static_cast<unsigned long>(result));
            s->result.store(result);
        });
        sessions[i]=std::move(session);
    }
    void request(Game g,bool launch=true) {
        int i=int(g);
        if (starting[i]) return;
        runLog.write(g==Game::Genshin?"收到原神启动或接管请求":"收到星布谷地启动或接管请求");
        starting[i]=true;
        struct Reset { bool& flag; ~Reset(){flag=false;} } reset{starting[i]};
        Entry entry;
        try { entry=Config::load(configPath).get(g); }
        catch (...) { if (launch) notify(std::wstring(title(g))+L"的配置无效。请在托盘菜单中选择“编辑配置”。"); return; }
        if (!supportedInstallation(g,entry.path)) {
            runLog.write("配置的路径无效，或无法确认是国服客户端");
            if (launch) notify(std::wstring(title(g))+L"国服尚未配置。请运行对应的快速配置脚本，或在托盘菜单中选择“编辑配置”。");
            return;
        }
        auto& session=sessions[i];
        if (session && alive(session->process.get())) {
            session->applyTarget(g,entry.fps);
            return;
        }
        session.reset();
        auto process=findRunning(g,entry.path);
        if (!process && launch) {
            runLog.write("正在启动游戏");
            process=execute(entry.path);
        }
        if (!process) return;
        if (!same(processPath(process.get()).wstring(),entry.path.wstring())) {
            notify(std::wstring(title(g))+L"进程路径无法验证，已停止调整帧率。"); return;
        }
        begin(g,entry,std::move(process));
    }
    bool refreshWatch(const fs::path& file=configPath,HKEY installs=HKEY_CURRENT_USER) {
        watched={};
        try {
            auto cfg=Config::load(file);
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
    void direct() {
        if (!fs::exists(configPath)) Config::blank().save(configPath);
        monitor=true;
        configTime=fs::last_write_time(configPath);
        if (!refreshWatch()) edit();
    }
    void poll() {
        bool ended=false;
        if (monitor) {
            std::error_code ec;
            auto changed=fs::last_write_time(configPath,ec);
            if (!ec && changed!=configTime) { configTime=changed; refreshWatch(); }
        }
        for (auto g:games) {
            int i=int(g);
            auto& session=sessions[i];
            if (session && !alive(session->process.get())) {
                DWORD code{};
                if (GetExitCodeProcess(session->process.get(),&code))
                    runLog.write(g==Game::Genshin?"原神退出，游戏进程退出码":"星布谷地退出，游戏进程退出码",code);
                else runLog.write("无法读取游戏退出码",GetLastError());
                session.reset(); ended=true;
            }
            if (session && !session->configuredFps && !session->reported) session->applyTarget(g,0);
            if (session && session->result.load() && !session->reported) {
                const int error=session->result.load();
                const wchar_t* why=L"无法调整帧率，请检查游戏版本和运行日志。";
                if (error==2) why=L"无法访问游戏进程。";
                if (error==3) why=L"当前游戏版本的帧率位置未匹配。";
                if (error==5) why=L"等待游戏窗口超时。";
                if (error==6) why=L"游戏 DLL 缺失或加载失败。";
                if (error==7) why=L"帧率调整的提权请求已取消。";
                notify(std::wstring(title(g))+L": "+why);
                session->reported=true;
            }
            if (monitor && !session && !watched[i].empty() && findRunning(g,watched[i])) request(g,false);
        }
        if (ended && !monitor && !sessions[0] && !sessions[1]) DestroyWindow(window);
    }
    static HMENU makeMenu() {
        HMENU menu=CreatePopupMenu();
        if (!menu) return nullptr;
        AppendMenuW(menu,MF_STRING,openGenshin,L"打开原神");
        AppendMenuW(menu,MF_STRING,openPetit,L"打开星布谷地");
        AppendMenuW(menu,MF_STRING,editConfig,L"编辑配置");
        AppendMenuW(menu,MF_STRING,exitTool,L"退出");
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
            if (wp==openGenshin || wp==openPetit) PostMessageW(window,WM_COMMAND,wp,0);
            return 1;
        case WM_COMMAND:
            switch (LOWORD(wp)) {
            case openGenshin: request(Game::Genshin); break;
            case openPetit: request(Game::Petit); break;
            case editConfig: edit(); break;
            case exitTool: DestroyWindow(window); break;
            }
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
        self->notify(L"操作失败，请检查游戏路径、文件权限和配置。");
        return 0;
    }
    void init(bool feedback=false) {
        WNDCLASSW wc{}; wc.hInstance=GetModuleHandleW(nullptr); wc.lpfnWndProc=proc; wc.lpszClassName=windowClass;
        if (feedback) wc.lpszClassName=L"HoYoFPSUnlocker.ConfigureFeedback.v1";
        RegisterClassW(&wc);
        if (!CreateWindowExW(WS_EX_TOOLWINDOW,wc.lpszClassName,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,wc.hInstance,this))
            throw std::runtime_error("window");
        ChangeWindowMessageFilterEx(window,requestMessage,MSGFLT_ALLOW,nullptr);
        addTray(); SetTimer(window,1,1000,nullptr);
    }
};
void configureAt(const fs::path& file,const fs::path& desktop,const fs::path& exe,HKEY installs,Game game) {
    const auto started=GetTickCount64();
    auto cfg=fs::exists(file)?Config::load(file,true):Config::blank();
    bool changed=cfg.fillMissing(game) || !fs::exists(file);
    auto entry=cfg.get(game);
    if (!supportedInstallation(game,entry.path,installs)) {
        entry.path=discover(game,installs);
        if (!entry.path.empty()) {
            cfg.root.GetNamedObject(key(game)).SetNamedValue(L"path",json::JsonValue::CreateStringValue(entry.path.wstring()));
            changed=true;
        }
    }
    if (changed) cfg.save(file);
    if (!entry.path.empty()) {
        const auto linkStarted=GetTickCount64();
        runLog.write("快速配置：路径与配置处理耗时（毫秒）",static_cast<unsigned long>(linkStarted-started));
        shortcut(desktop,exe,game,entry.path);
        runLog.write("快速配置：快捷方式写入与通知耗时（毫秒）",static_cast<unsigned long>(GetTickCount64()-linkStarted));
    } else runLog.write("快速配置未找到国服安装位置");
}
void configure(Game game) {
    Handle lock(CreateMutexW(nullptr,FALSE,L"Local\\HoYoFPSUnlocker.Config.8cebf48d"));
    auto wait=lock?WaitForSingleObject(lock.get(),5000):WAIT_FAILED;
    if (wait!=WAIT_OBJECT_0 && wait!=WAIT_ABANDONED) throw std::runtime_error("config busy");
    PWSTR raw{}; winrt::check_hresult(SHGetKnownFolderPath(FOLDERID_Desktop,0,nullptr,&raw));
    fs::path desktop(raw); CoTaskMemFree(raw);
    configureAt(configPath,desktop,processPath(GetCurrentProcess()),HKEY_CURRENT_USER,game);
    ReleaseMutex(lock.get());
}
int runApplication() {
    try {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        int count{};
        auto raw=CommandLineToArgvW(GetCommandLineW(),&count);
        if (!raw) return 1;
        std::vector<std::wstring> args(raw+1,raw+count); LocalFree(raw);
        if (args.size()==4 && args[0]==L"--session") {
            for (auto g:games) if (args[1]==key(g)) return runAdapter(g,std::stoul(args[2]),std::stoul(args[3]));
            return 1;
        }
        const bool quickSetup=args.size()==2 && args[0]==L"--configure";
        if (quickSetup) SetPriorityClass(GetCurrentProcess(),PROCESS_MODE_BACKGROUND_BEGIN);
        runLog.open(baseDir()/L"log");
        SetUnhandledExceptionFilter(recordUnhandledException);
        runLog.write("程序启动，进程 ID",GetCurrentProcessId());
        if (quickSetup) {
            try {
                for (auto game:games) if (same(args[1],key(game))) { configure(game); return 0; }
                return 1;
            }
            catch (...) {
                runLog.write("快速配置失败");
                App feedback; feedback.init(true); feedback.notify(L"快速配置失败，请检查 Config.json 和目录权限。");
                Sleep(3500); DestroyWindow(feedback.window); return 2;
            }
        }
        UINT command{};
        if (!args.empty()) {
            if (args.size()!=1) return 1;
            if (same(args[0],L"-genshinImpact")) command=openGenshin;
            else if (same(args[0],L"-petitplanet")) command=openPetit;
            else return 1;
        }
        Handle singleton(CreateMutexW(nullptr,TRUE,L"Local\\HoYoFPSUnlocker.8cebf48d.Owner.v1"));
        if (!singleton || GetLastError()==ERROR_ALREADY_EXISTS) {
            if (!command) return 0;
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
        if (!fs::exists(configPath)) Config::blank().save(configPath);
        if (command) PostMessageW(app.window,WM_COMMAND,command,0); else app.direct();
        MSG msg{};
        while (GetMessageW(&msg,nullptr,0,0)>0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        return 0;
    } catch (const winrt::hresult_error& e) {
        runLog.write("程序启动失败，Windows 错误码",static_cast<unsigned long>(e.code().value));
    } catch (const std::exception& e) {
        runLog.write(e.what());
    } catch (...) {
        runLog.write("程序启动时发生未知错误");
    }
    return 1;
}
}

int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int) {
    const int result=runApplication();
    runLog.write("程序退出，退出码",static_cast<unsigned long>(result));
    return result;
}
