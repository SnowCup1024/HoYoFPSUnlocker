#pragma once
#include "common.h"
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include <fstream>
#include <sstream>
#include <optional>
#include <vector>
#include <stdexcept>
#include <climits>
#include <shlobj.h>
#include <shobjidl.h>
#include <wrl/client.h>
namespace json = winrt::Windows::Data::Json;
struct Entry { fs::path path; int fps=0; };
inline bool installed(Game g,const fs::path& path) {
    std::error_code ec;
    return path.is_absolute() && gameFile(g,path) && fs::is_regular_file(path,ec) &&
        fs::is_directory(path.parent_path()/(path.stem().wstring()+L"_Data"),ec);
}
struct Config {
    json::JsonObject root;
    bool repairReleasedDefault=false;
    static constexpr std::array profileOrder{
        Game::Genshin,Game::Petit,Game::StarRail,Game::Honkai,
        Game::GenshinGlobal,Game::PetitGlobal,Game::StarRailGlobal,Game::HonkaiGlobal
    };
    static Config blank() {
        Config config;
        config.root.SetNamedValue(L"schemaVersion",json::JsonValue::CreateNumberValue(1));
        config.setLanguage(Language::Chinese);
        for (auto game:games) config.fillMissing(game);
        return config;
    }
    static bool isReleasedDefault(const json::JsonObject& object) {
        if (object.Size()!=profileOrder.size()+2 || object.GetNamedNumber(L"schemaVersion",-1)!=1 ||
            object.GetNamedString(L"language",L"")!=L"zh-CN") return false;
        for (auto game:profileOrder) {
            if (!object.HasKey(key(game))) return false;
            const auto value=object.Lookup(key(game));
            if (value.ValueType()!=json::JsonValueType::Object) return false;
            const auto profile=value.GetObject();
            if (profile.Size()!=2 || profile.GetNamedString(L"path",L"?")!=L"" ||
                profile.GetNamedNumber(L"fps",-1)!=defaultFps(game)) return false;
        }
        return true;
    }
    static Config load(const fs::path& path,bool allowEmpty=false) {
        std::ifstream file(path,std::ios::binary);
        if (!file) throw std::runtime_error("read config");
        std::ostringstream bytes; bytes<<file.rdbuf();
        auto data=bytes.str();
        if (data.starts_with("\xef\xbb\xbf")) data.erase(0,3);
        if (allowEmpty && data.find_first_not_of(" \r\n\t")==std::string::npos) return blank();
        Config cfg;
        if (!json::JsonObject::TryParse(winrt::to_hstring(data),cfg.root)) {
            // The shipped 1.2.1 defaults are recognizable and lack their final brace.
            if (!json::JsonObject::TryParse(winrt::to_hstring(data+"\n}"),cfg.root) ||
                !isReleasedDefault(cfg.root)) throw std::runtime_error("Config.json contains invalid JSON");
            cfg.repairReleasedDefault=true;
        }
        if (!cfg.root.HasKey(L"schemaVersion")) {
            // Older versions used zero as the default for both Genshin profiles.
            for (auto game:{Game::Genshin,Game::GenshinGlobal}) {
                if (!cfg.root.HasKey(key(game))) continue;
                auto value=cfg.root.Lookup(key(game));
                if (value.ValueType()!=json::JsonValueType::Object) continue;
                auto item=value.GetObject();
                if (item.GetNamedNumber(L"fps",-1)==0)
                    item.SetNamedValue(L"fps",json::JsonValue::CreateNumberValue(defaultFps(game)));
            }
            cfg.root.SetNamedValue(L"schemaVersion",json::JsonValue::CreateNumberValue(1));
        }
        return cfg;
    }
    Entry get(Game g) const {
        const auto obj=root.HasKey(key(g)) ? root.GetNamedObject(key(g)) : json::JsonObject();
        auto n=obj.GetNamedNumber(L"fps",defaultFps(g));
        if (!(n>=0 && n<=INT_MAX) || n!=int(n)) throw std::runtime_error("fps");
        auto path=fs::path(obj.HasKey(L"path") ? std::wstring(obj.GetNamedString(L"path")) : L"").lexically_normal();
        return {path.make_preferred(),normalizeFps(g,int(n))};
    }
    Language language() const {
        return root.GetNamedString(L"language",L"zh-CN")==L"en" ? Language::English : Language::Chinese;
    }
    void setLanguage(Language lang) {
        root.SetNamedValue(L"language",json::JsonValue::CreateStringValue(tr(lang,L"zh-CN",L"en")));
    }
    void set(Game g,const Entry& entry) {
        fillMissing(g);
        auto obj=root.GetNamedObject(key(g));
        obj.SetNamedValue(L"path",json::JsonValue::CreateStringValue(entry.path.wstring()));
        obj.SetNamedValue(L"fps",json::JsonValue::CreateNumberValue(entry.fps));
    }
    bool fillMissing(Game g) {
        bool changed=false;
        if (!root.HasKey(key(g)) || root.Lookup(key(g)).ValueType()==json::JsonValueType::Null) {
            root.SetNamedValue(key(g),json::JsonObject()); changed=true;
        }
        auto item=root.GetNamedObject(key(g));
        if (!item.HasKey(L"path") || item.Lookup(L"path").ValueType()==json::JsonValueType::Null) {
            item.SetNamedValue(L"path",json::JsonValue::CreateStringValue(L"")); changed=true;
        }
        if (!item.HasKey(L"fps") || item.Lookup(L"fps").ValueType()==json::JsonValueType::Null) {
            item.SetNamedValue(L"fps",json::JsonValue::CreateNumberValue(defaultFps(g))); changed=true;
        }
        return changed;
    }
    void save(const fs::path& path) const {
        std::wstring jsonText=L"{";
        bool first=true;
        const auto append = [&](std::wstring_view name,const std::wstring& value) {
            jsonText+=first?L"\r\n  ":L",\r\n  ";
            first=false;
            jsonText+=json::JsonValue::CreateStringValue(name).Stringify().c_str();
            jsonText+=L": ";
            jsonText+=value;
        };
        for (auto name:{L"schemaVersion",L"language"}) {
            if (root.HasKey(name)) append(name,std::wstring(root.Lookup(name).Stringify()));
        }
        for (auto game:profileOrder) {
            auto name=key(game);
            if (!root.HasKey(name)) continue;
            const auto value=root.Lookup(name);
            if (value.ValueType()!=json::JsonValueType::Object) {
                append(name,std::wstring(value.Stringify()));
                continue;
            }
            const auto profile=value.GetObject();
            std::wstring formatted=L"{";
            bool firstField=true;
            const auto appendField = [&](std::wstring_view field,const json::IJsonValue& item) {
                formatted+=firstField?L" ":L", ";
                firstField=false;
                formatted+=json::JsonValue::CreateStringValue(field).Stringify().c_str();
                formatted+=L": ";
                formatted+=item.Stringify().c_str();
            };
            for (auto field:{L"path",L"fps"})
                if (profile.HasKey(field)) appendField(field,profile.Lookup(field));
            for (const auto& field:profile)
                if (field.Key()!=L"path" && field.Key()!=L"fps") appendField(field.Key(),field.Value());
            formatted+=firstField?L"}":L" }";
            append(name,formatted);
        }
        for (const auto& field:root) {
            const auto name=field.Key();
            if (name==L"schemaVersion" || name==L"language" ||
                std::ranges::any_of(games,[&](Game game){ return name==key(game); })) continue;
            append(name,std::wstring(field.Value().Stringify()));
        }
        jsonText+=L"\r\n}\r\n";
        auto tmp=path.wstring()+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
        std::ofstream file(tmp,std::ios::binary);
        file<<winrt::to_string(jsonText);
        file.close();
        if (!file) {
            DeleteFileW(tmp.c_str());
            throw std::runtime_error("Could not write temporary Config.json");
        }
        if (!MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
            const auto error=GetLastError();
            DeleteFileW(tmp.c_str());
            throw std::system_error(int(error),std::system_category(),"Could not replace Config.json");
        }
    }
    template<class Edit>
    static void update(const fs::path& path,Edit&& edit) {
        // Serialize updates from the tray and the independent setup process.
        Handle lock(CreateMutexW(nullptr,FALSE,L"Local\\HoYoFPSUnlocker.ConfigWrite.v1"));
        if (!lock) winrt::throw_last_error();
        const auto wait=WaitForSingleObject(lock.get(),5000);
        if (wait!=WAIT_OBJECT_0 && wait!=WAIT_ABANDONED) throw std::runtime_error("configuration is busy");
        struct Release { HANDLE mutex; ~Release(){ ReleaseMutex(mutex); } } release{lock.get()};
        const bool exists=fs::exists(path);
        auto config=exists ? load(path,true) : blank();
        if (edit(config) || !exists || config.repairReleasedDefault) config.save(path);
    }
};
inline fs::path regPath(HKEY installs,const std::wstring& keyPath,const wchar_t* exe) {
    DWORD bytes{};
    if (RegGetValueW(installs,keyPath.c_str(),L"GameInstallPath",RRF_RT_REG_SZ|RRF_RT_REG_EXPAND_SZ,nullptr,nullptr,&bytes)) return {};
    std::wstring value(bytes/2+1,0);
    if (RegGetValueW(installs,keyPath.c_str(),L"GameInstallPath",RRF_RT_REG_SZ|RRF_RT_REG_EXPAND_SZ,nullptr,value.data(),&bytes)) return {};
    return (fs::path(value.c_str())/exe).lexically_normal();
}
struct GameRegistryPaths { std::wstring primary, alternate; };

