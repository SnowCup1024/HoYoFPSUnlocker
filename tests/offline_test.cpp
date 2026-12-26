#include "../src/app/tray.h"
#include "../src/app/notifications.h"
#include "../src/app/bettergi.h"
#include "../src/app/session.h"
#include "../src/core/shortcuts.h"
#include "../src/fps/display.h"
#include "../src/ui/settings.h"
#include <iostream>
#include <source_location>

const char* currentGroup="Initialization";

void group(const char* name) {
    currentGroup=name;
    std::cout<<"[TEST] "<<name<<std::endl;
}

void check(bool ok,const std::string& what,std::source_location where=std::source_location::current()) {
    if (!ok) throw std::runtime_error(what+" (offline_test.cpp:"+std::to_string(where.line())+")");
}
void installFixture(HKEY hive,const wchar_t* branch,const fs::path& exe) {
    fs::create_directories(exe.parent_path()/(exe.stem().wstring()+L"_Data"));
    std::ofstream(exe,std::ios::binary)<<"not executable";
    auto path=exe.parent_path().wstring();
    auto status=RegSetKeyValueW(hive,branch,L"GameInstallPath",REG_SZ,path.c_str(),DWORD((path.size()+1)*sizeof(wchar_t)));
    if (status) throw std::system_error(int(status),std::system_category(),"fixture");
}
void verifyLink(const fs::path& path,Game game,const fs::path& tool,const fs::path& image) {
    Microsoft::WRL::ComPtr<IShellLinkW> link;
    winrt::check_hresult(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)));
    Microsoft::WRL::ComPtr<IPersistFile> file; winrt::check_hresult(link.As(&file));
    winrt::check_hresult(file->Load(path.c_str(),STGM_READ));
    wchar_t value[32768]{}; int index{};
    winrt::check_hresult(link->GetPath(value,32768,nullptr,SLGP_RAWPATH));
    check(same(value,tool.wstring()),"shortcut target");
    winrt::check_hresult(link->GetArguments(value,32768));
    check(same(value,std::wstring(L"-")+key(game)),"shortcut game argument");
    winrt::check_hresult(link->GetIconLocation(value,32768,&index));
    check(same(value,image.wstring()) && index==0,"game icon reference");
    winrt::check_hresult(link->GetWorkingDirectory(value,32768));
    check(same(value,tool.parent_path().wstring()),"shortcut working directory");
}
int wmain(int argc,wchar_t** argv) {
    try {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        if (argc==2 && std::wstring_view(argv[1])==L"--display") {
            auto hz=monitorHz(MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY));
            std::cout<<"Windows primary display: "<<hz<<" Hz"<<std::endl;
            return hz>0 ? 0 : 1;
        }
        group("Adapter errors during game shutdown");
        // A manual-reset timer models a process handle that stays signaled after exit.
        Handle exiting(CreateWaitableTimerW(nullptr,TRUE,nullptr));
        LARGE_INTEGER due{};
        due.QuadPart=-50*10000LL;
        check(exiting && SetWaitableTimer(exiting.get(),&due,0,nullptr,nullptr,FALSE),"schedule simulated exit");
        check(adapterResultAfterExitCheck(exiting.get(),4)==0,"exit during maintenance failure");
        check(adapterResultAfterExitCheck(exiting.get(),3)==0,"exit before startup error");
        check(adapterResultAfterExitCheck(GetCurrentProcess(),4)==4,"preserve error while game remains running");
        check(adapterResultAfterExitCheck(GetCurrentProcess(),0)==0,"preserve success");
        group("Shared FPS timer");
        {
            const auto pid=GetCurrentProcessId();
            Handle source(CreateEventW(nullptr,FALSE,FALSE,tickName(pid).c_str()));
            auto tick=openFpsTick(pid);
            Handle owner(CreateEventW(nullptr,TRUE,FALSE,nullptr));
            Handle game(CreateEventW(nullptr,TRUE,FALSE,nullptr));
            check(source && tick && owner && game,"create isolated session events");
            check(SetEvent(source.get()) && SetEvent(source.get()) && waitFpsTick(owner.get(),tick.get())
                  && WaitForSingleObject(tick.get(),0)==WAIT_TIMEOUT,"merge queued ticks");
            check(SetEvent(source.get()) && waitFpsTick(owner.get(),tick.get(),game.get()),"next Petit check");
            check(SetEvent(game.get()) && SetEvent(source.get()) && !waitFpsTick(owner.get(),tick.get(),game.get()),
                  "game exit takes priority over pending tick");
            check(SetEvent(owner.get()) && !waitFpsTick(owner.get(),tick.get()),"stop when controller exits");
        }
        group("Launch FPS and BetterGI");
        check(roundedHz({60000,1001})==60 && roundedHz({239760,1000})==240 &&
              roundedHz({1,0})==0,"round fractional refresh rates and reject unavailable values");
        check(launchFps(0,0)==60 && launchFps(0,144)==144 && launchFps(0,500)==480 &&
              launchFps(165,240)==165,"launch display fallback, bounds and explicit FPS");
        CaptureCheck early,late,absent;
        check(!early.ready(100,true,false) && early.ready(1100,true,true) && early.compatible &&
              !early.warnOnce(60,true),"capture during launch selects compatibility mode");
        check(!late.ready(100,true,false) && late.ready(5100,true,false) && !late.compatible &&
              !late.warnOnce(144,false) && late.warnOnce(144,true) && !late.warnOnce(144,true) &&
              !late.compatible,"late capture only warns once without switching");
        check(absent.ready(100,false,false) && !absent.warnOnce(60,true),"normal launch and existing 60 FPS");
        check(sameCaptureArea({10,20,810,620},{11,19,810,620}) &&
              !sameCaptureArea({10,20,810,620},{1010,20,1810,620}),"mask matches only game area");
        auto prefs=Config::blank();
        auto profile=prefs.get(Game::Genshin);
        check(profile.betterGI,"compatibility defaults on");
        profile.betterGI=false;
        prefs.set(Game::Genshin,profile);
        check(!prefs.get(Game::Genshin).betterGI && prefs.get(Game::GenshinGlobal).betterGI,
              "separate compatibility preferences");
        // Shortcut fixtures only need an existing target, never a release build.
        const auto tool=argc==2 ? fs::absolute(argv[1]) : processPath(GetCurrentProcess());
        const auto root=baseDir()/(L"test-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
        if (!fs::create_directory(root)) throw std::runtime_error("create test directory");
        struct FixtureDirectory {
            const fs::path& path;
            ~FixtureDirectory() { std::error_code error; fs::remove_all(path,error); }
        } fixture{root};
        group("Embedded component integrity");
        {
            constexpr BYTE sample[]{1,2,3,4};
            constexpr BYTE altered[]{1,2,0,4};
            fs::path staged;
            {
                TemporaryComponent component;
                check(component.prepare(root,sample),"stage isolated component");
                staged=component.path;
                check(!lockVerifiedFile(staged,altered) && !lockVerifiedFile(staged,std::span(sample).first(3)),
                      "reject changed or truncated contents");
                Handle writer(CreateFileW(staged.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
                check(writer.get()==INVALID_HANDLE_VALUE && GetLastError()==ERROR_SHARING_VIOLATION,
                      "block changes after verification");
            }
            check(!fs::exists(staged),"remove temporary component");
        }
        group("Configuration recovery");
        const auto repairFile=root/L"setup.json";
        auto repair=[&] {
            Config::update(repairFile,[](Config& config) {
                bool changed=false;
                for (auto game:games) changed|=config.repairProfile(game);
                return changed;
            },true);
            return Config::load(repairFile);
        };
        check(repair().get(Game::Genshin).fps==120,"auto setup creates missing configuration");
        std::ofstream(repairFile)<<"  ";
        check(repair().get(Game::Petit).fps==0,"auto setup replaces blank configuration");
        std::ofstream(repairFile)<<R"({"schemaVersion":1,"language":"en","genshinImpact":{"fps":"oops","betterGI":false,"custom":42},"petitplanet":{"fps":165,"path":7},"genshinImpactGlobal":false,"honkaiImpact3rd":{"custom":2}})";
        const auto repaired=repair();
        check(repaired.get(Game::Genshin).fps==120 && !repaired.get(Game::Genshin).betterGI &&
              repaired.get(Game::GenshinGlobal).fps==120 && repaired.get(Game::Petit).fps==165 &&
              repaired.get(Game::Petit).path.empty() && repaired.language()==Language::English &&
              repaired.root.GetNamedObject(key(Game::Genshin)).GetNamedNumber(L"custom")==42 &&
              repaired.root.GetNamedObject(key(Game::Honkai)).Size()==1,
              "repair only malformed auto setup fields and preserve preferences");
        std::ofstream(repairFile)<<"{broken";
        bool refused=false;
        try { Config::update(repairFile,[](Config&){return true;}); }
        catch (const InvalidConfigJson&) { refused=true; }
        check(refused && repair().get(Game::Genshin).fps==120,"only auto setup rebuilds invalid JSON");
        bool backedUp=false;
        for (const auto& item:fs::directory_iterator(root)) {
            if (item.path().extension()!=L".bak") continue;
            std::string contents;
            std::ifstream(item.path())>>contents;
            backedUp=contents=="{broken";
        }
        check(backedUp,"back up malformed JSON before resetting it");
        group("Logging and retention");
        auto logs=root/L"log";
        fs::create_directories(logs);
        for (unsigned i=0;i<12;++i) {
            wchar_t filename[64]{};
            swprintf_s(filename,L"run-%020u-0000000000.log",i);
            std::ofstream(logs/filename)<<i;
        }
        std::ofstream(logs/L"notes.log")<<"keep";
        const auto notifications=logs/L"notifications.log";
        std::ofstream(notifications,std::ios::binary)<<"Earlier notification\r\n";
        {
            RunLog log;
            log.open(logs);
            log.write("Test error",0xC0000005);
            log.recordNotification(L"HoYoFPSUnlocker",L"第一条通知");
        }
        {
            RunLog next;
            next.open(logs);
            next.recordNotification(L"HoYoFPSUnlocker",L"第二条通知");
        }
        check(std::distance(fs::directory_iterator(logs),fs::directory_iterator{})==12 &&
              fs::is_regular_file(logs/L"notes.log") &&
              !fs::exists(logs/L"run-00000000000000000002-0000000000.log"),
              "retain ten runs and preserve unrelated logs");
        std::ifstream notificationLog(notifications,std::ios::binary);
        std::ostringstream notificationText;
        notificationText<<notificationLog.rdbuf();
        const auto archive=notificationText.str();
        const auto firstNotice=archive.find("[HoYoFPSUnlocker]  第一条通知\r\n");
        const auto secondNotice=archive.find("[HoYoFPSUnlocker]  第二条通知\r\n");
        check(archive.starts_with("Earlier notification\r\n") && firstNotice<secondNotice &&
              secondNotice!=std::string::npos,"append UTF-8 notifications across runs without rotation");
        group("Notification identity and localization");
        HKEY hive{};
        auto status=RegLoadAppKeyW((root/L"private.hiv").c_str(),&hive,KEY_ALL_ACCESS,REG_PROCESS_APPKEY,0);
        if (status) throw std::system_error(int(status),std::system_category(),"private registry hive");
        const std::unique_ptr<std::remove_pointer_t<HKEY>,decltype(&RegCloseKey)> registry(hive,RegCloseKey);
        const auto iconPath=root/L"notification.png";
        check(registerSender(hive,iconPath) && fs::file_size(iconPath)>8 &&
              registerSender(hive,iconPath),"register and reuse the embedded sender PNG");
        auto senderValue=[&](const wchar_t* name) {
            wchar_t value[1024]{};
            DWORD bytes=sizeof(value);
            return RegGetValueW(hive,LR"(Software\Classes\AppUserModelId\HoYoFPSUnlocker)",name,
                RRF_RT_REG_SZ,nullptr,value,&bytes)==ERROR_SUCCESS ? std::wstring(value) : std::wstring();
        };
        check(senderValue(L"DisplayName")==L"HoYoFPSUnlocker" && senderValue(L"IconUri")==iconPath.wstring(),
              "Windows notification sender name and icon path");
        NOTIFYICONDATAW trayIcon{};
        trayIcon.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(103));
        const auto notice=makeNotification(trayIcon,L"BetterGI");
        check(notice.hBalloonIcon && notice.hBalloonIcon==trayIcon.hIcon &&
              (notice.dwInfoFlags&NIIF_ICON_MASK)==NIIF_USER && (notice.dwInfoFlags&NIIF_NOSOUND) &&
              std::wstring_view(notice.szInfoTitle)==L"HoYoFPSUnlocker" && std::wstring_view(notice.szInfo)==L"BetterGI",
              "silent notification uses the application icon and title");
        for (auto lang:{Language::Chinese,Language::English}) {
            const bool english=lang==Language::English;
            auto intact=[&](const std::wstring& message) {
                const auto payload=makeNotification(trayIcon,message);
                const bool ascii=std::ranges::all_of(message,[](wchar_t c){return c<128;});
                return !message.empty() && ascii==english && message==payload.szInfo;
            };
            bool complete=intact(notices::operationFailed(lang));
            for (auto game:{Game::Genshin,Game::GenshinGlobal,Game::Petit,Game::PetitGlobal}) {
                for (auto body:{notices::betterGI,notices::nextLaunch,notices::invalidConfig,
                                notices::missingPath,notices::invalidPath,notices::adapterError(2),
                                notices::adapterError(3),notices::adapterError(4),notices::adapterError(5),
                                notices::adapterError(6),notices::adapterError(7)}) {
                    const auto message=notices::forGame(game,lang,body);
                    complete&=intact(message) && message.ends_with(english ? body.en : body.zh);
                }
            }
            const auto tip=std::wstring(unlockerAppId)+L"\n"+notices::betterGI(lang);
            check(complete && tip.size()<std::size(trayIcon.szTip),
                  english ? "all English notifications and tray text fit" : "all Chinese notifications and tray text fit");
        }
        group("Game detection and region isolation");
        auto desktop=root/L"desktop",file=root/L"Config.json";
        fs::create_directories(desktop);
        auto cfg=Config::blank();
        for (auto game:games)
            check(cfg.get(game).fps==defaultFps(game) && cfg.get(game).path.empty(),"new game defaults to the applicable FPS policy");
        check(cfg.language()==Language::Chinese,"Chinese is the default language");

        // Expected branches and value names must not come from the implementation under test.
        struct RegistryCase { Game game; const wchar_t* branch; };
        for (const auto& [game,branch] : {
                RegistryCase{Game::Genshin,LR"(Software\miHoYo\原神)"},
                RegistryCase{Game::GenshinGlobal,LR"(Software\miHoYo\Genshin Impact)"},
                RegistryCase{Game::Petit,LR"(Software\miHoYo\星布谷地)"},
                RegistryCase{Game::PetitGlobal,LR"(Software\miHoYo\PetitPlanet)"},
                RegistryCase{Game::StarRail,LR"(Software\miHoYo\崩坏：星穹铁道)"},
                RegistryCase{Game::StarRailGlobal,LR"(Software\Cognosphere\Star Rail)"},
                RegistryCase{Game::Honkai,LR"(Software\miHoYo\崩坏3)"},
                RegistryCase{Game::HonkaiGlobal,LR"(Software\miHoYo\Honkai Impact 3rd)"}}) {
            check(graphicsRegistryPaths(game).primary==branch,"exact client registry branch");
        }
        constexpr auto bhValue=L"GENERAL_DATA_V2_PersonalGraphicsSettingV2_h3480068519";
        constexpr auto railValue=L"GraphicsSettings_Model_h2986158309";
        auto cn=root/L"CN installation"/L"YuanShen.exe";
        auto petit=root/L"Petit Planet CN"/L"PetitPlanet.exe";
        auto global=root/L"OS"/L"GenshinImpact.exe";
        auto internationalPetit=root/L"Other region"/L"PetitPlanet.exe";
        installFixture(hive,L"Software\\miHoYo\\HYP\\1_1\\hk4e_cn",cn);
        installFixture(hive,L"Software\\miHoYo\\HYP\\1_1\\hyg_cn",petit);
        installFixture(hive,L"Software\\Cognosphere\\HYP\\1_0\\hk4e_global",global);
        installFixture(hive,L"Software\\Cognosphere\\HYP\\1_1\\hyg_global",internationalPetit);
        check(discover(Game::Genshin,hive)==cn && discover(Game::Petit,hive)==petit,
              "discover the two observed CN layouts");
        check(discover(Game::GenshinGlobal,hive)==global && !supportedInstallation(Game::Genshin,global,hive) &&
              !supportedInstallation(Game::GenshinGlobal,cn,hive),"separate Genshin installations by executable");
        check(!supportedInstallation(Game::Petit,internationalPetit,hive) && supportedInstallation(Game::Petit,petit,hive) &&
              supportedInstallation(Game::PetitGlobal,internationalPetit,hive),"separate Petit Planet installations by registration");
        installFixture(hive,L"Software\\Cognosphere\\HYP\\1_1\\hyg_global",petit);
        check(!supportedInstallation(Game::Petit,petit,hive) && !supportedInstallation(Game::PetitGlobal,petit,hive),
              "reject an executable registered for both regions");
        installFixture(hive,L"Software\\Cognosphere\\HYP\\1_1\\hyg_global",internationalPetit);
        auto movedPetit=root/L"Moved CN"/L"PetitPlanet.exe";
        fs::create_directories(movedPetit.parent_path()/L"PetitPlanet_Data");
        std::ofstream(movedPetit)<<"not executable";
        std::ofstream(movedPetit.parent_path()/L"config.ini")<<"[General]\r\nuapc={\"hyg_cn\":{},\"hyp\":{}}\r\n";
        check(supportedInstallation(Game::Petit,movedPetit,hive) &&
              !supportedInstallation(Game::PetitGlobal,movedPetit,hive),
              "validate a browsed game path using its installation metadata");
        fs::remove(cn);
        check(discover(Game::Genshin,hive).empty(),"ignore an installation registration with no executable");
        installFixture(hive,L"Software\\miHoYo\\HYP\\1_1\\hk4e_cn",cn);

        auto newer=root/L"New global"/L"GenshinImpact.exe";
        installFixture(hive,LR"(Software\Cognosphere\HYP\1_1\hk4e_global)",newer);
        check(discover(Game::GenshinGlobal,hive)==newer,"prefer HYP 1_1 over 1_0");
        fs::remove(newer);
        check(discover(Game::GenshinGlobal,hive)==global,"ignore stale HYP 1_1 and use 1_0");
        auto rail=root/L"Star Rail CN"/L"StarRail.exe";
        auto railGlobal=root/L"Star Rail Global"/L"StarRail.exe";
        installFixture(hive,LR"(Software\miHoYo\HYP\1_1\hkrpg_cn)",rail);
        installFixture(hive,LR"(Software\Cognosphere\HYP\1_1\hkrpg_global)",railGlobal);
        check(discover(Game::StarRail,hive)==rail && discover(Game::StarRailGlobal,hive)==railGlobal &&
              supportedInstallation(Game::StarRail,rail,hive) && supportedInstallation(Game::StarRailGlobal,railGlobal,hive) &&
              !supportedInstallation(Game::StarRail,railGlobal,hive) && !supportedInstallation(Game::StarRailGlobal,rail,hive),
              "separate Star Rail installations by launcher registration");
        fs::remove(rail);
        fs::remove(railGlobal);

        group("Shortcut creation and conflicts");
        auto foreign=desktop/L"原神.lnk",occupied=desktop/L"原神【FPS解锁】.lnk";
        std::ofstream(foreign)<<"keep";
        std::ofstream(occupied)<<"keep this too";
        shortcut(desktop,tool,Game::Genshin,cn);
        shortcut(desktop,tool,Game::Petit,petit);
        auto created=desktop/L"原神【FPS解锁】 (2).lnk";
        verifyLink(created,Game::Genshin,tool,cn);
        verifyLink(desktop/L"星布谷地【FPS解锁】.lnk",Game::Petit,tool,petit);
        const auto originalTime=fs::last_write_time(created);
        shortcut(desktop,tool,Game::Genshin,cn);
        verifyLink(desktop/L"原神【FPS解锁】 (3).lnk",Game::Genshin,tool,cn);
        check(fs::file_size(foreign)==4 && fs::file_size(occupied)==13 && fs::last_write_time(created)==originalTime,
              "each shortcut creation preserves all previous links");
        shortcut(desktop,tool,Game::PetitGlobal,internationalPetit);
        verifyLink(desktop/L"Petit Planet【FPS解锁】.lnk",Game::PetitGlobal,tool,internationalPetit);

        group("Registry FPS edits and data preservation");
        check(setRegistryFps(Game::Honkai,240,hive)==GraphicsResult::MissingSettings,"missing Honkai settings stay missing");
        const std::string prefix="\xef\xbb\xbf";
        const auto rawGraphics=prefix+R"({"TargetFrameRateForInLevel":120, "Extra":{"TargetFrameRateForOthers":30,"id":9007199254740993}, "TargetFrameRateForOthers":60})"+'\0';
        const auto expected=prefix+R"({"TargetFrameRateForInLevel":240, "Extra":{"TargetFrameRateForOthers":30,"id":9007199254740993}, "TargetFrameRateForOthers":240})"+'\0';
        for (auto game:{Game::Honkai,Game::HonkaiGlobal}) {
            status=RegSetKeyValueW(hive,graphicsRegistryPaths(game).primary.c_str(),bhValue,REG_BINARY,
                rawGraphics.data(),static_cast<DWORD>(rawGraphics.size()));
            if (status) throw std::system_error(int(status),std::system_category(),"write graphics fixture");
        }
        check(discover(Game::Honkai,hive).empty(),"residual Honkai graphics settings do not imply installation");
        auto bh3=root/L"BH3 CN"/L"BH3.exe",bh3Global=root/L"BH3 Global"/L"BH3.exe";
        installFixture(hive,L"Software\\miHoYo\\HYP\\1_1\\bh3_cn",bh3);
        installFixture(hive,L"Software\\Cognosphere\\HYP\\1_1\\bh3_global",bh3Global);
        check(supportedInstallation(Game::Honkai,bh3,hive) && supportedInstallation(Game::HonkaiGlobal,bh3Global,hive)
            && !supportedInstallation(Game::Honkai,bh3Global,hive),"validate Honkai installation and region independently");
        const auto readGraphics=[&](Game game) {
            std::string data(2048,'\0');
            DWORD size=static_cast<DWORD>(data.size());
            auto error=RegGetValueW(hive,graphicsRegistryPaths(game).primary.c_str(),bhValue,
                RRF_RT_REG_BINARY,nullptr,data.data(),&size);
            if (error) throw std::system_error(int(error),std::system_category(),"read graphics fixture");
            data.resize(size);
            return data;
        };
        check(setRegistryFps(Game::Honkai,144,hive)==GraphicsResult::InvalidSettings &&
              readRegistryFps(Game::Honkai,hive).values==std::array{120,60} &&
              setRegistryFps(Game::Honkai,240,hive)==GraphicsResult::Applied &&
              readGraphics(Game::Honkai)==expected && readGraphics(Game::HonkaiGlobal)==rawGraphics,
              "update only two FPS fields and preserve all other bytes and the other region");
        check(setRegistryFps(Game::HonkaiGlobal,240,hive)==GraphicsResult::Applied &&
              readGraphics(Game::HonkaiGlobal)==expected,"update the global graphics setting independently");
        check(!graphicsWithFps(R"({"TargetFrameRateForInLevel":60})",144,honkaiFpsFields) &&
              !graphicsWithFps(R"({"TargetFrameRateForInLevel":60,"TargetFrameRateForInLevel":90,"TargetFrameRateForOthers":60})",144,honkaiFpsFields),
              "reject incomplete and ambiguous Honkai graphics settings");

        check(validFps(Game::StarRail,30) && validFps(Game::StarRailGlobal,120) &&
              !validFps(Game::StarRail,90) && normalizeFps(Game::Genshin,1000)==480 &&
              normalizeFps(Game::PetitGlobal,30)==60,
              "enforce the registry FPS choices and clamp previously saved rates");
        const std::string rawRail=R"({"FPS":60,"other":{"FPS":30}})";
        const std::string expectedRail=R"({"FPS":120,"other":{"FPS":30}})";
        for (auto game:{Game::StarRail,Game::StarRailGlobal}) {
            const auto branch=graphicsRegistryPaths(game).primary;
            status=RegSetKeyValueW(hive,branch.c_str(),railValue,REG_BINARY,
                rawRail.data(),static_cast<DWORD>(rawRail.size()));
            if (status) throw std::system_error(int(status),std::system_category(),"Star Rail fixture");
            check(setRegistryFps(game,90,hive)==GraphicsResult::InvalidSettings &&
                  setRegistryFps(game,120,hive)==GraphicsResult::Applied,"enforce the supported Star Rail settings");
            std::string saved(expectedRail.size(),'\0');
            DWORD bytes=static_cast<DWORD>(saved.size());
            status=RegGetValueW(hive,branch.c_str(),railValue,RRF_RT_REG_BINARY,nullptr,saved.data(),&bytes);
            check(!status && saved==expectedRail,"write only the Star Rail top-level FPS field");
        }

        group("Settings, keyboard navigation and confirmation");
        for (const auto& path:{bh3,global,internationalPetit,bh3Global}) fs::remove(path);
        std::ofstream(file)<<R"({"genshinImpact":{"fps":165},"custom":"preserve"})";
        cfg=Config::load(file);
        check(cfg.get(Game::Genshin).path.empty() && cfg.get(Game::Genshin).fps==165 &&
            cfg.get(Game::HonkaiGlobal).fps==0,"read a partial configuration written by the previous version");

        {
            RunLog runLog;
            SettingsWindow settings(runLog);
            settings.show(nullptr,file,openGame,configChanged,hive);
            HWND dialog=settings.window();
            check(dialog && GetDlgItem(dialog,IDC_REGION_CN) && GetDlgItem(dialog,IDC_REGION_GLOBAL),
                  "the native settings window has two region controls");
            auto regionButton=GetDlgItem(dialog,IDC_REGION_CN);
            SendMessageW(dialog,WM_CLOSE,0,0);
            check(!IsWindowVisible(dialog),"close hides the main window");
            settings.show(nullptr,file,openGame,configChanged,hive);
            check(settings.window()==dialog && IsWindowVisible(dialog),"reuse main window on activation");
            check(!petitWindowDrawing(nullptr) && !petitWindowDrawing(GetDlgItem(dialog,IDC_ROW_2+IDC_GAME_FPS))
                  && petitWindowDrawing(dialog),"Petit drawing check rejects missing or hidden windows and accepts a visible window");
            SetFocus(regionButton);
            MSG tab{regionButton,WM_KEYDOWN,VK_TAB};
            check(settings.handle(tab) && GetFocus()!=regionButton && IsChild(dialog,GetFocus()),
                  "Tab moves focus to another control");
            const auto label=[&](int id) {
                wchar_t value[1024]{};
                GetDlgItemTextW(dialog,id,value,1024);
                return std::wstring(value);
            };
            auto click=[&](int id) {
                auto control=GetDlgItem(dialog,id);
                check(control && IsWindowVisible(control) && IsWindowEnabled(control),
                      "control unavailable: "+std::to_string(id));
                SendMessageW(control,BM_CLICK,0,0);
            };
            check(same(label(IDC_REGION_CN),L"国服") && same(label(IDC_REGION_GLOBAL),L"国际服"),
                  "region buttons keep the Chinese and global labels");
            check(same(label(IDC_ROW_1+IDC_GAME_PATH),cn.wstring()) && label(IDC_ROW_1+IDC_GAME_FPS)==L"165",
                  "prefill detected path and preserve old custom FPS");
            check(IsWindowVisible(GetDlgItem(dialog,IDC_ROW_1+IDC_GAME_FPS)) &&
                  !IsWindowVisible(GetDlgItem(dialog,IDC_ROW_2+IDC_GAME_FPS)),
                  "show the custom FPS field only when display following is disabled");
            settings.setCompatibilityActive(Game::Genshin,true);
            check(label(IDC_ROW_1+IDC_GAME_NAME).find(L"BetterGI")!=std::wstring::npos &&
                  label(IDC_ROW_1+IDC_GAME_FPS)==L"165","active compatibility preserves next launch setting");
            settings.setCompatibilityActive(Game::Genshin,false);
            check(label(IDC_ROW_1+IDC_GAME_NAME)==L"原神","clear compatibility after game exit");
            auto launch=GetDlgItem(dialog,IDC_ROW_1+IDC_GAME_LAUNCH);
            check(IsWindowVisible(GetDlgItem(dialog,IDC_ROW_1+IDC_GAME_MORE)) && IsWindowVisible(launch),
                  "installed games expose launch and more actions");
            check(!IsWindowVisible(GetDlgItem(dialog,IDC_ROW_3+IDC_GAME_NAME)) &&
                  !IsWindowVisible(GetDlgItem(dialog,IDC_ROW_3+IDC_GAME_LAUNCH)),
                  "omit the uninstalled game and every action in its row");
            click(IDC_ROW_2+IDC_GAME_AUTO);
            for (int row : {IDC_ROW_1,IDC_ROW_2}) {
                const int field=row+IDC_GAME_FPS;
                SetDlgItemTextW(dialog,field,L"165");
                click(row+IDC_GAME_FPS_MINUS);
                check(label(field)==L"120","custom FPS steps down to the previous preset");
                click(row+IDC_GAME_FPS_MINUS);
                check(label(field)==L"60" && !IsWindowEnabled(GetDlgItem(dialog,row+IDC_GAME_FPS_MINUS)),
                      "minimum preset disables minus");
                for (int preset : {120,240,360,480}) {
                    click(row+IDC_GAME_FPS_PLUS);
                    check(label(field)==std::to_wstring(preset),"step up one preset");
                }
                check(!IsWindowEnabled(GetDlgItem(dialog,row+IDC_GAME_FPS_PLUS)),"maximum preset disables plus");
                SetDlgItemTextW(dialog,field,L"165");
                check(IsWindowEnabled(GetDlgItem(dialog,row+IDC_GAME_FPS_PLUS))!=FALSE,
                      "typing below maximum immediately enables plus");
                click(row+IDC_GAME_FPS_PLUS);
                check(label(field)==L"240","custom FPS steps up to the next preset");
            }
            click(IDC_ROW_2+IDC_GAME_AUTO);
            SetDlgItemTextW(dialog,IDC_ROW_1+IDC_GAME_FPS,L"180");
            check(Config::load(file).get(Game::Genshin).fps==180,
                  "editing a frame rate updates the configuration immediately");
            click(IDC_REGION_GLOBAL);
            check(IsWindowVisible(GetDlgItem(dialog,IDC_EMPTY_TITLE)) && !IsWindowVisible(launch) &&
                  IsWindowVisible(GetDlgItem(dialog,IDC_EMPTY_LOCATE)),
                  "empty regions offer manual location and hide launch actions");
            const auto emptyTitle=label(IDC_EMPTY_TITLE);
            click(IDC_LANGUAGE_EN);
            check(!label(IDC_EMPTY_TITLE).empty() && label(IDC_EMPTY_TITLE)!=emptyTitle &&
                  Config::load(file).language()==Language::English && !IsWindowVisible(launch),
                  "switch an empty region to English without revealing any game and persist the preference");
            installFixture(hive,L"Software\\Cognosphere\\HYP\\1_0\\hk4e_global",global);
            installFixture(hive,L"Software\\Cognosphere\\HYP\\1_1\\bh3_global",bh3Global);
            click(IDC_EMPTY_RESCAN);
            check(same(label(IDC_ROW_1+IDC_GAME_PATH),global.wstring()) &&
                  label(IDC_ROW_2+IDC_GAME_NAME)==L"Honkai Impact 3rd" &&
                  label(IDC_ROW_2+IDC_GAME_PATH)==L"HKCU\\"+graphicsRegistryPaths(Game::HonkaiGlobal).primary &&
                  label(IDC_ROW_2+IDC_GAME_FPS_VALUE)==L"240" &&
                  !IsWindowVisible(GetDlgItem(dialog,IDC_ROW_2+IDC_GAME_MORE)) &&
                  !IsWindowVisible(GetDlgItem(dialog,IDC_ROW_3+IDC_GAME_NAME)) &&
                  !IsWindowVisible(GetDlgItem(dialog,IDC_EMPTY_TITLE)), "new installations fill consecutive visible rows after rescanning");
            click(IDC_ROW_2+IDC_GAME_FPS_MINUS);
            check(IsWindowVisible(GetDlgItem(dialog,IDC_CONFIRM)) &&
                  label(IDC_REVIEW_BODY).find(L"TargetFrameRateForInLevel")!=std::wstring::npos,
                  "review registry changes inside the settings window");
            click(IDC_BACK);
            check(readRegistryFps(Game::HonkaiGlobal,hive).values[0]==240,
                  "cancel leaves the isolated registry unchanged");
            click(IDC_REGION_CN);
            check(label(IDC_ROW_1+IDC_GAME_NAME)==L"原神","keep mainland client names in the English UI");
            click(IDC_CONFIGURE);
            check(label(IDC_REVIEW_BODY).find(L"Genshin Impact (原神)")!=std::wstring::npos &&
                  label(IDC_REVIEW_BODY).find(L"Petit Planet (星布谷地)")!=std::wstring::npos,
                  "show localized default settings for both adapter games");
            click(IDC_BACK);
            check(label(IDC_ROW_1+IDC_GAME_FPS)==L"180","a region switch restores the current FPS setting");
            cfg=Config::load(file);
            check(cfg.get(Game::Genshin).path==cn && cfg.get(Game::Genshin).fps==180 &&
                  cfg.get(Game::Petit).path==petit && !cfg.root.HasKey(key(Game::Honkai)) &&
                  cfg.get(Game::GenshinGlobal).path==global && !cfg.root.HasKey(key(Game::HonkaiGlobal)) &&
                  cfg.root.GetNamedString(L"custom")==L"preserve","save edited entries and preserve unknown configuration");
            SendMessageW(dialog,WM_CLOSE,0,0);
            check(!IsWindowVisible(dialog),"closing settings hides the window");
            settings.show(nullptr,file,openGame,configChanged,hive);
            check(IsWindowVisible(dialog),"reopen the same settings window");
        }
        group("Tray menu");
        TrayModel watcher;
        check(watcher.load(file,hive) && watcher.entries[size_t(Game::GenshinGlobal)].path==global &&
              watcher.entries[size_t(Game::HonkaiGlobal)].path.empty(),"watch only adapter games");
        auto menu=watcher.makeMenu();
        wchar_t menuLabel[64]{};
        GetMenuStringW(menu,3,menuLabel,64,MF_BYPOSITION);
        check(menu && GetMenuItemCount(menu)==5 && same(menuLabel,L"Settings") &&
              GetMenuItemID(menu,2)==openGame+UINT(Game::GenshinGlobal),"tray follows configured games and UI language");
        DestroyMenu(menu);
        std::cout<<"PASS: offline functional tests"<<std::endl;
        return 0;
    } catch(const winrt::hresult_error& ex) {
        std::cerr<<"FAIL ["<<currentGroup<<"] "<<winrt::to_string(ex.message())<<std::endl;
    } catch(const std::exception& ex) {
        std::cerr<<"FAIL ["<<currentGroup<<"] "<<ex.what()<<std::endl;
    }
    return 1;
}
