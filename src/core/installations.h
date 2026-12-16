#pragma once
#include "config.h"

inline bool installed(Game g,const fs::path& path) {
    std::error_code ec;
    return path.is_absolute() && gameFile(g,path) && fs::is_regular_file(path,ec) &&
        fs::is_directory(path.parent_path()/(path.stem().wstring()+L"_Data"),ec);
}

inline fs::path regPath(HKEY installs,const std::wstring& keyPath,const wchar_t* exe) {
    DWORD bytes{};
    if (RegGetValueW(installs,keyPath.c_str(),L"GameInstallPath",RRF_RT_REG_SZ|RRF_RT_REG_EXPAND_SZ,nullptr,nullptr,&bytes)) return {};
    std::wstring value(bytes/2+1,0);
    if (RegGetValueW(installs,keyPath.c_str(),L"GameInstallPath",RRF_RT_REG_SZ|RRF_RT_REG_EXPAND_SZ,nullptr,value.data(),&bytes)) return {};
    return (fs::path(value.c_str())/exe).lexically_normal();
}
struct GameRegistryPaths { std::wstring primary, alternate; };

inline GameRegistryPaths graphicsRegistryPaths(Game game) {
    // Windows key names are independent of display titles and launcher vendors.
    // bh3_global covers multiple clients. Never try other regions' settings as fallbacks.
    switch (game) {
    case Game::Genshin:       return {LR"(Software\miHoYo\原神)",{}};
    case Game::GenshinGlobal: return {LR"(Software\miHoYo\Genshin Impact)",{}};
    case Game::Petit:         return {LR"(Software\miHoYo\星布谷地)",{}};
    case Game::PetitGlobal:   return {LR"(Software\miHoYo\PetitPlanet)",{}};
    case Game::Honkai:        return {LR"(Software\miHoYo\崩坏3)",{}};
    case Game::HonkaiGlobal:  return {LR"(Software\miHoYo\Honkai Impact 3rd)",{}};
    case Game::StarRail:      return {LR"(Software\miHoYo\崩坏：星穹铁道)",{}};
    case Game::StarRailGlobal:return {LR"(Software\Cognosphere\Star Rail)",{}};
    }
    throw std::invalid_argument("unknown game");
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