inline GameRegistryPaths graphicsRegistryPaths(Game game) {
    const auto& spec=info(game);
    const auto mihoyo=std::wstring(L"Software\\miHoYo\\");
    if (!spec.global) return {mihoyo+spec.chinese,{}};
    if (spec.series==Series::StarRail)
        return {L"Software\\Cognosphere\\Star Rail",{}};
    if (spec.series==Series::Petit)
        return {mihoyo+L"PetitPlanet",{}};
    return {mihoyo+spec.english,{}};
}

inline fs::path discover(Game g,HKEY installs) {
    const auto& spec=info(g);
    auto root=std::wstring(L"Software\\")+(spec.global?L"Cognosphere":L"miHoYo")+L"\\HYP\\";
    for (auto version:{L"1_1\\",L"1_0\\"}) {
        auto path=regPath(installs,root+version+spec.business,spec.exe);
        if (installed(g,path)) return path;
    }
    const auto paths=graphicsRegistryPaths(g);
    for (const auto& branch:{paths.primary,paths.alternate}) {
        if (branch.empty()) continue;
        auto path=regPath(installs,branch,spec.exe);
        if (installed(g,path)) return path;
    }
    return {};
}
inline bool supportedInstallation(Game game,const fs::path& path,HKEY installs=HKEY_CURRENT_USER) {
    if (!installed(game,path)) return false;
    if (info(game).series==Series::Genshin) return true;
    // The executable names are shared. Reject paths assigned to the other region,
    // even if the same directory was also registered for this region.
    auto registered=discover(game,installs);
    auto other=otherRegion(game);
    auto otherPath=discover(other,installs);
    std::error_code error;
    if (!otherPath.empty() && fs::equivalent(path,otherPath,error)) return false;
    const bool registeredHere=!registered.empty() && fs::equivalent(path,registered,error);

    // The official launcher also records the business ID in the game's config.ini.
    // This lets Browse validate a moved installation before re-registering it.
    const auto metadata=path.parent_path()/L"config.ini";
    if (!fs::is_regular_file(metadata,error)) return registeredHere;
    wchar_t uapc[4096]{};
    auto length=GetPrivateProfileStringW(L"General",L"uapc",L"",uapc,DWORD(std::size(uapc)),metadata.c_str());
    json::JsonObject settings;
    if (!length || length>=std::size(uapc)-1 || !json::JsonObject::TryParse(uapc,settings)) return registeredHere;
    if (settings.HasKey(info(other).business)) return false;
    return registeredHere || settings.HasKey(info(game).business);
}
inline std::optional<Entry> installedEntry(const Config& config,Game game,HKEY installs) {
    auto entry=config.get(game);
    if (supportedInstallation(game,entry.path,installs)) return entry;
    entry.path=discover(game,installs);
    if (!supportedInstallation(game,entry.path,installs)) return std::nullopt;
    return entry;
}
inline void shortcut(const fs::path& desktop,const fs::path& tool,Game game,const fs::path& image) {
    using Microsoft::WRL::ComPtr;
    ComPtr<IShellLinkW> link; winrt::check_hresult(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)));
    ComPtr<IPersistFile> persist; winrt::check_hresult(link.As(&persist));
    std::wstring arg=std::wstring(L"-")+key(game);
    fs::path publicDir;
    PWSTR shared{};
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_PublicDesktop,0,nullptr,&shared))) {
        publicDir=shared; CoTaskMemFree(shared);
    }
    winrt::check_hresult(link->SetPath(tool.c_str()));
    winrt::check_hresult(link->SetArguments(arg.c_str()));
    winrt::check_hresult(link->SetWorkingDirectory(tool.parent_path().c_str()));
    winrt::check_hresult(link->SetIconLocation(image.c_str(),0));
    // Finish writing the link outside the desktop before publishing it.
    wchar_t tempDir[MAX_PATH]{};
    const auto tempLength=GetTempPathW(MAX_PATH,tempDir);
    if (!tempLength) winrt::throw_last_error();
    if (tempLength>=MAX_PATH) winrt::throw_hresult(HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER));
    wchar_t temp[MAX_PATH]{};
    if (!GetTempFileNameW(tempDir,L"HFU",0,temp)) winrt::throw_last_error();
    struct TempFile { const wchar_t* path; ~TempFile(){ DeleteFileW(path); } } temporary{temp};
    winrt::check_hresult(persist->Save(temp,FALSE));
    for (unsigned i=1;;++i) {
        std::wstring name=clientTitle(game);
        // Windows filenames cannot contain the colon in the English Star Rail title.
        std::erase(name,L':');
        name+=L"【FPS解锁】";
        if (i>1) name+=L" ("+std::to_wstring(i)+L")";
        auto p=desktop/(name+L".lnk");
        bool occupied=fs::exists(p) || fs::exists(desktop/name) || fs::exists(desktop/(name+L".url"));
        if (!publicDir.empty()) {
            std::error_code ec;
            occupied=occupied || fs::exists(publicDir/p.filename(),ec) || fs::exists(publicDir/(name+L".url"),ec) ||
                fs::exists(publicDir/name,ec);
        }
        if (occupied) continue;
        if (MoveFileExW(temp,p.c_str(),MOVEFILE_COPY_ALLOWED)) {
            // Tell the shell about just this item and return while delivery proceeds.
            PIDLIST_ABSOLUTE item{};
            if (SUCCEEDED(SHParseDisplayName(p.c_str(),nullptr,&item,0,nullptr))) {
                SHChangeNotify(SHCNE_CREATE,SHCNF_IDLIST|SHCNF_FLUSHNOWAIT,item,nullptr);
                CoTaskMemFree(item);
            } else {
                SHChangeNotify(SHCNE_CREATE,SHCNF_PATHW|SHCNF_FLUSHNOWAIT,p.c_str(),nullptr);
            }
            return;
        }
        const auto error=GetLastError();
        if (error!=ERROR_ALREADY_EXISTS && error!=ERROR_FILE_EXISTS) winrt::throw_hresult(HRESULT_FROM_WIN32(error));
    }
}
