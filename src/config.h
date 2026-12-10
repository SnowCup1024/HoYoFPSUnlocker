#pragma once
#include "common.h"
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include <fstream>
#include <sstream>
#include <vector>
#include <stdexcept>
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
    static Config blank() {
        return {json::JsonObject::Parse(LR"({"genshinImpact":{"path":"","fps":0},"petitplanet":{"path":"","fps":0}})")};
    }
    static Config load(const fs::path& path,bool allowEmpty=false) {
        std::ifstream file(path,std::ios::binary);
        if (!file) throw std::runtime_error("read config");
        std::ostringstream bytes; bytes<<file.rdbuf();
        auto data=bytes.str();
        if (data.starts_with("\xef\xbb\xbf")) data.erase(0,3);
        if (allowEmpty && data.find_first_not_of(" \r\n\t")==std::string::npos) return {json::JsonObject()};
        return {json::JsonObject::Parse(winrt::to_hstring(data))};
    }
    Entry get(Game g) const {
        auto obj=root.GetNamedObject(key(g));
        auto n=obj.GetNamedNumber(L"fps");
        if (!(n>=0 && n<=1000) || n!=int(n) || (n!=0 && !validFps(g,int(n)))) throw std::runtime_error("fps");
        auto path=fs::path(std::wstring(obj.GetNamedString(L"path"))).lexically_normal();
        return {path.make_preferred(),int(n)};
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
            item.SetNamedValue(L"fps",json::JsonValue::CreateNumberValue(0)); changed=true;
        }
        return changed;
    }
    void save(const fs::path& path) const {
        std::wstring jsonText=L"{";
        bool first=true;
        for (auto const& field:root) {
            jsonText+=first?L"\r\n  ":L",\r\n  ";
            first=false;
            jsonText+=json::JsonValue::CreateStringValue(field.Key()).Stringify().c_str();
            jsonText+=L": ";
            jsonText+=field.Value().Stringify().c_str();
        }
        jsonText+=L"\r\n}\r\n";
        auto tmp=path.wstring()+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
        std::ofstream file(tmp,std::ios::binary);
        file<<winrt::to_string(jsonText);
        file.close();
        if (!file || !MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
            DeleteFileW(tmp.c_str());
            throw std::runtime_error("save config");
        }
    }
};
inline fs::path regPath(HKEY installs,const std::wstring& keyPath,const wchar_t* exe) {
    DWORD bytes{};
    if (RegGetValueW(installs,keyPath.c_str(),L"GameInstallPath",RRF_RT_REG_SZ|RRF_RT_REG_EXPAND_SZ,nullptr,nullptr,&bytes)) return {};
    std::wstring value(bytes/2+1,0);
    if (RegGetValueW(installs,keyPath.c_str(),L"GameInstallPath",RRF_RT_REG_SZ|RRF_RT_REG_EXPAND_SZ,nullptr,value.data(),&bytes)) return {};
    return (fs::path(value.c_str())/exe).lexically_normal();
}
inline fs::path discover(Game g,HKEY installs) {
    auto path=g==Game::Genshin
        ? regPath(installs,L"Software\\miHoYo\\HYP\\1_1\\hk4e_cn",L"YuanShen.exe")
        : regPath(installs,L"Software\\miHoYo\\HYP\\1_1\\hyg_cn",L"PetitPlanet.exe");
    return installed(g,path)?path:fs::path{};
}
inline bool supportedInstallation(Game game,const fs::path& path,HKEY installs=HKEY_CURRENT_USER) {
    if (!installed(game,path)) return false;
    if (game==Game::Genshin) return true;
    // Petit Planet's executable name alone does not identify the region.
    auto registered=discover(game,installs);
    std::error_code error;
    return !registered.empty() && fs::equivalent(path,registered,error);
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
        std::wstring name=std::wstring(title(game))+L"【FPS解锁】";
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
