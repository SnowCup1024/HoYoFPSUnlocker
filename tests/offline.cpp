#include "../src/app.cpp"
#include <iostream>
#include <iomanip>

void check(bool ok,const char* what) {
    if (!ok) throw std::runtime_error(what);
    std::cout<<"PASS "<<what<<std::endl;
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
        check(roundedHz({60000,1001})==60 && roundedHz({239760,1000})==240 &&
              roundedHz({1,0})==0,"round fractional refresh rates and reject unavailable values");
        DisplayTarget target;
        HMONITOR first=reinterpret_cast<HMONITOR>(1),second=reinterpret_cast<HMONITOR>(2);
        auto rate=[](HMONITOR m){return reinterpret_cast<uintptr_t>(m)==1 ? 144 : 240;};
        auto fail=[](HMONITOR){return 0;};
        check(target.resolve(Game::Genshin,0,first,0,fail)==60,"startup fallback");
        check(target.resolve(Game::Genshin,0,first,5000,rate)==144 &&
              target.resolve(Game::Genshin,0,second,5100,rate)==240,"follow window between displays");
        check(target.resolve(Game::Genshin,0,second,10500,fail)==240,"keep last rate during display changes");
        check(target.resolve(Game::Genshin,0,second,16000,[](HMONITOR){return 120;})==120,"follow mode change on same display");
        check(target.resolve(Game::Petit,165,second,16500,fail)==165,"explicit FPS overrides display");
        if (argc!=3) return 1;
        fs::path root=fs::absolute(argv[1]), tool=fs::absolute(argv[2]);
        fs::create_directories(root);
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
        HKEY hive{};
        auto status=RegLoadAppKeyW((root/L"private.hiv").c_str(),&hive,KEY_ALL_ACCESS,REG_PROCESS_APPKEY,0);
        if (status) throw std::system_error(int(status),std::system_category(),"private registry hive");
        auto desktop=root/L"desktop",file=root/L"Config.json";
        fs::create_directories(desktop);
        configureAt(file,desktop,tool,hive,Game::Genshin);
        auto initial=Config::load(file);
        check(initial.get(Game::Genshin).fps==0 && initial.get(Game::Petit).fps==0,"missing JSON created, both defaults 0");
        check(fs::is_empty(desktop),"no installation creates no links");
        auto cn=root/L"CN installation"/L"YuanShen.exe",petit=root/L"Petit Planet CN"/L"PetitPlanet.exe";
        installFixture(hive,L"Software\\miHoYo\\HYP\\1_1\\hk4e_cn",cn);
        installFixture(hive,L"Software\\miHoYo\\HYP\\1_1\\hyg_cn",petit);
        auto foreign=desktop/L"原神.lnk";
        auto occupied=desktop/L"原神【FPS解锁】.lnk";
        std::ofstream(foreign)<<"keep";
        std::ofstream(occupied)<<"keep this too";
        std::ofstream(file)<<R"({"genshinImpact":{"fps":165}})";
        configureAt(file,desktop,tool,hive,Game::Genshin);
        auto cfg=Config::load(file);
        check(cfg.get(Game::Genshin).path==cn && cfg.get(Game::Genshin).fps==165,"fill missing path and preserve custom FPS");
        check(!fs::exists(desktop/L"星布谷地【FPS解锁】.lnk") && !cfg.root.HasKey(key(Game::Petit)),
              "Genshin setup leaves Petit Planet alone");
        configureAt(file,desktop,tool,hive,Game::Petit);
        cfg=Config::load(file);
        check(cfg.get(Game::Petit).path==petit && cfg.get(Game::Petit).fps==0,"fill missing game using current CN key");
        auto created=desktop/L"原神【FPS解锁】 (2).lnk";
        verifyLink(created,Game::Genshin,tool,cn);
        verifyLink(desktop/L"星布谷地【FPS解锁】.lnk",Game::Petit,tool,petit);
        const auto originalTime=fs::last_write_time(created);
        configureAt(file,desktop,tool,hive,Game::Genshin);
        verifyLink(desktop/L"原神【FPS解锁】 (3).lnk",Game::Genshin,tool,cn);
        check(fs::file_size(foreign)==4 && fs::file_size(occupied)==13 && fs::last_write_time(created)==originalTime,
              "each setup creates a new shortcut and preserves all previous links");
        auto global=root/L"OS"/L"GenshinImpact.exe";
        installFixture(hive,L"Software\\Cognosphere\\HYP\\1_1\\hk4e_global",global);
        cfg.root.GetNamedObject(key(Game::Genshin)).SetNamedValue(L"path",json::JsonValue::CreateStringValue(global.wstring()));
        cfg.save(file);
        configureAt(file,desktop,tool,hive,Game::Genshin);
        check(Config::load(file).get(Game::Genshin).path==cn && !supportedInstallation(Game::Genshin,global,hive),
              "replace an international configuration with a detected CN installation");
        auto internationalPetit=root/L"Other region"/L"PetitPlanet.exe";
        installFixture(hive,L"Software\\Cognosphere\\HYP\\1_1\\hyg_global",internationalPetit);
        check(!supportedInstallation(Game::Petit,internationalPetit,hive) &&
              supportedInstallation(Game::Petit,petit,hive),"identify Petit Planet CN by the registered installation");
        fs::remove(cn);
        check(discover(Game::Genshin,hive).empty(),"international registry entry is ignored");
        installFixture(hive,L"Software\\miHoYo\\HYP\\1_1\\hk4e_cn",cn);
        auto stale=root/L"Missing region"/L"YuanShen.exe";
        cfg.root.GetNamedObject(key(Game::Genshin)).SetNamedValue(L"path",json::JsonValue::CreateStringValue(stale.wstring()));
        cfg.save(file);
        configureAt(file,desktop,tool,hive,Game::Genshin);
        check(Config::load(file).get(Game::Genshin).path==cn,"repair stale path");
        std::ofstream(file,std::ios::binary)<<"\xef\xbb\xbf  \r\n";
        configureAt(file,desktop,tool,hive,Game::Genshin);
        check(Config::load(file).get(Game::Genshin).path==cn,"empty JSON repaired");
        std::ofstream(file)<<R"({"genshinImpact":{"fps":"invalid"}})";
        configureAt(file,desktop,tool,hive,Game::Petit);
        cfg=Config::load(file);
        check(cfg.get(Game::Petit).path==petit &&
              cfg.root.GetNamedObject(key(Game::Genshin)).GetNamedString(L"fps")==L"invalid",
              "Petit Planet setup ignores and preserves invalid Genshin settings");
        App watcher;
        check(watcher.refreshWatch(file,hive) && watcher.watched[0].empty() && watcher.watched[1]==petit,
              "one configured game can run in monitor mode without opening the editor");
        Config::blank().save(file);
        check(!watcher.refreshWatch(file),"empty configuration still offers the editor");
        std::ofstream(file)<<"{invalid";
        bool rejected=false;
        try { configureAt(file,desktop,tool,hive,Game::Genshin); } catch (...) { rejected=true; }
        check(rejected && fs::file_size(file)==8,"malformed nonempty JSON preserved");
        auto menu=App::makeMenu();
        check(menu && GetMenuItemCount(menu)==4,"four tray commands");
        const std::array labels{L"打开原神",L"打开星布谷地",L"编辑配置",L"退出"};
        const std::array commands{openGenshin,openPetit,editConfig,exitTool};
        for (int i=0;i<4;++i) {
            wchar_t label[64]{};
            GetMenuStringW(menu,i,label,64,MF_BYPOSITION);
            check(same(label,labels[i]) && GetMenuItemID(menu,i)==commands[i],"tray label and command binding");
        }
        DestroyMenu(menu);
        RegCloseKey(hive);
        return 0;
    } catch(const std::exception& ex) {std::cerr<<ex.what()<<std::endl; return 1;}
}
